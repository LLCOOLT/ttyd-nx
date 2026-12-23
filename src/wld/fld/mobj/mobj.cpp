// The field's map objects: wld::fld::mobj::Mobj (0x71004379d8-0x7100450200).

#include "wld/fld/mobj/mobj.h"

// For the drafts from 0x710043ffb0.
#include <cstdio>
#include <initializer_list>
#include <cstring>
#include <functional>
#include <new>
#include <random>
#include <sstream>
#include <string>

#include "as/context.h"
#include "as/manager.h"
#include "collision/fast_alloc.h"
#include "fake.h"
#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "math/random.h"
#include "mem/manager.h"
#include "msg/pm2.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/badgeshop.h"
#include "ui/hud/hud.h"
#include "wld/fld/find_function.h"
#include "wld/cam/manager.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/item.h"
#include "wld/manager.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/player/manager.h"
// For the drafts from 0x7100437ce0.
#include <memory>
#include <new>
#include <string_view>
#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "wld/chr/handle.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/player/player.h"
#include "wld/res/manager.h"
#include "nn/os/os_Tick.h"
#include "snd/data/data.h"
#include "snd/snd.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/break_slot.h"
#include "wld/btl/camera.h"
#include "wld/btl/command.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/stage.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_caption.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/state.h"
#include "wld/btl/weapon/clear.h"
#include "wld/res/res.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/res/res_script.h"
#include "sys/time/manager.h"
#include "ui/hud/message_window.h"
#include "wld/btl/break_slot.h"
#include "wld/btl/command.h"
#include "wld/btl/effect.h"
#include "wld/btl/item/manager.h"
#include "wld/btl/map/map.h"
#include "wld/btl/mobj/manager.h"
#include "wld/btl/mobj/mobj.h"
#include "wld/btl/item/item.h"
#include "wld/btl/stage.h"
#include "nn/util/util_VectorZeroW.h"
#include "wld/btl/target.h"
#include "wld/btl/unit/model.h"
#include "scene/startup_data.h"
#include "collision/mesh/mesh_data.h"
#include "collision/hit/shape_obj_manager.h"
#include "collision/hit/check_c_tree.h"
#include "collision/object/obj_root.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "gfx/lod_change_component.h"
#include "gfx/tracing_paper_component.h"
#include "script/game.h"
#include "snd/manager.h"
#include "util/split.h"
#include "wld/chr/sync_bones.h"
#include "wld/fld/data.h"


// The battle managers' pools are set up by their own units (wld/btl/*/manager).
extern template void util::FastAllocBase<wld::btl::item::Item, 0, u16>::Pool::Initialize(u16 capacity, u32 alignment);
extern template void util::FastAllocBase<wld::btl::mobj::Mobj, 0, u16>::Pool::Initialize(u16 capacity, u32 alignment);
extern template void util::FastAllocBase<wld::btl::unit::Model, 0, u16>::Pool::Initialize(u16 capacity, u32 alignment);
extern template void util::FastAllocBase<wld::btl::effect::Effect, 0, u16>::Pool::Initialize(u16 capacity, u32 alignment);
// FAKE: extern template of the battle pools (docs/FAKES.md).
extern template class util::FastAllocLite<wld::btl::item::Item, 0>;
extern template class util::FastAllocLite<wld::btl::mobj::Mobj, 0>;
extern template class util::FastAllocLite<wld::btl::unit::Model, 0>;
extern template class util::FastAllocLite<wld::btl::effect::Effect, 0>;

namespace ui {
namespace hud {
// Keeps the status bar's flags in `keep` and sets `set` (defined in ui/hud_4.cpp; inlined at the link).
void StatusChangeFlags(u16 keep, u16 set);
}  // namespace hud
}  // namespace ui

// Defined in src/wld/chr/chr.cpp.
namespace wld {
namespace chr {
void FollowChr(Chr* chr, const ChrHandle& target, const char* locator, bool keepRelative, bool ignoreHit);
}  // namespace chr
}  // namespace wld

