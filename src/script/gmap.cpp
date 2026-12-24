// The script namespace `gmap`: the field map (map objects, groups, materials, collision).

#include <algorithm>
#include <cstring>
#include <string>

#include "collision/object/obj_root.h"
#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "as/variable.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "math/vector.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "script/game.h"
#include "util/color.h"
#include "wld/cam/road_data.h"
#include "wld/cam/road_play_model_control.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/state.h"
#include "wld/gfx_obj.h"
#include "wld/cam/manager.h"
#include "wld/manager.h"

namespace gmap {

// Constants that the scripts read.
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

/** The map the calling script belongs to, or the field's map when it belongs to none. */
static Gmap* GetGmap(as::Context* context) {
    Gmap* gmap = static_cast<Gmap*>(context->m_Gmap.get());
    if (gmap != nullptr && gmap->m_Index != util::HANDLE_INDEX_NONE &&
        util::g_HandleSlots[gmap->m_Type][gmap->m_Index].object == gmap) {
        return gmap;
    }
    return wld::fld::g_Manager->m_GmapManager->getGmap();
}

/** The animation in slot `index` of the map's current render object (null when the slot is empty). */
static gfx::ModelAnim* GetAnime(Gmap* gmap, s32 index) {
    wld::base::Model* model = gmap->m_ModelLoads.m_Model.operator->();
    return model->m_Objs.data()[model->m_CurrentObj]->obj->m_AnimSet->m_Anims[index].get();
}

/** Makes the map model of Rogueport for a test. */
static GmapHandle Entry() {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_GmapManager->create("test", "Fld_AD_Town");
}

/** The id of the map, such as a room of an area. */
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

/** The id of the area the map belongs to. */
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

/** The field's map, or null. */
static Gmap* GetFieldGmap() {
    return wld::fld::g_Manager->m_GmapManager->getGmap();
}

/** Waits while the map prepares and its initialize event runs. */
static void WaitInitializeEvent() {
    Gmap* gmap = GetFieldGmap();
    if (gmap != nullptr && (gmap->m_Preparing ||
                            gmap->m_ActionScripts.isRunning(wld::fld::gmap::GMAP_ACTION_START))) {
        as::Context::running()->wait();
        return;
    }
    if (!wld::fld::g_Manager->m_MapLoaded) {
        as::Context::running()->wait();
        return;
    }
    wld::fld::maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
    // A link's enter thread that is this script marks the links as started.
    as::Context* current = as::Context::current();
    as::Context* enter = links->m_EnterContext.get();
    if (enter != nullptr && enter->m_State == as::Context::STATE_RUNNING && enter == current) {
        links->m_Started = true;
    }
    as::Context::current()->done();
}

/** Waits until the field runs its main state. */
static void WaitFieldMain() {
    s32 state = wld::fld::g_Manager->m_StateManager->m_Current->m_Id;
    as::Context* context = as::Context::current();
    if (state != wld::fld::STATE_FIELD_MAIN) {
        context->wait();
    } else {
        context->done();
    }
}

/** Loads the light and picture settings `id` for the map. */
static void LoadSettings(as::string& id) {
    g_Wld->m_GfxObj->loadSettings(0, id.c_str(), nullptr, false);
}

/** Plays an animation of the map's model. */
static void ChangeAnime(const as::string& anime_name, s32 idx) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        gmap->changeAnime(anime_name.c_str(), idx, 0.0f, true, false);
    }
    as::Context::current()->done();
}

/** Plays an animation of the map's model from the start, even if it is playing already. */
static void ChangeAnimeForce(const as::string& anime_name, s32 idx) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        std::string& name = gmap->m_ModelLoads.m_AnimeNames[idx];
        if (!name.empty()) {
            name = "";
            gmap->m_ModelLoads.m_Model->destroyAnime(idx);
        }
        gmap->changeAnime(anime_name.c_str(), idx, 0.0f, true, false);
    }
    as::Context::current()->done();
}

/** Waits until the animation of the map's model has played through once. */
static void WaitAnimeEnd(s32 idx) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        gfx::ModelAnim* anime = GetAnime(gmap, idx);
        if (anime == nullptr || anime->m_FrameCtrl == nullptr || anime->m_FrameCtrl->m_EndFrame == 0.0f) {
            as::Context::current()->done();
            return;
        }
        bool end = anime->m_IsLooped;
        as::Context* context = as::Context::current();
        if (!end) {
            context->wait();
            return;
        }
        context->done();
        return;
    }
    as::Context::current()->done();
}

/** Ends an animation of the map's model. */
static void DestroyAnime(s32 idx) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        std::string& name = gmap->m_ModelLoads.m_AnimeNames[idx];
        if (!name.empty()) {
            name = "";
            gmap->m_ModelLoads.m_Model->destroyAnime(idx);
        }
    }
    as::Context::current()->done();
}

