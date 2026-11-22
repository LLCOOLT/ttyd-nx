// The script namespace `gmap`: the field map (map objects, groups, materials, collision).
//
// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// data/lto_symbols.txt gives them stand-ins: the registration records take their addresses with
// adrp/add, as from this file.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "math/vector.h"
#include "script/game.h"
#include "util/color.h"
#include "wld/cam/road_data.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

#define HIDDEN __attribute__((visibility("hidden")))

namespace gmap {

// Script constants (registered by address).
const s32 LeftPull = 0;
const s32 LeftPush = 1;
const s32 RightPull = 2;
const s32 RightPush = 3;
const s32 CenterPull = 4;
const s32 CenterPush = 5;
const s32 LeftShutter = 6;
const s32 RightShutter = 7;
const s32 Auto = 8;
const s32 EntryArg_LinkID = 2;
const s32 EntryArg_Param1 = 3;
const s32 ExitArg_LinkID = 2;
const s32 ExitArg_Param1 = 3;
const s32 LinkType_Bero = 0;
const s32 LinkType_BeroBG = 1;
const s32 LinkType_BeroDoorBG = 2;
const s32 LinkType_Dokan = 3;
const s32 LinkType_DokanBG = 4;
const s32 LinkType_Door = 5;
const s32 LinkType_Goal = 6;
const s32 LinkType_Save = 7;
const s32 LinkType_Pitfall = 9;
const s32 LinkType_PitfallBG = 10;

}  // namespace gmap

using wld::fld::gmap::Gmap;
using wld::fld::gmap::GmapHandle;
using wld::fld::maplink::LinkNode;

// The map the calling script belongs to, or the field's map when it belongs to none.
static Gmap* GetGmap(as::Context* context) {
    Gmap* gmap = static_cast<Gmap*>(context->m_Gmap.get());
    if (gmap != nullptr && gmap->m_Index != util::HANDLE_INDEX_NONE &&
        util::g_HandleSlots[gmap->m_Type][gmap->m_Index].object == gmap) {
        return gmap;
    }
    return wld::fld::g_Manager->m_GmapManager->getGmap();
}

// The animation in slot `index` of the map's current render object (null when the slot is empty).
static gfx::ModelAnim* GetAnime(Gmap* gmap, s32 index) {
    wld::base::Model* model = gmap->m_Model.operator->();
    return model->m_Objs.data()[model->m_CurrentObj]->obj->m_AnimSet->m_Anims[index];
}

static GmapHandle Entry() {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_GmapManager->create("test", "Fld_AD_Town");
}

static as::string GetMapId() {
    Gmap* gmap = GetGmap(as::Context::current());
    if (gmap == nullptr) {
        as::Context::current()->done();
        return as::string("");
    }
    as::string id(gmap->m_Data->m_MapId);
    as::Context::current()->done();
    return id;
}

static as::string GetCourseId() {
    Gmap* gmap = GetGmap(as::Context::current());
    if (gmap == nullptr) {
        as::Context::current()->done();
        return as::string("");
    }
    as::string id(gmap->m_Data->m_CourseId);
    as::Context::current()->done();
    return id;
}

HIDDEN void WaitInitializeEvent();

HIDDEN void WaitFieldMain();

static void LoadSettings(as::string& id) {
    g_Wld->m_GfxObj->loadSettings(0, id.c_str(), nullptr, false);
}

static void ChangeAnime(const as::string& anime_name, s32 idx) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        gmap->changeAnime(anime_name.c_str(), 0.0f, idx, true, false);
    }
    as::Context::current()->done();
}

static void ChangeAnimeForce(const as::string& anime_name, s32 idx) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        std::string& name = gmap->m_AnimeNames[idx];
        if (!name.empty()) {
            name = "";
            gmap->m_Model->destroyAnime(idx);
        }
        gmap->changeAnime(anime_name.c_str(), 0.0f, idx, true, false);
    }
    as::Context::current()->done();
}

static void WaitAnimeEnd(s32 idx) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        gfx::ModelAnim* anime = GetAnime(gmap, idx);
        if (anime != nullptr && anime->m_FrameCtrl != nullptr && anime->m_FrameCtrl->m_EndFrame != 0.0f) {
            bool end = anime->m_IsLooped;
            as::Context* context = as::Context::current();
            if (end) {
                context->done();
            } else {
                context->wait();
            }
            return;
        }
    }
    as::Context::current()->done();
}

static void DestroyAnime(s32 idx) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        std::string& name = gmap->m_AnimeNames[idx];
        if (!name.empty()) {
            name = "";
            gmap->m_Model->destroyAnime(idx);
        }
    }
    as::Context::current()->done();
}

static bool IsAnimeContinue(s32 idx) {
    if (as::Context::running()->isFirstCall()) {
        Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
        as::Context* context = as::Context::current();
        if (gmap == nullptr) {
            context->done();
            return false;
        }
        context->m_NativeWork.setPointer(gmap);
    }
    as::Context::current()->done();
    return false;
}

static void WaitAnimeNextLoop(s32 idx) {
    if (as::Context::running()->isFirstCall()) {
        Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
        as::Context* context = as::Context::current();
        if (gmap == nullptr) {
            context->done();
            return;
        }
        context->m_NativeWork.setPointer(gmap);
    }
    as::Context::current()->done();
}

static void SetAnimeFrame(f32 frame, s32 index) {
    if (Gmap* gmap = GetGmap(as::Context::current())) {
        gmap->m_Model->setAnimeFrame(frame, index);
    }
    as::Context::current()->done();
}