namespace wld {
namespace fld {
namespace mobj {

void Mobj::updateMove() {
    if (m_UpdateEnabled) {
        Chr::updateMove();
    }
}

void Mobj::updateHitAfter() {}

void Mobj::updateHit() {
    if (m_UpdateEnabled) {
        Chr::updateHit();
        if (!m_HitMapDisabled) {
            m_StateManager->postCollision();
        }
    }
}

void Mobj::onUpdateBegin() {}

void Mobj::show() {
    m_Visible = true;
    m_Hidden = false;
    m_HitShape->enabled = true;
    setCheckToHitMap(true);
}

void Mobj::hide() {
    m_Visible = false;
    m_Hidden = true;
    m_HitShape->enabled = false;
    setCheckToHitMap(false);
}

const char* Mobj::getId() {
    return m_Data->id;
}

void Mobj::onRemove() {}

void* Mobj::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

// ---- Drafts (0x7100437ce0-0x710043fd88): not built yet ----

// The camera of the scene `model` is drawn in, and its position. TODO: the model's scene (+0xe8),
// its camera (+0x5a0) and the camera's position (+0x208) are not mapped.
gfx::cam::Viewproj* GetSceneCamera(const base::Model* model);
static inline const math::Vec3& GetSceneCameraPos(const base::Model* model) {
    return reinterpret_cast<const math::Vec3&>(model->m_Scene->m_Camera->m_View->m_Eye);
}

// The handles, strings, script variables and the item locator list construct themselves; the
// rest starts cleared. TODO: the unmapped blocks at 0x1080 (a handle), 0x10b8-0x1108, 0x12d0,
// 0x1340 and 0x13b0 (each a word, two script handles, a flag and, for the first two, two
// strings) are zeroed in main too.
// FIXME: chr::Owner stands in for the character manager the constructor is given.
// 0x71004379d8
Mobj::Mobj(Manager* manager)
    : MobjBase(reinterpret_cast<chr::Owner*>(manager), nullptr),
      m_ReactionHitPlace(-1),
      m_ReactionCount(0),
      m_DirectReaction(false),
      m_ReactionEndRequest(false),
      m_ItemDir(-1.0f),
      m_ItemDirRange(-1.0f),
      m_ItemSpd(-1.0f),
      m_UnkF3c(0.0f),
      // FAKE: m_ReactionMask is cleared inside m_Data's initialiser, after the item values
      // (docs/FAKES.md): main stores it apart from m_ItemDir's word.
      m_Data((m_ReactionMask = 0, nullptr)),
      m_NextData(nullptr),
      m_Dispos(nullptr),
      m_ItemCountGlobal(false),
      m_ItemSetFromData(false),
      m_ReactionPlayable(false),
      m_KindActive(false),
      m_Hidden(false),
      m_StateManager(new MobjStateManager(this)),
      m_StateId(MOBJ_STATE_WAIT),
      m_StateId2(MOBJ_STATE_REACTION),
      m_ReactionPermitted(true),
      m_KouraHitReaction(false),
      m_ReactionNoCheckPlayer(false),
      m_SwitchAction("") {
    setWorkCount(0x10);
    m_UseWorkCount = true;
}

// FAKE: the destructor's body as a function with external linkage (see FAKES.md): it is inlined only at
// link time, so before the link the destructor has no stack temporary (the released ResHandle) and
// its base destructor call is marked as a tail call, as main's.
void ReleaseMobjScripts(Mobj* mobj);
void ReleaseMobjScripts(Mobj* mobj) {
    if (mobj->m_Script.get() != nullptr) {
        res::g_ResManager->release(res::ResHandle(mobj->m_ScriptRes.get()));
        mobj->m_ScriptRes.reset();
        mobj->m_Script.reset();
    }
    if (mobj->m_OwnScript.get() != nullptr) {
        as::g_Manager->releaseScript(mobj->m_OwnScript);
        mobj->m_OwnScript.reset();
    }
    as::Context* init = mobj->m_InitContext.get();
    if (init != nullptr && init->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(mobj->m_InitContext, true);
    }
    mobj->m_InitContext.reset();
    as::Context* main = mobj->m_MainContext.get();
    if (main != nullptr && main->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(mobj->m_MainContext, true);
    }
    mobj->m_MainContext.reset();
    as::Context* end = mobj->m_EndContext.get();
    if (end != nullptr && end->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(mobj->m_EndContext, true);
    }
    mobj->m_EndContext.reset();
}

// 0x7100437ce0
Mobj::~Mobj() {
    ReleaseMobjScripts(this);
    // The members' destructors follow (m_ItemLctNames, the strings at 0x12b0-0x13a8, the action
    // scripts at 0x1080, the strings at 0x1000-0x1078).
}

// Tells the fade's owner that a fade-out starts. A function of its own, as in DefaultObj::startFade:
// with `fade` a parameter the callback's pointer is read once.
static void NotifyFadeOutStart(gfx::ModelFadeComponent* fade) {
    if (fade->m_OnFadeOutStart) {
        fade->m_OnFadeOutStart(fade->m_Model);
    }
}

// Starts a fade of the model in (type 1) or out (type 2) by `step` a frame, unless its fade is blocked.
static void StartFade(gfx::models::DefaultObj* obj, s32 type, f32 step) {
    s32 prev = obj->m_FadeType;
    if (prev == 3) {
        return;
    }
    auto it = obj->m_Components.find(gfx::ModelFadeComponent::KIND);
    if (it == obj->m_Components.end() || it->second == nullptr) {
        return;
    }
    gfx::ModelFadeComponent* fade = static_cast<gfx::ModelFadeComponent*>(it->second);
    obj->m_PrevFadeType = prev;
    obj->m_FadeType = type;
    fade->m_Step = step;
    if (type == 1) {
        if (prev == 0) {
            fade->m_Rate = 0.0f;
        }
    } else if (prev == 0) {
        NotifyFadeOutStart(fade);
        fade->m_Rate = fade->m_Step;
        fade->m_Model->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_NEAR_HIDE;
    }
}

// Whether the map object is hidden by distance: the camera is near it or, with a parent name, the parent map
// object (returned in `parent`) fades out or Mario stands in the bounding box of that name.
static bool IsDistErased(Mobj* mobj, Mobj** parent) {
    cam::Manager* camMgr = cam::GetManager();
    math::Vec3 eyePos =
        *reinterpret_cast<const math::Vec3*>(&camMgr->m_States[camMgr->m_Level]->m_View->m_Eye);
    player::Player* mario = player::GetMario();
    std::string parentName = mobj->m_DistEraseParent;
    if (parentName.empty()) {
        if (!mobj->isVisible()) {
            return false;
        }
        f32 nearSq = mobj->m_CameraFadeNear * mobj->m_CameraFadeNear;
        return math::Vec3Static::DistanceSquared(
                   math::Vec3(eyePos.get_x(), 0.0f, eyePos.get_z()),
                   math::Vec3(mobj->m_Position.get_x(), 0.0f, mobj->m_Position.get_z())) < nearSq;
    }
    Manager* manager = fld::g_Manager->m_MobjManager;
    const char* name = parentName.c_str();
    for (chr::Chr& c : manager->m_ChrList) {
        if (std::strcmp(c.m_Name, name) == 0) {
            Mobj* found = chr::DynamicCast<Mobj>(&c);
            if (found != nullptr) {
                *parent = found;
                gfx::models::DefaultObj* parentObj = found->m_ModelLoads.m_Model->getObj();
                return parentObj->m_DisplayType == 1 && parentObj->m_FadeType != 1;
            }
            break;
        }
    }
    return fld::g_Manager->m_ColManager->isContainBoundingBox(parentName.c_str(), math::Vec3(mario->m_Position),
                                                              0.0f);
}

// Fades the map object out while it is hidden by distance, and in again after (a part of
// Mobj::updateVisibility).
static void UpdateDistErase(Mobj* mobj) {
    Mobj* parent = nullptr;
    bool fade = IsDistErased(mobj, &parent);
    if (mobj->m_DistErased != fade) {
        s32 fadeType = fade ? 2 : 1;
        if (parent == nullptr) {
            StartFade(mobj->m_ModelLoads.m_Model->getObj(), fadeType, 0.12f);
        } else {
            f32 step = 0.0f;
            gfx::models::DefaultObj* parentObj = parent->m_ModelLoads.m_Model->getObj();
            auto parentIt = parentObj->m_Components.find(gfx::ModelFadeComponent::KIND);
            if (parentIt != parentObj->m_Components.end() && parentIt->second != nullptr) {
                step = static_cast<gfx::ModelFadeComponent*>(parentIt->second)->m_Step;
            }
            StartFade(mobj->m_ModelLoads.m_Model->getObj(), fadeType, step);
        }
        mobj->m_DistErased = fade;
    }
}

// A map object placed to follow another follows it once the other exists, unless it already rides
// something (a part of Mobj::updateVisibility).
static void SetDisposFollow(Mobj* mobj) {
    const char* followName = mobj->m_Dispos != nullptr ? mobj->m_Dispos->followName : nullptr;
    if (followName != nullptr && (mobj->m_Ride == nullptr || mobj->m_Ride->chr.get() == nullptr)) {
        chr::ChrHandle followed = chr::GetHandle(followName, chr::ChrHandle());
        if (followed.get() != nullptr) {
            const char* locator = mobj->m_Dispos->followLocator;
            bool keepRelative = mobj->m_Dispos->followKeepRelative;
            if (locator != nullptr) {
                chr::FollowChr(mobj, followed, locator, keepRelative, false);
            } else {
                chr::FollowChr(mobj, followed, nullptr, keepRelative, false);
            }
        }
    }
}

// 0x7100438474
void Mobj::updateVisibility() {
    if (!m_UpdateEnabled) {
        return;
    }
    SetDisposFollow(this);
    if (m_UpdateEnabled) {
        Chr::updateVisibility();
    }
    player::GetMario();
    if (m_Access != nullptr) {
        m_Access->offeredSeen = m_Access->offered;
    }
    m_ActionScripts.releaseEnded(1);
    MobjStateManager* states = m_StateManager.get();
    states->m_Changed = false;
    if (states->m_Current != nullptr) {
        states->m_Current->update(states->m_Owner);
    }
    m_DistanceHidden = false;
    if (m_Dispos == nullptr) {
        return;
    }
    // The distance from the camera hides the map object, and picks its level of detail.
    if (m_DistanceHideLength > 0.0f) {
        const math::Vec3& camPos = GetSceneCameraPos(m_ModelLoads.m_Model.get());
        f32 distSq = math::Vec3Static::DistanceSquared(camPos, m_Position);
        if (m_DistanceHideLength * m_DistanceHideLength < distSq) {
            m_DistanceHidden = true;
        }
    }
    f32 lod1Dist = m_LOD1Dist;
    f32 lod2Dist = m_LOD2Dist;
    if (lod1Dist > 0.0f || lod2Dist > 0.0f) {
        const math::Vec3& camPos = GetSceneCameraPos(m_ModelLoads.m_Model.get());
        f32 distSq = math::Vec3Static::DistanceSquared(camPos, m_Position);
        if (lod1Dist > 0.0f && lod1Dist * lod1Dist < distSq) {
            m_ModelLoads.m_Model->getObj()->m_LodRequest = 1;
        } else if (lod2Dist > 0.0f && lod2Dist * lod2Dist < distSq) {
            m_ModelLoads.m_Model->getObj()->m_LodRequest = 2;
        } else {
            m_ModelLoads.m_Model->getObj()->m_LodRequest = 0;
        }
    }
    if (m_Dispos == nullptr || !m_Dispos->distErase || m_DisableUseDistErase) {
        return;
    }
    if (m_ModelLoads.m_Model->getObj()->m_FadeType == 3) {
        return;
    }
    UpdateDistErase(this);
}

// 0x7100438d00
void Mobj::updateBefore() {
    if (!m_UpdateEnabled) {
        return;
    }
    Chr::updateBefore();
    // Bit 0 of the draw flags: Mario stands on the map object.
    if (!(m_DrawFlags & 1)) {
        return;
    }
    player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
    if (mario == nullptr) {
        return;
    }
    mario->m_StandMobj.assign(this);
}

static std::string ItemCountName(const dbg::mobj::ObjectKey* dispos);

// 0x7100438e78
void Mobj::drawDebugInfo() {
    const MobjItemSet* sets;
    if (m_Dispos != nullptr && m_Dispos->itemSets[0].id != nullptr) {
        sets = reinterpret_cast<const MobjItemSet*>(m_Dispos->itemSets);
    } else if (m_Data != nullptr && m_Data->itemSets[0].id != nullptr) {
        sets = m_Data->itemSets;
    } else {
        return;
    }
    const MobjItemSet* set = getItemSet(sets);
    if (set == nullptr) {
        return;
    }
    std::string text = std::string(m_Name) + "  [" + m_Data->id + "]";
    bool global = m_ItemCountGlobal;
    pouch::Switch* sw = pouch::g_Switch;
    s32 count;
    if (global) {
        std::string countName = ItemCountName(m_Dispos);
        count = sw->getGsw(countName.c_str());
    } else {
        std::string countName = ItemCountName(m_Dispos);
        count = sw->getLsw("COURCE", countName.c_str());
    }
    text.append("\r\n");
    text.append("[");
    text.append(set->id);
    text.append("] ");
    text.append(std::to_string(count).c_str());
    // Not a math::Vec3 of its own: main leaves the result uninitialised before the call.
    nn::util::Vector3fType screen;
    math::Vec3 pos = m_Position;
    m_ModelLoads.m_Model->m_Scene->m_Camera->calcScreenPos(static_cast<math::Vec3*>(&screen), pos);
}

// The script function `name` of `script` if it has one, else `altName`'s, else `fallback`, set
// up as the script function `func` (0x7100442520).
static void RunFirstFunction(chr::ScriptFunc* func, const char* name, const char* altName,
                             const char* fallback, const as::ScriptHandle& script);

// Gives texture `index` of `material` the multimap texture "<map>_<object>_<material><suffix>"
// of `group`, its name with the bytes from 0x80 up written in hex, when the library has it.
// A macro, not a function: main has each copy's locals in Mobj::init's own frame order, after
// `name` and `objName` (an inlined function's locals would come first; the stack slots follow).
#define SET_MULTIMAP_TEXTURE(material, index, map, objName, group, suffix)                                   \
    do {                                                                                                      \
        std::string mapName(map);                                                                             \
        std::string key = mapName + "_" + (objName) + "_" + (material)->GetResource()->GetName();            \
        std::stringstream ss;                                                                                 \
        for (u8 c : key) {                                                                                    \
            if ((c & 0x80) != 0) {                                                                            \
                ss << std::hex << static_cast<s32>(c);                                                        \
            } else {                                                                                          \
                ss << static_cast<char>(c);                                                                   \
            }                                                                                                 \
        }                                                                                                     \
        key = ss.str();                                                                                       \
        gfx::TextureLibrary::TextureRef found =                                                               \
            gfx::g_Manager->m_TextureLibrary->findTexture(group, key, std::string(suffix));                  \
        if (found.m_View != nullptr && found.m_Slot.IsValid()) {                                              \
            nn::g3d::TextureRef ref = {found.m_View, found.m_Slot};                                           \
            (material)->SetTexture(index, ref);                                                               \
        }                                                                                                     \
    } while (0)

// The textures the "jon_NN" floors give their objects: on the floors of `floors` (bit NN), the
// textures of material `material` of the object `object` whose names end in `suffix` become
// `texture` (group 5 for "DM", else 4).
struct JonTexture {
    u32 floors;
    const char* object;
    const char* material;
    const char* suffix;
    const char* texture;
};
static const JonTexture s_JonTextures[] = {
    {0x3f, "Mobj_DokanPopUp", "Mt_Base", "MM", "jon_00_Mobj_DokanPopUp_Mt_Base_MM"},
    {0x3f, "Mobj_DokanPopUp", "Mt_Dokan", "MM", "jon_00_Mobj_DokanPopUp_Mt_Dokan_MM"},
    {0x3f, "Mobj_DokanJonA", "Mt_Dokan", "MM", "jon_00_Mobj_DokanJonA_Mt_Dokan_MM"},
    {0x38, "Mobj_DokanJonB", "Mt_Dokan", "MM", "jon_00_Mobj_DokanJonB_Mt_Dokan_MM"},
    {0x38, "box10", "Mt_Board", "MM", "jon_00_box10_Mt_Board_MM"},
    {0x38, "box20", "Mt_Board", "MM", "jon_00_box10_Mt_Board_MM"},
    {0x38, "box30", "Mt_Board", "MM", "jon_00_box10_Mt_Board_MM"},
    {0x38, "box40", "Mt_Board", "MM", "jon_00_box10_Mt_Board_MM"},
    {0x38, "box50", "Mt_Board", "MM", "jon_00_box10_Mt_Board_MM"},
    {0x38, "box60", "Mt_Board", "MM", "jon_00_box10_Mt_Board_MM"},
    {0x38, "box70", "Mt_Board", "MM", "jon_00_box10_Mt_Board_MM"},
    {0x38, "box80", "Mt_Board", "MM", "jon_00_box10_Mt_Board_MM"},
    {0x38, "box90", "Mt_Board", "MM", "jon_00_box10_Mt_Board_MM"},
    {0x38, "box10", "Mt_Rim", "MM", "jon_00_box10_Mt_Rim_MM"},
    {0x38, "box20", "Mt_Rim", "MM", "jon_00_box10_Mt_Rim_MM"},
    {0x38, "box30", "Mt_Rim", "MM", "jon_00_box10_Mt_Rim_MM"},
    {0x38, "box40", "Mt_Rim", "MM", "jon_00_box10_Mt_Rim_MM"},
    {0x38, "box50", "Mt_Rim", "MM", "jon_00_box10_Mt_Rim_MM"},
    {0x38, "box60", "Mt_Rim", "MM", "jon_00_box10_Mt_Rim_MM"},
    {0x38, "box70", "Mt_Rim", "MM", "jon_00_box10_Mt_Rim_MM"},
    {0x38, "box80", "Mt_Rim", "MM", "jon_00_box10_Mt_Rim_MM"},
    {0x38, "box90", "Mt_Rim", "MM", "jon_00_box10_Mt_Rim_MM"},
    {0x38, "board", "Mt_BoardInfo", "MM", "jon_00_board_Mt_BoardInfo_MM"},
    {0x38, "sw", "Mt_Box", "MM", "jon_00_sw_Mt_Box_MM"},
    {0x38, "sw", "Mt_Switch", "MM", "jon_00_sw_Mt_Switch_MM"},
    {0x01, "idou_sw", "Mt_Box", "MM", "jon_00_idou_sw_Mt_Box_MM"},
    {0x01, "idou_sw", "Mt_Switch", "MM", "jon_00_idou_sw_Mt_Switch_MM"},
    {0x09, "Mobj_SlateB_Brown", "Mt_SlateB", "MM", "jon_00_Mobj_SlateB_Mt_SlateB_MM"},
    {0x12, "Mobj_SlateB_Green", "Mt_SlateB", "MM", "jon_00_Mobj_SlateB_Mt_SlateB_MM"},
    {0x24, "Mobj_SlateB_LightGreen", "Mt_SlateB", "MM", "jon_00_Mobj_SlateB_Mt_SlateB_MM"},
    {0x38, "box10", "Mt_Board", "DM", "jon_00_box10_Mt_Board_DM"},
    {0x38, "box20", "Mt_Board", "DM", "jon_00_box10_Mt_Board_DM"},
    {0x38, "box30", "Mt_Board", "DM", "jon_00_box10_Mt_Board_DM"},
    {0x38, "box40", "Mt_Board", "DM", "jon_00_box10_Mt_Board_DM"},
    {0x38, "box50", "Mt_Board", "DM", "jon_00_box10_Mt_Board_DM"},
    {0x38, "box60", "Mt_Board", "DM", "jon_00_box10_Mt_Board_DM"},
    {0x38, "box70", "Mt_Board", "DM", "jon_00_box10_Mt_Board_DM"},
    {0x38, "box80", "Mt_Board", "DM", "jon_00_box10_Mt_Board_DM"},
    {0x38, "box90", "Mt_Board", "DM", "jon_00_box10_Mt_Board_DM"},
    {0x38, "box10", "Mt_Rim", "DM", "jon_00_box10_Mt_Rim_DM"},
    {0x38, "box20", "Mt_Rim", "DM", "jon_00_box10_Mt_Rim_DM"},
    {0x38, "box30", "Mt_Rim", "DM", "jon_00_box10_Mt_Rim_DM"},
    {0x38, "box40", "Mt_Rim", "DM", "jon_00_box10_Mt_Rim_DM"},
    {0x38, "box50", "Mt_Rim", "DM", "jon_00_box10_Mt_Rim_DM"},
    {0x38, "box60", "Mt_Rim", "DM", "jon_00_box10_Mt_Rim_DM"},
    {0x38, "box70", "Mt_Rim", "DM", "jon_00_box10_Mt_Rim_DM"},
    {0x38, "box80", "Mt_Rim", "DM", "jon_00_box10_Mt_Rim_DM"},
    {0x38, "box90", "Mt_Rim", "DM", "jon_00_box10_Mt_Rim_DM"},
};

// The number of "jon_NN" floors.
const s32 JON_FLOOR_NUM = 6;

// Sets `bits` in the attribute of every mesh of `mesh`'s scene.
static void SetMeshAttribute(std::shared_ptr<collision::mesh::MeshData> mesh, u64 bits) {
    if (mesh != nullptr) {
        CModelWiiU& model = mesh->m_Scene->m_Model;
        for (u32 i = 0; i < model.m_MeshCount; i++) {
            model.m_Meshes[i].m_Attribute |= bits;
        }
    }
}

// The hit shape part called `name` (ObjRoot::FindShape on the hit shape).
static inline chr::HitShape::Part* FindPart(collision::object::ObjRoot* root, std::string_view name) {
    return reinterpret_cast<chr::HitShape::Part*>(root->FindShape(name));
}

// `text` without the white space around it, in `out` (left alone when there is nothing else).
static void Trim(std::string& out, const std::string& text) {
    size_t first = text.find_first_not_of(" \t\n\v\r");
    if (first != std::string::npos) {
        size_t last = text.find_last_not_of(" \t\n\v\r");
        out = text.substr(first, last - first + 1);
    }
}

// util::Split on a C string.
static void SplitText(std::vector<std::string>& out, const char* text, char separator) {
    util::Split(out, std::string(text), separator);
}

// The kind's script, its functions and the placement's own ones.
static void SetupScripts(Mobj* mobj) {
    if (mobj->m_Script.get() != nullptr) {
        res::g_ResManager->release(res::ResHandle(mobj->m_ScriptRes.get()));
        mobj->m_ScriptRes.reset();
        mobj->m_Script.reset();
    }
    {
        char path[0x80] = {};
        std::sprintf(path, "contents:/script/wld/fld/mobj/%s.bin", mobj->m_Data->script);
        mobj->m_ScriptRes = res::g_ResManager->loadNow<res::ResScript>(path);
        mobj->m_ScriptRes.getAs<res::ResScript>();
        as::ScriptHandle script = mobj->m_ScriptRes.getAs<res::ResScript>()->getScript();
        // FAKE: blocks JumpThreading from threading mobj->m_Script = script into a w26 flag (docs/FAKES.md).
        FAKE_USE_VOLATILE(mobj);
        mobj->m_Script = script;
        {
            // Each function takes its own copy of the script's handle, made from the script looked up
            // before the copy's lifetime starts.
            chr::ScriptFunc* initFunc = &mobj->m_ScriptFuncs[0];
            const char* funcInit = mobj->m_Data->funcInit;
            as::Script* initScript = script.get();
            as::ScriptHandle initHandle(initScript);
            RunFirstFunction(initFunc, "mobj_init", funcInit, "mobj_default_init", initHandle);
            chr::ScriptFunc* mainFunc = &mobj->m_ScriptFuncs[1];
            const char* funcMain = mobj->m_Data->funcMain;
            as::Script* mainScript = script.get();
            as::ScriptHandle mainHandle(mainScript);
            RunFirstFunction(mainFunc, "mobj_main", funcMain, "mobj_default_main", mainHandle);
            const char* funcAction = mobj->m_Data->funcAction;
            as::Script* actionScript = script.get();
            as::ScriptHandle actionHandle(actionScript);
            RunFirstFunction(&mobj->m_ScriptFuncs[2], "mobj_action", funcAction, "mobj_default_action", actionHandle);
        }
        mobj->m_ActionScripts.m_Owner.assign(mobj);
        mobj->m_ActionScripts.m_Funcs = mobj->m_ScriptFuncs;
        mobj->m_ActionScripts.m_Num = 3;
        mobj->m_ActionScripts.m_Last = nullptr;
        mobj->m_ActionScripts.m_LastType = 0;
        mobj->m_ActionScripts.m_Stopped.reset();
        mobj->m_ActionScripts.m_Current.reset();
        for (u32 i = 0; i < 3; i++) {
            mobj->m_ScriptFuncs[i].m_Context.reset();
            mobj->m_ScriptFuncs[i].m_Started = false;
        }
        for (u32 i = 3; i < mobj->m_ActionScripts.m_Num; i++) {
            mobj->m_ActionScripts.m_Funcs[i].m_Context.reset();
            mobj->m_ActionScripts.m_Funcs[i].m_Started = false;
        }
        for (u32 i = 0; i < 16; i++) {
            mobj->m_ActionScripts.m_RunWords[i] = 0;
        }
        // The placement's own functions, in the map's script.
        as::ScriptHandle gmapScript = mobj->m_Gmap != nullptr
                                          ? mobj->m_Gmap->m_ScriptRes.getAs<res::ResScript>()->getScript()
                                          : as::ScriptHandle();
        if (mobj->m_Dispos != nullptr) {
            (mobj->m_ScriptFuncs[0].set("mobj_init", mobj->m_Dispos->funcInit, as::ScriptHandle(gmapScript.get()), true,
                                  true, nullptr),
             mobj->m_ScriptFuncs[1].set("mobj_main", mobj->m_Dispos->funcMain, as::ScriptHandle(gmapScript.get()), true,
                                  true, nullptr),
             mobj->m_ScriptFuncs[2].set("mobj_action", mobj->m_Dispos->funcAction, as::ScriptHandle(gmapScript.get()),
                                  true, true, nullptr));
        }
    }
}

// 0x71004392cc
void Mobj::init(const EntryParam& param) {
    if (m_UpdateEnabled) {
        return;
    }
    // FIXME: one record mapped twice (data::ObjData, MobjData).
    m_Data = reinterpret_cast<MobjData*>(const_cast<data::ObjData*>(
        param.isAobj ? data::FindAobjData(param.kind) : data::FindMobjData(param.kind)));
    const dbg::mobj::ObjectKey* dispos = static_cast<const dbg::mobj::ObjectKey*>(param.dispos);
    if (dispos != nullptr) {
        m_Dispos = const_cast<dbg::mobj::ObjectKey*>(dispos);
        m_DisposCameraFadeNear = dispos->cameraFadeNear;
        m_LOD1Dist = dispos->lod1Dist;
        m_LOD2Dist = dispos->lod2Dist;
    }
    m_ItemCountGlobal = param.isAobj;
    const data::ModelData* model = data::FindModelMobj(m_Data->model, param.isAobj);

    // The model is named after the placement when it has its own name.
    std::string name(param.kind);
    if (m_Dispos != nullptr && std::strcmp(m_Dispos->disposId, name.c_str()) != 0) {
        name = std::string(m_Dispos->disposId);
    }
    setupModel(name.c_str(), "mobj", m_Data->model, param.isAobj);

    // The map's own textures of the multimap materials.
    nn::g3d::ModelObj* g3dModel =
        static_cast<nn::g3d::ModelObj*>(m_ModelLoads.m_Model->getObj()->getG3dModel());
    if (g3dModel != nullptr) {
        std::string objName(name);
        if (std::strcmp(fld::g_Manager->m_MapData->m_MapId, "las_06") == 0) {
            s32 materialCount = g3dModel->GetMaterialCount();
            for (s32 i = 0; i < materialCount; i++) {
                nn::g3d::MaterialObj* material = g3dModel->GetMaterial(i);
                s32 texCount = material->GetResource()->GetTextureCount();
                for (s32 j = 0; j < texCount; j++) {
                    const char* texName = material->GetResource()->GetTextureName(j);
                    if (std::strcmp(texName + std::strlen(texName) - 3, "_MM") == 0) {
                        SET_MULTIMAP_TEXTURE(material, j, fld::g_Manager->m_MapData->m_MapId, objName, 4, "_MM");
                    }
                    if (std::strcmp(texName + std::strlen(texName) - 4, "_MM2") == 0) {
                        SET_MULTIMAP_TEXTURE(material, j, fld::g_Manager->m_MapData->m_MapId, objName, 4, "_MM2");
                    }
                    if (std::strcmp(texName + std::strlen(texName) - 3, "_DM") == 0) {
                        SET_MULTIMAP_TEXTURE(material, j, fld::g_Manager->m_MapData->m_MapId, objName, 5, "_DM");
                    }
                }
            }
        }
        if (std::strcmp(fld::g_Manager->m_MapData->m_MapId, "las_06") == 0 && name.compare("Mobj_DoorPalaceB2") == 0) {
            objName.assign("Mobj_DoorPalaceB");
        }
        s32 materialCount = g3dModel->GetMaterialCount();
        for (s32 i = 0; i < materialCount; i++) {
            nn::g3d::MaterialObj* material = g3dModel->GetMaterial(i);
            s32 texCount = material->GetResource()->GetTextureCount();
            for (s32 j = 0; j < texCount; j++) {
                // The texture's name without its extensions.
                const char* texName = material->GetResource()->GetTextureName(j);
                size_t len = std::strlen(texName);
                const char* dot = std::strchr(texName, '.');
                if (dot != nullptr) {
                    const char* next;
                    while ((next = std::strchr(dot + 1, '.')) != nullptr) {
                        dot = next;
                    }
                    len = static_cast<size_t>(dot - texName);
                }
                if (std::strncmp(&texName[len - 3], "_MM", 3) == 0) {
                    SET_MULTIMAP_TEXTURE(material, j, fld::g_Manager->m_MapData->m_ModelName, objName, 4, "_MM");
                }
                if (std::strncmp(&texName[len - 4], "_MM2", 4) == 0) {
                    SET_MULTIMAP_TEXTURE(material, j, fld::g_Manager->m_MapData->m_ModelName, objName, 4, "_MM2");
                }
                if (std::strncmp(&texName[len - 3], "_DM", 3) == 0) {
                    SET_MULTIMAP_TEXTURE(material, j, fld::g_Manager->m_MapData->m_ModelName, objName, 5, "_DM");
                }
            }
        }
        if (std::strncmp(fld::g_Manager->m_MapData->m_MapId, "jon", 3) == 0) {
            for (s32 floor = 0; floor < JON_FLOOR_NUM; floor++) {
                char floorId[0x20];
                std::snprintf(floorId, sizeof(floorId), "jon_%02d", floor);
                if (std::strcmp(floorId, fld::g_Manager->m_MapData->m_MapId) != 0) {
                    continue;
                }
                for (s32 i = 0; i < static_cast<s32>(sizeof(s_JonTextures) / sizeof(s_JonTextures[0])); i++) {
                    const JonTexture& entry = s_JonTextures[i];
                    if ((entry.floors & (1 << floor)) == 0 || name.compare(entry.object) != 0) {
                        continue;
                    }
                    nn::g3d::MaterialObj* material = g3dModel->FindMaterial(entry.material);
                    if (material == nullptr) {
                        continue;
                    }
                    s32 texCount = material->GetResource()->GetTextureCount();
                    for (s32 j = 0; j < texCount; j++) {
                        const char* texName = material->GetResource()->GetTextureName(j);
                        if (std::strcmp(texName + std::strlen(texName) - 2, entry.suffix) != 0) {
                            continue;
                        }
                        s32 group = std::strcmp(entry.suffix, "DM") == 0 ? 5 : 4;
                        if (gfx::g_Manager->m_TextureLibrary->findTexture(group, entry.texture).IsValid()) {
                            gfx::TextureLibrary::TextureRef found =
                                gfx::g_Manager->m_TextureLibrary->findTextureOrDefault(group, entry.texture);
                            if (found.m_View != nullptr && found.m_Slot.IsValid()) {
                                nn::g3d::TextureRef ref = {found.m_View, found.m_Slot};
                                material->SetTexture(j, ref);
                            }
                        }
                    }
                }
                break;
            }
        }
    }

    // The hit shape, from the model's record.
    m_HitShapeKind = model->m_HitObjType;
    m_HitObject = reinterpret_cast<chr::HitObject*>(
        m_HitShapeKind != -1 ? g_Wld->m_ShapeObjManager->m_Ctrls[static_cast<u32>(m_HitShapeKind)]
                             : g_Wld->m_ShapeObjManager->m_NoShapeCtrl);
    m_HitObject->setupShape(m_HitShape, this);
    refreshHitShape();
    {
        chr::HitShape* hitShape = m_HitShape;
        for (auto* part : hitShape->parts) {
            part->setGroup(0x800);
        }
        hitShape->group = 0x800;
    }
    {
        chr::HitShape* hitShape = m_HitShape;
        for (auto* part : hitShape->parts) {
            part->setCollideMask(0x31005);
        }
        hitShape->collideMask = 0x31005;
    }
    m_Weight = static_cast<f32>(model->m_Weight);
    m_HitCorrect = model->m_HitCorrect;
    f32 hitWidth = model->m_HitWidth;
    f32 hitHeight = model->m_HitHeight;
    f32 hitDepth = model->m_HitDepth;
    m_HitHeight = hitHeight;
    m_HitWidth = hitWidth;
    m_HitDepth = hitDepth;
    refreshHitShape();
    const bool noHit = hitWidth * hitHeight == 0.0f;
    m_StatusFlags = (m_StatusFlags & ~0x2000u) | (noHit ? 0x2000u : 0u);
    m_HitOffsetPos = math::Vec3(model->m_HitOffset.x, model->m_HitOffset.y, model->m_HitOffset.z);
    m_HitShapeKind = model->m_HitObjType;
    m_HitObject = reinterpret_cast<chr::HitObject*>(
        m_HitShapeKind != -1 ? g_Wld->m_ShapeObjManager->m_Ctrls[static_cast<u32>(m_HitShapeKind)]
                             : g_Wld->m_ShapeObjManager->m_NoShapeCtrl);
    m_HitObject->setupShape(m_HitShape, this);
    refreshHitShape();
    m_RenderWidth = model->m_RenderWidth;
    m_RenderHeight = model->m_RenderHeight;
    m_RenderDepth = model->m_RenderDepth;
    refreshHitShape();
    {
        FindPart(reinterpret_cast<collision::object::ObjRoot*>(m_HitShape), ".")->reaction = 0;
        chr::HitShape* hitShape = m_HitShape;
        hitShape->name = std::string_view(param.name);
    }

    // The access box: the record's, or the hit box widened.
    auto setupAccess = [this, model]() {
        const chr::AccessShape* access = reinterpret_cast<const chr::AccessShape*>(&model->m_AccessType);
        u16 hitObjType = model->m_HitObjType;
        if (static_cast<u8>(model->m_AccessType) != 0) {
            setupAccessShape(*access, hitObjType == 4);
        } else {
            f32 sx = m_HitWidth + 1.5f;
            f32 sy = m_HitHeight + 0.1f;
            f32 sz = m_HitDepth + 1.5f;
            if (hitObjType == 4) {
                chr::AccessShape box;
                box.size[0] = sx;
                box.size[1] = sy;
                box.size[2] = sz;
                box.offset[0] = m_HitOffsetPos.get_x();
                box.offset[1] = m_HitOffsetPos.get_y();
                box.offset[2] = m_HitOffsetPos.get_z();
                setupAccessShape(box, true);
            } else {
                chr::AccessShape box;
                box.size[0] = sx;
                box.size[1] = sy;
                box.size[2] = sz;
                box.offset[0] = m_HitOffsetPos.get_x();
                box.offset[1] = m_HitOffsetPos.get_y();
                box.offset[2] = m_HitOffsetPos.get_z();
                setupAccessShape(box, false);
            }
        }
    };
    if (model->m_HasAccess) {
        setupAccess();
    } else {
        collision::object::ObjRoot* objRoot = reinterpret_cast<collision::object::ObjRoot*>(m_HitShape);
        if (objRoot->m_Shapes.RemoveShape("access")) {
            objRoot->m_Changed = true;
        }
    }
    if (model->m_HitObjType == -1) {
        collision::object::ObjRoot* objRoot = reinterpret_cast<collision::object::ObjRoot*>(m_HitShape);
        if (objRoot->m_Shapes.RemoveShape(".")) {
            objRoot->m_Changed = true;
        }
    }
    m_AccessDirType = model->m_AccessDirType;
    std::strcpy(m_Name, param.name);
    setPos(param.pos[0], param.pos[1], param.pos[2]);
    m_Gmap = gmap::g_Manager->getGmap();

    SetupScripts(this);

    m_StateId2 = 0x10;
    m_Direction.setPeraType(0);
    m_Dir = param.rot[1];
    m_FirstDir = m_Dir;
    m_Rot.set_y(param.rot[1]);
    m_Rot.set_x(param.rot[0]);
    m_Rot.set_z(param.rot[2]);
    m_Direction.setPeraType(0);
    m_SystemFlag = 0x10;
    m_ReactionMask = -1;
    m_AttributeFlags |= 0x10040;
    m_EntryWords[0] = param.words[0];
    m_EntryWords[1] = param.words[1];

    // The placement's shadow, fade and model options.
    gfx::models::DefaultObj* modelObj = m_ModelLoads.m_Model->getCurrentObj();
    if (param.dispos != nullptr) {
        const dbg::mobj::ObjectKey* shadowDispos = static_cast<const dbg::mobj::ObjectKey*>(param.dispos);
        if (!shadowDispos->noShadow) {
            if (modelObj->m_StencilShadows.size() != 0) {
                if (shadowDispos->shadowModel == nullptr) {
                    modelObj->m_CastShadow = false;
                    modelObj->m_CastStencilShadow = true;
                    if (m_ItemCountGlobal) {
                        m_CheckGroundShadow = true;
                    }
                } else {
                    modelObj->m_CastStencilShadow = false;
                    modelObj->m_CastShadow = true;
                }
            }
        } else {
            modelObj->m_CastShadow = false;
            modelObj->m_CastStencilShadow = false;
            m_FollowFlags |= 0x14;
        }
        f32 length = shadowDispos->shadowLength;
        if (length != 0.0f) {
            for (gfx::models::StencilShadow& shadow : m_ModelLoads.m_Model->getObj()->m_StencilShadows) {
                shadow.m_Length = std::min(std::max(length, 0.5f), 1000.0f);
            }
        }
        f32 darkness = shadowDispos->shadowDarkness;
        if (darkness >= 0.0f) {
            for (gfx::models::StencilShadow& shadow : m_ModelLoads.m_Model->getObj()->m_StencilShadows) {
                shadow.m_Darkness = std::min(std::max(darkness, 0.0f), 1.0f);
            }
        }
    }
    if (m_Dispos != nullptr) {
        if (m_Dispos->distErase) {
            modelObj->getComponent<gfx::ModelFadeComponent>();
            m_CameraFadeNear = m_DisposCameraFadeNear;
            if (m_Dispos->distEraseParent != nullptr) {
                m_DistEraseParent.assign(m_Dispos->distEraseParent);
            }
        }
    }
    if (m_Dispos != nullptr) {
        if (m_Dispos->hideDistance > 0.0f) {
            modelObj->getComponent<gfx::ModelFadeComponent>();
        }
    }
    if (m_Dispos != nullptr) {
        if (m_Dispos->dynamicBounding) {
            modelObj->m_BoundingType = 3;
        }
    }
    if (m_Dispos != nullptr) {
        if (m_Dispos->hideDistance > 0.0f) {
            m_DistanceHideLength = m_Dispos->hideDistance;
        }
        const char* options = m_Dispos->options;
        if (options == nullptr) {
            m_ModelLoads.m_Model->getObj()->m_CollectEnabled = false;
        } else {
            std::vector<std::string> tokens;
            SplitText(tokens, options, ',');
            modelObj->m_CollectEnabled = false;
            for (const std::string& token : tokens) {
                std::string option;
                Trim(option, token);
                if (option == "reflection") {
                    modelObj->m_CollectEnabled = true;
                } else if (option == "lod") {
                    // FAKE: placement new in the memory manager's storage, as
                    // ModelObj::addComponent (docs/FAKES.md).
                    gfx::LodChangeComponent* lod = new (mem::g_Manager->Alloc(sizeof(gfx::LodChangeComponent), 0x10, 0))
                        gfx::LodChangeComponent;
                    modelObj->m_Components.emplace(gfx::LodChangeComponent::KIND, lod);
                    lod->attach(modelObj);
                } else if (option == "fade_apply_gi") {
                    modelObj->m_UsesAltShadowShader = true;
                }
                std::vector<std::string> layer;
                util::Split(layer, option, '=');
                if (layer[0] == "layerd_groupid") {
                    s32 group = std::stoi(layer[1]);
                    gfx::TracingPaperComponent* tracing = gfx::FindComponent<gfx::TracingPaperComponent>(modelObj);
                    if (tracing != nullptr) {
                        tracing->m_Layer = group;
                        for (u32 shape : tracing->m_LayerShapes) {
                            tracing->m_Model->m_Shapes[shape]->m_TracingPaperGroup = group;
                        }
                    }
                }
                std::vector<std::string> order;
                util::Split(order, option, '=');
                // FAKE: branch weight; main lays the store out as the fall-through (docs/FAKES.md).
                if (__builtin_expect_with_probability(order[0] == "translucency_render_order", 1, 0.5)) {
                    modelObj->m_TranslucencyRenderOrder = std::stoi(order[1]);
                }
            }
        }
    }
    if (m_Dispos != nullptr) {
        // An item lot whose first entry is a map item that was not collected yet resets the
        // object's flag and switch.
        const char* lotId = m_Dispos->itemSets[0].id;
        if (lotId != nullptr) {
            const item::ItemLotData* lot = static_cast<const item::ItemLotData*>(
                g_Wld->m_FldData.getAs<res::ResElf>()->getSymbol("wld::fld::data::s_data"));
            if (lot != nullptr) {
                for (; lot->name != nullptr; lot++) {
                    if (std::strcmp(lot->name, lotId) != 0) {
                        continue;
                    }
                    {
                        s64 idx;
                        if (static_cast<s32>(lot->totalWeight) > 0) {
                            s32 entryNum = static_cast<s32>(lot->entryNum);
                            if (entryNum < 1) {
                                break;
                            }
                            u32 rest = 0;
                            s32 i = 0;
                            for (; i < entryNum; i++) {
                                if (i < lot->fixedNum) {
                                    if (i == 0) {
                                        break;
                                    }
                                } else {
                                    u32 weight = lot->entries[i].weight;
                                    bool found = rest < weight;
                                    rest -= weight;
                                    if (found) {
                                        break;
                                    }
                                }
                            }
                            if (i >= entryNum) {
                                break;
                            }
                            idx = i;
                        } else {
                            if (lot->fixedNum < 1) {
                                break;
                            }
                            idx = 0;
                        }
                        const char* itemId = lot->entries[idx].itemId;
                        if (itemId != nullptr && item::GetType(itemId) == 4) {
                            m_ItemSetFromData = true;
                            if (!item::IsCollected(as::string(lot->entries[idx].itemId))) {
                                dbg::mobj::SetFlag(m_Dispos, false);
                                dbg::mobj::SetSwitch(m_Dispos, 0);
                            }
                        }
                    }
                    break;
                }
            }
        }
    }

    const char* trigger = m_Dispos != nullptr && m_Dispos->soundTrigger != nullptr ? m_Dispos->soundTrigger
                                                                                     : m_Data->soundTrigger;
    if (trigger != nullptr) {
        m_SoundTrigger = snd::CreateSoundTrigger(trigger);
    }
    const char* action = m_Dispos != nullptr && m_Dispos->soundAction != nullptr ? m_Dispos->soundAction
                                                                                   : m_Data->soundAction;
    if (action != nullptr) {
        m_SoundAction = snd::CreateSoundAction(action);
    }
    if (m_Dispos != nullptr && m_Dispos->houseId != nullptr) {
        const std::string houseId(m_Dispos->houseId);
        m_HouseId = houseId;
    }
    if (m_Data->helpLabel != nullptr) {
        const std::string helpLabel(m_Data->helpLabel);
        m_HelpLabel = helpLabel;
    }
    m_StateId = MOBJ_STATE_PREPARE;
    m_FollowFlags |= 2;
    m_StateManager->change(MOBJ_STATE_PREPARE);

    // The model's collision mesh, when it has one.
    if (model->m_Files->m_Name[0] != '\0') {
        std::string csbPath = std::string("contents:/") + model->m_Files->m_Directory + "/" + model->m_Files->m_Name + ".csb";
        const char* meshName = param.name;
        fs::File* csb = fs::g_Manager->openNow<fs::File>(csbPath.c_str(), &fs::g_Memory);
        std::shared_ptr<collision::mesh::MeshData> mesh = collision::mesh::MeshData::Create(*csb, meshName);
        fs::g_Manager->release(csb);
        if (mesh != nullptr) {
            m_MapMesh = mesh;
            g_CollisionScene->m_Scene->addMesh(mesh);
            // The sphere around the meshes' spheres.
            CModelWiiU& meshes = mesh->m_Scene->m_Model;
            math::Vec3 center(0.0f, 0.0f, 0.0f);
            f32 radius = 0.0f;
            for (u32 i = 0; i < meshes.m_MeshCount; i++) {
                const CMeshWiiU& part = meshes.m_Meshes[i];
                math::Vec3 partCenter;
                partCenter = part.m_Translate + part.m_WorldCenter;
                f32 partRadius = part.m_Radius;
                if (radius != 0.0f && partRadius != 0.0f) {
                    math::Vec3 diff = partCenter - center;
                    f32 inner = (radius - partRadius) * (radius - partRadius);
                    f32 distSq = diff.LengthSquared();
                    if (!(distSq < inner)) {
                        f32 merged = (radius + partRadius + diff.Length()) * 0.5f;
                        diff.Normalize();
                        if (distSq == 0.0f) {
                            diff = math::Vec3(0.0f, 0.0f, 0.0f);
                        }
                        center = center + diff * (merged - radius);
                        radius = merged;
                        continue;
                    }
                }
                if (radius < partRadius) {
                    center = partCenter;
                    radius = partRadius;
                }
            }
            chr::HitShape::PartDesc desc(mesh, center, radius);
            m_HitShape->addPart("mesh", desc, 8, 0x18037);
            gfx::models::DefaultObj* syncModelObj = m_ModelLoads.m_Model->getCurrentObj();
            chr::SyncBones* sync = new chr::SyncBones();
            sync->setup(&mesh, syncModelObj);
            m_SyncBones.reset(sync);
            nn::util::MatrixRowMajor4x3fType mtx = m_ModelLoads.m_Model.get()->getSrt().m_WorldMatrix;
            mtx._m.val[3] = m_Position._v;
            m_SyncBones->update(&mtx, (m_AttributeFlags >> 29) & 1, true);
            fitHitSizeToModel(m_MapMesh.get());
            refreshHitShape();
            if (reinterpret_cast<collision::object::ObjRoot*>(m_HitShape)->FindShape("access")->m_Active) {
                setupAccess();
            }
            FindPart(reinterpret_cast<collision::object::ObjRoot*>(m_HitShape), ".")->setGroup(0x800);
            FindPart(reinterpret_cast<collision::object::ObjRoot*>(m_HitShape), ".")->setCollideMask(0x31005);

            // Model kinds whose meshes are marked for the map's own checks.
            using namespace std::string_view_literals;
            std::string_view modelId(m_Data->model);
            if (modelId == "ヒコーキパネル"sv || modelId == "ボートパネル"sv) {
                SetMeshAttribute(m_MapMesh, 1ull << 61);
            }
            if (modelId == "ブロックＬ１特大"sv) {
                SetMeshAttribute(m_MapMesh, 1ull << 62);
            }
            if (modelId == "ブロックＬ２特大"sv) {
                SetMeshAttribute(m_MapMesh, 1ull << 63);
            }
            if (modelId == "クルリン床通常"sv || modelId == "クルリン床金属"sv || modelId == "Mobj_AnimalBeachA"sv ||
                modelId == "Mobj_AnimalBeachB"sv) {
                chr::HitShape::Part* meshPart =
                    FindPart(reinterpret_cast<collision::object::ObjRoot*>(m_HitShape), "mesh");
                meshPart->setCollideMask(meshPart->collideMask | 0x450);
                std::shared_ptr<collision::mesh::MeshData> mapMesh = m_MapMesh;
                if (mapMesh != nullptr) {
                    CModelWiiU& sceneModel = mapMesh->m_Scene->m_Model;
                    for (u32 i = 0; i < sceneModel.m_MeshCount; i++) {
                        CMeshWiiU& part = sceneModel.m_Meshes[i];
                        if (static_cast<char>(part.m_Flags) == 'G') {
                            part.m_Attribute |= 1ull << 60;
                        }
                    }
                }
            }
        }
    }

    if (m_Dispos != nullptr) {
        if (m_Dispos->hidden) {
            hide();
            m_HitShape->enabled = false;
            setCheckToHitMap(false);
        }
        if (m_Dispos->screenCull != nullptr) {
            m_UnkCAC = true;
        }
    }
    if (!m_Data->noSoundActor) {
        if (!m_SoundActor.isValid()) {
            m_SoundActor = snd::g_Manager->GetActorHandle(m_Name, 0, -1);
        }
        // FAKE: keeps the end of the inner test as a block of its own (docs/FAKES.md).
        FAKE_BARRIER();
    }
    m_KindActive = !m_Data->inactive;
    if (m_Dispos != nullptr) {
        m_ItemDir = m_Dispos->itemDir;
        m_ItemDirRange = m_Dispos->itemDirRange;
        m_ItemSpd = m_Dispos->itemSpd;
    }
    updateAttached();
    updateHitShapeMtx();

    // The item locators "Lct_ItemPos0" on; the first two may be missing.
    for (u32 i = 0; i < 0x20; i++) {
        std::string lctName = std::string("Lct_ItemPos") + std::to_string(static_cast<s32>(i));
        const char* lct = lctName.c_str();
        gfx::lct::Manager* locators = m_ModelLoads.m_Model->getObj()->m_Locators;
        s32 bone = gfx::lct::FindBoneIndex(locators->m_Skeleton, lct);
        const nn::g3d::SkeletonObj* skeleton = locators->m_Skeleton;
        if (bone < 0 || bone >= skeleton->GetBoneCount() || skeleton->GetWorldMtxArray() == nullptr) {
            if (i < 2) {
            } else {
                break;
            }
        } else {
            m_ItemLctNames.emplace_back(lctName.c_str());
        }
    }
    addItemLct("Lct_ItemL");
    addItemLct("Lct_ItemR");
    addItemLct("Lct_ItemC");
    m_UpdateEnabled = true;
}

}  // namespace mobj
}  // namespace fld

namespace chr {

// 0x710043fb04
HitShape::Part* HitShape::addPart(std::string_view name, const PartDesc& desc, u32 group, u32 mask) {
    std::string partName(name);
    std::string_view sv(partName);
    collision::hit::ShapeObj* raw = new collision::hit::ShapeObj();
    new (&raw->GetShape<collision::SMesh>())
        collision::SMesh(*reinterpret_cast<const collision::SMesh*>(&desc));
    raw->m_ShapeKind = collision::hit::SHAPE_KIND_SMESH;
    raw->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<collision::SMesh>::s_Instance;
    std::unique_ptr<collision::hit::ShapeObj> shape(raw);
    collision::object::ObjRoot* root = reinterpret_cast<collision::object::ObjRoot*>(this);
    collision::hit::ShapeObj* part = root->m_Shapes.AddShape(std::move(shape));
    root->m_Changed = true;
    part->m_Name.assign(sv.data(), sv.size());
    part->m_Owner = root;
    root->m_Dirty = true;
    part->SetGroup(group);
    part->m_CollideMask = mask;
    return reinterpret_cast<Part*>(part);
}

}  // namespace chr

namespace fld {
namespace mobj {

// 0x710043fd88
void Mobj::addItemLct(const char* name) {
    gfx::lct::Manager* locators = m_ModelLoads.m_Model->getObj()->m_Locators;
    s32 index = locators->findBoneIndex(name);
    const nn::g3d::SkeletonObj* skeleton = locators->m_Skeleton;
    if (index >= 0 && index < skeleton->GetBoneCount() && skeleton->GetWorldMtxArray() != nullptr) {
        m_ItemLctNames.emplace_back(name);
    }
}

// ---- Drafts (0x710043ffb0-0x7100444d60): not built yet ----

// The declaration of the script function `name`.
static std::string FunctionDecl(const char* name) {
    char decl[0x100];
    sprintf(decl, "void %s(void)", name);
    return decl;
}

// The name of the item set's count switch: "Switch_<map>_<dispos>_ItemCount".
static std::string ItemCountName(const dbg::mobj::ObjectKey* dispos) {
    std::string name;
    name.append("Switch_");
    name.append(dispos->mapId);
    name.append("_");
    name.append(dispos->disposId);
    name.append("_ItemCount");
    return name;
}

// An entry of "wld::fld::data::s_data" (0x60 bytes): an item set chosen by weight or by count.
struct ItemSetData {
    const char* id;
    u8 pad_8[0x10 - 0x8];
    struct Entry {
        const char* item;
        u32 weight;
    } entries[4];  // 0x10
    s32 entryNum;  // 0x50
    s32 mode;      // 0x54: positive to choose by weight
    s32 count;     // 0x58
    u8 pad_5c[0x60 - 0x5c];
};

// The entry of `data` to give: the first by count, or the first whose weight `r` runs past; null
// if none.
static inline const ItemSetData::Entry* PickItemSetEntry(const ItemSetData* data,
                                                         const MobjItemSet*& fallback) {
    if (data->mode >= 1) {
        if (data->entryNum < 1) {
            return nullptr;
        }
        u32 r = 0;
        s64 index = 0;
        for (;;) {
            if (index < data->count) {
                if (index == 0) {
                    break;
                }
            } else {
                u32 weight = data->entries[index].weight;
                u32 prev = r;
                r -= weight;
                if (prev < weight) {
                    break;
                }
            }
            if (++index == data->entryNum) {
                fallback = reinterpret_cast<const MobjItemSet*>(
                    __builtin_annotation(reinterpret_cast<uintptr_t>(fallback), "fake"));
                return nullptr;
            }
        }
        return &data->entries[index];
    } else if (data->count < 1) {
        return nullptr;
    }
    return &data->entries[0];
}

// What an item set without a usable entry gives (0x7100ece3a8).
static const MobjItemSet s_DefaultItemSet = {"BL_IC_GET_1COIN", 0};

// FAKE (docs/FAKES.md): the bool tests are combined through these inline `&&` helpers, which become i1
// selects that keep main's operand order in the `and`s (BLK2's AllOf).
static inline bool AllOf(bool a, bool b, bool c, bool d, bool e) { return a && b && c && d && e; }
static inline bool Both(bool a, bool b) { return a && b; }

// 0x710043ffb0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) bool Mobj::canReact() {
    u32 lastHitBits = *reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(this) + 0x218);
    u32 drawFlags = m_DrawFlags;
    u32 reactionFlags = m_ReactionFlags;
    bool changed = ((drawFlags ^ lastHitBits) & reactionFlags) != 0;
    u8 reactionsPaused = *reinterpret_cast<const u8*>(&fld::g_Manager->m_MobjManager->m_AccessFromPartyDisabled);
    bool hit = Both(reactionsPaused == 0, changed);
    player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
    if (mario != nullptr && !m_ReactionNoCheckPlayer) {
        bool playable = true;
        if (*reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(mario) + 0x1030)) {
            playable = false;
        } else if (mario->m_DamageEvent.get() != nullptr &&
                   mario->m_DamageEvent->m_State == as::Context::STATE_RUNNING) {
            playable = false;
        } else if (mario->m_SystemCtrlEvent.get() != nullptr &&
                   mario->m_SystemCtrlEvent->m_State == as::Context::STATE_RUNNING) {
            playable = false;
        }
        bool hpOk = pouch::g_PouchData->hp > 0;
        bool eventOk = (mario->m_Flags->event & 0x10) == 0;
        hit = AllOf(mario->isFree(), eventOk, hpOk, playable, hit);
    }
    u8 linkFlags = *reinterpret_cast<const u8*>(reinterpret_cast<const u8*>(fld::g_Manager->m_MaplinkManager) + 0xc);
    return Both((linkFlags & 2) == 0, hit);
}