/** Always false in this version. */
static bool IsAnimeContinue(s32 idx) {
    as::Context* context;
    if (as::Context::running()->isFirstCall()) {
        Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
        context = as::Context::current();
        if (gmap == nullptr) {
            goto done;
        }
        context->m_NativeWork.setPointer(gmap);
    }
    context = as::Context::current();
done:
    context->done();
    return false;
}

/** Waits for nothing in this version. */
static void WaitAnimeNextLoop(s32 idx) {
    as::Context* context;
    if (as::Context::running()->isFirstCall()) {
        Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
        context = as::Context::current();
        if (gmap == nullptr) {
            goto done;
        }
        context->m_NativeWork.setPointer(gmap);
    }
    context = as::Context::current();
done:
    context->done();
}

/** Sets the frame of the animation of the map's model. */
static void SetAnimeFrame(f32 frame, s32 index) {
    if (Gmap* gmap = GetGmap(as::Context::current())) {
        gmap->m_ModelLoads.m_Model->setAnimeFrame(frame, index);
    }
    as::Context::current()->done();
}

/** The frame the animation of the map's model is at. */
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

/** Sets the speed of the animation of the map's model. */
static void SetAnimeSpeed(f32 frame, s32 index) {
    if (Gmap* gmap = GetGmap(as::Context::current())) {
        if (gfx::ModelAnim* anime = GetAnime(gmap, index)) {
            anime->m_Speed = frame;
        }
    }
    as::Context::current()->done();
}

/** The speed of the animation of the map's model, 1 when none plays. */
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

/** The last frame of the animation of the map's model. */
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

/** The name of the animation of the map's model. */
static as::string GetAnimeName(s32 index) {
    Gmap* gmap = GetGmap(as::Context::current());
    if (gmap == nullptr) {
        as::Context::current()->done();
        return as::string("");
    }
    const char* name = gmap->m_ModelLoads.m_AnimeNames[index].c_str();
    as::Context::current()->done();
    if (name == nullptr) {
        return as::string("");
    }
    return as::string(name);
}

/**
 * Waits until the map's animation in slot `index` has reached `frame`. It is done at once without a map, or
 * when the animation is shorter.
 */
static void WaitAnimeFrame(f32 frame, s32 index) {
    as::Context* context;
    if (GetGmap(as::Context::current()) == nullptr) {
        context = as::Context::running();
        context->m_ScriptContext->SetCustomInt(as::NATIVE_DONE);
    } else if (GetTotalAnimeFrame(index) < frame) {
        context = as::Context::running();
        context->m_ScriptContext->SetCustomInt(as::NATIVE_DONE);
    } else {
        f32 now = GetAnimeFrame(index);
        f32 total = GetTotalAnimeFrame(index);
        context = as::Context::running();
        if (now < frame && now < total && frame < total) {
            context->m_ScriptContext->SetCustomInt(as::NATIVE_SUSPEND);
        } else {
            context->m_ScriptContext->SetCustomInt(as::NATIVE_DONE);
        }
    }
    context->m_AbortHandler = nullptr;
}

/** Does nothing in this version. */
static void SetAnimeStopSystemFlag(bool stop, s32 index, s32 sys_flag) {
    GetGmap(as::Context::current());
    as::Context::current()->done();
}

/** The world position of the map model's locator `lctName`. */
static math::Vec3 GetLctPos(const as::string& lctName) {
    if (Gmap* gmap = GetFieldGmap()) {
        if (gfx::models::DefaultObj* model = gmap->m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::lct::Manager* locators = model->m_Locators;
            s32 boneIndex = locators->findBoneIndex(lctName.c_str());
            if (boneIndex >= 0) {
                as::Context::current()->done();
                return math::Vec3(locators->m_Skeleton->GetWorldMtxArray()[boneIndex]._m.val[3]);
            }
        }
    }
    as::Context::current()->done();
    return math::Vec3Static::Zero();
}

/** Whether a part of the map's model is shown. With `recursive` the parts it hangs on count too. */
static bool IsLctVisible(const as::string& lctName, bool recursive) {
    if (Gmap* gmap = GetFieldGmap()) {
        if (gfx::models::DefaultObj* model = gmap->m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::lct::Manager* locators = model->m_Locators;
            s32 boneIndex = locators->findBoneIndex(lctName.c_str());
            if (boneIndex >= 0) {
                as::Context::current()->done();
                return locators->isBoneVisible(boneIndex, recursive);
            }
        }
    }
    as::Context::current()->done();
    return false;
}

/** Shows or hides a part of the map's model. */
static void SetLctVisible(const as::string& lctName, bool visible) {
    if (Gmap* gmap = GetFieldGmap()) {
        if (gfx::models::DefaultObj* model = gmap->m_ModelLoads.m_Model->getCurrentObj()) {
            s32 boneIndex = model->m_Locators->findBoneIndex(lctName.c_str());
            if (boneIndex >= 0) {
                static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->SetBoneVisibility(boneIndex, visible);
            }
        }
    }
    as::Context::current()->done();
}