static f32 GetAnimeFrame(s32 index) {
    Gmap* gmap = GetGmap(as::Context::current());
    f32 frame = 0.0f;
    gfx::ModelAnim* anime = GetAnime(gmap, index);
    if (anime != nullptr && anime->m_FrameCtrl != nullptr) {
        frame = anime->m_FrameCtrl->m_Frame;
    }
    as::Context::current()->done();
    return frame;
}

static void SetAnimeSpeed(f32 frame, s32 index) {
    if (Gmap* gmap = GetGmap(as::Context::current())) {
        if (gfx::ModelAnim* anime = GetAnime(gmap, index)) {
            anime->m_Speed = frame;
        }
    }
    as::Context::current()->done();
}

static f32 GetAnimeSpeed(s32 index) {
    Gmap* gmap = GetGmap(as::Context::current());
    f32 speed;
    if (gfx::ModelAnim* anime = GetAnime(gmap, index)) {
        speed = anime->m_Speed;
    } else {
        speed = 1.0f;
    }
    as::Context::current()->done();
    return speed;
}

static f32 GetTotalAnimeFrame(s32 index) {
    f32 total = 0.0f;
    if (Gmap* gmap = GetGmap(as::Context::current())) {
        gfx::ModelAnim* anime = GetAnime(gmap, index);
        if (anime != nullptr && anime->m_FrameCtrl != nullptr) {
            total = anime->m_FrameCtrl->m_EndFrame;
        }
    }
    as::Context::current()->done();
    return total;
}

static as::string GetAnimeName(s32 index) {
    Gmap* gmap = GetGmap(as::Context::current());
    if (gmap == nullptr) {
        as::Context::current()->done();
        return as::string("");
    }
    const char* name = gmap->m_AnimeNames[index].c_str();
    as::Context::current()->done();
    return as::string(name != nullptr ? name : "");
}

static void WaitAnimeFrame(f32 frame, s32 index) {
    if (GetGmap(as::Context::current()) == nullptr || GetTotalAnimeFrame(index) < frame) {
        as::Context::current()->done();
        return;
    }
    f32 now = GetAnimeFrame(index);
    f32 total = GetTotalAnimeFrame(index);
    as::Context* context = as::Context::current();
    if (now < frame && now < total && frame < total) {
        context->end(as::NATIVE_SUSPEND);
    } else {
        context->done();
    }
}

static void SetAnimeStopSystemFlag(bool stop, s32 index, s32 sys_flag) {
    GetGmap(as::Context::current());
    as::Context::current()->done();
}

HIDDEN math::Vec3 GetLctPos(const as::string& lctName);

HIDDEN bool IsLctVisible(const as::string& lctName, bool recursive);

HIDDEN void SetLctVisible(const as::string& lctName, bool visible);

static void Exit(const as::string& id, bool disable_no_auto_cinema, bool disable_push_death_group_log) {
    const char* name = id.c_str();
    wld::fld::Manager* field = wld::fld::g_Manager;
    if (disable_no_auto_cinema) {
        field->m_DisableNoAutoCinema = true;
    }
    if (disable_push_death_group_log) {
        field->m_DisablePushDeathGroupLog = true;
    }
    field->m_MaplinkManager->exit(name, true);
    as::Context::current()->done();
}

static void ExitEvent(const as::string& id, bool disable_no_auto_cinema, bool disable_push_death_group_log) {
    const char* name = id.c_str();
    Gmap* gmap = GetGmap(as::Context::current());
    wld::fld::Manager* field = wld::fld::g_Manager;
    if (disable_no_auto_cinema) {
        field->m_DisableNoAutoCinema = true;
    }
    if (disable_push_death_group_log) {
        field->m_DisablePushDeathGroupLog = true;
    }
    field->m_MaplinkManager->exitEvent(gmap, name, wld::fld::maplink::Manager::EXIT_EVENT_PRIORITY);
    as::Context::current()->done();
}

static void DisablePushDeathGroupLog() {
    wld::fld::g_Manager->m_DisablePushDeathGroupLog = true;
    as::Context::current()->done();
}

static void LinkGetPos(const as::string& id, f32& x, f32& y, f32& z, bool check_ground) {
    wld::fld::maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
    links->getPos(links->findIndex(id.c_str()), x, y, z, check_ground);
    as::Context::current()->done();
}

static bool LinkGetGoalPos(const as::string& id, f32& x, f32& y, f32& z, bool check_ground) {
    wld::fld::maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
    bool found = links->getGoalPos(links->findIndex(id.c_str()), x, y, z, check_ground);
    as::Context::current()->done();
    return found;
}

static void LinkGetDirection(const as::string& id, f32& dir) {
    const char* name = id.c_str();
    if (LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name)) {
        dir = link->getDirection();
    }
    as::Context::current()->done();
}

static as::string LinkGetLocate(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    return as::string(link != nullptr ? link->locateOrNull() : "");
}

static bool LinkCheckWalk(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    if (link == nullptr) {
        return false;
    }
    u32 event = wld::fld::player::GetMario()->m_Flags->event;
    if (event & 2) {
        return link->m_Walk[0];
    }
    if (event & 4) {
        return link->m_Walk[1];
    }
    return false;
}

static as::string LinkGetType(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    return as::string(link != nullptr ? link->m_Kind.c_str() : "");
}

static s32 LinkGetDoorType(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    return link != nullptr ? link->m_DoorType : 0;
}