static inline bool GetGswf(const char* name) {
    return pouch::g_Switch->getGswf(name);
}

// 0x7100440124
const MobjItemSet* Mobj::getItemSet(const MobjItemSet* sets) {
    s32 count = m_ItemCountGlobal ? pouch::g_Switch->getGsw(ItemCountName(m_Dispos).c_str())
                                  : pouch::g_Switch->getLsw("COURCE", ItemCountName(m_Dispos).c_str());
    bool fromData = m_ItemSetFromData;
    const char* id = sets[0].id;
    if (!fromData) {
        if (id == nullptr || count < sets[0].count) {
            return &sets[0];
        }
        s32 index = 0;
        if (sets[1].id != nullptr) {
            if (count < sets[0].count + sets[1].count) {
                return &sets[1];
            }
            if (sets[2].id != nullptr) {
                return &sets[2];
            }
            index = 1;
        }
        FAKE_BARRIER_VOLATILE();
        return &sets[index];
    }
    if (id == nullptr) {
        return sets;
    }
    res::ResHandle* dataRes = &g_Wld->m_FldData;
    const ItemSetData* data = static_cast<const ItemSetData*>(
        dataRes->getAs<res::ResElf>()->getSymbol("wld::fld::data::s_data"));
    const MobjItemSet* fallback = &s_DefaultItemSet;
    if (data != nullptr) {
        for (; data->id != nullptr; data++) {
            if (strcmp(data->id, id) == 0) {
                break;
            }
        }
        if (data->id != nullptr) {
            const ItemSetData::Entry* entry = PickItemSetEntry(data, fallback);
            if (entry != nullptr && entry->item != nullptr) {
                const item::ItemData* itemData = item::GetData(entry->item);
                if (itemData != nullptr && static_cast<u32>(itemData->kind - item::ITEM_KIND_KEY_NORMAL) <= 3) {
                    bool collected = GetGswf(item::GetCollectedFlag(as::string(entry->item)).c_str());
                    if (!collected) {
                        return sets;
                    }
                }
            }
        }
    }
    return fallback;
}