/**
 * Leaves the map through the exit `id`. The flags leave out the cinema bars that otherwise come in with the
 * next map, and the note that keeps the enemies beaten here away.
 */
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

/** Leaves the map through the exit `id` as part of an event. The flags mean the same as for Exit. */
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

/** Leaves out the note that keeps the enemies beaten on this map away, for the next time Mario leaves. */
static void DisablePushDeathGroupLog() {
    wld::fld::g_Manager->m_DisablePushDeathGroupLog = true;
    as::Context::current()->done();
}

/** Where the exit or entrance `id` of the map is, on the ground if `check_ground` is set. */
static void LinkGetPos(const as::string& id, f32& x, f32& y, f32& z, bool check_ground) {
    wld::fld::maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
    links->getPos(links->findIndex(id.c_str()), x, y, z, check_ground);
    as::Context::current()->done();
}

/** Where Mario walks to when he comes in at the entrance `id`. Returns whether there is such a point. */
static bool LinkGetGoalPos(const as::string& id, f32& x, f32& y, f32& z, bool check_ground) {
    wld::fld::maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
    bool found = links->getGoalPos(links->findIndex(id.c_str()), x, y, z, check_ground);
    as::Context::current()->done();
    return found;
}

/** The direction of the exit or entrance `id`. `dir` stays as it is when there is none. */
static void LinkGetDirection(const as::string& id, f32& dir) {
    const char* name = id.c_str();
    if (LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name)) {
        dir = link->getDirection();
    }
    as::Context::current()->done();
}

/** On which side of the map the exit or entrance `id` lies. */
static as::string LinkGetLocate(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    return as::string(link != nullptr ? link->locateOrNull() : "");
}

/**
 * Whether Mario walks by himself at the exit or entrance `id`, depending on whether he is coming or going.
 */
static bool LinkCheckWalk(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    if (link == nullptr) {
        return false;
    }
    u32 event = wld::fld::player::GetMario()->m_Flags->event;
    if (event & wld::fld::player::EVENT_ENTER) {
        return link->m_Walk[0];
    }
    if (event & wld::fld::player::EVENT_EXIT) {
        return link->m_Walk[1];
    }
    return false;
}

/** The kind of the exit or entrance `id`, such as a door or a pipe. */
static as::string LinkGetType(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    return as::string(link != nullptr ? link->m_Kind.c_str() : "");
}

/** The kind of door at the exit or entrance `id`. */
static s32 LinkGetDoorType(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    return link != nullptr ? link->m_DoorType : 0;
}

/** Whether the exit or entrance `id` leads from one door straight to another. */
static bool LinkCheckDoorToDoor(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    return link != nullptr ? link->m_DoorToDoor : false;
}

/** Whether the door at the exit or entrance `id` leads down. */
static bool LinkCheckDoorDown(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    return link != nullptr ? link->m_DoorDown : false;
}

/** Which way Mario looks at the entrance `id`, or "none". */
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

using wld::fld::maplink::LINK_TYPE_BERO_BG;
using wld::fld::maplink::LINK_TYPE_BERO_DOOR_BG;
using wld::fld::maplink::LINK_TYPE_DOKAN;
using wld::fld::maplink::LINK_TYPE_DOKAN_BG;
using wld::fld::maplink::LINK_TYPE_PITFALL_BG;

/** The pipe settings of the link `id`; empty when it is not a pipe. */
static void LinkGetDokanConfig(const as::string& id, as::string& lobj, as::string& anim, as::string& camera,
                               s32& animIndex, bool& isReverse) {
    lobj = "";
    anim = "";
    camera = "";
    animIndex = 0;
    isReverse = false;
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(id.c_str());
    if (link->getType() == LINK_TYPE_DOKAN || link->getType() == LINK_TYPE_DOKAN_BG) {
        lobj = link->m_DokanLobj.c_str();
        // FAKE: no code; keeps the address of the pipe's animation name at hand over the assignment above.
        // Three in a row, so that the addition comes first.
        const u8* p = reinterpret_cast<const u8*>(&link->m_DokanAnim) + 0x10;
        FAKE_VALUE(p);
        FAKE_VALUE(p);
        FAKE_VALUE(p);
        bool animIsLong = (*reinterpret_cast<const u8*>(&link->m_DokanAnim) & 1) != 0;
        const char* animInline = reinterpret_cast<const char*>(&link->m_DokanAnim) + 1;
        const char* animLong = *reinterpret_cast<const char* const*>(p);
        const char* camInline = reinterpret_cast<const char*>(p + 9);
        anim = animIsLong ? animLong : animInline;
        bool camIsLong = (*reinterpret_cast<const u8*>(&link->m_DokanCamera) & 1) != 0;
        const char* camLong = *reinterpret_cast<const char* const*>(reinterpret_cast<const u8*>(&link->m_DokanCamera) + 0x10);
        camera = camIsLong ? camLong : camInline;
        animIndex = link->m_DokanAnimIndex;
        isReverse = link->m_DokanReverse;
    }
    as::Context::current()->done();
}