static bool LinkCheckDoorToDoor(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    return link != nullptr ? link->m_DoorToDoor : false;
}

static bool LinkCheckDoorDown(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    return link != nullptr ? link->m_DoorDown : false;
}

static as::string LinkGetMarioDir(const as::string& id) {
    wld::fld::maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
    LinkNode* link = links->find(id.c_str());
    as::string dir;
    if (link != nullptr) {
        dir = link->m_Dir.c_str();
    } else {
        dir = "none";
    }
    as::Context::current()->done();
    return dir;
}

HIDDEN void LinkGetDokanConfig(const as::string& id, as::string& lobj, as::string& anim, as::string& camera, s32& animIndex, bool& isReverse);

static as::string LinkGetFuncEnterName(const as::string& id) {
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(id.c_str());
    return as::string(link->getEnterFunc());
}

static as::string LinkGetFuncExitName(const as::string& id) {
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(id.c_str());
    return as::string(link->getExitFunc());
}

static as::string LinkGetFuncEnterNameDefault(const as::string& id) {
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(id.c_str());
    return as::string(wld::fld::maplink::GetDefaultEnterFunc(link->getType()));
}

static as::string LinkGetFuncExitNameDefault(const as::string& id) {
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(id.c_str());
    return as::string(wld::fld::maplink::GetDefaultExitFunc(link->getType()));
}

static as::string LinkGetExitName() {
    as::Context::current()->done();
    if (LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->getExitLink()) {
        return as::string(link->nameOrNull());
    }
    return as::string();
}

static as::string LinkGetNextName() {
    as::Context::current()->done();
    if (LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->getExitLink()) {
        return as::string(link->nextNameOrNull());
    }
    return as::string();
}

static void LinkCancel(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    if (link != nullptr) {
        as::string func(link->getExitFunc());
        wld::fld::g_Manager->m_CasesManager->cancel(link->nameOrNull(), nullptr, func.c_str());
    }
}

static void LinkUncancel(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    if (link != nullptr) {
        as::string func(link->getExitFunc());
        wld::fld::g_Manager->m_CasesManager->uncancel(link->nameOrNull(), nullptr, func.c_str());
    }
}

static void LinkExitCancel() {
    wld::fld::g_Manager->m_MaplinkManager->m_Flags |= wld::fld::maplink::Manager::FLAG_EXIT_CANCEL;
    as::Context::current()->done();
}

static void LinkExitUncancel() {
    wld::fld::g_Manager->m_MaplinkManager->m_Flags &= ~wld::fld::maplink::Manager::FLAG_EXIT_CANCEL;
    as::Context::current()->done();
}

// The game tests the exit-cancel bit here.
static bool LinkCheckSameMap() {
    u32 flags = wld::fld::g_Manager->m_MaplinkManager->m_Flags;
    as::Context::current()->done();
    return (flags & wld::fld::maplink::Manager::FLAG_EXIT_CANCEL) != 0;
}

HIDDEN bool LinkCheckSameGroup();

static as::string GetLastEnterNode() {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_MaplinkManager->m_LastEnterNode;
}

static as::string GetLastExitNode() {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_MaplinkManager->m_LastExitNode;
}

static void DisableCourseCaption() {
    as::Context::current()->done();
    wld::fld::g_Manager->m_MaplinkManager->m_CourseCaption = false;
}

static void EnableCourseCaption() {
    as::Context::current()->done();
    wld::fld::g_Manager->m_MaplinkManager->m_CourseCaption = true;
}

static bool CheckCourseCaption() {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_MaplinkManager->m_CourseCaption;
}

static as::string GetArriveID() {
    as::Context::current()->done();
    const char* id = wld::fld::g_Manager->m_MaplinkManager->m_ArriveId.c_str_or_null();
    if (id != nullptr) {
        return as::string(id);
    }
    return as::string("");
}

static as::string LinkGetExitFadeOut(const as::string& link_id) {
    as::Context::current()->done();
    const char* fade = wld::fld::g_Manager->m_MaplinkManager->getExitFadeOut(link_id.c_str());
    if (fade != nullptr) {
        return as::string(fade);
    }
    return as::string("");
}

static as::string LinkGetNextFadeIn(const as::string& link_id) {
    as::Context::current()->done();
    const char* fade = wld::fld::g_Manager->m_MaplinkManager->getNextFadeIn(link_id.c_str());
    if (fade != nullptr) {
        return as::string(fade);
    }
    return as::string("");
}

HIDDEN void LinkSetFade(const as::string& linkId, const as::string& exitFadeOut, const as::string& nextFadeIn);

HIDDEN bool IsEnterMapBG(const as::string& linkId);

HIDDEN void LinkSetNextName(const as::string& linkId, const as::string& nextMap);

static as::string GetLastMapId() {
    return wld::fld::g_Manager->m_MaplinkManager->m_LastMapId;
}

static as::string GetLastCourseId() {
    return wld::fld::g_Manager->m_MaplinkManager->m_LastCourseId;
}

static as::string GetLastStageId() {
    return wld::fld::g_Manager->m_MaplinkManager->m_LastStageId;
}

HIDDEN void SetIgnoreDokanName();

static void SetDisableMeshCollision(const as::string& mesh, bool ignore, bool copyToChildren) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        gmap->setDisableMeshCollision(mesh.c_str(), ignore, copyToChildren);
    }
    as::Context::current()->done();
}

static void EnableMeshCollision(const as::string& mesh, bool copyToChildren) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        gmap->enableMeshCollision(mesh.c_str(), copyToChildren);
    }
    as::Context::current()->done();
}