// 0x7100440484
void Mobj::incItemSetEntryCount() {
    std::string name = ItemCountName(m_Dispos);
    bool global = m_ItemCountGlobal;
    pouch::Switch* sw = pouch::g_Switch;
    const char* key = name.c_str();
    if (global) {
        s32 count = sw->getGsw(key);
        sw->setGsw(key, count < 99999 ? count + 1 : 99999);
    } else {
        s32 count = sw->getLsw("COURCE", key);
        sw->setLsw("COURCE", key, count < 99999 ? count + 1 : 99999);
    }
}

// 0x71004405cc
void Mobj::resetItemSetEntryCount() {
    std::string name = ItemCountName(m_Dispos);
    if (m_ItemCountGlobal) {
        pouch::g_Switch->setGsw(name.c_str(), 0);
    } else {
        pouch::g_Switch->setLsw("COURCE", name.c_str(), 0);
    }
}

// A handle to the loaded script "mobj_default", empty if there is none (inlined into runInit and
// runMain).
static as::ScriptHandle FindDefaultScript() {
    as::Manager* manager = as::g_Manager;
    manager->m_ScriptMutex.Lock();
    for (as::Script* s = manager->m_Scripts; s != nullptr; s = s->m_Next) {
        if (s->m_BuildState >= 0 && strcmp(s->m_Name, "mobj_default") == 0) {
            manager->m_ScriptMutex.Unlock();
            return as::ScriptHandle(s);
        }
    }
    manager->m_ScriptMutex.Unlock();
    return as::ScriptHandle();
}

// Whether the status window is opening (never while it is hidden); that holds the action back.
static inline bool IsWindowOpening() {
    const ui::hud::WinWork& win = ui::hud::g_WinWork;
    if ((win.flags & ui::hud::WIN_HIDDEN) != 0) {
        return false;
    }
    if (win.openTimer != 0 && win.openTimer < 200) {
        return true;
    }
    return win.openRequested;
}

// The declaration of the script function `name`.
// The std::move is deliberate: main copies the finished string once more before the assignment.
static inline std::string FunctionDecl(const std::string& name) {
    std::string decl = "void " + name + "(void)";
    return std::move(decl);
}

// The name of the context that runs the function for `event` of the map object `name`.
static inline as::string EventContextName(const char* name, const char* event) {
    char buf[0x100];
    sprintf(buf, "%s_%s", name, event);
    return as::string(buf);
}

// 0x71004406d8
void Mobj::runAction() {
    bool paused = fld::g_Manager->isBattle();
    bool opening = IsWindowOpening();
    if (opening || paused) {
        m_ReactionEndRequest = true;
        return;
    }
    if (!(m_EndContext == as::ContextHandle()) && m_ReactionPermitted) {
        as::g_Manager->stopContext(m_EndContext, true);
        m_EndContext.reset();
    }
    std::string decl;
    // FAKE: a branch weight next to the default 0.625 (docs/FAKES.md): main loads the address of
    // mem::g_Manager once, which needs an even block frequency here.
    if (__builtin_expect_with_probability(!m_SwitchAction.empty(), 1, 0.62)) {
        decl = FunctionDecl(m_SwitchAction);
    } else {
        char buf[0x100];
        if (m_Dispos != nullptr && m_Dispos->funcAction != nullptr) {
            sprintf(buf, "void %s(void)", m_Dispos->funcAction);
        } else if (m_Data->funcAction != nullptr) {
            sprintf(buf, "void %s(void)", m_Data->funcAction);
        } else {
            sprintf(buf, "void %s(void)", "action");
        }
        std::string text(buf);
        decl = text;
    }
    if (m_EndContext == as::ContextHandle() && m_ScriptFuncs[1].m_Context.get() == nullptr) {
        as::ScriptHandle script(m_ScriptFuncs[2].m_Script.get());
        as::ScriptHandle mapScript =
            gmap::g_Manager->getGmap()->m_ScriptRes.getAs<res::ResScript>()->getScript();
        as::string name = EventContextName(m_Name, "action");
        // FAKE: `m_EndContext = createNamedContext(...)` written out (docs/FAKES.md): main stores the
        // context pointer once, after both arms.
        as::Context* running;
        if (as::g_Manager->findFunction(script, decl.c_str()) != nullptr) {
            const as::ContextHandle& context =
                as::g_Manager->createNamedContext(name.c_str(), script, decl.c_str(), 0, 0x10, 2);
            m_EndContext.m_Serial = context.m_Serial;
            m_EndContext.m_Index = context.m_Index;
            running = m_EndContext.get();
        } else {
            const as::ContextHandle& context =
                as::g_Manager->createNamedContext(name.c_str(), mapScript, decl.c_str(), 0, 0x10, 2);
            m_EndContext.m_Serial = context.m_Serial;
            m_EndContext.m_Index = context.m_Index;
            running = m_EndContext.get();
        }
        m_EndContext.m_Ptr = running;
    }
    if (!(m_EndContext == as::ContextHandle())) {
        if (as::Context* mainCtx = m_MainContext.get()) {
            if (mainCtx->m_State == as::Context::STATE_RUNNING) {
                mainCtx->m_PauseCount++;
            }
        }
        m_ReactionPermitted = false;
        m_EndContext->m_Mobj = GetHandle(m_Name, MobjHandle(this));
        as::g_Manager->executeContext(m_EndContext);
        m_ReactionCount++;
    }
}

// 0x7100440ed8
void Mobj::runInit() {
    {
        std::string decl;
        {
            char buf[0x100];
            if (m_Dispos != nullptr && m_Dispos->funcInit != nullptr) {
                sprintf(buf, "void %s(void)", m_Dispos->funcInit);
            } else if (m_Data->funcInit != nullptr) {
                sprintf(buf, "void %s(void)", m_Data->funcInit);
            } else {
                sprintf(buf, "void %s(void)", "init");
            }
            std::string text(buf);
            decl = text;
        }
        as::ScriptHandle script(m_ScriptFuncs[0].m_Script.get());
        if (as::g_Manager->findFunction(script, decl.c_str()) == nullptr) {
            as::ScriptHandle found = FindDefaultScript();
            // FAKE: dead stores (docs/FAKES.md): they keep the assignment's second lookup of
            // the slot.
            script.reset();
            script = found;
            if (as::g_Manager->findFunction(script, decl.c_str()) != nullptr) {
                script.reset();
            }
        }
        m_InitContext = as::g_Manager->createNamedContext(
            [&]() {
                char name[0x100];
                sprintf(name, "%s_%s", m_Name, "init");
                return as::string(name);
            }().c_str(),
            script, decl.c_str(), 0, 0x10, 2);
        if (as::Context* ctx = m_InitContext.get()) {
            ctx->m_Mobj = MobjHandle(this);
            m_InitContext->m_Gmap = gmap::GmapHandle(fld::g_Manager->m_GmapManager->getGmap());
            as::g_Manager->executeContext(m_InitContext);
        } else {
            m_InitContext.reset();
        }
    }
    if (m_Dispos == nullptr) {
        return;
    }
    if (m_Dispos->startAnime != nullptr &&
        m_ModelLoads.hasAnime(m_Dispos->startAnime, m_ModelLoads.m_ModelStyle, true)) {
        changeAnime(m_Dispos->startAnime, 0.0f, 0, false, false);
    }
    if (m_Dispos->startAnimeRandom) {
        s32 endFrame = 0;
        if (gfx::ModelAnim* anim = m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get()) {
            if (anim->m_FrameCtrl != nullptr) {
                endFrame = static_cast<s32>(anim->m_FrameCtrl->m_EndFrame);
            }
        }
        std::uniform_int_distribution<s32> dist(0, endFrame);
        f32 frame = static_cast<f32>(dist(math::g_RandomEngine));
        m_ModelLoads.m_Model->setAnimeFrame(frame, 0);
    }
}

// 0x71004415c0
void Mobj::runMain() {
    if (m_MainContext.get() != nullptr && m_MainContext->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(m_MainContext, true);
        m_MainContext.reset();
    }
    std::string decl;
    if (m_Dispos != nullptr && m_Dispos->funcMain != nullptr) {
        char buf[0x100];
        sprintf(buf, "void %s(void)", m_Dispos->funcMain);
        std::string text(buf);
        decl = text;
    } else if (m_Data->funcMain != nullptr) {
        char buf[0x100];
        sprintf(buf, "void %s(void)", m_Data->funcMain);
        std::string text(buf);
        decl = text;
    } else {
        return;
    }
    as::ScriptHandle script(m_ScriptFuncs[1].m_Script.get());
    if (as::g_Manager->findFunction(script, decl.c_str()) == nullptr) {
        as::ScriptHandle found = FindDefaultScript();
        // FAKE: dead stores (docs/FAKES.md): they keep the assignment's second lookup of the slot.
        script.reset();
        script = found;
        if (as::g_Manager->findFunction(script, decl.c_str()) != nullptr) {
            script.reset();
        }
    }
    m_MainContext = as::g_Manager->createNamedContext(
        [&]() {
            char name[0x100];
            sprintf(name, "%s_%s", m_Name, "main");
            return as::string(name);
        }().c_str(),
        script, decl.c_str(), 0, 0x10, 2);
    if (as::Context* ctx = m_MainContext.get()) {
        ctx->m_Mobj = MobjHandle(this);
        m_MainContext->m_Gmap = gmap::GmapHandle(fld::g_Manager->m_GmapManager->getGmap());
        as::g_Manager->executeContext(m_MainContext);
    }
}

// 0x7100441ca8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Mobj::directReaction(s32 hitPlace, bool direct) {
    if (m_ActionScripts.isBusy()) {
        return;
    }
    fld::Manager* field = fld::g_Manager;
    bool paused = true;
    if (!field->m_InBattle) {
        const u8* npcMgr = reinterpret_cast<const u8*>(field->m_NpcManager);
        const auto& talkers =
            *reinterpret_cast<const std::vector<u8[0x20]>*>(npcMgr + 0x78);
        if (static_cast<s32>(talkers.size()) <= 0 && !field->m_BattleStarting) {
            paused = reinterpret_cast<const u8*>(pouch::g_PouchData)[0x49a5] != 0;
        }
    }
    // The status window opening holds the reaction back, unless the window is hidden.
    const ui::hud::WinWork& win = ui::hud::g_WinWork;
    bool opening = false;
    if ((win.flags & ui::hud::WIN_HIDDEN) == 0) {
        if (win.openTimer != 0 && win.openTimer < 200) {
            return;
        }
        opening = win.openRequested;
    }
    if (opening || paused) {
        return;
    }
    if (direct) {
        if (static_cast<s32>(m_DrawFlags) == -1) {
            return;
        }
    } else {
        u32 prevHit = *reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(this) + 0x21c);
        if ((m_ReactionMask & hitPlace) == 0 && (prevHit & hitPlace) == 0) {
            return;
        }
    }
    if (!isVisible() || !isHouseOut()) {
        hitPlace &= 0x7000;
    }
    if (m_ReactionHitPlace == hitPlace) {
        return;
    }
    if (m_StateManager->m_Current != nullptr &&
        m_StateManager->m_Current->m_Id == MOBJ_STATE_REACTION) {
        return;
    }
    if ((m_ReactionFlags & hitPlace) == 0) {
        return;
    }
    m_ReactionHitPlace = hitPlace;
    m_DirectReaction = direct;
    m_StateId = MOBJ_STATE_REACTION;
    m_StateManager->change(MOBJ_STATE_REACTION);
}

// 0x7100441ed4
bool Mobj::isPlayer() {
    return m_HitCorrect == 1 && !(m_AttributeFlags & 0x80000);
}

// 0x7100441ef4
void Mobj::runExit() {
    if (m_Script.get() == nullptr) {
        return;
    }
    std::string decl = FunctionDecl("exit");
    // Main builds the handle once on the stack and passes it to both calls.
    as::ScriptHandle script(m_Script.get());
    if (as::g_Manager->findFunction(script, decl.c_str()) == nullptr) {
        return;
    }
    as::ContextHandle context;
    context = as::g_Manager->createNamedContext(
        [&]() {
            char name[0x100];
            sprintf(name, "%s_%s", m_Name, "exit");
            return as::string(name);
        }().c_str(),
        script, decl.c_str(), 0, 0x10, 2);
    // The test is the out-of-line Handle::operator== (inlined only at the link). Main inlines
    // executeContext below, which a plain get() test makes too unlikely (< 2% of entries) to inline.
    if (context == as::ContextHandle()) {
        return;
    }
    context.get()->m_Mobj = GetHandle(m_Data->id, MobjHandle(this));
    as::g_Manager->executeContext(context);
}

// 0x71004422b0
math::Vec3 Mobj::getItemLct(s32 index) {
    if (m_ItemLctNames.empty()) {
        return m_Position;
    }
    math::Vec3 result;
    const char* name = m_ItemLctNames.at(index).c_str();
    gfx::lct::Manager* locators = m_ModelLoads.m_Model->getObj()->m_Locators;
    s32 bone = gfx::lct::FindBoneIndex(locators->m_Skeleton, name);
    const math::Vec3* out;
    if (bone >= 0 && bone < locators->m_Skeleton->GetBoneCount() &&
        locators->m_Skeleton->GetWorldMtxArray() != nullptr) {
        result = math::Vec3(locators->m_Skeleton->GetWorldMtxArray()[static_cast<u32>(bone)]._m.val[3]);
        out = &result;
    } else {
        out = &m_Position;
    }
    return *out;
}

// 0x71004423bc
void Mobj::onSetup() {}

// 0x71004423c0
void Mobj::releaseScripts() {
    if (as::Context* context = m_MainContext.get()) {
        context->m_HeldRunCtrl &= ~0x7fff;
    }
    if (as::Context* context = as::ContextHandle(m_SubActionScripts.m_Current.get()).get()) {
        context->m_HeldRunCtrl &= ~0x7fff;
    }
}

// 0x7100442464
void Mobj::holdScripts() {
    if (as::Context* context = m_MainContext.get()) {
        context->m_HeldRunCtrl |= 0x7fff;
    }
    if (as::Context* context = as::ContextHandle(m_SubActionScripts.m_Current.get()).get()) {
        context->m_HeldRunCtrl |= 0x7fff;
    }
}

// 0x710044250c
void Mobj::onActivate() {}

// 0x7100442510
void Mobj::onDeactivate() {}

// 0x7100444710
// FAKE: noinline (main keeps it out of line for its two callers; docs/FAKES.md).
__attribute__((noinline)) static bool HasFunction(as::ScriptHandle script, const char* name) {
    if (name == nullptr) {
        return false;
    }
    as::Manager* mgr = as::g_Manager;
    std::string decl = FunctionDecl(name);
    const char* declStr = decl.c_str();
    return mgr->findFunction(script.get(), declStr, nullptr, false) != nullptr;
}

// 0x7100442520
static void RunFirstFunction(chr::ScriptFunc* func, const char* name, const char* altName,
                             const char* fallback, const as::ScriptHandle& script) {
    // FAKE: Retake keeps main's one not-found block (docs/FAKES.md).
    as::ScriptHandle module = as::Retake(script);
    const char* chosen = name;
    if (!HasFunction(as::ScriptHandle(module.get()), name)) {
        chosen = HasFunction(as::ScriptHandle(module.get()), altName) ? altName : fallback;
    }
    func->set(name, chosen, as::ScriptHandle(script.get()), true, false, nullptr);
}

// 0x7100442770
void Mobj::setMultimapTexture(const std::string& textureName) {
    nn::g3d::ModelObj* g3dModel =
        static_cast<nn::g3d::ModelObj*>(m_ModelLoads.m_Model->getObj()->getG3dModel());
    if (g3dModel == nullptr) {
        return;
    }
    s32 materialCount = g3dModel->GetMaterialCount();
    for (s32 i = 0; i < materialCount; i++) {
        nn::g3d::MaterialObj* material = g3dModel->GetMaterial(i);
        s32 textureCount = material->GetResource()->GetTextureCount();
        for (s32 j = 0; j < textureCount; j++) {
            const char* name = material->GetResource()->GetTextureName(j);
            size_t len = strlen(name);
            for (const char* dot = strchr(name, '.'); dot != nullptr; dot = strchr(dot + 1, '.')) {
                len = static_cast<size_t>(dot - name);
            }
            if (strncmp(&name[len - 3], "_MM", 3) == 0) {
                std::string mapName(fld::g_Manager->m_MapData->m_ModelName);
                std::string objName(Chr::getId());
                std::string prefix = mapName + "_" + objName + "_" + material->GetResource()->GetName() + "_";
                std::stringstream prefixSs;
                for (u8 c : prefix) {
                    if ((c & 0x80) != 0) {
                        prefixSs << std::hex << static_cast<s32>(c);
                    } else {
                        prefixSs << static_cast<char>(c);
                    }
                }
                prefix = prefixSs.str();

                std::stringstream texSs;
                for (u8 c : textureName) {
                    if ((c & 0x80) != 0) {
                        texSs << std::hex << static_cast<s32>(c);
                    } else {
                        texSs << static_cast<char>(c);
                    }
                }
                std::string texStr = texSs.str();
                if (texStr.compare(0, prefix.size(), prefix) == 0) {
                    gfx::TextureLibrary::TextureRef found =
                        gfx::g_Manager->m_TextureLibrary->findTexture(4, texStr, std::string(""));
                    if (found.m_View != nullptr && found.m_Slot.IsValid()) {
                        nn::g3d::TextureRef ref = {found.m_View, found.m_Slot};
                        material->SetTexture(j, ref);
                    }
                }
            }
        }
    }
}