/** The script function that runs when Mario comes in at `id`. */
static as::string LinkGetFuncEnterName(const as::string& id) {
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(id.c_str());
    return as::string(link->getEnterFunc());
}

/** The script function that runs when Mario leaves at `id`. */
static as::string LinkGetFuncExitName(const as::string& id) {
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(id.c_str());
    return as::string(link->getExitFunc());
}

/** The script function that usually runs when Mario comes in at an entrance of the kind that `id` has. */
static as::string LinkGetFuncEnterNameDefault(const as::string& id) {
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(id.c_str());
    return as::string(wld::fld::maplink::GetDefaultEnterFunc(link->getType()));
}

/** The script function that usually runs when Mario leaves at an exit of the kind that `id` has. */
static as::string LinkGetFuncExitNameDefault(const as::string& id) {
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(id.c_str());
    return as::string(wld::fld::maplink::GetDefaultExitFunc(link->getType()));
}

/** The name of the exit Mario is leaving by, empty when he is not leaving. */
static as::string LinkGetExitName() {
    as::Context::current()->done();
    if (LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->getExitLink()) {
        return as::string(link->nameOrNull());
    }
    return as::string();
}

/** The name of the entrance in the next map that Mario is leaving for, empty when he is not leaving. */
static as::string LinkGetNextName() {
    as::Context::current()->done();
    if (LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->getExitLink()) {
        return as::string(link->nextNameOrNull());
    }
    return as::string();
}

/** Turns off the exit `id`. */
static void LinkCancel(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    if (link != nullptr) {
        as::string func(link->getExitFunc());
        wld::fld::g_Manager->m_CasesManager->cancel(link->nameOrNull(), nullptr, func.c_str());
    }
}

/** Turns the exit `id` on again. */
static void LinkUncancel(const as::string& id) {
    const char* name = id.c_str();
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(name);
    as::Context::current()->done();
    if (link != nullptr) {
        as::string func(link->getExitFunc());
        wld::fld::g_Manager->m_CasesManager->uncancel(link->nameOrNull(), nullptr, func.c_str());
    }
}

/** Turns off all exits of the map. */
static void LinkExitCancel() {
    wld::fld::g_Manager->m_MaplinkManager->m_Flags |= wld::fld::maplink::Manager::FLAG_EXIT_CANCEL;
    as::Context::current()->done();
}

/** Turns the exits of the map on again. */
static void LinkExitUncancel() {
    wld::fld::g_Manager->m_MaplinkManager->m_Flags &= ~wld::fld::maplink::Manager::FLAG_EXIT_CANCEL;
    as::Context::current()->done();
}

/**
 * Whether the player leaves by a link that leads to the same map. The bit is FLAG_EXIT_CANCEL, which
 * LinkExitCancel sets too.
 */
static bool LinkCheckSameMap() {
    u32 flags = wld::fld::g_Manager->m_MaplinkManager->m_Flags;
    as::Context::current()->done();
    return (flags & wld::fld::maplink::Manager::FLAG_EXIT_CANCEL) != 0;
}

/**
 * Whether the map Mario leaves for, or comes from, is in the same group as this one (the groups of the map
 * data, or their names).
 */