static void DisableMeshCollision(const as::string& mesh, bool copyToChildren) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        gmap->disableMeshCollision(mesh.c_str(), copyToChildren);
    }
    as::Context::current()->done();
}

static bool IsExistBoundingShape(const as::string& shape_name) {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_ColManager->isExistBoundingShape(shape_name.c_str());
}

static math::Vec3 GetBoundingShapePos(const as::string& shape_name) {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_ColManager->getBoundingShapePos(shape_name.c_str());
}

static math::Vec3 GetBoundingShapeSize(const as::string& shape_name) {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_ColManager->getBoundingShapeSize(shape_name.c_str());
}

HIDDEN bool IsContainBoundingBox(const as::string& boxName, const math::Vec3& pos);

static bool IsContainBoundingBox(const as::string& box_name, const math::Vec3& pos, f32 expand) {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_ColManager->isContainBoundingBox(box_name.c_str(), pos, expand);
}

static bool SetBoundingShapePos(const as::string& box_name, const math::Vec3& pos) {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_ColManager->setBoundingShapePos(box_name.c_str(), pos);
}

static bool AddBoundingBox(const as::string& box_name, const math::Vec3& center, const math::Vec3& bounds,
                           const math::Mtx43& rotmtx) {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_ColManager->addBoundingBox(box_name.c_str(), center, bounds, rotmtx);
}

HIDDEN void RemoveBoundingShape(const as::string& boxName);

static void SetEnabledBoundingShape(const as::string& box_name, bool enabled) {
    as::Context::current()->done();
    wld::fld::g_Manager->m_ColManager->setEnabledBoundingShape(box_name.c_str(), enabled);
}

static void RoadCurveOff(as::string curveName) {
    ::g_Wld->m_Field->m_RoadData->CurveOff(curveName.c_str(), false, false);
}

static void RoadCurveOn(as::string curveName) {
    ::g_Wld->m_Field->m_RoadData->CurveOn(curveName.c_str(), false, false);
}

static void RoadCurveStartWithOnly(as::string curveNameStartWith) {
    ::g_Wld->m_Field->m_RoadData->CurveOn(curveNameStartWith.c_str(), true, true);
}

static void RoadCurveNotStartWithOnly(as::string curveNameStartWith) {
    ::g_Wld->m_Field->m_RoadData->CurveOff(curveNameStartWith.c_str(), true, true);
}

static void RoadCurveSetOffsetRotY_Deg(as::string curveName, f32 deg) {
    ::g_Wld->m_Field->m_RoadData->CurveSetOffsetRotateY(curveName.c_str(), deg, false);
}

HIDDEN void RoadPlayModelOff(as::string curveName);

HIDDEN void RoadPlayModelOn(as::string curveName);

static void HideNode(const as::string& name, bool copyToChildren) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        gmap->hideNode(name.c_str(), copyToChildren);
    }
    as::Context::current()->done();
}

static void ShowNode(const as::string& name, bool copyToChildren) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        gmap->showNode(name.c_str(), copyToChildren);
    }
    as::Context::current()->done();
}

static bool IsHideNode(const as::string& name) {
    bool hidden = true;
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        hidden = gmap->isHideNode(name.c_str());
    }
    as::Context::current()->done();
    return hidden;
}

static bool IsShowNode(const as::string& name) {
    bool shown = false;
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        shown = gmap->isShowNode(name.c_str());
    }
    as::Context::current()->done();
    return shown;
}

HIDDEN void TranslateNode(const as::string& name, const math::Vec3& pos);

HIDDEN math::Vec3 GetWorldPosNode(const as::string& name);

HIDDEN math::Mtx43 GetWorldMtxNode(const as::string& name);

HIDDEN void ScaleNode(const as::string& name, const math::Vec3& scale);

HIDDEN void RotateNode(const as::string& name, const math::Vec3& rot);

static as::string GetEntryBeroName() {
    as::Context::current()->done();
    const char* name = wld::fld::g_Manager->m_MaplinkManager->m_EntryBeroName.c_str_or_null();
    if (name != nullptr) {
        return as::string(name);
    }
    return as::string("");
}

static bool IsSaveEntry() {
    as::Context::current()->done();
    return strcmp(wld::fld::g_Manager->m_MaplinkManager->m_EntryBeroName.c_str_or_null(), "__save") == 0;
}

static void KillAnimeSound(s32 idx) {
    as::Context::current()->done();
}

static void KillAnimeEffect(s32 idx) {
    as::Context::current()->done();
}

static void SetBlendColor(s32 r, s32 g, s32 b, s32 a) {
    wld::fld::g_Manager->m_GmapManager->getGmap()->m_BlendColor = util::Color4u8(r, g, b, a);
    as::Context::current()->done();
}

static void SetBlendColor2(s32 r, s32 g, s32 b, s32 a) {
    wld::fld::g_Manager->m_GmapManager->getGmap()->m_BlendColor2 = util::Color4u8(r, g, b, a);
    as::Context::current()->done();
}

static void SetBoundingTypeDynamic() {
    Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
    wld::base::Model* model = gmap->m_Model.operator->();
    model->m_Objs.data()[model->m_CurrentObj]->obj->m_BoundingType = gfx::models::DefaultObj::BOUNDING_TYPE_DYNAMIC;
}

static void SetBoundingTypeDefault() {
    Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
    wld::base::Model* model = gmap->m_Model.operator->();
    model->m_Objs.data()[model->m_CurrentObj]->obj->m_BoundingType = gfx::models::DefaultObj::BOUNDING_TYPE_DEFAULT;
}