// 0x7100443a18
void Mobj::setMultimapTextureDirect(const std::string& materialName, const std::string& textureName) {
    nn::g3d::ModelObj* g3dModel =
        static_cast<nn::g3d::ModelObj*>(m_ModelLoads.m_Model->getObj()->getG3dModel());
    if (g3dModel == nullptr) {
        return;
    }
    nn::g3d::MaterialObj* material = g3dModel->FindMaterial(materialName.c_str());
    if (material == nullptr) {
        return;
    }
    s32 count = material->GetResource()->GetTextureCount();
    if (count == 0) {
        return;
    }
    for (s32 i = 0; i < count; i++) {
        const char* name = material->GetResource()->GetTextureName(i);
        size_t len = strlen(name);
        const char* dot = strchr(name, '.');
        if (dot != nullptr) {
            const char* next;
            while ((next = strchr(dot + 1, '.')) != nullptr) {
                dot = next;
            }
            len = static_cast<size_t>(dot - name);
        }
        if (strncmp(&name[len - 3], "_MM", 3) == 0 &&
            textureName.compare(textureName.size() - 3, 3, "_MM") == 0) {
            std::stringstream ss;
            for (u8 c : textureName) {
                // FAKE: keep unsigned byte load (ldrb + tbnz #7) instead of sextload (ldrsb + tbz #31 + uxtb).
                s32 ch = c;
                FAKE_VALUE(ch);
                if ((ch & 0x80) == 0) {
                    ss << static_cast<char>(ch);
                } else {
                    ss << std::hex << ch;
                }
            }
            std::string key = ss.str();
            gfx::TextureLibrary::TextureRef found =
                gfx::g_Manager->m_TextureLibrary->findTexture(4, key, std::string(""));
            if (found.m_View != nullptr && found.m_Slot.IsValid()) {
                nn::g3d::TextureRef ref = {found.m_View, found.m_Slot};
                material->SetTexture(i, ref);
            }
        }
    }
}

}  // namespace mobj
}  // namespace fld
}  // namespace wld

// ---- Drafts (0x7100444d60-0x710044fc80): the battle's own file ----
// From 0x7100444d60 the unit holds the battle system (wld::btl::BattleWork and its frame), not
// map objects: its static initialiser (0x710044fc80) builds the global BattleWork. Kept here
// until the unit is split; not built yet.

namespace wld {
namespace btl {

// The battle's work (0x7102555578), which the static initializer constructs, and the pointer
// every battle function reads (reached with adrp+ldr, not the GOT).
static BattleWork s_BattleWork;
extern __attribute__((visibility("hidden"))) BattleWork* g_BattleWork;
BattleWork* g_BattleWork = &s_BattleWork;

using unit::BTLUNIT;

// The battle's UI manager, owned (Initialize creates it, Finalize deletes it).
static ui::Manager* s_UIManager;  // 0x71025b2f60

// The battle's own pools (0x7102557bf0, 0x7102557c18): a 0x68400-byte unit pool with its
// 0x80-byte index table, a 0xa0000-byte part pool with its 0x200-byte index table.
util::FastAllocLite<unit::BTLUNIT, 0> g_UnitPool;
util::FastAllocLite<unit::UNITPARTS, 0> g_PartsPool;

// The time the battle's frame started (0x7102557b40), cleared by the static initializer.
nn::os::Tick unit::g_FrameStartTick(0);

// 0x71004451b8
void Initialize() {
    g_UnitPool.Initialize(0x40, 0x20);
    g_PartsPool.Initialize(0x100, 0x20);
    s_UIManager = new ui::Manager();
    g_BattleWork->m_UIManager = s_UIManager;
    s_UIManager->createUIs();
    BattleCamera* camera = static_cast<BattleCamera*>(mem::g_Manager->Alloc(sizeof(BattleCamera), 0x10, 0));
    std::memset(camera, 0, sizeof(BattleCamera));
    g_BattleWork->m_Camera = camera;
    new (camera) BattleCamera();
    for (s32 i = 0; i < 4; i++) {
        FieldBattleInfo& info = g_BattleWork->m_FieldBattleInfos[i];
        info.m_Unk00 = 0;
        info.m_PartyKind = "UNITKIND_NULL";
        info.m_FirstAttack = 0;
        info.m_SetData = nullptr;
        info.m_BattleSetData.clear();
        info.m_Result = 0;
        info.m_StoredCoin = 0;
        info.m_ArenaMatch = 0;
        info.m_RuleKeepResult = 0;
        info.m_RuleParam = 0;
        info.m_RuleParam2 = 0;
        info.m_StageModelName = "";
        info.m_Unk4B8 = "";
        info.m_Unk4D0 = 0;
    }
    g_BattleWork->m_FieldBattleInfoIndex = 0;
    g_BattleWork->m_ContinueFieldBGM = false;
}

// 0x7100445650
void Update() {
    g_BattleWork->m_ModelSetupCount = 0;
    unit::g_FrameStartTick = nn::os::GetSystemTick();
    if (!g_BattleWork->m_Active) {
        // Only the UI runs while no battle is up.
        g_BattleWork->m_UIManager->update();
        for (auto& ui : g_BattleWork->m_UIManager->m_UIs) {
            if (ui != nullptr && ui->isEntried()) {
                ui->draw();
            }
        }
    } else if (!g_BattleWork->main()) {
        g_BattleWork->m_BattleFlags |= 0x4000000;
    }
}

// FAKE: always_inline; main inlines both calls into BattleWork::main.
static inline __attribute__((always_inline)) void UpdateBattleManagersAndUI(BattleWork* work, bool dispMain) {
    work->m_UnitModelManager->update();
    work->m_MapManager->update();
    work->m_MobjManager->update();
    work->m_ItemManager->update();
    for (effect::Effect& effect : work->m_EffectManager->m_List) {
        effect.checkEnd();
    }
    work->m_UIManager->update();
    if (dispMain) {
        DispMain();
    }
    work->m_UnitModelManager->updateBefore();
    work->m_MapManager->updateBefore();
    work->m_MobjManager->updateBefore();
    work->m_ItemManager->updateBefore();
    auto& effects = work->m_EffectManager->m_List;
    for (effect::Effect& effect : effects) {
        effect.update();
    }
    for (auto it = effects.begin(); it != effects.end();) {
        effect::Effect& effect = *it++;
        if (effect.m_IsEnd) {
            effect.destroy();
        }
    }
    for (auto& ui : work->m_UIManager->m_UIs) {
        if (ui != nullptr && ui->isEntried()) {
            ui->draw();
        }
    }
}

// 0x71004456f4
bool BattleWork::main() {
    if (!m_Running) {
        UpdateBattleManagersAndUI(this, false);
        return true;
    }

    sys::time::g_TimeManager->m_Timers[1].m_Scale = m_GameSpeed;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && (unit->m_UnitFlags & 0x80000000)) {
            unit::BattleUnitDelete(unit, false);
        }
    }

    BtlPadUpdate(&g_BtlPads[0], 0);
    m_Command->seqMain();
    ACWork* ac = m_AC;
    BtlPadUpdate(reinterpret_cast<BtlPad*>(&ac->m_GuardInput), 0);
    BattleActionCommandGuardMain(ac);
    // The action command runs while it has a main function; its display only then.
    if (ac->m_MainFunc != nullptr) {
        if (!(ac->m_MainFunc() & 1)) {
            ac->m_MainFunc = nullptr;
        }
        if (ac->m_DispFunc != nullptr) {
            reinterpret_cast<void (*)(BattleWork*)>(ac->m_DispFunc)(g_BattleWork);
        }
    }

    m_StageWork->main();
    BattleAcHelpMain();
    m_Audience->main();
    BattleBreakSlot_Main();

    UpdateBattleManagersAndUI(this, true);

    return g_BattleWork->m_SeqStage != 4;
}

// 0x7100445acc
void Finalize() {
    s_UIManager->deleteUIs();
    delete s_UIManager;
    s_UIManager = nullptr;
    g_BattleWork->m_UIManager = nullptr;
    if (g_BattleWork->m_Camera != nullptr) {
        delete g_BattleWork->m_Camera;
        g_BattleWork->m_Camera = nullptr;
    }
    g_UnitPool.Finalize();
    g_PartsPool.Finalize();
}

// 0x7100445ddc
template <>
ui::UICaption* ui::Manager::getUI<ui::UICaption>() {
    return DynamicCast<UICaption>(m_UIs[UI_INDEX_CAPTION].get());
}

// 0x7100445c40
void BattleWork::onEnterField() {
    s_UIManager->getUI<ui::UICaption>()->entry();
    for (s32 i = 0; i < 4; i++) {
        FieldBattleInfo& info = m_FieldBattleInfos[i];
        info.m_Unk00 = 0;
        info.m_PartyKind = "UNITKIND_NULL";
        info.m_FirstAttack = 0;
        info.m_SetData = nullptr;
        info.m_BattleSetData.clear();
        info.m_Result = 0;
        info.m_StoredCoin = 0;
        info.m_ArenaMatch = 0;
        info.m_RuleKeepResult = 0;
        info.m_RuleParam = 0;
        info.m_RuleParam2 = 0;
        info.m_StageModelName = "";
        info.m_Unk4B8 = "";
        info.m_Unk4D0 = 0;
    }
    m_FieldBattleInfoIndex = 0;
    pouch::g_PouchData->encount.flags.battleFlag = false;
    pouch::g_PouchData->encount.flags.majinaiCoinUpDisabled = false;
}

// 0x7100445edc
void BattleWork::onExitField() {
    s_UIManager->getUI<ui::UICaption>()->release();
    BattleSetData* set = pouch::g_PouchData->encount.battleInfo.m_SetData;
    if (set == nullptr) {
        return;
    }
    // The badges the partners held go back into the pouch's badge list.
    for (s32 i = 0; i < 8; i++) {
        std::string& item = set->m_StolenItem[i];
        if (item == "ITEM_NULL") {
            continue;
        }
        const fld::item::ItemData* data = fld::item::GetData(item.c_str());
        if (data != nullptr &&
            static_cast<u32>(data->kind - fld::item::ITEM_KIND_BADGE_JUMP) < 6) {
            badgeshop::AddCount(pouch::g_PouchData->badgeShopWork.badgeTableThrow,
                                badgeshop::ItemKey{badgeshop::ITEM_KEY_STRING, item.c_str()}, 1);
            item.assign("ITEM_NULL");
        }
    }
}



// The loops index the tables: with the member address computed each time, the 21 weapons stay a loop.
// The entries of the command work are cleared by functions of their own: each is simplified before it is inlined,
// so its last members are one memset inside the entry, as in main.
static inline void ClearRing(CommandRingItem& p) {
    p.m_Kind = 0;
    p.m_Enable = false;
    p.m_Layout[0] = '\0';
    p.m_Icon = nullptr;
    p.m_Disable = 0;
}

static inline void ClearWeapon(CommandWeapon& p) {
    p.m_Weapon = nullptr;
    p.m_Enable = false;
    p.m_Name[0] = '\0';
    p.m_Icon = nullptr;
    p.m_ItemIndex = 0;
    p.m_ItemId[0] = '\0';
    p.m_Disable = 0;
}

static inline void ClearOperation(CommandOperation& p) {
    p.m_Kind = 0;
    p.m_Enable = false;
    p.m_Disable = 0;
    p.m_Name[0] = '\0';
    p.m_Icon = nullptr;
    p.m_Help = nullptr;
    p.m_Cost = 0;
}

static inline void ClearChangeParty(CommandParty& p) {
    p.m_Kind.assign("UNITKIND_NULL");
    p.m_Enable = false;
    p.m_Name = nullptr;
    p.m_Icon = nullptr;
    p.m_Help = nullptr;
    p.m_Cost = 0;
    p.m_Count = 0;
}

static inline void ClearMultiItem(CommandMultiItem& p) {
    p.m_Enable = false;
    p.m_Name[0] = '\0';
    p.m_Help = nullptr;
    p.m_Icon = nullptr;
    p.m_Kind = 0;
    p.m_Cost = 0;
    p.m_Disable = 0;
}

static inline void ClearMonosiri(CommandMonosiri& p) {
    p.m_Enable = false;
    p.m_Disable = 0;
    p.m_Name[0] = '\0';
    p.m_Id = 0;
    p.m_Help = nullptr;
    p.m_Icon = nullptr;
}

static inline void ClearLvupObject(CommandWork::LvupObject& p) {
    p.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
    p.m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    p.m_Work20 = 0;
    p.m_Work28 = 0;
    p.m_Work30 = 0;
    p.m_ParamDisp = 0;
    p.m_Work3C = 0;
    p.m_Work40 = 0;
    p.m_Work44 = false;
}

inline void CommandWork::reset() {
    m_State = 0;
    m_Flags = 0;
    for (s32 i = 0; i < 6; i++) {
        ClearRing(m_Ring[i]);
    }
    for (s32 i = 0; i < 21; i++) {
        ClearWeapon(m_Weapons[i]);
    }
    for (s32 i = 0; i < 7; i++) {
        ClearOperation(m_Operations[i]);
    }
    for (s32 i = 0; i < 8; i++) {
        ClearChangeParty(m_ChangeParty[i]);
    }
    for (s32 i = 0; i < 3; i++) {
        ClearMultiItem(m_MultiItems[i]);
    }
    for (s32 i = 0; i < 20; i++) {
        ClearMonosiri(m_MonosiriList[i]);
    }
    m_MarioActClass = {};
    m_PartyActClass = {};
    m_JumpCursor = {};
    m_HammerCursor = {};
    m_PartyTechCursor = {};
    m_SuperActionCursor = {};
    m_MarioOperation = {};
    m_PartyOperation = {};
    m_ChangePartyCursor = {};
    m_ItemCursor = {};
    m_MultiItemCursor = {};
    m_MultiItemMsgCursor = {};
    m_SpecialCursor = {};
    m_ActKind = 0;
    m_PrevActKind = 0;
    m_OperationKind = 0;
    m_ChangePartyKind.assign("UNITKIND_NULL");
    m_MultiItemKind = 0;
    m_EventEnded = false;
    m_RestoreCursor = 0;
    m_EventStarted = 0;
    m_RingTurning = false;
    m_RingWork = 0.0f;
    m_RingFlag = false;
    m_CmdError = 0;
    m_Event.reset();
    std::memset(pad_1dc8, 0, sizeof(pad_1dc8));
    m_EndStep = 0;
    m_EndTimer = 0.0f;
    m_TotalStarPoint = 0;
    m_ResultStarPoint = 0;
    m_ResultBonus = 0;
    m_IsLevelUp = false;
    m_LvupStatusCursor = 0;
    m_LvupStatusSelect = 0;
    m_LvupStatusNum = 0;
    m_LvupWork1DF4 = 0;
    m_LvupWork1DF8 = 0;
    m_LvupConfirmCursor = 0;
    m_LvupConfirmSelect = 0;
    m_LvupConfirmNum = 0;
    m_LvupDispFlags = 0;
    m_LvupEventContext.reset();
    for (s32 i = 0; i < 3; i++) {
        ClearLvupObject(m_LvupObjects[i]);
    }
    m_WinRankWork = 0;
    m_WinRankEventContext.reset();
    m_RoomtoneSe.Invalidate();
}

// FAKE: out of line (docs/FAKES.md). Main emits the four handles' vtables and deleting destructors in this
// unit (0x710044e764-0x710044f604), so it reaches them directly and the others through the GOT.
mobj::MobjHandle::~MobjHandle() {}
item::ItemHandle::~ItemHandle() {}
unit::ModelHandle::~ModelHandle() {}
effect::EffectHandle::~EffectHandle() {}

// The battle's stage, and the map in front of it.
static inline void EntryMainMap(map::Manager* manager, const char* model) {
    map::Map* map = new map::Map(manager, manager->m_Group);
    map->init("main", model, false);
    manager->m_ChrList.push_back(*map);
    manager->m_Main = map;
}
static inline void EntrySubMap(map::Manager* manager, const char* model) {
    map::Map* map = new map::Map(manager, manager->m_Group);
    map->init("sub", model, true);
    manager->m_ChrList.push_back(*map);
    manager->m_Sub = map;
}

void BattleSetUnitPtr(BattleWork* work, s32 id, unit::BTLUNIT* unit);

// Whether the battle stage has render parameters of its own for the set's background event.
static inline bool HasStageParam(FieldBattleInfo* info) {
    const char* bgEvent = *reinterpret_cast<const char* const*>(
        reinterpret_cast<const u8*>(info->m_SetData->m_BgSetAttack) + 0x20);
    if (bgEvent == nullptr || bgEvent[0] == '\0') {
        return false;
    }
    static const char* const s_StagePrefixes[4] = {"bti_01", "bti_02", "bti_03", "bti_04"};
    char buf[256];
    std::sprintf(buf, "%s_%s", s_StagePrefixes[pouch::g_PouchData->batStageSet], bgEvent);
    std::string name(buf);
    return scene::g_StartupData->hasProperty(0, name.c_str(), name.size());
}

// Puts a new stage work in its starting state: every object cleared, no scripts, attacks or
// weapons, the nozzles and the fog reset (main inlines it right after the work's construction).
static inline void ResetStageWork(StageWork* work) {
    for (s32 i = 0; i < STAGE_OBJECT_MAX; i++) {
        work->m_Objects[i].clear();
    }
    work->m_ResetWords[0] = 0;
    work->m_ResetWords[1] = 0;
    work->m_ResetWords[2] = 0;
    work->m_FogCount = 0;
    work->m_BRotation = fld::item::SetupZeroPos();
    work->m_LastBRotation = fld::item::SetupZeroPos();
    work->m_Flags = 0;
    for (s32 i = 0; i < STAGE_EVENT_MAX; i++) {
        work->m_Events[i].reset();
    }
    data::ClearWeaponFields(&work->m_WeaponData[0]);
    data::ClearWeaponFields(&work->m_WeaponData[1]);
    work->m_AttackData = nullptr;
    work->m_FallData = nullptr;
    work->m_Weapons[0] = nullptr;
    work->m_Weapons[1] = nullptr;
    work->m_NozzleDir[0] = 0;
    work->m_NozzleDir[1] = 0;
    work->m_NozzleTurn[0] = 0;
    work->m_NozzleTurn[1] = 0;
    work->m_NozzleTurnEvent[0].reset();
    work->m_NozzleTurnEvent[1].reset();
    work->m_NozzleType = 0;
    work->m_NozzleWorkKind = 0;
    // The nozzles' work event.
    work->m_NozzleTurnEvent[2].reset();
    work->m_NozzleTurnStarted = false;
    work->m_NozzleWorkStarted = false;
    work->m_NozzleBonusRate = 0;
    work->m_FogType = 0;
    work->m_FogTurnCountP = 0;
    work->m_FogTurnCountE = 0;
    work->m_CloseWallEvent.reset();
    work->m_FallFrameEvent.reset();
    work->m_ObjectFallEvent.reset();
    work->m_ObjectFallWaitsEnemy = false;
    work->m_MobjShakeWaitsEnemy = false;
    work->m_FogWaitsEnemy = false;
    work->m_NozzleWaitsEnemy = false;
    work->m_SpeakerEvent.reset();
}
// FAKE: in seq_phase.cpp, so that they are calls until the link (docs/FAKES.md).
__attribute__((visibility("hidden"))) void ClearACResult(ACWork* ac);
__attribute__((visibility("hidden"))) void ClearACTargets(ACWork* ac);

// Parts of the action command work's reset, each in a function of its own: its memset is made first and stays in
// its place.
static inline void ClearACMove(ACWork* ac) {
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x8a0) = 0;
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x8a8) = 0;
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x8b0) = 0;
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x8b8) = 0;
}

static inline void ClearAcrobat(ACWork* ac) {
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x4a40) = 0;
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x4a48) = 0;
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x4a50) = 0;
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x4a58) = 0;
    ac->m_AcrobatActive = false;
}

// The camera's first mode, by who strikes first.
static inline void SetInitMode(BattleCamera* cam, s32 firstAttack) {
    if (static_cast<u32>(firstAttack) > 9) {
        return;
    }
    switch (firstAttack) {
    case 0:
        cam->m_Mode = 17;
        return;
    case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8:
        cam->m_Mode = 18;
        return;
    case 9:
        cam->m_Mode = 19;
        return;
    }
}