static bool LinkCheckSameGroup() {
    as::Context::current()->done();
    // While Mario leaves, the other map is the one behind the link; while he comes in, it is the one he was
    // on before.
    u32 events = wld::fld::player::g_Manager->find("mario")->m_Flags->event;
    const wld::fld::gmap::MapData* there;
    const wld::fld::gmap::MapData* here;
    if (events & wld::fld::player::EVENT_EXIT) {
        wld::fld::maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
        const char* next;
        switch (links->m_ArriveSide) {
        case wld::fld::maplink::Manager::ARRIVE_LINK:
        case wld::fld::maplink::Manager::ARRIVE_SAVE:
        case wld::fld::maplink::Manager::ARRIVE_NONE:
            if (links->m_EnterName.c_str_or_null() != nullptr) {
                next = links->m_EnterName.c_str_or_null();
                break;
            }
            [[fallthrough]];
        case wld::fld::maplink::Manager::SIDE_FRONT:
        case wld::fld::maplink::Manager::SIDE_BACK:
            next = links->m_ExitLink.m_NextMap.c_str();
            if (*next == '\0') {
                return false;
            }
            break;
        default:
            return false;
        }
        if (next == nullptr) {
            return false;
        }
        here = wld::fld::gmap::FindMapData(wld::fld::g_Manager->m_MapData->m_MapId,
                                           wld::fld::g_Manager->m_MapData->m_Group);
        there = wld::fld::gmap::FindMapData(next, wld::fld::g_Manager->m_MapData->m_Group);
    } else if (events & wld::fld::player::EVENT_ENTER) {
        as::string course = wld::fld::g_Manager->m_MaplinkManager->m_LastCourseId;
        if (course.empty()) {
            here = nullptr;
            there = nullptr;
        } else {
            here = wld::fld::gmap::FindMapData(wld::fld::g_Manager->m_MapData->m_MapId,
                                               wld::fld::g_Manager->m_MapData->m_Group);
            there = wld::fld::gmap::FindMapData(course.c_str(), wld::fld::g_Manager->m_MapData->m_Group);
        }
    } else {
        return false;
    }
    if (here == nullptr || there == nullptr) {
        return false;
    }
    if (here->m_NpcGroup != 0 && there->m_NpcGroup != 0) {
        return here->m_NpcGroup == there->m_NpcGroup;
    }
    if (here->m_CourseId == nullptr || there->m_CourseId == nullptr) {
        return false;
    }
    return std::strcmp(here->m_CourseId, there->m_CourseId) == 0;
}

/** The name of the entrance Mario came in by last. */
static as::string GetLastEnterNode() {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_MaplinkManager->m_LastEnterNode;
}

/** The name of the exit Mario left by last. */
static as::string GetLastExitNode() {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_MaplinkManager->m_LastExitNode;
}

/** Keeps the name of the area from being shown when Mario comes in. */
static void DisableCourseCaption() {
    as::Context::current()->done();
    wld::fld::g_Manager->m_MaplinkManager->m_CourseCaption = false;
}

/** Lets the name of the area be shown when Mario comes in. */
static void EnableCourseCaption() {
    as::Context::current()->done();
    wld::fld::g_Manager->m_MaplinkManager->m_CourseCaption = true;
}

/** Whether the name of the area is shown when Mario comes in. */
static bool CheckCourseCaption() {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_MaplinkManager->m_CourseCaption;
}

/** The id of the entrance that Mario arrives at. */
static as::string GetArriveID() {
    as::Context::current()->done();
    const char* id = wld::fld::g_Manager->m_MaplinkManager->m_ArriveId.c_str_or_null();
    if (id != nullptr) {
        return as::string(id);
    }
    return as::string("");
}

/** The fade with which the screen goes dark at the exit `link_id`. */
static as::string LinkGetExitFadeOut(const as::string& link_id) {
    as::Context::current()->done();
    const char* fade = wld::fld::g_Manager->m_MaplinkManager->getExitFadeOut(link_id.c_str());
    if (fade != nullptr) {
        return as::string(fade);
    }
    return as::string("");
}

/** The fade with which the next map appears after the exit `link_id`. */
static as::string LinkGetNextFadeIn(const as::string& link_id) {
    as::Context::current()->done();
    const char* fade = wld::fld::g_Manager->m_MaplinkManager->getNextFadeIn(link_id.c_str());
    if (fade != nullptr) {
        return as::string(fade);
    }
    return as::string("");
}

/** Sets the fade with which the screen goes dark at the exit `id`. */
static inline void SetLinkExitFadeOut(wld::fld::maplink::Manager* mgr, const char* id, const char* fade) {
    if (LinkNode* link = mgr->find(id)) {
        link->m_ExitFadeOut = fade;
    }
}

/** Sets the fade with which the next map appears after the exit `id`. */
static inline void SetLinkNextFadeIn(wld::fld::maplink::Manager* mgr, const char* id, const char* fade) {
    if (LinkNode* link = mgr->find(id)) {
        link->m_NextFadeIn = fade;
    }
}

/**
 * Sets the two fades of an exit: the one that makes the screen dark and the one with which the next map
 * appears.
 */
static void LinkSetFade(const as::string& linkId, const as::string& exitFadeOut, const as::string& nextFadeIn) {
    as::Context::current()->done();
    SetLinkExitFadeOut(wld::fld::g_Manager->m_MaplinkManager, linkId.c_str(), exitFadeOut.c_str());
    SetLinkNextFadeIn(wld::fld::g_Manager->m_MaplinkManager, linkId.c_str(), nextFadeIn.c_str());
}

/** Whether the link `linkId` leads into the map's background. */
static bool IsEnterMapBG(const as::string& linkId) {
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(linkId.c_str());
    as::Context::current()->done();
    if (link != nullptr) {
        if (link->getType() == LINK_TYPE_DOKAN_BG || link->getType() == LINK_TYPE_BERO_BG ||
            link->getType() == LINK_TYPE_BERO_DOOR_BG || link->getType() == LINK_TYPE_PITFALL_BG) {
            return true;
        }
    }
    return false;
}