HIDDEN as::ScriptHandle GetScript();

static void SelectSameLocateLink(const as::string& link_id) {
    wld::fld::g_Manager->m_MaplinkManager->selectSameLocateLink(link_id.c_str());
    as::Context::current()->done();
}

// The script API.
static as::RegisterGlobalProperty s_LeftPull("gmap", "const as_s32 LeftPull", &gmap::LeftPull);
static as::RegisterGlobalProperty s_LeftPush("gmap", "const as_s32 LeftPush", &gmap::LeftPush);
static as::RegisterGlobalProperty s_RightPull("gmap", "const as_s32 RightPull", &gmap::RightPull);
static as::RegisterGlobalProperty s_RightPush("gmap", "const as_s32 RightPush", &gmap::RightPush);
static as::RegisterGlobalProperty s_CenterPull("gmap", "const as_s32 CenterPull", &gmap::CenterPull);
static as::RegisterGlobalProperty s_CenterPush("gmap", "const as_s32 CenterPush", &gmap::CenterPush);
static as::RegisterGlobalProperty s_LeftShutter("gmap", "const as_s32 LeftShutter", &gmap::LeftShutter);
static as::RegisterGlobalProperty s_RightShutter("gmap", "const as_s32 RightShutter", &gmap::RightShutter);
static as::RegisterGlobalProperty s_Auto("gmap", "const as_s32 Auto", &gmap::Auto);
static as::RegisterGlobalFunction s_Entry("gmap", asFUNCTION(Entry), "Handle Entry()");
static as::RegisterGlobalProperty s_EntryArg_LinkID("gmap", "const as_s32 EntryArg_LinkID", &gmap::EntryArg_LinkID);
static as::RegisterGlobalProperty s_EntryArg_Param1("gmap", "const as_s32 EntryArg_Param1", &gmap::EntryArg_Param1);
static as::RegisterGlobalProperty s_ExitArg_LinkID("gmap", "const as_s32 ExitArg_LinkID", &gmap::ExitArg_LinkID);
static as::RegisterGlobalProperty s_ExitArg_Param1("gmap", "const as_s32 ExitArg_Param1", &gmap::ExitArg_Param1);
static as::RegisterGlobalProperty s_LinkType_Bero("gmap", "const as_s32 LinkType_Bero", &gmap::LinkType_Bero);
static as::RegisterGlobalProperty s_LinkType_BeroBG("gmap", "const as_s32 LinkType_BeroBG", &gmap::LinkType_BeroBG);
static as::RegisterGlobalProperty s_LinkType_BeroDoorBG("gmap", "const as_s32 LinkType_BeroDoorBG", &gmap::LinkType_BeroDoorBG);
static as::RegisterGlobalProperty s_LinkType_Dokan("gmap", "const as_s32 LinkType_Dokan", &gmap::LinkType_Dokan);
static as::RegisterGlobalProperty s_LinkType_DokanBG("gmap", "const as_s32 LinkType_DokanBG", &gmap::LinkType_DokanBG);
static as::RegisterGlobalProperty s_LinkType_Door("gmap", "const as_s32 LinkType_Door", &gmap::LinkType_Door);
static as::RegisterGlobalProperty s_LinkType_Goal("gmap", "const as_s32 LinkType_Goal", &gmap::LinkType_Goal);
static as::RegisterGlobalProperty s_LinkType_Save("gmap", "const as_s32 LinkType_Save", &gmap::LinkType_Save);
static as::RegisterGlobalProperty s_LinkType_Pitfall("gmap", "const as_s32 LinkType_Pitfall", &gmap::LinkType_Pitfall);
static as::RegisterGlobalProperty s_LinkType_PitfallBG("gmap", "const as_s32 LinkType_PitfallBG", &gmap::LinkType_PitfallBG);
static as::RegisterGlobalFunction s_GetMapId("gmap", asFUNCTION(GetMapId), "string GetMapId(void)");
static as::RegisterGlobalFunction s_GetCourseId("gmap", asFUNCTION(GetCourseId), "string GetCourseId(void)");
static as::RegisterGlobalFunction s_WaitInitializeEvent("gmap", asFUNCTION(WaitInitializeEvent), "void WaitInitializeEvent(void)");
static as::RegisterGlobalFunction s_WaitFieldMain("gmap", asFUNCTION(WaitFieldMain), "void WaitFieldMain(void)");
static as::RegisterGlobalFunction s_LoadSettings("gmap", asFUNCTION(LoadSettings), "void LoadSettings(string& id)");
static as::RegisterGlobalFunction s_ChangeAnime("gmap", asFUNCTION(ChangeAnime), "void ChangeAnime( const string& anime_name, int idx = 0)");
static as::RegisterGlobalFunction s_ChangeAnimeForce("gmap", asFUNCTION(ChangeAnimeForce), "void ChangeAnimeForce( const string& anime_name, int idx = 0)");
static as::RegisterGlobalFunction s_WaitAnimeEnd("gmap", asFUNCTION(WaitAnimeEnd), "void WaitAnimeEnd( int idx = 0 )");
static as::RegisterGlobalFunction s_DestroyAnime("gmap", asFUNCTION(DestroyAnime), "void DestroyAnime( int idx = 0 )");
static as::RegisterGlobalFunction s_IsAnimeContinue("gmap", asFUNCTION(IsAnimeContinue), "bool IsAnimeContinue( int idx = 0 )");
static as::RegisterGlobalFunction s_WaitAnimeNextLoop("gmap", asFUNCTION(WaitAnimeNextLoop), "void WaitAnimeNextLoop( int idx = 0 )");
static as::RegisterGlobalFunction s_SetAnimeFrame("gmap", asFUNCTION(SetAnimeFrame), "void SetAnimeFrame( float frame, int index = 0 )");
static as::RegisterGlobalFunction s_GetAnimeFrame("gmap", asFUNCTION(GetAnimeFrame), "float GetAnimeFrame( int index = 0 )");
static as::RegisterGlobalFunction s_SetAnimeSpeed("gmap", asFUNCTION(SetAnimeSpeed), "void SetAnimeSpeed( float frame, int index = 0 )");
static as::RegisterGlobalFunction s_GetAnimeSpeed("gmap", asFUNCTION(GetAnimeSpeed), "float GetAnimeSpeed( int index = 0 )");
static as::RegisterGlobalFunction s_GetTotalAnimeFrame("gmap", asFUNCTION(GetTotalAnimeFrame), "float GetTotalAnimeFrame( int index = 0 )");
static as::RegisterGlobalFunction s_GetAnimeName("gmap", asFUNCTION(GetAnimeName), "string GetAnimeName( int index = 0 )");
static as::RegisterGlobalFunction s_WaitAnimeFrame("gmap", asFUNCTION(WaitAnimeFrame), "void WaitAnimeFrame( float frame, int index = 0 )");
static as::RegisterGlobalFunction s_SetAnimeStopSystemFlag("gmap", asFUNCTION(SetAnimeStopSystemFlag), "void SetAnimeStopSystemFlag(bool stop, s32 index=0, s32 sys_flag=-1)");
static as::RegisterGlobalFunction s_GetLctPos("gmap", asFUNCTION(GetLctPos), "math::Vec3 GetLctPos(const string& lct_name)");
static as::RegisterGlobalFunction s_IsLctVisible("gmap", asFUNCTION(IsLctVisible), "bool IsLctVisible(const string& lct_name, bool recursive)");
static as::RegisterGlobalFunction s_SetLctVisible("gmap", asFUNCTION(SetLctVisible), "void SetLctVisible(const string& lct_name, bool visible)");
static as::RegisterGlobalFunction s_Exit("gmap", asFUNCTION(Exit), "void Exit(const string& id, bool disable_no_auto_cinema = false, bool disable_push_death_group_log = false)");
static as::RegisterGlobalFunction s_ExitEvent("gmap", asFUNCTION(ExitEvent), "void ExitEvent(const string& id, bool disable_no_auto_cinema = false, bool disable_push_death_group_log = false)");
static as::RegisterGlobalFunction s_DisablePushDeathGroupLog("gmap", asFUNCTION(DisablePushDeathGroupLog), "void DisablePushDeathGroupLog()");
static as::RegisterGlobalFunction s_LinkGetPos("gmap", asFUNCTION(LinkGetPos), "void LinkGetPos(const string& id, float& x, float& y, float& z, bool check_ground = true)");
static as::RegisterGlobalFunction s_LinkGetGoalPos("gmap", asFUNCTION(LinkGetGoalPos), "bool LinkGetGoalPos(const string& id, float& x, float& y, float& z, bool check_ground = true)");
static as::RegisterGlobalFunction s_LinkGetDirection("gmap", asFUNCTION(LinkGetDirection), "void LinkGetDirection(const string& id, float& dir)");
static as::RegisterGlobalFunction s_LinkGetLocate("gmap", asFUNCTION(LinkGetLocate), "string LinkGetLocate(const string& id)");
static as::RegisterGlobalFunction s_LinkCheckWalk("gmap", asFUNCTION(LinkCheckWalk), "bool LinkCheckWalk(const string& id)");
static as::RegisterGlobalFunction s_LinkGetType("gmap", asFUNCTION(LinkGetType), "string LinkGetType(const string& id)");
static as::RegisterGlobalFunction s_LinkGetDoorType("gmap", asFUNCTION(LinkGetDoorType), "s32 LinkGetDoorType(const string& id)");
static as::RegisterGlobalFunction s_LinkCheckDoorToDoor("gmap", asFUNCTION(LinkCheckDoorToDoor), "bool LinkCheckDoorToDoor(const string& id)");
static as::RegisterGlobalFunction s_LinkCheckDoorDown("gmap", asFUNCTION(LinkCheckDoorDown), "bool LinkCheckDoorDown(const string& id)");
static as::RegisterGlobalFunction s_LinkGetMarioDir("gmap", asFUNCTION(LinkGetMarioDir), "string LinkGetMarioDir(const string& id)");
static as::RegisterGlobalFunction s_LinkGetDokanConfig("gmap", asFUNCTION(LinkGetDokanConfig), "void LinkGetDokanConfig(const string& id, string& lobj, string& anim, string& camera, int& anim_index, bool& is_reverse)");
static as::RegisterGlobalFunction s_LinkGetFuncEnterName("gmap", asFUNCTION(LinkGetFuncEnterName), "string LinkGetFuncEnterName(const string& id)");
static as::RegisterGlobalFunction s_LinkGetFuncExitName("gmap", asFUNCTION(LinkGetFuncExitName), "string LinkGetFuncExitName(const string& id)");
static as::RegisterGlobalFunction s_LinkGetFuncEnterNameDefault("gmap", asFUNCTION(LinkGetFuncEnterNameDefault), "string LinkGetFuncEnterNameDefault(const string& id)");
static as::RegisterGlobalFunction s_LinkGetFuncExitNameDefault("gmap", asFUNCTION(LinkGetFuncExitNameDefault), "string LinkGetFuncExitNameDefault(const string& id)");
static as::RegisterGlobalFunction s_LinkGetExitName("gmap", asFUNCTION(LinkGetExitName), "string LinkGetExitName(void)");
static as::RegisterGlobalFunction s_LinkGetNextName("gmap", asFUNCTION(LinkGetNextName), "string LinkGetNextName(void)");
static as::RegisterGlobalFunction s_LinkCancel("gmap", asFUNCTION(LinkCancel), "void LinkCancel(const string& id)");
static as::RegisterGlobalFunction s_LinkUncancel("gmap", asFUNCTION(LinkUncancel), "void LinkUncancel(const string& id)");
static as::RegisterGlobalFunction s_LinkExitCancel("gmap", asFUNCTION(LinkExitCancel), "void LinkExitCancel()");
static as::RegisterGlobalFunction s_LinkExitUncancel("gmap", asFUNCTION(LinkExitUncancel), "void LinkExitUncancel()");
static as::RegisterGlobalFunction s_LinkCheckSameMap("gmap", asFUNCTION(LinkCheckSameMap), "bool LinkCheckSameMap()");
static as::RegisterGlobalFunction s_LinkCheckSameGroup("gmap", asFUNCTION(LinkCheckSameGroup), "bool LinkCheckSameGroup()");
static as::RegisterGlobalFunction s_GetLastEnterNode("gmap", asFUNCTION(GetLastEnterNode), "string GetLastEnterNode()");
static as::RegisterGlobalFunction s_GetLastExitNode("gmap", asFUNCTION(GetLastExitNode), "string GetLastExitNode()");
static as::RegisterGlobalFunction s_DisableCourseCaption("gmap", asFUNCTION(DisableCourseCaption), "void DisableCourseCaption()");
static as::RegisterGlobalFunction s_EnableCourseCaption("gmap", asFUNCTION(EnableCourseCaption), "void EnableCourseCaption()");
static as::RegisterGlobalFunction s_CheckCourseCaption("gmap", asFUNCTION(CheckCourseCaption), "bool CheckCourseCaption()");
static as::RegisterGlobalFunction s_GetArriveID("gmap", asFUNCTION(GetArriveID), "string GetArriveID()");
static as::RegisterGlobalFunction s_LinkGetExitFadeOut("gmap", asFUNCTION(LinkGetExitFadeOut), "string LinkGetExitFadeOut(const string& link_id)");
static as::RegisterGlobalFunction s_LinkGetNextFadeIn("gmap", asFUNCTION(LinkGetNextFadeIn), "string LinkGetNextFadeIn(const string& link_id)");
static as::RegisterGlobalFunction s_LinkSetFade("gmap", asFUNCTION(LinkSetFade), "void LinkSetFade(const string& link_id, const string& exit_fade_out, const string& next_fade_in)");
static as::RegisterGlobalFunction s_IsEnterMapBG("gmap", asFUNCTION(IsEnterMapBG), "bool IsEnterMapBG(const string& link_id)");
static as::RegisterGlobalFunction s_LinkSetNextName("gmap", asFUNCTION(LinkSetNextName), "void LinkSetNextName(const string& link_id, const string& next_map)");
static as::RegisterGlobalFunction s_GetLastMapId("gmap", asFUNCTION(GetLastMapId), "string GetLastMapId()");
static as::RegisterGlobalFunction s_GetLastCourseId("gmap", asFUNCTION(GetLastCourseId), "string GetLastCourseId()");
static as::RegisterGlobalFunction s_GetLastStageId("gmap", asFUNCTION(GetLastStageId), "string GetLastStageId()");
static as::RegisterGlobalFunction s_SetIgnoreDokanName("gmap", asFUNCTION(SetIgnoreDokanName), "void SetIgnoreDokanName()");
static as::RegisterGlobalFunction s_SetDisableMeshCollision("gmap", asFUNCTION(SetDisableMeshCollision), "void SetDisableMeshCollision( const string& mesh, bool ignore, bool copyToChildren = true )");
static as::RegisterGlobalFunction s_EnableMeshCollision("gmap", asFUNCTION(EnableMeshCollision), "void EnableMeshCollision( const string& mesh, bool copyToChildren = true )");
static as::RegisterGlobalFunction s_DisableMeshCollision("gmap", asFUNCTION(DisableMeshCollision), "void DisableMeshCollision( const string& mesh, bool copyToChildren = true )");
static as::RegisterGlobalFunction s_IsExistBoundingShape("gmap", asFUNCTION(IsExistBoundingShape), "bool IsExistBoundingShape(const string& shape_name)");
static as::RegisterGlobalFunction s_GetBoundingShapePos("gmap", asFUNCTION(GetBoundingShapePos), "math::Vec3 GetBoundingShapePos(const string& shape_name)");
static as::RegisterGlobalFunction s_GetBoundingShapeSize("gmap", asFUNCTION(GetBoundingShapeSize), "math::Vec3 GetBoundingShapeSize(const string& shape_name)");
static as::RegisterGlobalFunction s_IsContainBoundingBox("gmap", asFUNCTIONPR(IsContainBoundingBox, (const as::string&, const math::Vec3&), bool), "bool IsContainBoundingBox(const string& box_name, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_IsContainBoundingBox2("gmap", asFUNCTIONPR(IsContainBoundingBox, (const as::string&, const math::Vec3&, f32), bool), "bool IsContainBoundingBox(const string& box_name, const math::Vec3& pos, float expand)");
static as::RegisterGlobalFunction s_SetBoundingShapePos("gmap", asFUNCTION(SetBoundingShapePos), "bool SetBoundingShapePos(const string& box_name, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_AddBoundingBox("gmap", asFUNCTION(AddBoundingBox), "bool AddBoundingBox(const string& box_name, const math::Vec3& center, const math::Vec3& bounds, const math::Mtx43& rotmtx)");
static as::RegisterGlobalFunction s_RemoveBoundingShape("gmap", asFUNCTION(RemoveBoundingShape), "void RemoveBoundingShape(const string& box_name)");
static as::RegisterGlobalFunction s_SetEnabledBoundingShape("gmap", asFUNCTION(SetEnabledBoundingShape), "void SetEnabledBoundingShape(const string& box_name, bool enabled)");
static as::RegisterGlobalFunction s_RoadCurveOff("gmap", asFUNCTION(RoadCurveOff), "void RoadCurveOff(string curveName)");
static as::RegisterGlobalFunction s_RoadCurveOn("gmap", asFUNCTION(RoadCurveOn), "void RoadCurveOn(string curveName)");
static as::RegisterGlobalFunction s_RoadCurveStartWithOnly("gmap", asFUNCTION(RoadCurveStartWithOnly), "void RoadCurveStartWithOnly(string curveNameStartWith)");
static as::RegisterGlobalFunction s_RoadCurveNotStartWithOnly("gmap", asFUNCTION(RoadCurveNotStartWithOnly), "void RoadCurveNotStartWithOnly(string curveNameStartWith)");
static as::RegisterGlobalFunction s_RoadCurveSetOffsetRotY_Deg("gmap", asFUNCTION(RoadCurveSetOffsetRotY_Deg), "void RoadCurveSetOffsetRotY_Deg(string curveName, float deg)");
static as::RegisterGlobalFunction s_RoadPlayModelOff("gmap", asFUNCTION(RoadPlayModelOff), "void RoadPlayModelOff(string curveName)");
static as::RegisterGlobalFunction s_RoadPlayModelOn("gmap", asFUNCTION(RoadPlayModelOn), "void RoadPlayModelOn(string curveName)");
static as::RegisterGlobalFunction s_HideNode("gmap", asFUNCTION(HideNode), "void HideNode(const string& name, bool copyToChildren=true)");
static as::RegisterGlobalFunction s_ShowNode("gmap", asFUNCTION(ShowNode), "void ShowNode(const string& name, bool copyToChildren=true)");
static as::RegisterGlobalFunction s_IsHideNode("gmap", asFUNCTION(IsHideNode), "bool IsHideNode(const string& name)");
static as::RegisterGlobalFunction s_IsShowNode("gmap", asFUNCTION(IsShowNode), "bool IsShowNode(const string& name)");
static as::RegisterGlobalFunction s_TranslateNode("gmap", asFUNCTION(TranslateNode), "void TranslateNode(const string& name, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetWorldPosNode("gmap", asFUNCTION(GetWorldPosNode), "math::Vec3 GetWorldPosNode(const string& name)");
static as::RegisterGlobalFunction s_GetWorldMtxNode("gmap", asFUNCTION(GetWorldMtxNode), "math::Mtx43 GetWorldMtxNode(const string& name)");
static as::RegisterGlobalFunction s_ScaleNode("gmap", asFUNCTION(ScaleNode), "void ScaleNode(const string& name, const math::Vec3& scale)");
static as::RegisterGlobalFunction s_RotateNode("gmap", asFUNCTION(RotateNode), "void RotateNode(const string& name, const math::Vec3& rot)");
static as::RegisterGlobalFunction s_GetEntryBeroName("gmap", asFUNCTION(GetEntryBeroName), "string GetEntryBeroName(void)");
static as::RegisterGlobalFunction s_IsSaveEntry("gmap", asFUNCTION(IsSaveEntry), "bool IsSaveEntry(void)");
static as::RegisterGlobalFunction s_KillAnimeSound("gmap", asFUNCTION(KillAnimeSound), "void KillAnimeSound(int idx=0)");
static as::RegisterGlobalFunction s_KillAnimeEffect("gmap", asFUNCTION(KillAnimeEffect), "void KillAnimeEffect(int idx=0)");
static as::RegisterGlobalFunction s_SetBlendColor("gmap", asFUNCTION(SetBlendColor), "void SetBlendColor(int r, int g, int b, int a)");
static as::RegisterGlobalFunction s_SetBlendColor2("gmap", asFUNCTION(SetBlendColor2), "void SetBlendColor2(int r, int g, int b, int a)");
static as::RegisterGlobalFunction s_SetBoundingTypeDynamic("gmap", asFUNCTION(SetBoundingTypeDynamic), "void SetBoundingTypeDynamic()");
static as::RegisterGlobalFunction s_SetBoundingTypeDefault("gmap", asFUNCTION(SetBoundingTypeDefault), "void SetBoundingTypeDefault()");
static as::RegisterGlobalFunction s_GetScript("gmap", asFUNCTION(GetScript), "as::ScriptHandle GetScript()");
static as::RegisterGlobalFunction s_SelectSameLocateLink("gmap", asFUNCTION(SelectSameLocateLink), "void SelectSameLocateLink(const as::string& link_id)");