// 0x7100446024
void BattleWork::init(FieldBattleInfo* info) {
    m_Active = false;
    m_Running = false;
    m_Turn = 0;
    *reinterpret_cast<u32*>(pad_8) = 0;
    m_SeqStage = 0;
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < 3; i++) {
        // FAKE: the two fields before m_Defeated as one word (docs/FAKES.md).
        *reinterpret_cast<u64*>(&m_Alliances[i]) = 0;
        m_Alliances[i].m_Defeated = false;
    }
    std::memset(m_Units, 0, sizeof(m_Units) + sizeof(m_UnitOrder) + sizeof(m_PhaseEventTable) +
                              sizeof(m_AttackUnitId) + sizeof(m_LectureUnitId) +
                              sizeof(m_BattleFlags) + sizeof(m_BattleFlags2) + sizeof(m_SeqWaitTimer) +
                              sizeof(m_StoredExp) + sizeof(m_ShownExp) + sizeof(m_ExpCountTime) +
                              sizeof(m_SeqInit) + sizeof(m_SeqFirstAct) + sizeof(m_SeqTurn) +
                              sizeof(m_Phase) + sizeof(m_SeqMove) + sizeof(m_SeqAct) +
                              sizeof(m_SeqEnd));
    m_BattleFlags = 0;
    m_FieldBattleInfo = nullptr;
    *reinterpret_cast<u32*>(&m_StatusWindowEpilogue) = 0;
    m_StatusWindowAPRecovery = false;
    // FAKE: the word before m_PartyKeep by its offset (docs/FAKES.md).
    *reinterpret_cast<u32*>(reinterpret_cast<u8*>(this) + offsetof(BattleWork, m_PartyKeep) - sizeof(u32)) = 0;
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < PARTY_KEEP_MAX; i++) {
        // The disable turns are kept.
        std::memset(&m_PartyKeep[i], 0, offsetof(BattlePartyKeep, m_SkillDisableTurn));
    }
    std::memset(m_MonosiriFlags, 0,
                offsetof(BattleWork, m_StatusChangeText) - offsetof(BattleWork, m_MonosiriFlags));
    m_StatusChangeText[0] = '\0';
    m_StatusChangeMsgMask = 0;
    m_PinchSoundTimer = 0.0f;
    m_MajinaiDone = 0;
    m_NanikaLuckTimer = 0.0f;
    std::memset(pad_2464, 0, sizeof(pad_2464));
    m_MarioJumpDisableTurn = 0;
    m_MarioHammerDisableTurn = 0;
    m_MarioItemDisableTurn = 0;
    m_MarioJumpDisableDisp = 0;
    m_MarioHammerDisableDisp = 0;
    *reinterpret_cast<u32*>(pad_24b8) = 0;
    m_NanikaLuckEvent.reset();
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < 4; i++) {
        m_ReserveItems[i].assign("ITEM_NULL");
    }
    m_FirstActSe.Invalidate();
    m_SacFrankliACResult = 0;
    m_LectureFlags = 0;
    std::memset(pad_2550, 0, sizeof(pad_2550));
    m_ACMasterSelectAction = 0;
    m_ACMasterMode = 0;
    m_GameSpeed = 1.0f;
    m_Command = nullptr;
    m_Audience = nullptr;
    m_StageData = nullptr;
    m_StageWork = nullptr;
    m_AC = nullptr;
    m_UnitModelManager = nullptr;
    m_MobjManager = nullptr;
    m_ItemManager = nullptr;
    m_MapManager = nullptr;
    m_EffectManager = nullptr;

    std::memset(&g_WeaponTargetWork, 0, sizeof(g_WeaponTargetWork));

    m_MapManager = map::g_Manager = new map::Manager(this);
    m_MobjManager = mobj::g_Manager = new mobj::Manager(this);
    m_ItemManager = item::g_Manager = new item::Manager(this);
    m_UnitModelManager = unit::g_ModelManager = new unit::ModelManager(this);
    m_EffectManager = effect::g_Manager = new effect::Manager(this);

    m_UIManager->entry();

    CommandWork* command = static_cast<CommandWork*>(::operator new(sizeof(CommandWork)));
    // FAKE: taken before the memset, as main has the address there (docs/FAKES.md).
    as::Context** event = &command->m_Event.m_Ptr;
    std::memset(command, 0, sizeof(CommandWork));
    *event = nullptr;
    new (command) CommandWork();
    m_Command = command;
    m_Command->reset();

    StageData* stageData = static_cast<StageData*>(::operator new(sizeof(StageData)));
    std::memset(stageData, 0, sizeof(StageData));
    m_StageData = stageData;
    stageData->m_Flags = 0;
    stageData->m_Size = fld::item::SetupZeroPos();
    stageData->m_AudienceArea = fld::item::SetupZeroPos();

    StageWork* stageWork = new StageWork();
    m_StageWork = stageWork;
    ResetStageWork(m_StageWork);

    AudienceWork* audience = new AudienceWork();
    m_Audience = audience;
    m_Audience->clear();

    ACWork* ac = new ACWork();
    m_AC = ac;
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x44) = 0;
    ClearACMove(ac);
    *reinterpret_cast<u32*>(reinterpret_cast<u8*>(ac) + 0x10) = 0;
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x00) = 0;
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x08) = 0;
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x20) = 0;
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x28) = 0;
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x30) = 0;
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x38) = 0;
    ClearACResult(ac);
    *reinterpret_cast<math::Vec3*>(reinterpret_cast<u8*>(ac) + 0x8c0) = fld::item::SetupZeroPos();
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x8d0) = 0;
    *reinterpret_cast<u32*>(reinterpret_cast<u8*>(ac) + 0x8d8) = 0;
    *reinterpret_cast<u64*>(reinterpret_cast<u8*>(ac) + 0x8e0) = 0;
    ClearACTargets(ac);
    *reinterpret_cast<u32*>(reinterpret_cast<u8*>(ac) + 0x4c) = 0;
    *reinterpret_cast<u32*>(reinterpret_cast<u8*>(ac) + 0xaf4) = 0;
    *reinterpret_cast<u16*>(reinterpret_cast<u8*>(ac) + 0xaf8) = 0;
    ClearAcrobat(ac);
    std::memset(reinterpret_cast<u8*>(ac) + 0x4a7c, 0, 0x10);
    ac->m_Effects[0].reset();
    ac->m_Effects[1].reset();
    ac->m_MarioGuardTime = 0.0f;
    ac->m_MarioCounterTime = 0.0f;
    ac->m_MarioGuardMashTime = 0.0f;
    ac->m_MarioCounterMashTime = 0.0f;

    m_FirstActSe.Invalidate();
    m_LectureUnitId = -1;
    m_FieldBattleInfo = info;
    std::memset(g_BtlPads, 0, sizeof(g_BtlPads));

    const data::ParamData* param = static_cast<const data::ParamData*>(
        data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum");
    while (param->m_Name == nullptr || std::strcmp(param->m_Name, "BTLPAD_INPUT_LEVEL_STICK") != 0) {
        param++;
    }
    g_BtlPadStickThreshold = static_cast<s32>(param->m_Value);

    g_ACHelpDisp.m_Message = nullptr;
    g_ACHelpDisp.m_State = 0;
    g_ACHelpDisp.m_Speed = 0.0f;
    g_ACHelpDisp.m_ClosingApplied = true;
    g_ACHelpDisp.m_Closing = true;
    g_ACHelpOpen = false;

    BattleWork* work = g_BattleWork;
    ACWork* guardAc = work->m_AC;
    guardAc->m_GuardInputCount = 0;
    guardAc->m_GuardInputTime = 0;
    std::memset(&guardAc->m_GuardInput, 0, sizeof(guardAc->m_GuardInput));
    guardAc->m_MainFunc = nullptr;
    guardAc->m_ResultFunc = nullptr;
    guardAc->m_DispFunc = nullptr;
    guardAc->m_StopFunc = nullptr;
    guardAc->m_ResultAC = 0;
    guardAc->m_ResultACDefence = 0;

    for (s32 i = 0; i < UNIT_MAX; i++) {
        work->m_AfterReactions[i].m_UnitId = -1;
        work->m_AfterReactions[i].m_DataIndex = 0;
    }
    BattleWork* msgWork = g_BattleWork;
    msgWork->m_StatusChangeMsgMask = 0;
    std::memset(msgWork->m_StatusChangeMsgs, 0, sizeof(msgWork->m_StatusChangeMsgs) + 1);
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < STATUS_CHANGE_MSG_MAX; i++) {
        msgWork->m_StatusChangeMsgs[i].m_Type = -1;
    }

    BattleCamera* cam = msgWork->m_Camera;
    new (cam) BattleCamera();
    cam->m_Flags = 0;
    ui::g_DispScale = 0.1f;
    SetInitMode(cam, g_BattleWork->m_FieldBattleInfo->m_FirstAttack);
    cam->m_ModeStep = 0;
    cam->m_PriLimit = 0;
    cam->m_Zoom = 0.0f;
    cam->m_MoveSpeedLv = 1;
    cam->m_ZoomSpeedLv = 1;
    cam->m_DefaultAt[0] = 0.0f;
    cam->m_DefaultAt[1] = 60.0f;
    cam->m_DefaultAt[2] = -32.0f;
    cam->m_DefaultPos[0] = 0.0f;
    cam->m_DefaultPos[1] = 109.0f;
    cam->m_DefaultPos[2] = 717.0f;
    cam->m_PosOffset = math::Vec3(0.0f, 0.0f, 0.0f);
    g_BattleWork->m_BattleFlags2 |= 4;

    EntryMainMap(m_MapManager, info->m_StageModelName.c_str());
    const char* subModel = info->m_Unk4B8.c_str();
    if (subModel[0] != '/') {
        EntrySubMap(m_MapManager, subModel);
    }

    m_MapManager->entryStageMobjs(info->m_SetData->m_BgSetAttack);

    if (!HasStageParam(info)) {
        g_BattleWork->m_BattleFlags2 |= BATTLE_FLAG2_NO_GFX_SUB_PARAM;
    }

    for (s32 i = 0; i < UNIT_MAX; i++) {
        BattleSetUnitPtr(g_BattleWork, i, nullptr);
    }
    m_Active = true;
}

// 0x71004495d4
// FAKE: noinline: main calls it.
// The reserved slots between m_Event and m_Members (0x20 to 0x450, 19 entries of 0x38 bytes that
// main zeroes field by field) have no members in audience.h yet (header queue).
__attribute__((noinline)) void AudienceWork::clear() {
    m_BaseFlags = 0;
    m_Event.reset();
    m_Spare = 0;
    for (s32 i = 0; i < AUDIENCE_KIND_NUM; i++) {
        AudienceKindParam& param = m_KindParams[i];
        param.m_Flags = 0;
        param.m_Model = nullptr;
        param.m_Items = nullptr;
        param.m_ItemOffsetX = 0.0f;
        param.m_ItemOffsetY = 0.0f;
        param.m_SpWeight = 0.0f;
        param.m_Anims = nullptr;
        param.m_KindData = nullptr;
    }

    for (s32 i = 0; i < AUDIENCE_MAX + AUDIENCE_GUEST_MAX; i++) {
        m_Members[i].clear();
    }

    for (s32 i = 0; i < AUDIENCE_ITEM_MAX; i++) {
        AudienceItem& item = m_Items[i];
        item.m_Flags = 0;
        item.m_Seq = 0;
        item.m_Count = 0.0f;
        item.m_MemberNo = 0;
        item.m_ItemNo = nullptr;
        item.m_Position = fld::item::SetupZeroPos();
        item.m_Scale = 0.0f;
        item.m_RotateZ = 0.0f;
        item.m_Velocity = fld::item::SetupZeroPos();
        item.m_Target = fld::item::SetupZeroPos();
        item.m_TargetUnit = -1;
        item.m_TargetPart = 0;
        item.m_Model.reset();
        item.m_Shadow.reset();
        item.m_Effect.reset();
        item.m_Force = false;
        item.m_Sound.Invalidate();
    }

    m_Sound = nullptr;
    m_ApInfoReport.m_Weapon = nullptr;
    m_ApInfoReport.m_AcSuccessRate = 0.0f;
    m_ApInfoReport.m_AcrobatRate = 0.0f;
    m_ApInfoReport.m_AcSuccessBonus = 0.0f;
    m_ApInfoReport.m_AcrobatBonus = 0.0f;
    m_ApInfoReport.m_AcSuccessWork = 0;
    m_ApInfoReport.m_BingoRate = 0;
    m_ApInfoReport.m_Count = 0;
    m_BaseNum = 0.0f;
    m_TargetNum = 0.0f;
    m_TargetExtraNum = 0.0f;
    m_Num = 0;
    m_RightNum = 0;
    m_LeftNum = 0;
    m_Max = 0;
    for (s32 i = 0; i < 14; i++) {
        m_EntryKindRates[i] = 0;
    }
    m_UpDownPP = 0;
    m_CheerPP = 0;
    m_UpDownPPTotal = 0;
    m_LastApInfoReport.m_Weapon = nullptr;
    m_LastApInfoReport.m_AcSuccessRate = 0.0f;
    m_LastApInfoReport.m_AcrobatRate = 0.0f;
    m_LastApInfoReport.m_AcSuccessBonus = 0.0f;
    m_LastApInfoReport.m_AcrobatBonus = 0.0f;
    m_LastApInfoReport.m_AcSuccessWork = 0;
    m_LastApInfoReport.m_BingoRate = 0;
    m_LastApInfoReport.m_Count = 0;
    m_PleasedStreak = 0;
    m_DispleasedStreak = 0;
    m_ActReactionNum = 0;
    m_ActReactionWork = 0;
    m_MonsterPhaseCount = 0;
    m_PhaseReactionStep = 0;
    m_PresentItem = "ITEM_NULL";
    m_PresentResult = 0;
    m_PresentTargetId = 0;
    m_ItemThrowCount = 0;
    m_ItemThrowMax = 0;
    m_PresentHitCount = 0;
    // The weapon's words are cleared in another unit's function, inlined after the link: the
    // call keeps the stage rates and the attack fields out of the weapon's zero runs (main
    // stores them after the weapon's two memsets).
    data::ClearWeaponFields(&m_PresentWeapon);
    m_AttackAudienceNo = 0;
    m_AttackAudienceX = 0.0f;
    m_AttackAudienceY = 0.0f;
    m_AttackAudienceZ = 0.0f;
    for (s32 i = 0; i < AUDIENCE_EVENT_MAX; i++) {
        m_EventKinds[i] = 0;
        m_EventParams[i] = 0;
    }
    m_EventNum = 0;
    for (s32 i = 0; i < AUDIENCE_TURN_EVENT_NUM; i++) {
        m_TurnEventRates[i] = 0;
    }
    m_JoyEndingCount = 0;
    m_LevelUpFever = false;
    m_AttackedNum = 0;
    m_AttackedPosition = fld::item::SetupZeroPos();
    m_LoopSound.clear();
    m_FrameCount = 0;
}

// 0x7100449e14
void BattleWork::start() {
    static const s32 s_Reel0Cards[8] = {0, 1, 2, 1, 2, 0, 3, 4};
    static const s32 s_Reel1Cards[8] = {3, 1, 0, 1, 4, 2, 0, 2};
    static const s32 s_Reel2Cards[5] = {0, 1, 2, 3, 4};

    BattleSetData* setData = g_BattleWork->m_FieldBattleInfo->m_SetData;
    g_BattleWork->m_SeqStage = 0;
    g_BattleWork->m_SeqInit = 0x1000000;
    CommandWork* command = m_Command;
    command->m_Flags = 0;
    for (CommandCursor* cursor :
         {&command->m_MarioActClass, &command->m_PartyActClass, &command->m_JumpCursor, &command->m_HammerCursor,
          &command->m_PartyTechCursor, &command->m_SuperActionCursor, &command->m_MarioOperation,
          &command->m_PartyOperation}) {
        cursor->m_Top = 0;
        cursor->m_Index = 0;
    }
    g_BattleWork->m_Turn = 0;
    for (s32 i = 0; i < 4; i++) {
        g_BattleWork->m_ReserveItems[i].assign("ITEM_NULL");
    }
    m_BattleFlags = 0;

    if (setData->m_Flags & 0x40000000) {
        g_BattleWork->m_BattleFlags |= BATTLE_FLAG_AC_MASTER;
        // The pouch is saved as it was and the copy in use is refilled; the badge lists are
        // cleared through the pointer read for the save.
        pouch::PouchData* saved = pouch::g_PouchData;
        pouch::g_PushedPouch = *saved;

        pouch::PouchData* pouch = pouch::g_PouchData;
        s16 prevHp = pouch->hp;
        pouch->hp = pouch->maxHp;
        if (prevHp >= 1 && pouch->maxHp <= 0) {
            if (!pouch->gameoverNoCheck) {
                if (fld::player::g_Manager != nullptr && fld::player::GetMario() != nullptr) {
                    pouch->gameoverIsLeft = fld::player::GetMario()->m_Direction.isLeft();
                } else {
                    pouch->gameoverIsLeft = false;
                }
            } else {
                pouch->gameoverIsLeft = false;
            }
        }

        pouch = pouch::g_PouchData;
        for (s32 i = 0; i < 8; i++) {
            pouch->party[i].hp = pouch->party[i].maxHp;
        }
        pouch->fp = pouch->maxFp;
        pouch->ap = pouch->maxAp;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            saved->haveBadges[i].assign("ITEM_NULL");
        }
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            saved->equipBadges[i].assign("ITEM_NULL");
        }
    }

    for (s32 i = 0; i < PARTY_KEEP_MAX; i++) {
        BattlePartyKeep& keep = g_BattleWork->m_PartyKeep[i];
        std::memset(&keep.m_Status, 0, sizeof(keep.m_Status));
        keep.m_StatusFlags = 0;
        keep.m_StatusMg = 1.0f;
        keep.m_SkillDisableTurn = 0;
        keep.m_ItemDisableTurn = 0;
    }

    m_StageData->init();
    m_Audience->init();
    BattleBreakSlot_Init(&g_BreakSlotWork);

    g_BreakSlotWork.m_Phase = 0;
    for (s32 i = 0; i < BREAKSLOT_REEL_NUM; i++) {
        g_BreakSlotWork.m_Reels[i].m_Kind = i;
        g_BreakSlotWork.m_Reels[i].m_State = 0;
    }

    BreakSlotReel& reel0 = g_BreakSlotWork.m_Reels[0];
    reel0.m_CardNum = 8;
    reel0.m_Cards = static_cast<s32*>(g_BattleAllocator.Allocate(sizeof(s_Reel0Cards), 0x20));
    std::memcpy(reel0.m_Cards, s_Reel0Cards, reel0.m_CardNum * sizeof(s32));

    BreakSlotReel& reel1 = g_BreakSlotWork.m_Reels[1];
    reel1.m_CardNum = 8;
    reel1.m_Cards = static_cast<s32*>(g_BattleAllocator.Allocate(sizeof(s_Reel1Cards), 0x20));
    std::memcpy(reel1.m_Cards, s_Reel1Cards, reel1.m_CardNum * sizeof(s32));

    BreakSlotReel& reel2 = g_BreakSlotWork.m_Reels[2];
    reel2.m_CardNum = 5;
    reel2.m_Cards = static_cast<s32*>(g_BattleAllocator.Allocate(sizeof(s_Reel2Cards), 0x20));
    std::memcpy(reel2.m_Cards, s_Reel2Cards, reel2.m_CardNum * sizeof(s32));

    // On Mario's side the status bar starts opening and closing again, and opens (or closes, for
    // the Action Command lesson) for the battle.
    // FAKE: `__builtin_constant_p(side)` is always false; it keeps the second test of `side`
    // (docs/FAKES.md).
    u32 side = pouch::g_PouchData->side;
    if (side == pouch::SIDE_MARIO || __builtin_constant_p(side)) {
        u16 flags = ::ui::hud::g_StatusWork.flags;
        if (flags & ::ui::hud::STATUS_OPENED) {
            flags = (flags & 0xfde0) | (::ui::hud::STATUS_OPENING | ::ui::hud::STATUS_OPEN_PENDING);
            ::ui::hud::g_StatusWork.flags = flags;
        } else if (flags & ::ui::hud::STATUS_OPENING) {
            flags = (flags & 0xfdf0) | (::ui::hud::STATUS_OPENING | ::ui::hud::STATUS_OPEN_PENDING);
            ::ui::hud::g_StatusWork.flags = flags;
        }
        if (flags & ::ui::hud::STATUS_CLOSED) {
            ::ui::hud::g_StatusWork.flags =
                (flags & 0xffd0) | (::ui::hud::STATUS_CLOSING | ::ui::hud::STATUS_CLOSE_PENDING);
        } else if (flags & ::ui::hud::STATUS_CLOSING) {
            ::ui::hud::g_StatusWork.flags =
                (flags & 0xfff0) | (::ui::hud::STATUS_CLOSING | ::ui::hud::STATUS_CLOSE_PENDING);
        }
    }
    if (side == pouch::SIDE_MARIO) {
        bool lesson = g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER;
        u16 set = lesson ? ::ui::hud::STATUS_CLOSING | ::ui::hud::STATUS_CLOSE_PENDING
                         : ::ui::hud::STATUS_OPENING | ::ui::hud::STATUS_OPEN_PENDING;
        u16 mask = lesson ? 0xfff0 : 0xfdf0;
        // FAKE: both values pass an empty asm, the mask's volatile, so that the flags stored above are
        // stored and read again (docs/FAKES.md).
        FAKE_VALUE(set);
        FAKE_VALUE_VOLATILE(mask);
        ::ui::hud::g_StatusWork.flags = (::ui::hud::g_StatusWork.flags & mask) | set;
    }

    m_Running = true;
}