/** Sets the map that an exit leads to. */
static void LinkSetNextName(const as::string& linkId, const as::string& nextMap) {
    LinkNode* link = wld::fld::g_Manager->m_MaplinkManager->find(linkId.c_str());
    as::Context::current()->done();
    if (link != nullptr) {
        link->m_NextMap = nextMap.c_str();
    }
}

/** The id of the map Mario was in before. */
static as::string GetLastMapId() {
    return wld::fld::g_Manager->m_MaplinkManager->m_LastMapId;
}

/** The id of the area Mario was in before. */
static as::string GetLastCourseId() {
    return wld::fld::g_Manager->m_MaplinkManager->m_LastCourseId;
}

/** The id of the stage Mario was in before. */
static as::string GetLastStageId() {
    return wld::fld::g_Manager->m_MaplinkManager->m_LastStageId;
}

/** The pipe the player leaves by is not taken again on arrival. */
static void SetIgnoreDokanName() {
    as::Context::current()->done();
    wld::fld::maplink::Manager* links = wld::fld::g_Manager->m_MaplinkManager;
    if (wld::fld::maplink::LinkNode* link = links->getExitLink()) {
        wld::fld::player::PlayerParam* param = wld::fld::player::g_Manager->m_Param.get();
        param->m_DokanCaseName = std::string_view(link->nextNameOrNull());
    }
}

/**
 * Lets characters go through a part of the map, or not; `copyToChildren` takes the parts that hang on it
 * too.
 */
static void SetDisableMeshCollision(const as::string& mesh, bool ignore, bool copyToChildren) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        gmap->setDisableMeshCollision(mesh.c_str(), ignore, copyToChildren);
    }
    as::Context::current()->done();
}

/** Makes a part of the map solid. With `copyToChildren` this includes the parts that hang on it. */
static void EnableMeshCollision(const as::string& mesh, bool copyToChildren) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        gmap->enableMeshCollision(mesh.c_str(), copyToChildren);
    }
    as::Context::current()->done();
}

/**
 * Lets characters pass through a part of the map. With `copyToChildren` this includes the parts that hang on
 * it.
 */
static void DisableMeshCollision(const as::string& mesh, bool copyToChildren) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        gmap->disableMeshCollision(mesh.c_str(), copyToChildren);
    }
    as::Context::current()->done();
}

/** Whether the map has an area called `shape_name`. */
static bool IsExistBoundingShape(const as::string& shape_name) {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_ColManager->isExistBoundingShape(shape_name.c_str());
}

/** The middle of an area of the map. */
static math::Vec3 GetBoundingShapePos(const as::string& shape_name) {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_ColManager->getBoundingShapePos(shape_name.c_str());
}

/** The size of an area of the map. */
static math::Vec3 GetBoundingShapeSize(const as::string& shape_name) {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_ColManager->getBoundingShapeSize(shape_name.c_str());
}

/** Whether a point lies in an area of the map. */
static bool IsContainBoundingBox(const as::string& boxName, const math::Vec3& pos) {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_ColManager->isContainBoundingBox(std::string(boxName.c_str()), pos, 0.0f);
}

/** Whether a point lies in an area of the map that is made larger by `expand`. */
static bool IsContainBoundingBox(const as::string& box_name, const math::Vec3& pos, f32 expand) {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_ColManager->isContainBoundingBox(box_name.c_str(), pos, expand);
}

/** Moves an area of the map. Returns whether there is one of that name. */
static bool SetBoundingShapePos(const as::string& box_name, const math::Vec3& pos) {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_ColManager->setBoundingShapePos(box_name.c_str(), pos);
}

/** Adds an area to the map: a box with the given middle, size and rotation. */
static bool AddBoundingBox(const as::string& box_name, const math::Vec3& center, const math::Vec3& bounds,
                           const math::Mtx43& rotmtx) {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_ColManager->addBoundingBox(box_name.c_str(), center, bounds, rotmtx);
}

/** Takes the bounding shape `boxName` out of the map's hit shape. */
static void RemoveBoundingShape(const as::string& boxName) {
    as::Context::current()->done();
    std::string name(boxName.c_str());
    wld::fld::gmap::Manager* manager = wld::fld::g_Manager->m_GmapManager;
    // The count is not used.
    s32 count = 0;
    for (auto it = manager->m_ChrList.begin(), end = manager->m_ChrList.end(); it != end; ++it) {
        count++;
    }
    Gmap* gmap = count != 0 ? manager->getGmap() : nullptr;
    if (gmap != nullptr) {
        if (collision::object::ObjRoot* shape = gmap->m_HitShape) {
            if (shape->m_Shapes.RemoveShape(name)) {
                shape->m_Changed = true;
            }
        }
    }
}

/** Turns an area of the map on or off. */
static void SetEnabledBoundingShape(const as::string& box_name, bool enabled) {
    as::Context::current()->done();
    wld::fld::g_Manager->m_ColManager->setEnabledBoundingShape(box_name.c_str(), enabled);
}

/** Turns off a path of the camera. */
static void RoadCurveOff(as::string curveName) {
    ::g_Wld->m_CamManager->m_RoadData->CurveOff(curveName.c_str(), false, false);
}

/** Turns on a path of the camera. */
static void RoadCurveOn(as::string curveName) {
    ::g_Wld->m_CamManager->m_RoadData->CurveOn(curveName.c_str(), false, false);
}

/** Turns on only those paths of the camera whose names start with the given text. */
static void RoadCurveStartWithOnly(as::string curveNameStartWith) {
    ::g_Wld->m_CamManager->m_RoadData->CurveOn(curveNameStartWith.c_str(), true, true);
}

/** Turns off only those paths of the camera whose names start with the given text. */
static void RoadCurveNotStartWithOnly(as::string curveNameStartWith) {
    ::g_Wld->m_CamManager->m_RoadData->CurveOff(curveNameStartWith.c_str(), true, true);
}

/** Turns the view of a path of the camera by `deg` degrees about the vertical axis. */
static void RoadCurveSetOffsetRotY_Deg(as::string curveName, f32 deg) {
    ::g_Wld->m_CamManager->m_RoadData->CurveSetOffsetRotateY(curveName.c_str(), deg, false);
}

/** Hides the play models of the road curve `curveName`. */
static void RoadPlayModelOff(as::string curveName) {
    wld::cam::RoadPlayModelControl* control =
        static_cast<wld::cam::RoadPlayModelControl*>(
            static_cast<wld::cam::Manager*>(::g_Wld->m_GfxObj->getSceneObj()->m_Camera->m_Controller->m_State)
                ->current()
                ->m_Road);
    const char* name = curveName.c_str();
    control->OnOff(control->m_Data, name, false, false, false);
}

/** Shows the models along the camera road `curveName` again. */
static void RoadPlayModelOn(as::string curveName) {
    wld::cam::RoadPlayModelControl* control =
        static_cast<wld::cam::RoadPlayModelControl*>(
            static_cast<wld::cam::Manager*>(::g_Wld->m_GfxObj->getSceneObj()->m_Camera->m_Controller->m_State)
                ->current()
                ->m_Road);
    const char* name = curveName.c_str();
    control->OnOff(control->m_Data, name, true, false, false);
}

/** Hides a part of the map. With `copyToChildren` this includes the parts that hang on it. */
static void HideNode(const as::string& name, bool copyToChildren) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        gmap->hideNode(name.c_str(), copyToChildren);
    }
    as::Context::current()->done();
}

/** Shows a part of the map. With `copyToChildren` this includes the parts that hang on it. */
static void ShowNode(const as::string& name, bool copyToChildren) {
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        gmap->showNode(name.c_str(), copyToChildren);
    }
    as::Context::current()->done();
}

/** Whether a part of the map is hidden; true when there is no map. */
static bool IsHideNode(const as::string& name) {
    bool hidden = true;
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        hidden = gmap->isHideNode(name.c_str());
    }
    as::Context::current()->done();
    return hidden;
}

/** Whether a part of the map is shown; false when there is no map. */
static bool IsShowNode(const as::string& name) {
    bool shown = false;
    if (Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap()) {
        shown = gmap->isShowNode(name.c_str());
    }
    as::Context::current()->done();
    return shown;
}

/** The bone of `model`'s skeleton called `name`, or -1. */
static s32 FindModelBone(gfx::models::DefaultObj* model, const char* name) {
    return gfx::lct::FindBoneIndex(model->m_Locators->m_Skeleton, name);
}

/** The locator on bone `bone` of `model`, or null. */
static gfx::lct::Locator* FindBoneLocator(gfx::models::DefaultObj* model, s32 bone) {
    gfx::lct::LocatorList& list = model->m_Locators->m_Locators;
    gfx::lct::LocatorList::iterator it =
        std::find_if(list.begin(), list.end(), [bone](const gfx::lct::Locator& l) { return l.m_BoneIndex == bone; });
    return it == list.end() ? nullptr : &*it;
}

/** The locator on bone `bone` (called `name`) of `model`, made when there is none. */
static gfx::lct::Locator* GetBoneLocator(gfx::models::DefaultObj* model, s32 bone, const char* name) {
    gfx::lct::Locator* locator = FindBoneLocator(model, bone);
    if (locator == nullptr) {
        locator = model->m_Locators->find(name);
    }
    return locator;
}