void BattleWork::freeWork() {
    if (CommandWork* command = m_Command) {
        command->~CommandWork();
        mem::g_Manager->Free(command);
        m_Command = nullptr;
    }
    if (m_StageData != nullptr) {
        mem::g_Manager->Free(m_StageData);
        m_StageData = nullptr;
    }
    if (m_StageWork != nullptr) {
        mem::g_Manager->Free(m_StageWork);
        m_StageWork = nullptr;
    }
    if (m_Audience != nullptr) {
        mem::g_Manager->Free(m_Audience);
        m_Audience = nullptr;
    }
    if (m_AC != nullptr) {
        mem::g_Manager->Free(m_AC);
        m_AC = nullptr;
    }

    unit::ModelManager* unitModelMgr = unit::g_ModelManager;
    while (!unitModelMgr->m_ChrList.empty()) {
        unitModelMgr->remove(&unitModelMgr->m_ChrList.front());
    }
    delete unit::g_ModelManager;
    unit::g_ModelManager = nullptr;
    m_UnitModelManager = nullptr;

    map::Manager* mapMgr = map::g_Manager;
    while (!mapMgr->m_ChrList.empty()) {
        mapMgr->remove(&mapMgr->m_ChrList.front());
    }
    mapMgr->m_Main = nullptr;
    mapMgr->m_Sub = nullptr;
    delete map::g_Manager;
    map::g_Manager = nullptr;
    m_MapManager = nullptr;

    mobj::Manager* mobjMgr = mobj::g_Manager;
    while (!mobjMgr->m_ChrList.empty()) {
        mobjMgr->remove(&mobjMgr->m_ChrList.front());
    }
    delete mobj::g_Manager;
    mobj::g_Manager = nullptr;
    m_MobjManager = nullptr;

    item::Manager* itemMgr = item::g_Manager;
    while (!itemMgr->m_ChrList.empty()) {
        itemMgr->remove(&itemMgr->m_ChrList.front());
    }
    delete item::g_Manager;
    item::g_Manager = nullptr;
    m_ItemManager = nullptr;

    effect::Manager* effMgr = effect::g_Manager;
    while (effMgr->m_List.begin() != effMgr->m_List.end()) {
        effect::Effect& eff = effMgr->m_List.front();
        effMgr->m_List.pop_front();
        eff.~Effect();
        effMgr->m_Alloc.Free(&eff);
    }
    delete effect::g_Manager;
    effect::g_Manager = nullptr;
    m_EffectManager = nullptr;

    s_UIManager->release();

    msg::pm2::CloseBattleMessages();

    if (g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) {
        g_BattleWork->m_BattleFlags &= ~BATTLE_FLAG_AC_MASTER;
        g_BattleWork->m_ACMasterMode = 0;

        // The battle being fought stays: only the pouch around it is put back.
        struct EncountBackup {
            pouch::EncountEntry entry;
            FieldBattleInfo battleInfo;
            pouch::EncountFlags flags;
        };
        pouch::PouchData* pouch = pouch::g_PouchData;
        EncountBackup backup = {pouch->encount.entry, pouch->encount.battleInfo, pouch->encount.flags};
        *pouch::g_PouchData = pouch::g_PushedPouch;
        pouch = pouch::g_PouchData;
        pouch->encount.entry = backup.entry;
        pouch->encount.battleInfo = backup.battleInfo;
        pouch->encount.flags = backup.flags;
    }
}

// 0x710044a508
void BattleWork::end() {
    if (!m_Active) {
        s_UIManager->release();
        return;
    }

    sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Scale = 1.0f;

    for (s32 i = 0; i < UNIT_MAX; i++) {
        if (m_Units[i] != nullptr) {
            unit::BattleUnitDelete(m_Units[i], true);
        }
    }

    pouch::PouchData* pouch = pouch::g_PouchData;
    if (!(pouch->encount.entry.flag & 2) && !pouch->encount.flags.majinaiCoinUpDisabled) {
        BattleSetData* setData = pouch->encount.battleInfo.m_SetData;
        bool hasItem = false;
        for (s32 i = 0; i < 8; i++) {
            if (setData->m_StolenItem[i] != "ITEM_NULL") {
                hasItem = true;
            }
        }
        if (g_BattleWork->m_FieldBattleInfo->m_Result == 1 && !hasItem) {
            m_FieldBattleInfos[m_FieldBattleInfoIndex] = *m_FieldBattleInfo;
            m_FieldBattleInfos[m_FieldBattleInfoIndex].m_BattleSetData =
                *m_FieldBattleInfo->m_SetData;
            m_FieldBattleInfoIndex++;
        }
    }

    as::g_Manager->stopScript(g_StageScript.getAs<res::ResScript>()->getScript(), true);
    m_StageWork->end();
    m_Audience->end();
    BattleBreakSlot_End();
    unit::StopSubScript();
    unit::StopItemScript();
    data::StopAutoScript();

    freeWork();
    m_Active = false;
    m_Running = false;
}

static data::ENTRYUNIT s_MarioEntryUnit = {"マリオ", 0, 0x4000002, math::Vec3(-100.0f, 0.0f, -5.0f)};  // 0x7102557b50
static data::ENTRYUNIT s_SystemEntryUnit = {"システム", 0, 0x4000002, math::Vec3(0.0f, 0.0f, 0.0f)};  // 0x7102557b90
// The partners' entries (0x7100ee25f0): main reaches them through the GOT, so another unit
// defines them (not written yet; data/lto_symbols.txt gives a stand-in).
extern data::ENTRYUNIT g_PartyEntryUnits[PARTY_KEEP_MAX];

// 0x710044b284
bool UnitSetup() {
    std::string partyKind;
    BattleWork* wp = g_BattleWork;
    FieldBattleInfo* info = wp->m_FieldBattleInfo;
    BattleSetData* setData = info->m_SetData;
    const BattleSetGroup* group = setData->m_Group;
    pouch::PouchData* pouch = pouch::g_PouchData;

    wp->m_Alliances[0].m_LossCondition = BATTLE_LOSS_LEADERS;
    wp->m_Alliances[0].m_FaceDirection = 1;
    wp->m_Alliances[1].m_LossCondition = BATTLE_LOSS_ALL_UNITS;
    wp->m_Alliances[1].m_FaceDirection = -1;
    wp->m_Alliances[2].m_LossCondition = 0;
    wp->m_Alliances[2].m_FaceDirection = 1;

    wp->m_Alliances[0].m_Defeated = false;
    wp->m_Alliances[1].m_Defeated = false;
    wp->m_Alliances[2].m_Defeated = false;

    BTLUNIT* sysUnit = unit::BattleUnitEntry(&s_SystemEntryUnit);
    sysUnit->equipItems(3, nullptr, false);

    BTLUNIT* mario = unit::BattleUnitEntry(&s_MarioEntryUnit);
    mario->equipItems(3, nullptr, false);
    mario->setParamFromPouch();

    partyKind = std::string(g_BattleWork->m_FieldBattleInfo->m_PartyKind);
    if (partyKind != "UNITKIND_NULL") {
        s32 partyId = TransPartyId(partyKind);
        BTLUNIT* party = unit::BattleUnitEntry(&g_PartyEntryUnits[partyId]);
        // The partner stands at x -140, z 5, at its own height.
        party->m_HomePosition.set_z(5.0f);
        party->m_HomePosition.set_x(-140.0f);
        party->m_Position._v = party->m_HomePosition._v;
        party->equipItems(5, nullptr, false);
        party->setParamFromPouch();
    }

    const auto* unitData = group->m_Units;
    for (s32 i = 0; i < group->m_UnitNum; i++, unitData++) {
        BTLUNIT* unit = unit::BattleUnitEntry(const_cast<data::ENTRYUNIT*>(
            reinterpret_cast<const data::ENTRYUNIT*>(unitData)));
        unit->m_PartyNumber = i;
        unit->m_PossessionItem = "ITEM_NULL";
        unit->m_StolenItem = "ITEM_NULL";
        // What was stolen from Mario in the last battle against this group is kept by the
        // enemy of the same number.
        if (setData->m_StolenItem[unit->m_PartyNumber] != "ITEM_NULL") {
            unit->m_StolenItem = setData->m_StolenItem[unit->m_PartyNumber];
            unit->m_StolenCoin = setData->m_StolenWork[unit->m_PartyNumber];
            unit->m_UnitFlags |= 0x40000000;
            setData->m_StolenItem[unit->m_PartyNumber] = "ITEM_NULL";
            setData->m_StolenWork[unit->m_PartyNumber] = 0;
        } else if ((setData->m_Flags & 0x200000) == 0 && setData->m_PossessionItem[i] != "ITEM_NULL") {
            unit->m_PossessionItem = setData->m_PossessionItem[i];
            unit->equipItems(1, unit->m_PossessionItem.c_str(), false);
        }
        unit->m_ItemList = reinterpret_cast<const unit::UnitItemEntry*>(setData->m_PartyWork[i]);
        unit->m_Hp = unit->m_MaxHp;
        unit->m_Fp = unit->m_MaxFp;
    }

    g_BattleWork->m_AttackUnitId = -1;
    g_BattleWork->m_PoseStayFlags = 0;
    std::string id;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        id = pouch->equipBadges[i];
        if (id == "ITEM_BADGE_QUICK_CHANGE") {
            g_BattleWork->m_PoseStayFlags |= 0x1;
        } else if (id == "ITEM_BADGE_HP_MIERU") {
            g_BattleWork->m_PoseStayFlags |= 0x2;
        } else if (id == "ITEM_BADGE_TIMING_OSHIEERU") {
            g_BattleWork->m_PoseStayFlags |= 0x4;
        } else if (id == "ITEM_BADGE_HEART_DERU") {
            g_BattleWork->m_PoseStayFlags |= 0x8;
        } else if (id == "ITEM_BADGE_FLOWER_DERU") {
            g_BattleWork->m_PoseStayFlags |= 0x10;
        } else if (id == "ITEM_BADGE_COIN_COIN") {
            g_BattleWork->m_PoseStayFlags |= 0x80;
        } else if (id == "ITEM_BADGE_PIKKYORO_R") {
            g_BattleWork->m_PoseStayFlags |= 0x100;
        } else if (id == "ITEM_BADGE_PIKKYORO_B") {
            g_BattleWork->m_PoseStayFlags |= 0x400;
        } else if (id == "ITEM_BADGE_PIKKYORO_G") {
            g_BattleWork->m_PoseStayFlags |= 0x800;
        } else if (id == "ITEM_BADGE_PIKKYORO_Y") {
            g_BattleWork->m_PoseStayFlags |= 0x200;
        } else if (id == "ITEM_BADGE_PIKKYORO_P") {
            g_BattleWork->m_PoseStayFlags |= 0x1000;
        }
    }
    return true;
}

// 0x710044ba0c
BTLUNIT* GetParty(BattleWork*) {
    return g_BattleWork->getParty();
}

// 0x710044ba5c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) BTLUNIT* BattleWork::changeParty() {
    s32 value;
    s32 turns;
    std::string kind = m_Command->m_ChangePartyKind;
    BTLUNIT* old = GetParty();
    s32 oldId = old->m_Id;
    BTLUNIT* party = nullptr;
    if (kind.find("UNITKIND_PARTY_") != std::string::npos) {
        party = unit::BattleUnitEntry(const_cast<data::ENTRYUNIT*>(&g_PartyEntryUnits[TransPartyId(kind)]));
        if (party != nullptr) {
            party->m_MultiItemState = 0;
            if (party->m_Id != -1) {
                s32 prev = party->m_Id;
                for (s32 i = UNIT_MAX - 1; i >= 0; i--) {
                    s32 cur = g_BattleWork->m_UnitOrder[i];
                    g_BattleWork->m_UnitOrder[i] = prev;
                    if (cur == -1) {
                        break;
                    }
                    prev = cur;
                }
            }
        }
        // Only the first part tests party: main dereferences it unguarded below, so the null path never
        // reaches the string's destructor and the load of its long flag is partially redundant.
        party->getStatus(10, &value, &turns);
        if (value != 0) {
            party->m_Big = true;
        }
        party->getStatus(11, &value, &turns);
        if (value != 0) {
            party->m_Small = true;
        }
        // The new partner acts in the old one's place.
        for (s32 i = 0; i < UNIT_MAX; i++) {
            if (m_UnitOrder[i] != -1) {
                if (m_UnitOrder[i] == oldId) {
                    m_UnitOrder[i] = party->m_Id;
                } else if (m_UnitOrder[i] == party->m_Id) {
                    m_UnitOrder[i] = oldId;
                }
            }
        }
        math::Vec3 home = old->m_HomePosition;
        f32 posY = party->m_HomePosition.get_y();
        f32 homeZ = home.get_z();
        party->equipItems(5, nullptr, true);
        f32 floorY = (g_BattleWork->m_StageData->m_Depth >= homeZ)
                         ? 0.0f
                         : g_BattleWork->m_StageData->m_AudienceAreaHeight;
        party->m_HomePosition = math::Vec3(home.get_x(), posY + floorY, home.get_z());
        if (g_BattleWork->m_AttackUnitId == oldId) {
            g_BattleWork->m_AttackUnitId = party->m_Id;
        }
        party->m_MultiItemState = old->m_MultiItemState;
        party->m_MoveCount = old->m_MoveCount;
        party->m_ThisTurnMaxMoveCount = old->m_ThisTurnMaxMoveCount;
        party->m_SlowWaitTurn = old->m_SlowWaitTurn;
        old->setParamToPouch();
        old->m_UnitFlags |= unit::UNITFLAG_NoPartyCharactor;
        party->m_MoveColorLvTarget = old->m_MoveColorLvTarget;
        party->m_MoveColorLv = old->m_MoveColorLv;
    }
    return party;
}

// 0x710044bd9c
s32 BattleWork::getPartyId(std::string kind) {
    if (kind == "UNITKIND_PARTY_CHRISTINE" || kind == "UNITKIND_ENEMY_LECTURE_CHRISTINE" ||
        kind == "UNITKIND_ENEMY_GULLIBLE_CHRISTINE" || kind == "UNITKIND_ENEMY_FAKER_CHRISTINE") {
        return 1;
    }
    if (kind == "UNITKIND_PARTY_NOKOTAROU" || kind == "UNITKIND_ENEMY_GULLIBLE_NOKOTAROU" ||
        kind == "UNITKIND_ENEMY_FAKER_NOKOTAROU") {
        return 2;
    }
    if (kind == "UNITKIND_PARTY_YOSHI" || kind == "UNITKIND_ENEMY_GULLIBLE_YOSHI" ||
        kind == "UNITKIND_ENEMY_FAKER_YOSHI") {
        return 4;
    }
    if (kind == "UNITKIND_PARTY_CLAUDA" || kind == "UNITKIND_ENEMY_GULLIBLE_CLAUDA" ||
        kind == "UNITKIND_ENEMY_FAKER_CLAUDA") {
        return 5;
    }
    if (kind == "UNITKIND_PARTY_VIVIAN" || kind == "UNITKIND_ENEMY_FAKER_VIVIAN") {
        return 6;
    }
    if (kind == "UNITKIND_PARTY_BARREL" || kind == "UNITKIND_ENEMY_FAKER_BARREL") {
        return 3;
    }
    if (kind == "UNITKIND_PARTY_CHUCHURINA" || kind == "UNITKIND_ENEMY_FAKER_CHUCHURINA") {
        return 7;
    }
    // UNITKIND_NULL is compared too, but every other name gives 0 as well.
    (void)(kind == "UNITKIND_NULL");
    return 0;
}

// 0x710044c130
std::string BattleWork::getPartyKind(s32 partyId) {
    switch (partyId) {
    case 1:
        return "UNITKIND_PARTY_CHRISTINE";
    case 2:
        return "UNITKIND_PARTY_NOKOTAROU";
    case 3:
        return "UNITKIND_PARTY_BARREL";
    case 4:
        return "UNITKIND_PARTY_YOSHI";
    case 5:
        return "UNITKIND_PARTY_CLAUDA";
    case 6:
        return "UNITKIND_PARTY_VIVIAN";
    case 7:
        return "UNITKIND_PARTY_CHUCHURINA";
    default:
        return "UNITKIND_NULL";
    }
}

// Takes the entry `index` out of m_AfterReactions, moving the later ones up.
static inline void RemoveAfterReaction(BattleWork* work, s32 unitId, s32 dataIndex) {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        AfterReaction& entry = work->m_AfterReactions[i];
        if (entry.m_UnitId != -1 && entry.m_UnitId == unitId && entry.m_DataIndex == dataIndex) {
            for (s32 j = i; j < UNIT_MAX - 1; j++) {
                work->m_AfterReactions[j].m_UnitId = work->m_AfterReactions[j + 1].m_UnitId;
                work->m_AfterReactions[j].m_DataIndex = work->m_AfterReactions[j + 1].m_DataIndex;
            }
            work->m_AfterReactions[UNIT_MAX - 1].m_UnitId = -1;
            work->m_AfterReactions[UNIT_MAX - 1].m_DataIndex = 0;
            i--;
        }
    }
}

// The entry `index` of the data table of `unit`, or null (BTLUNIT::getData's search).
static inline const data::BATTLEDATA* FindBattleData(unit::BTLUNIT* unit, s32 index) {
    const data::BATTLEDATA* entry = unit->m_DataTable;
    if (entry != nullptr) {
        for (; entry->m_Index != 0; entry++) {
            if (entry->m_Index == index) {
                return entry;
            }
        }
    }
    return nullptr;
}

// 0x710044c2cc
bool BattleWork::afterReactionMain() {
retry:
    for (s32 i = 0; i < UNIT_MAX; i++) {
        AfterReaction& entry = m_AfterReactions[i];
        if (entry.m_UnitId == -1) {
            continue;
        }
        s32 unitId = entry.m_UnitId;
        s32 dataIndex = entry.m_DataIndex;
        BTLUNIT* unit = g_BattleWork->getUnit(unitId);
        if (unit == nullptr) {
            // The entries moved up: look again from the first.
            RemoveAfterReaction(g_BattleWork, unitId, dataIndex);
            goto retry;
        }
        consumeReserveItems();
        if (m_Command->checkConcluded(false)) {
            return false;
        }
        RemoveAfterReaction(g_BattleWork, unitId, dataIndex);
        // The unit's data entry `dataIndex` names its attack event.
        // Only a function name runs.
        const data::BATTLEDATA* data = FindBattleData(unit, dataIndex);
        if (data == nullptr || data->m_Data.m_Type != unit::UNITWORK_STRING) {
            return true;
        }
        const char* func = data->m_Data.m_Value.str;
        as::ContextHandle handle = unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id,
                                                      "q_attack_evt", func, 0);
        if (handle.get() == nullptr) {
            return true;
        }
        unit->m_AttackEventContext = handle;
        handle->m_BattleUnitId = unit->m_Id;
        return true;
    }
    return false;
}