/** The locator of the map model's node `name`, created and enabled; null without such a bone. */
inline gfx::lct::Locator* GetNodeLocator(const as::string& name) {
    Gmap* gmap = GetFieldGmap();
    if (gmap == nullptr) {
        return nullptr;
    }
    const char* node = name.c_str();
    gfx::models::DefaultObj* model = gmap->m_ModelLoads.m_Model->getCurrentObj();
    s32 boneIndex = FindModelBone(model, node);
    if (boneIndex < 0) {
        return nullptr;
    }
    gfx::lct::Locator* locator = GetBoneLocator(model, boneIndex, node);
    locator->m_IsEnabled = true;
    return locator;
}

/** Sets the position of a part of the map. */
static void TranslateNode(const as::string& name, const math::Vec3& pos) {
    if (gfx::lct::Locator* locator = GetNodeLocator(name)) {
        locator->m_Translate->set(pos);
    }
    as::Context::current()->done();
}

/** Where a part of the map is in the world. */
static math::Vec3 GetWorldPosNode(const as::string& name) {
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    if (Gmap* gmap = GetFieldGmap()) {
        pos = gmap->getNodeWorldPos(name.c_str());
    }
    as::Context::current()->done();
    return pos;
}

/** The position, rotation and size of a part of the map in the world, as a matrix. */
static math::Mtx43 GetWorldMtxNode(const as::string& name) {
    math::Mtx43 mtx = math::Mtx43::Zero();
    if (Gmap* gmap = GetFieldGmap()) {
        mtx = gmap->getNodeWorldMtx(name.c_str());
    }
    as::Context::current()->done();
    return mtx;
}

/** Sets the size of a part of the map. */
static void ScaleNode(const as::string& name, const math::Vec3& scale) {
    if (gfx::lct::Locator* locator = GetNodeLocator(name)) {
        locator->m_Scale->set(scale);
    }
    as::Context::current()->done();
}

/** Sets the rotation of a part of the map. */
static void RotateNode(const as::string& name, const math::Vec3& rot) {
    if (gfx::lct::Locator* locator = GetNodeLocator(name)) {
        locator->m_Rotate->set(rot);
    }
    as::Context::current()->done();
}

/** The name of the entrance Mario came in by, empty when there is none. */
static as::string GetEntryBeroName() {
    as::Context::current()->done();
    const char* name = wld::fld::g_Manager->m_MaplinkManager->m_EntryBeroName.c_str_or_null();
    if (name != nullptr) {
        return as::string(name);
    }
    return as::string("");
}

/** Whether Mario came into the map from a saved game. */
static bool IsSaveEntry() {
    as::Context::current()->done();
    return strcmp(wld::fld::g_Manager->m_MaplinkManager->m_EntryBeroName.c_str_or_null(), "__save") == 0;
}

/** Does nothing in this version. */
static void KillAnimeSound(s32 idx) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void KillAnimeEffect(s32 idx) {
    as::Context::current()->done();
}

/** Sets the colour that is mixed into the map. */
static void SetBlendColor(s32 r, s32 g, s32 b, s32 a) {
    wld::fld::g_Manager->m_GmapManager->getGmap()->m_BlendColor = util::Color4u8(r, g, b, a);
    as::Context::current()->done();
}

/** Sets the second colour that is mixed into the map. */
static void SetBlendColor2(s32 r, s32 g, s32 b, s32 a) {
    wld::fld::g_Manager->m_GmapManager->getGmap()->m_BlendColor2 = util::Color4u8(r, g, b, a);
    as::Context::current()->done();
}

/** Lets the size of the map's model for hiding what is out of view follow its animation. */
static void SetBoundingTypeDynamic() {
    Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
    wld::base::Model* model = gmap->m_ModelLoads.m_Model.operator->();
    model->m_Objs.data()[model->m_CurrentObj]->obj->m_BoundingType = gfx::models::DefaultObj::BOUNDING_TYPE_DYNAMIC;
}

/** Uses the fixed size of the map's model for hiding what is out of view. */
static void SetBoundingTypeDefault() {
    Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
    wld::base::Model* model = gmap->m_ModelLoads.m_Model.operator->();
    model->m_Objs.data()[model->m_CurrentObj]->obj->m_BoundingType = gfx::models::DefaultObj::BOUNDING_TYPE_DEFAULT;
}

/** The script of the field's map. */
static as::ScriptHandle GetScript() {
    as::Context::current()->done();
    return GetFieldGmap()->getScript();
}

/** Chooses the exit `link_id` among those that lie in the same place. */
static void SelectSameLocateLink(const as::string& link_id) {
    wld::fld::g_Manager->m_MaplinkManager->selectSameLocateLink(link_id.c_str());
    as::Context::current()->done();
}

/** The script API. */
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
static as::RegisterGlobalFunction s_SetDisableMeshCollision("gmap", asFUNCTIONPR(SetDisableMeshCollision, (const as::string&, bool, bool), void), "void SetDisableMeshCollision( const string& mesh, bool ignore, bool copyToChildren = true )");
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