// 0x710044c5b4
void BattleWork::consumeReserveItems() {
    for (std::string& item : m_ReserveItems) {
        if (item != "ITEM_NULL") {
            pouch::g_PouchData->removeItem(item.c_str());
        }
        item = "ITEM_NULL";
    }
}

static inline f32 FindBtlParamValue(const char* name) {
    data::ParamData* param =
        static_cast<data::ParamData*>(data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum");
    while (param->m_Name == nullptr || std::strcmp(param->m_Name, name) != 0) {
        param++;
    }
    return param->m_Value;
}

// 0x710044c78c
u8 BattleWork::checkMajinai() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    u8 ret = 0;
    if (pouch->majinaiCount == 0) {
        return ret;
    }
    if (pouch->majinaiLeft < 0) {
        pouch->majinaiUsed = 0;
        s32 base = static_cast<s32>(data::GetParamData("MAJINAI_TURN_BASE", 0)->m_Value);
        s32 rnd = static_cast<s32>(data::GetParamData("MAJINAI_TURN_RND", 0)->m_Value);
        s32 extra = (rnd != 0) ? std::uniform_int_distribution<s32>(0, std::abs(rnd) - 1)(math::g_RandomEngine) : 0;
        pouch->majinaiLeft = static_cast<s8>(base + extra - 1);
        return ret;
    }
    if (pouch->majinaiUsed != 0) {
        return pouch->majinaiUsed;
    }
    pouch->majinaiLeft--;
    if (pouch->majinaiLeft > 0) {
        return ret;
    }
    pouch->majinaiLeft = 0;
    if ((m_FieldBattleInfo->m_SetData->m_Flags & 0x20) != 0) {
        s32 powerRate = static_cast<s32>(data::GetParamData("MJEFF_POWER_UP_RATE_EVENT", 0)->m_Value);
        s32 defRate = static_cast<s32>(data::GetParamData("MJEFF_DEFENCE_UP_RATE_EVENT", 0)->m_Value);
        f32 expRate = data::GetParamData("MJEFF_EXP_UP_RATE_EVENT", 0)->m_Value;
        expRate = pouch::g_PouchData->level < 99 ? expRate : 0.0f;
        s32 total = powerRate + defRate + static_cast<s32>(expRate);
        s32 r = (total != 0) ? std::uniform_int_distribution<s32>(0, std::abs(total) - 1)(math::g_RandomEngine) : 0;
        if (r < powerRate) {
            return pouch->majinaiUsed = 1;
        } else if (r < powerRate + defRate) {
            return pouch->majinaiUsed = 2;
        } else {
            return pouch->majinaiUsed = 3;
        }
    } else {
        s32 powerRate = static_cast<s32>(data::GetParamData("MJEFF_POWER_UP_RATE_NORMAL", 0)->m_Value);
        s32 defRate = static_cast<s32>(data::GetParamData("MJEFF_DEFENCE_UP_RATE_NORMAL", 0)->m_Value);
        f32 expRate = data::GetParamData("MJEFF_EXP_UP_RATE_NORMAL", 0)->m_Value;
        s32 coinRate = static_cast<s32>(data::GetParamData("MJEFF_COIN_UP_RATE_NORMAL", 0)->m_Value);
        expRate = pouch::g_PouchData->level < 99 ? expRate : 0.0f;
        // FAKE: always coinRate; the test folds only at the link and orders the total's last add (docs/FAKES.md).
        coinRate = __builtin_constant_p(coinRate) ? 0 : coinRate;
        s32 total = powerRate + defRate + static_cast<s32>(expRate) + coinRate;
        s32 r = (total != 0) ? std::uniform_int_distribution<s32>(0, std::abs(total) - 1)(math::g_RandomEngine) : 0;
        if (r < powerRate) {
            return pouch->majinaiUsed = 1;
        } else if (r < powerRate + defRate) {
            return pouch->majinaiUsed = 2;
        } else if (r < powerRate + defRate + coinRate) {
            return pouch->majinaiUsed = 4;
        } else {
            return pouch->majinaiUsed = 3;
        }
    }
}

namespace unit {
extern __attribute__((visibility("hidden"))) res::ResHandle g_CommonScript;
}

static inline s32 CountEquipBadge(const char* name) {
    s32 count = 0;
    const std::string* badges = pouch::g_PouchData->equipBadges;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (badges[i] == name) {
            count++;
        }
    }
    return count;
}

// (x, y, z) with w cleared again by the copy into the item's parameters.
static inline math::Vec3 DropPos(const math::Vec3& base, f32 y) {
    return math::Vec3(nn::util::neon::VectorZeroW(nn::util::neon::VectorSetLanes(base.get_x(), y, base.get_z())));
}

static inline fld::item::ItemHandle DropFieldItem(const char* itemId, const math::Vec3& pos, f32 dir, f32 moveSpeed) {
    fld::item::SetupParam param;
    param.itemId = itemId;
    param.name = "dropitem";
    param.pos = pos;
    param.dir = dir;
    param.moveSpeed = moveSpeed;
    param.vanishState = 1;
    param.dropKind = 1;
    param.entryKind = 3;
    return fld::g_Manager->m_ItemManager->entry(&param);
}

// FAKE (docs/FAKES.md): an empty std::function that is never destroyed, as party.cpp's. Main inlines
// as::Manager::executeContext(const ContextHandle&) in BattleWork::drop; this unit's call site is too
// rare for that inline, and a plain temporary keeps its destructor.
struct EmptyReturnCallback {
    union {
        std::function<void(as::Context*)> func;
    };
    EmptyReturnCallback() : func() {}
    ~EmptyReturnCallback() {}
};

// Gives the coin event its arguments and starts it. The handle is taken by value: main keeps it in a
// stack slot of its own.
static inline void StartDropCoin(as::ContextHandle event, s32 count, const math::Vec3& pos, f32 y) {
    if (event.get() != nullptr) {
        event.getLW_Var(0) = count;
        event.getLW_Var(1) = pos.get_x();
        event.getLW_Var(2) = y;
        event.getLW_Var(3) = pos.get_z();
        // FAKE: executeContext(event) by hand; see EmptyReturnCallback.
        as::Manager* manager = as::g_Manager;
        if (event->m_State == as::Context::STATE_RUNNING) {
            manager->executeContext(event.operator->(), false, EmptyReturnCallback().func, false);
        }
        manager->executeInherited();
    }
}

// 0x710044ce8c
void BattleWork::drop(const fld::npc::NpcHandle& npc) {
    fld::npc::Npc* npcPtr = npc.get();
    if (npcPtr == nullptr || m_FieldBattleInfoIndex < 1) {
        return;
    }

    math::Vec3 npcPos = npcPtr->m_Position;
    f32 height = std::min(npcPtr->m_HitHeight, 2.0f);
    f32 dropY = npcPos.get_y() + height;
    pouch::PouchData* pouch = pouch::g_PouchData;

    s32 coinRate = 100;
    if (pouch->encount.flags.battleFlag) {
        pouch->encount.flags.battleFlag = false;
        coinRate = static_cast<s32>(FindBtlParamValue("MAJINAI_UP_COIN_RATE"));
    }

    if (CountEquipBadge("ITEM_BADGE_COIN_COIN") > 0) {
        coinRate += CountEquipBadge("ITEM_BADGE_COIN_COIN") * 100;
    }

    BattleSetData& setData = m_FieldBattleInfos[0].m_BattleSetData;
    if (setData.m_Flags & 0x100) {
        coinRate += 100;
    }

    s32 coinTotal = coinRate * m_FieldBattleInfos[0].m_StoredCoin;
    s32 coinCount = std::min(coinTotal / 100, 99);
    s32 hpCount = setData.m_HpCoin;
    s32 fpCount = setData.m_FpCoin;

    s32 heartBadges = CountEquipBadge("ITEM_BADGE_HEART_DERU");
    if (heartBadges > 0) {
        s32 maxExtra = (heartBadges == 1) ? 2 : heartBadges + 2;
        hpCount += std::uniform_int_distribution<s32>(0, maxExtra)(math::g_RandomEngine) + 1;
    }

    s32 flowerBadges = CountEquipBadge("ITEM_BADGE_FLOWER_DERU");
    if (flowerBadges > 0) {
        s32 maxExtra = (flowerBadges == 1) ? 2 : flowerBadges + 2;
        fpCount += std::uniform_int_distribution<s32>(0, maxExtra)(math::g_RandomEngine) + 1;
    }

    if (setData.m_SetItem1 != "ITEM_NULL") {
        f32 dir = std::uniform_real_distribution<f32>(0.0f, 360.0f)(math::g_RandomEngine);
        fld::item::SetupParam param;
        param.itemId = setData.m_SetItem1.c_str();
        param.name = "dropitem";
        param.pos = DropPos(npcPos, dropY);
        param.dir = dir;
        param.moveSpeed = 0.2f;
        param.vanishState = 1;
        param.dropKind = 1;
        param.entryKind = 3;
        fld::g_Manager->m_ItemManager->entry(&param);
    } else if (coinCount == 0 && fpCount == 0 && hpCount == 0) {
        f32 dir = std::uniform_real_distribution<f32>(0.0f, 360.0f)(math::g_RandomEngine);
        fld::item::SetupParam param;
        param.itemId = "ITEM_USE_COIN";
        param.name = "dropitem";
        param.pos = DropPos(npcPos, dropY);
        param.dir = dir;
        param.moveSpeed = 0.1f;
        param.vanishState = 1;
        param.dropKind = 1;
        param.entryKind = 3;
        fld::g_Manager->m_ItemManager->entry(&param);
    }

    if (coinTotal >= 100) {
        StartDropCoin(unit::RunEvent(unit::g_CommonScript.getAs<res::ResScript>(), "btl_drop_coin", 0, "btl_drop_coin", 0),
                      coinCount, npcPos, dropY);
    }

    if (fpCount > 0) {
        f32 step = 360.0f / static_cast<f32>(fpCount);
        f32 dir = 0.0f;
        for (s32 i = 0; i < fpCount; i++) {
            DropFieldItem("ITEM_USE_FLOWER", DropPos(npcPos, dropY), dir, 0.05f);
            dir += step;
        }
    }

    if (hpCount > 0) {
        f32 step = 360.0f / static_cast<f32>(hpCount);
        f32 dir = 0.0f;
        for (s32 i = 0; i < hpCount; i++) {
            DropFieldItem("ITEM_USE_HEART", DropPos(npcPos, dropY), dir, 0.05f);
            dir += step;
        }
    }

    m_FieldBattleInfos[0] = m_FieldBattleInfos[1];
    m_FieldBattleInfos[1] = m_FieldBattleInfos[2];
    m_FieldBattleInfos[2] = m_FieldBattleInfos[3];
    m_FieldBattleInfoIndex--;
}

// Vec3::Zero() with lane w cleared: each vector member starts as its x, y and z (main loads the
// constant and clears lane 3 per member).
static inline math::Vec3 ZeroXYZ() {
    return math::Vec3(nn::util::neon::VectorZeroW(math::Vec3::Zero()._v));
}

// 0x710044dd14
// FAKE: noinline (docs/FAKES.md): main calls it out of line from Initialize, which
// would inline this draft otherwise.
__attribute__((noinline)) BattleCamera::BattleCamera()
    : m_Flags(0),
      m_ModeStep(0),
      m_PriLimit(0),
      m_Mode(0),
      m_HomingUnit{0, 0},
      m_HomingParts{0, 0},
      m_HomingAudience(0),
      m_Zoom(0.0f),
      m_MoveSpeedLv(0),
      m_ZoomSpeedLv(0),
      m_Pos(ZeroXYZ()),
      m_PrevPos(ZeroXYZ()),
      m_At(ZeroXYZ()),
      m_PrevAt(ZeroXYZ()),
      m_PosOffset(ZeroXYZ()),
      m_MoveSpeed(ZeroXYZ()),
      m_AtMoveSpeed(ZeroXYZ()),
      m_CameraOffset(ZeroXYZ()),
      m_TargetOffset(ZeroXYZ()),
      m_ListenerPos(ZeroXYZ()),
      m_DirectListener(false),
      m_DirectListenerPos(ZeroXYZ()),
      m_MoveToType(0),
      m_MoveToCount(0.0f),
      m_MoveToFrame(0),
      m_MoveToStartEye(ZeroXYZ()),
      m_MoveToEye(ZeroXYZ()),
      m_MoveToStartAt(ZeroXYZ()),
      m_MoveToAt(ZeroXYZ()),
      m_HomingPos{ZeroXYZ(), ZeroXYZ()},
      m_ShakeTypeW(0),
      m_ShakeTypeH(0),
      m_ShakeFrameW(0),
      m_ShakeFrameH(0),
      m_ShakeCountW(0.0f),
      m_ShakeCountH(0.0f),
      m_ShakeW0(0.0f),
      m_ShakeW1(0.0f),
      m_ShakeH0(0.0f),
      m_ShakeH1(0.0f),
      m_ShakePosX(0.0f),
      m_ShakePosY(0.0f),
      m_ViewAngle(0.0f),
      m_ModeReset(false),
      m_Limit(false),
      m_LimitEyeY(0.0f),
      m_LimitAtY(0.0f),
      m_LimitSpare{0.0f, 0.0f},
      m_ViewR(0.0f),
      m_ViewRSpare(false),
      m_ModeCount(0) {}

// 0x710044ea78
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void AudienceMember::clear() {
    m_Flags = 0;
    m_Seq = 0;
    m_StatusChanged = false;
    m_Count = 0.0f;
    std::memset(m_Params, 0, sizeof(m_Params));
    m_Status = 0;
    m_Kind = 0;
    m_ItemOnIndex = 0;
    m_ModelName = nullptr;
    m_Anims = nullptr;
    m_KindData = nullptr;
    m_Anime = -1;
    m_Timer = 0.0f;
    m_PolyAnimCount = 0.0f;
    std::memset(m_AnimeWork, 0, sizeof(m_AnimeWork));
    m_AddColor = {};
    m_Position = math::Vec3::Zero();
    m_Scale = math::Vec3::Zero();
    m_Stretch = math::Vec3::Zero();
    m_Skew = math::Vec3::Zero();
    m_Move = math::Vec3::Zero();
    m_SubMove = math::Vec3::Zero();
    m_Front = math::Vec3::Zero();
    m_Rotate = math::Vec3::Zero();
    m_RotateOffset = math::Vec3::Zero();
    m_HomePosition = math::Vec3::Zero();
    m_DispPosition = math::Vec3::Zero();
    m_OffsetPosition = math::Vec3::Zero();
    m_SubOffsetPosition = math::Vec3::Zero();
    m_Gravity = 0.0f;
    m_Dir = 0.0f;
    m_Target = nullptr;
    m_TargetAud = 0;
    m_SleepTurn = 0;
    m_GreatCheersStop = false;
    m_SoundSignal = false;
    m_OutOfScreen = false;
    m_OutOfScreenCtrl = false;
    m_EventShow = false;
    m_EventShowTimer = 0.0f;
    // The eight floats from m_WorkCount to m_MoveEndZ: main stores them as one memset (before the 0x140 group).
    std::memset(&m_WorkCount, 0, 8 * sizeof(f32));
    m_MoveDelta = math::Vec3::Zero();
    m_MoveGravity = 0.0f;
    m_MoveType = 0;
    m_ShellTurn = 0;
    m_Unk1B4 = 0.0f;
    m_Unk1B8 = 0.0f;
    m_SubEvent.reset();
    m_StatusTimer = 0;
    m_PakkunDstNo = 0;
    m_Event.reset();
    m_MoveTrack.m_Start = math::Vec3::Zero();
    m_MoveTrack.m_Position = math::Vec3::Zero();
    m_MoveTrack.m_Target = math::Vec3::Zero();
    m_MoveFrame = 0.0f;
    m_MoveSpeed = 0.0f;
    m_FallAccel = 0.0f;
    m_JumpSpeed = 0.0f;
    m_MoveAngle = 0.0f;
    m_MoveDistance = 0.0f;
    m_DiveDepth = 0.0f;
    m_MoveDirection = 0;
    pad_250 = 0;
    m_WorkVec = math::Vec3::Zero();
    pad_270[0] = 0;
    pad_270[1] = 0;
    m_MoveMode = 0;
    m_SoundHandle.Invalidate();
    m_SubSoundHandle.Invalidate();
    m_GreatCheers.Invalidate();
    m_CrisisVoice.Invalidate();
    m_ModelRes.reset();
    m_SubRes.reset();
    m_Model.reset();
    m_Scene = nullptr;
    m_SceneIndex = 5;
}

// 0x710044cd10
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) bool BattleWork::updateStatusWindow() {
    // Returns whether the window is to be shown (false while nothing talks).
    // Only while something talks: a field event, an NPC that starts a battle, the battle's start
    // or the pouch's battle entry.
    fld::Manager* field = fld::g_Manager;
    if (field != nullptr && !field->m_InBattle &&
        static_cast<s32>(field->m_NpcManager->m_BattleEntries.size()) <= 0 && !field->m_BattleStarting &&
        !pouch::g_PouchData->gameoverNoCheck) {
        return false;
    }
    f32 fade = snd::data::GetDefineData("SND_FADE_BATTLE_TALKING")->value.f;
    const snd::data::DefineData* volume = snd::data::GetDefineData("SND_VOLUME_BATTLE_TALKING_BGM");
    snd::slot::SetVolume("BGM", m_StatusWindowOn ? 1.0f : volume->value.f, fade);
    bool show = false;
    if (!m_StatusWindowEpilogue && !m_StatusWindowLecture) {
        if (m_StatusWindowAPRecovery || (m_StatusWindowOn && m_StatusWindowSystem)) {
            show = true;
        }
    }
    if (g_BattleWork->m_BattleFlags & 0x200000) {
        return show;
    }
    // Mario's status bar opens or closes with the window (not while another side is played).
    u16 flags = ::ui::hud::g_StatusWork.flags;
    u16 opened = flags & (::ui::hud::STATUS_OPENING | ::ui::hud::STATUS_OPENED);
    if (show) {
        if (opened != 0 || pouch::g_PouchData->side != pouch::SIDE_MARIO) {
            return true;
        }
        ::ui::hud::StatusChangeFlags(0xfdf0, ::ui::hud::STATUS_OPENING | ::ui::hud::STATUS_OPEN_PENDING);
    } else {
        if (opened == 0 || pouch::g_PouchData->side != pouch::SIDE_MARIO) {
            return false;
        }
        ::ui::hud::StatusChangeFlags(0xfff0, ::ui::hud::STATUS_CLOSING | ::ui::hud::STATUS_CLOSE_PENDING);
    }
    return show;
}

// 0x710044e57c
// FAKE: noinline (docs/FAKES.md): main calls it for each of the stage's objects.
__attribute__((noinline)) void StageObject::clear() {
    m_Id = 0;
    m_Position = math::Vec3::Zero();
    m_OffsetPosition = math::Vec3::Zero();
    m_Rotation = math::Vec3::Zero();
    m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    m_Shake = math::Vec3::Zero();
    m_LastPosition = math::Vec3::Zero();
    m_LastOffsetPosition = math::Vec3::Zero();
    m_LastRotation = math::Vec3::Zero();
    m_LastScale = math::Vec3(1.0f, 1.0f, 1.0f);
    m_LastShake = math::Vec3::Zero();
    m_FixData = nullptr;
    m_Flags = 0;
    m_TurnDelay = 0.0f;
    m_TurnCount = 0.0f;
    unk_c8[0] = 0;
    unk_c8[1] = 0;
    unk_c8[2] = 0;
    unk_c8[3] = 0;
    m_Mobj.reset();
    m_Shown = false;
}

}  // namespace btl
}  // namespace wld

// Main has gfx::Handle<wld::base::Model>'s members (0x710044e9ac, 0x710044e9d4) with this file's
// code, and every later file reaches its vtable through the GOT: the instance is this file's.
// FAKE: explicit instantiation (docs/FAKES.md): main's code here that used the class is not known.
template class gfx::Handle<wld::base::Model>;
