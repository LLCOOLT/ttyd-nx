// The field's map objects: wld::fld::mobj::Mobj. The second half of the file is the battle's start, its frame and
// its end (wld::btl::BattleWork).

#include "wld/fld/mobj/mobj.h"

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
#include "wld/fld/chr_views.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/item.h"
#include "wld/manager.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/player/manager.h"
#include <memory>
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
#include "wld/btl/camera/constants.h"
#include "wld/btl/command.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/seq_command.h"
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
#include "wld/btl/effect.h"
#include "wld/btl/item/manager.h"
#include "wld/btl/map/map.h"
#include "wld/btl/mobj/manager.h"
#include "wld/btl/mobj/mobj.h"
#include "wld/btl/item/item.h"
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
// Kept (possibly original): extern template of the battle pools.
extern template class util::FastAllocLite<wld::btl::item::Item, 0>;
extern template class util::FastAllocLite<wld::btl::mobj::Mobj, 0>;
extern template class util::FastAllocLite<wld::btl::unit::Model, 0>;
extern template class util::FastAllocLite<wld::btl::effect::Effect, 0>;

namespace ui {
namespace hud {
/** Keeps the status bar's flags in `keep` and sets `set` (defined in ui/hud/status_bar.cpp). */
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

/** The character's movement while the object is updated. */
void Mobj::updateMove() {
    if (m_UpdateEnabled) {
        Chr::updateMove();
    }
}

void Mobj::updateHitAfter() {}

/** The character's collision step and the state's, while the object is updated. */
void Mobj::updateHit() {
    if (m_UpdateEnabled) {
        Chr::updateHit();
        if (!m_HitMapDisabled) {
            m_StateManager->postCollision();
        }
    }
}

void Mobj::onUpdateBegin() {}

/** Shows the object and lets it be touched. */
void Mobj::show() {
    m_Visible = true;
    m_Hidden = false;
    m_HitShape->m_Enabled = true;
    setCheckToHitMap(true);
}

/** Hides the object and takes it out of the collision. */
void Mobj::hide() {
    m_Visible = false;
    m_Hidden = true;
    m_HitShape->m_Enabled = false;
    setCheckToHitMap(false);
}

/** The id of the object's kind. */
const char* Mobj::getId() {
    return m_Data->id;
}

void Mobj::onUpdateAttached() {}

void* Mobj::getChrType() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

/**
 * The camera of the scene `model` is drawn in, and its position.
 */
gfx::cam::Viewproj* GetSceneCamera(const base::Model* model);
/** The place of the camera that draws `model`. */
static inline const math::Vec3& GetSceneCameraPos(const base::Model* model) {
    return static_cast<const math::Vec3&>(model->m_Scene->m_Camera->m_View->m_Eye);
}

Mobj::Mobj(Manager* manager)
    : MobjBase(GetOwner(manager), nullptr),
      m_ReactionHitPlace(-1),
      m_ReactionCount(0),
      m_DirectReaction(false),
      m_ReactionEndRequest(false),
      m_ItemDir(-1.0f),
      m_ItemDirRange(-1.0f),
      m_ItemSpd(-1.0f),
      reserved_f3c(0.0f),
      // FAKE: m_ReactionMask is cleared inside m_Data's initialiser, so that it is set after the item values
      // and on its own.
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
      reserved_127c(MOBJ_STATE_REACTION),
      m_ReactionPermitted(true),
      m_KouraHitReaction(false),
      m_ReactionNoCheckPlayer(false),
      m_SwitchAction("") {
    setWorkCount(0x10);
    m_UseWorkCount = true;
}

// FAKE: the destructor's body as a function that other files could call, so that the base class's destructor is
// the last thing the destructor does.
void ReleaseMobjScripts(Mobj* mobj);
/** Stops the object's scripts and lets go of their files. */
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
    as::Context* action = mobj->m_ActionContext.get();
    if (action != nullptr && action->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(mobj->m_ActionContext, true);
    }
    mobj->m_ActionContext.reset();
}

Mobj::~Mobj() {
    ReleaseMobjScripts(this);
    // The members' destructors follow (m_ItemLctNames, the strings at 0x12b0-0x13a8, the action
    // scripts at 0x1080, the strings at 0x1000-0x1078).
}

/** Tells the fade's owner that a fade-out starts. */
static void NotifyFadeOutStart(gfx::ModelFadeComponent* fade) {
    if (fade->m_OnFadeOutStart) {
        fade->m_OnFadeOutStart(fade->m_Model);
    }
}

/** Starts a fade of the model (`type`: FADE_IN or FADE_OUT) of `length` seconds, unless its fade is locked. */
static void StartFade(gfx::models::DefaultObj* obj, s32 type, f32 length) {
    s32 prev = obj->m_FadeType;
    if (prev == gfx::models::DefaultObj::FADE_LOCKED) {
        return;
    }
    auto it = obj->m_Components.find(gfx::ModelFadeComponent::KIND);
    if (it == obj->m_Components.end() || it->second == nullptr) {
        return;
    }
    gfx::ModelFadeComponent* fade = static_cast<gfx::ModelFadeComponent*>(it->second);
    obj->m_PrevFadeType = prev;
    obj->m_FadeType = type;
    fade->m_Length = length;
    if (type == gfx::models::DefaultObj::FADE_IN) {
        if (prev == gfx::models::DefaultObj::FADE_NONE) {
            fade->m_Time = 0.0f;
        }
    } else if (prev == gfx::models::DefaultObj::FADE_NONE) {
        NotifyFadeOutStart(fade);
        fade->m_Time = fade->m_Length;
        fade->m_Model->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_NEAR_HIDE;
    }
}

/**
 * Whether the map object is hidden by distance: the camera is near it or, with a parent name, the parent map
 * object (returned in `parent`) fades out or Mario stands in the bounding box of that name.
 */
static bool IsDistErased(Mobj* mobj, Mobj** parent) {
    cam::Manager* camMgr = cam::GetManager();
    math::Vec3 eyePos =
        static_cast<const math::Vec3&>(camMgr->m_States[camMgr->m_Level]->m_View->m_Eye);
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
                return parentObj->m_DisplayType == gfx::models::DefaultObj::DISPLAY_TYPE_NEAR_HIDE &&
                    parentObj->m_FadeType != gfx::models::DefaultObj::FADE_IN;
            }
            break;
        }
    }
    return fld::g_Manager->m_ColManager->isContainBoundingBox(parentName.c_str(), math::Vec3(mario->m_Position),
                                                              0.0f);
}

/**
 * Fades the map object out while it is hidden by distance, and in again after (a part of
 * Mobj::update).
 */
static void UpdateDistErase(Mobj* mobj) {
    Mobj* parent = nullptr;
    bool fade = IsDistErased(mobj, &parent);
    if (mobj->m_DistErased != fade) {
        s32 fadeType = fade ? gfx::models::DefaultObj::FADE_OUT : gfx::models::DefaultObj::FADE_IN;
        if (parent == nullptr) {
            StartFade(mobj->m_ModelLoads.m_Model->getObj(), fadeType, 0.12f);
        } else {
            f32 length = 0.0f;
            gfx::models::DefaultObj* parentObj = parent->m_ModelLoads.m_Model->getObj();
            auto parentIt = parentObj->m_Components.find(gfx::ModelFadeComponent::KIND);
            if (parentIt != parentObj->m_Components.end() && parentIt->second != nullptr) {
                length = static_cast<gfx::ModelFadeComponent*>(parentIt->second)->m_Length;
            }
            StartFade(mobj->m_ModelLoads.m_Model->getObj(), fadeType, length);
        }
        mobj->m_DistErased = fade;
    }
}

/**
 * A map object placed to follow another follows it once the other exists, unless it already rides
 * something (a part of Mobj::update).
 */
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

void Mobj::update() {
    if (!m_UpdateEnabled) {
        return;
    }
    SetDisposFollow(this);
    if (m_UpdateEnabled) {
        Chr::update();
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
    if (m_ModelLoads.m_Model->getObj()->m_FadeType == gfx::models::DefaultObj::FADE_LOCKED) {
        return;
    }
    UpdateDistErase(this);
}

void Mobj::updateBefore() {
    if (!m_UpdateEnabled) {
        return;
    }
    Chr::updateBefore();
    // Mario stands on the map object.
    if (!(m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_FOOT)) {
        return;
    }
    player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
    if (mario == nullptr) {
        return;
    }
    mario->m_StandMobj.assign(this);
}

static std::string ItemCountName(const data::DisposMobj* dispos);

void Mobj::drawDebugInfo() {
    const MobjItemSet* sets;
    if (m_Dispos != nullptr && m_Dispos->itemSets[0].id != nullptr) {
        sets = m_Dispos->itemSets;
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
    nn::util::Vector3fType screen;
    math::Vec3 pos = m_Position;
    m_ModelLoads.m_Model->m_Scene->m_Camera->calcScreenPos(static_cast<math::Vec3*>(&screen), pos);
}

/**
 * The script function `name` of `script` if it has one, else `altName`'s, else `fallback`, set up as the
 * script function `func`.
 */
static void RunFirstFunction(chr::ScriptFunc* func, const char* name, const char* altName,
                             const char* fallback, const as::ScriptHandle& script);

// Gives texture `index` of `material` the multimap texture "<map>_<object>_<material><suffix>" of `group`, its
// name with the bytes from 0x80 up written in hex, when the library has it.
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
        nn::g3d::TextureRef found =                                                               \
            gfx::g_Manager->m_TextureLibrary->findTexture(group, key, std::string(suffix));                  \
        if (found.pTextureView != nullptr && found.descriptorSlot.IsValid()) {                                              \
            nn::g3d::TextureRef ref = {found.pTextureView, found.descriptorSlot};                                           \
            (material)->SetTexture(index, ref);                                                               \
        }                                                                                                     \
    } while (0)

/**
 * The textures the "jon_NN" floors give their objects: on the floors of `floors` (bit NN), the
 * textures of material `material` of the object `object` whose names end in `suffix` become
 * `texture` (group 5 for "DM", else 4).
 */
struct JonTexture {
    u32 floors;
    const char* object;
    const char* material;
    const char* suffix;
    const char* texture;
};
/** Which floors of the Pit of 100 Trials give which object another texture. */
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

/** Sets `bits` in the attribute of every mesh of `mesh`'s scene. */
static void SetMeshAttribute(std::shared_ptr<collision::mesh::MeshData> mesh, u64 bits) {
    if (mesh != nullptr) {
        CModelWiiU& model = mesh->m_Scene->m_Model;
        for (u32 i = 0; i < model.m_MeshCount; i++) {
            model.m_Meshes[i].m_Attribute |= bits;
        }
    }
}

/** The hit shape part called `name` (ObjRoot::FindShape on the hit shape). */
static inline collision::hit::ShapeObj* FindPart(collision::object::ObjRoot* root, std::string_view name) {
    return root->FindShape(name);
}

/** `text` without the white space around it, in `out` (left alone when there is nothing else). */
static void Trim(std::string& out, const std::string& text) {
    size_t first = text.find_first_not_of(" \t\n\v\r");
    if (first != std::string::npos) {
        size_t last = text.find_last_not_of(" \t\n\v\r");
        out = text.substr(first, last - first + 1);
    }
}

/** util::Split on a C string. */
static void SplitText(std::vector<std::string>& out, const char* text, char separator) {
    util::Split(out, std::string(text), separator);
}

/** The kind's script, its functions and the placement's own ones. */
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
        // FAKE: keeps the script's handle a plain copy; without it the test for an empty one is remembered in a flag.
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

// The groups a map object's own shapes meet, and those its collision mesh meets.
static const u32 MOBJ_COLLIDE_MASK = collision::hit::SHAPE_GROUP_PLAYER | player::VIVIAN_HIDE_GROUP |
                                     collision::hit::SHAPE_GROUP_HAMMER_RANGE | collision::hit::SHAPE_GROUP_ATTACK |
                                     collision::hit::SHAPE_GROUP_HIPATTACK_RANGE;
static const u32 MOBJ_MESH_COLLIDE_MASK = collision::hit::SHAPE_GROUP_PLAYER | collision::hit::SHAPE_GROUP_NPC |
                                          player::VIVIAN_HIDE_GROUP | collision::hit::SHAPE_GROUP_ITEM |
                                          collision::hit::SHAPE_GROUP_HAMMER | collision::hit::SHAPE_GROUP_NPC_BODY |
                                          collision::hit::SHAPE_GROUP_ATTACK;

void Mobj::init(const EntryParam& param) {
    if (m_UpdateEnabled) {
        return;
    }
    m_Data = const_cast<MobjData*>(param.isAobj ? data::FindAobjData(param.kind) : data::FindMobjData(param.kind));
    const data::DisposMobj* dispos = param.dispos;
    if (dispos != nullptr) {
        m_Dispos = const_cast<data::DisposMobj*>(dispos);
        m_DisposCameraFadeNear = dispos->cameraFadeNear;
        m_LOD1Dist = dispos->lod1Dist;
        m_LOD2Dist = dispos->lod2Dist;
    }
    m_ItemCountGlobal = param.isAobj;
    const data::ModelSet* model = data::FindModelMobj(m_Data->model, param.isAobj);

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
                            nn::g3d::TextureRef found =
                                gfx::g_Manager->m_TextureLibrary->findTextureOrDefault(group, entry.texture);
                            if (found.pTextureView != nullptr && found.descriptorSlot.IsValid()) {
                                nn::g3d::TextureRef ref = {found.pTextureView, found.descriptorSlot};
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
    m_HitShapeKind = model->m_HitShapeKind;
    m_HitObject = GetHitObject(
        m_HitShapeKind != -1 ? g_Wld->m_ShapeObjManager->m_Ctrls[static_cast<u32>(m_HitShapeKind)]
                             : g_Wld->m_ShapeObjManager->m_NoShapeCtrl);
    m_HitObject->setupShape(m_HitShape, this);
    refreshHitShape();
    {
        collision::object::ObjRoot* hitShape = m_HitShape;
        for (auto& entry : hitShape->m_Shapes) {
            collision::hit::ShapeObj* part = entry.get();
            part->SetGroupMarked(collision::hit::SHAPE_GROUP_MOBJ);
        }
        hitShape->m_Group = collision::hit::SHAPE_GROUP_MOBJ;
    }
    {
        collision::object::ObjRoot* hitShape = m_HitShape;
        for (auto& entry : hitShape->m_Shapes) {
            collision::hit::ShapeObj* part = entry.get();
            part->SetCollideMask(MOBJ_COLLIDE_MASK);
        }
        hitShape->m_CollideMask = MOBJ_COLLIDE_MASK;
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
    m_StatusFlags = (m_StatusFlags & ~chr::STATUS_NO_HIT_SIZE) | (noHit ? chr::STATUS_NO_HIT_SIZE : 0u);
    m_HitOffsetPos = math::Vec3(model->m_HitOffset.x, model->m_HitOffset.y, model->m_HitOffset.z);
    m_HitShapeKind = model->m_HitShapeKind;
    m_HitObject = GetHitObject(
        m_HitShapeKind != -1 ? g_Wld->m_ShapeObjManager->m_Ctrls[static_cast<u32>(m_HitShapeKind)]
                             : g_Wld->m_ShapeObjManager->m_NoShapeCtrl);
    m_HitObject->setupShape(m_HitShape, this);
    refreshHitShape();
    m_RenderWidth = model->m_RenderWidth;
    m_RenderHeight = model->m_RenderHeight;
    m_RenderDepth = model->m_RenderDepth;
    refreshHitShape();
    {
        FindPart(m_HitShape, ".")->m_BlocksMask = 0;
        collision::object::ObjRoot* hitShape = m_HitShape;
        hitShape->m_Name = std::string_view(param.name);
    }

    // The access box: the record's, or the hit box widened.
    auto setupAccess = [this, model]() {
        const chr::AccessShape* access = GetAccessShape(model);
        u16 shapeKind = model->m_HitShapeKind;
        if (static_cast<u8>(model->m_AccessType) != 0) {
            setupAccessShape(*access, shapeKind == collision::hit::SHAPE_KIND_AACYLINDER);
        } else {
            f32 sx = m_HitWidth + 1.5f;
            f32 sy = m_HitHeight + 0.1f;
            f32 sz = m_HitDepth + 1.5f;
            if (shapeKind == collision::hit::SHAPE_KIND_AACYLINDER) {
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
        collision::object::ObjRoot* objRoot = m_HitShape;
        if (objRoot->m_Shapes.RemoveShape("access")) {
            objRoot->m_Changed = true;
        }
    }
    if (model->m_HitShapeKind == collision::hit::SHAPE_KIND_NONE) {
        collision::object::ObjRoot* objRoot = m_HitShape;
        if (objRoot->m_Shapes.RemoveShape(".")) {
            objRoot->m_Changed = true;
        }
    }
    m_AccessDirType = model->m_AccessDirType;
    std::strcpy(m_Name, param.name);
    setPos(param.pos[0], param.pos[1], param.pos[2]);
    m_Gmap = gmap::g_Manager->getGmap();

    SetupScripts(this);

    reserved_127c = 0x10;
    m_Direction.setPeraType(chr::PeraType_Nothing);
    m_Dir = param.rot[1];
    m_FirstDir = m_Dir;
    m_Rot.set_y(param.rot[1]);
    m_Rot.set_x(param.rot[0]);
    m_Rot.set_z(param.rot[2]);
    m_Direction.setPeraType(chr::PeraType_Nothing);
    m_SystemFlag = sys::SYSTEM_FLAG_MENU;
    m_ReactionMask = -1;
    m_AttributeFlags |= ATTR_MATERIAL_HARD | 1 << 6;  // Unknown: what bit 6 is
    m_EntryWords[0] = param.words[0];
    m_EntryWords[1] = param.words[1];

    // The placement's shadow, fade and model options.
    gfx::models::DefaultObj* modelObj = m_ModelLoads.m_Model->getCurrentObj();
    if (param.dispos != nullptr) {
        const data::DisposMobj* shadowDispos = param.dispos;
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
            m_FollowFlags |= 0x14;  // Unknown: what these flags are; nothing in the game reads them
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
            modelObj->m_BoundingType = gfx::models::DefaultObj::BOUNDING_TYPE_ANIM;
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
                    // ModelObj::addComponent.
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
                // FAKE: a branch hint.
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
                        if (itemId != nullptr && item::GetType(itemId) == item::ITEM_TYPE_KEY_ITEM) {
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
    m_FollowFlags |= 2;  // Unknown, as above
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
            collision::object::ObjRoot::MeshDesc desc(mesh, center, radius);
            m_HitShape->addMesh("mesh", desc, collision::hit::SHAPE_GROUP_MOBJ_MESH, MOBJ_MESH_COLLIDE_MASK);
            gfx::models::DefaultObj* syncModelObj = m_ModelLoads.m_Model->getCurrentObj();
            chr::SyncBones* sync = new chr::SyncBones();
            sync->setup(&mesh, syncModelObj);
            m_SyncBones.reset(sync);
            nn::util::MatrixRowMajor4x3fType mtx = m_ModelLoads.m_Model.get()->getSrt().m_WorldMatrix;
            mtx._m.val[3] = m_Position._v;
            m_SyncBones->update(&mtx, (m_AttributeFlags >> ATTR_FAST_MOVE_SHIFT) & 1, true);
            fitHitSizeToModel(m_MapMesh.get());
            refreshHitShape();
            if (m_HitShape->FindShape("access")->m_Active) {
                setupAccess();
            }
            FindPart(m_HitShape, ".")->SetGroupMarked(collision::hit::SHAPE_GROUP_MOBJ);
            FindPart(m_HitShape, ".")->SetCollideMask(MOBJ_COLLIDE_MASK);

            // Model kinds whose meshes are marked for the map's own checks.
            using namespace std::string_view_literals;
            std::string_view modelId(m_Data->model);
            if (modelId == "ヒコーキパネル"sv || modelId == "ボートパネル"sv) {
                SetMeshAttribute(m_MapMesh, COL_FLAG_PAPER_LANDING);
            }
            if (modelId == "ブロックＬ１特大"sv) {
                SetMeshAttribute(m_MapMesh, COL_FLAG_BLOCK_LV1);
            }
            if (modelId == "ブロックＬ２特大"sv) {
                SetMeshAttribute(m_MapMesh, COL_FLAG_BLOCK_LV2);
            }
            if (modelId == "クルリン床通常"sv || modelId == "クルリン床金属"sv || modelId == "Mobj_AnimalBeachA"sv ||
                modelId == "Mobj_AnimalBeachB"sv) {
                collision::hit::ShapeObj* meshPart =
                    FindPart(m_HitShape, "mesh");
                meshPart->SetCollideMask(meshPart->m_CollideMask | collision::hit::SHAPE_GROUP_ITEM |
                                         collision::hit::SHAPE_GROUP_PARTY |
                                         collision::hit::SHAPE_GROUP_EX_PARTY);
                std::shared_ptr<collision::mesh::MeshData> mapMesh = m_MapMesh;
                if (mapMesh != nullptr) {
                    CModelWiiU& sceneModel = mapMesh->m_Scene->m_Model;
                    for (u32 i = 0; i < sceneModel.m_MeshCount; i++) {
                        CMeshWiiU& part = sceneModel.m_Meshes[i];
                        if (static_cast<char>(part.m_Flags) == 'G') {
                            part.m_Attribute |= COL_FLAG_KURURIN_FLOOR;
                        }
                    }
                }
            }
        }
    }

    if (m_Dispos != nullptr) {
        if (m_Dispos->hidden) {
            hide();
            m_HitShape->m_Enabled = false;
            setCheckToHitMap(false);
        }
        if (m_Dispos->screenCull != nullptr) {
            m_ScreenCull = true;
        }
    }
    if (!m_Data->noSoundActor) {
        if (!m_SoundActor.isValid()) {
            m_SoundActor = snd::g_Manager->GetActorHandle(m_Name, 0, -1);
        }
        // FAKE: keeps the ends of the two tests apart.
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

}  // namespace wld

namespace collision {
namespace object {

hit::ShapeObj* ObjRoot::addMesh(std::string_view name, const MeshDesc& desc, u32 group, u32 mask) {
    std::string partName(name);
    std::string_view sv(partName);
    hit::ShapeObj* raw = new hit::ShapeObj();
    // FAKE: the description of the part is declared apart from the mesh it is copied into.
    new (&raw->GetShape<SMesh>())
        SMesh(*reinterpret_cast<const SMesh*>(&desc));
    raw->m_ShapeKind = hit::SHAPE_KIND_SMESH;
    raw->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<SMesh>::s_Instance;
    std::unique_ptr<hit::ShapeObj> shape(raw);
    hit::ShapeObj* part = m_Shapes.AddShape(std::move(shape));
    m_Changed = true;
    part->m_Name.assign(sv.data(), sv.size());
    part->m_Owner = this;
    m_Dirty = true;
    part->SetGroup(group);
    part->m_CollideMask = mask;
    return part;
}

}  // namespace object
}  // namespace collision

namespace wld {
namespace fld {
namespace mobj {

void Mobj::addItemLct(const char* name) {
    gfx::lct::Manager* locators = m_ModelLoads.m_Model->getObj()->m_Locators;
    s32 index = locators->findBoneIndex(name);
    const nn::g3d::SkeletonObj* skeleton = locators->m_Skeleton;
    if (index >= 0 && index < skeleton->GetBoneCount() && skeleton->GetWorldMtxArray() != nullptr) {
        m_ItemLctNames.emplace_back(name);
    }
}

/** The declaration of the script function `name`. */
static std::string FunctionDecl(const char* name) {
    char decl[0x100];
    sprintf(decl, "void %s(void)", name);
    return decl;
}

/** The name of the item set's count switch: "Switch_<map>_<dispos>_ItemCount". */
static std::string ItemCountName(const data::DisposMobj* dispos) {
    std::string name;
    name.append("Switch_");
    name.append(dispos->mapId);
    name.append("_");
    name.append(dispos->disposId);
    name.append("_ItemCount");
    return name;
}

/**
 * The entry of the item lot `data` to give, as if the number drawn were 0: the first of the fixed entries, else the
 * first with a weight; null if there is none.
 */
static inline const item::ItemLotData::Entry* PickItemSetEntry(const item::ItemLotData* data,
                                                               const MobjItemSet*& fallback) {
    if (static_cast<s32>(data->totalWeight) >= 1) {
        if (static_cast<s32>(data->entryNum) < 1) {
            return nullptr;
        }
        u32 r = 0;
        s64 index = 0;
        for (;;) {
            if (index < data->fixedNum) {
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
            if (++index == static_cast<s32>(data->entryNum)) {
                // FAKE: the annotation hides `fallback` from the optimiser.
                fallback = reinterpret_cast<const MobjItemSet*>(
                    __builtin_annotation(reinterpret_cast<uintptr_t>(fallback), "fake"));
                return nullptr;
            }
        }
        return &data->entries[index];
    } else if (data->fixedNum < 1) {
        return nullptr;
    }
    return &data->entries[0];
}

// What an item set without a usable entry gives.
static const MobjItemSet s_DefaultItemSet = {"BL_IC_GET_1COIN", 0};

/** Whether all five are true. */
// FAKE: the tests are put together by a function, which keeps their order.
static inline bool AllOf(bool a, bool b, bool c, bool d, bool e) { return a && b && c && d && e; }

/** Whether both are true, as AllOf. */
static inline bool Both(bool a, bool b) { return a && b; }

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) bool Mobj::canReact() {
    u32 lastHitBits = m_PrevHitPlaceFlags;
    u32 hitPlaces = m_HitPlaceFlags;
    u32 reactionFlags = m_ReactionFlags;
    bool changed = ((hitPlaces ^ lastHitBits) & reactionFlags) != 0;
    bool reactionsDisabled = fld::g_Manager->m_MobjManager->m_AccessFromPartyDisabled;
    bool hit = Both(!reactionsDisabled, changed);
    player::Player* mario = fld::g_Manager->m_PlayerManager->find("mario");
    if (mario != nullptr && !m_ReactionNoCheckPlayer) {
        bool playable = true;
        if (mario->m_InDamageEvent) {
            playable = false;
        } else if (mario->m_DamageEvent.get() != nullptr &&
                   mario->m_DamageEvent->m_State == as::Context::STATE_RUNNING) {
            playable = false;
        } else if (mario->m_SystemCtrlEvent.get() != nullptr &&
                   mario->m_SystemCtrlEvent->m_State == as::Context::STATE_RUNNING) {
            playable = false;
        }
        bool hpOk = pouch::g_PouchData->hp > 0;
        bool eventOk = (mario->m_Flags->event & player::EVENT_EVENT) == 0;
        hit = AllOf(mario->isFree(), eventOk, hpOk, playable, hit);
    }
    u32 linkFlags = fld::g_Manager->m_MaplinkManager->m_Flags;
    return Both((linkFlags & maplink::Manager::FLAG_EXIT) == 0, hit);
}

/** Whether the global flag `name` is set. */
static inline bool GetGswf(const char* name) {
    return pouch::g_Switch->getGswf(name);
}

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
        // FAKE: an empty asm, so that the code before and after it is not merged or moved.
        FAKE_BARRIER_VOLATILE();
        return &sets[index];
    }
    if (id == nullptr) {
        return sets;
    }
    res::ResHandle* dataRes = &g_Wld->m_FldData;
    const item::ItemLotData* data = static_cast<const item::ItemLotData*>(
        dataRes->getAs<res::ResElf>()->getSymbol("wld::fld::data::s_data"));
    const MobjItemSet* fallback = &s_DefaultItemSet;
    if (data != nullptr) {
        for (; data->name != nullptr; data++) {
            if (strcmp(data->name, id) == 0) {
                break;
            }
        }
        if (data->name != nullptr) {
            const item::ItemLotData::Entry* entry = PickItemSetEntry(data, fallback);
            if (entry != nullptr && entry->itemId != nullptr) {
                const item::ItemData* itemData = item::GetData(entry->itemId);
                if (itemData != nullptr && static_cast<u32>(itemData->kind - item::ITEM_KIND_KEY_NORMAL) <= 3) {
                    bool collected = GetGswf(item::GetCollectedFlag(as::string(entry->itemId)).c_str());
                    if (!collected) {
                        return sets;
                    }
                }
            }
        }
    }
    return fallback;
}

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

/** The object's item set starts from the beginning again. */
void Mobj::resetItemSetEntryCount() {
    std::string name = ItemCountName(m_Dispos);
    if (m_ItemCountGlobal) {
        pouch::g_Switch->setGsw(name.c_str(), 0);
    } else {
        pouch::g_Switch->setLsw("COURCE", name.c_str(), 0);
    }
}

/** A handle to the loaded script "mobj_default", empty if there is none. */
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

/** Whether the status window is opening (never while it is hidden); that holds the action back. */
static inline bool IsWindowOpening() {
    const ui::hud::WinWork& win = ui::hud::g_WinWork;
    if ((win.flags & ui::hud::WIN_HIDDEN) != 0) {
        return false;
    }
    if (win.openStep != 0 && win.openStep < 200) {
        return true;
    }
    return win.openRequested;
}

/** The declaration of the script function `name`. */
static inline std::string FunctionDecl(const std::string& name) {
    std::string decl = "void " + name + "(void)";
    return std::move(decl);
}

/** The name of the context that runs the function for `event` of the map object `name`. */
static inline as::string EventContextName(const char* name, const char* event) {
    char buf[0x100];
    sprintf(buf, "%s_%s", name, event);
    return as::string(buf);
}

/** Runs the object's reaction: the action set for a switch, else the placed object's or its kind's function. */
void Mobj::runAction() {
    bool paused = fld::g_Manager->isBattle();
    bool opening = IsWindowOpening();
    if (opening || paused) {
        m_ReactionEndRequest = true;
        return;
    }
    if (!(m_ActionContext == as::ContextHandle()) && m_ReactionPermitted) {
        as::g_Manager->stopContext(m_ActionContext, true);
        m_ActionContext.reset();
    }
    std::string decl;
    // FAKE: a branch hint.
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
    if (m_ActionContext == as::ContextHandle() && m_ScriptFuncs[1].m_Context.get() == nullptr) {
        as::ScriptHandle script(m_ScriptFuncs[2].m_Script.get());
        as::ScriptHandle mapScript =
            gmap::g_Manager->getGmap()->m_ScriptRes.getAs<res::ResScript>()->getScript();
        as::string name = EventContextName(m_Name, "action");
        // FAKE: `m_ActionContext = createNamedContext(...)` written out, so that its pointer is stored once, after
        // both cases.
        as::Context* running;
        if (as::g_Manager->findFunction(script, decl.c_str()) != nullptr) {
            const as::ContextHandle& context =
                as::g_Manager->createNamedContext(name.c_str(), script, decl.c_str(),
                                                  0, RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
            m_ActionContext.m_Serial = context.m_Serial;
            m_ActionContext.m_Index = context.m_Index;
            running = m_ActionContext.get();
        } else {
            const as::ContextHandle& context =
                as::g_Manager->createNamedContext(name.c_str(), mapScript, decl.c_str(),
                                                  0, RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
            m_ActionContext.m_Serial = context.m_Serial;
            m_ActionContext.m_Index = context.m_Index;
            running = m_ActionContext.get();
        }
        m_ActionContext.m_Ptr = running;
    }
    if (!(m_ActionContext == as::ContextHandle())) {
        if (as::Context* mainCtx = m_MainContext.get()) {
            if (mainCtx->m_State == as::Context::STATE_RUNNING) {
                mainCtx->m_PauseCount++;
            }
        }
        m_ReactionPermitted = false;
        m_ActionContext->m_Mobj = GetHandle(m_Name, MobjHandle(this));
        as::g_Manager->executeContext(m_ActionContext);
        m_ReactionCount++;
    }
}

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
            // FAKE: dead stores: they keep the assignment's second lookup of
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
            script, decl.c_str(), 0, RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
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

/** Runs the object's main function, the placed object's own or its kind's, after stopping the one that runs. */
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
        // FAKE: dead stores: they keep the assignment's second lookup of the slot.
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
        script, decl.c_str(), 0, RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
    if (as::Context* ctx = m_MainContext.get()) {
        ctx->m_Mobj = MobjHandle(this);
        m_MainContext->m_Gmap = gmap::GmapHandle(fld::g_Manager->m_GmapManager->getGmap());
        as::g_Manager->executeContext(m_MainContext);
    }
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Mobj::directReaction(s32 hitPlace, bool direct) {
    if (m_ActionScripts.isBusy()) {
        return;
    }
    fld::Manager* field = fld::g_Manager;
    bool paused = true;
    if (!field->m_InBattle) {
        if (static_cast<s32>(field->m_NpcManager->m_BattleEntries.size()) <= 0 && !field->m_BattleStarting) {
            paused = pouch::g_PouchData->inBattle;
        }
    }
    // The status window opening holds the reaction back, unless the window is hidden.
    const ui::hud::WinWork& win = ui::hud::g_WinWork;
    bool opening = false;
    if ((win.flags & ui::hud::WIN_HIDDEN) == 0) {
        if (win.openStep != 0 && win.openStep < 200) {
            return;
        }
        opening = win.openRequested;
    }
    if (opening || paused) {
        return;
    }
    if (direct) {
        if (static_cast<s32>(m_HitPlaceFlags) == -1) {
            return;
        }
    } else {
        u32 extraMask = m_ExtraReactionMask;
        if ((m_ReactionMask & hitPlace) == 0 && (extraMask & hitPlace) == 0) {
            return;
        }
    }
    if (!isVisible() || !isHouseOut()) {
        // Out of sight it can still be accessed.
        hitPlace &= collision::hit::HIT_PLACE_FLAG_ACCESS_RANGE | collision::hit::HIT_PLACE_FLAG_BUTTON |
                    collision::hit::HIT_PLACE_FLAG_BUTTON_FRONT;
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

bool Mobj::isPlayer() {
    return m_HitCorrect == 1 && !(m_AttributeFlags & ATTR_KAKURE_BLOCK);
}

void Mobj::runExit() {
    if (m_Script.get() == nullptr) {
        return;
    }
    std::string decl = FunctionDecl("exit");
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
        script, decl.c_str(), 0, RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
    if (context == as::ContextHandle()) {
        return;
    }
    context.get()->m_Mobj = GetHandle(m_Data->id, MobjHandle(this));
    as::g_Manager->executeContext(context);
}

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

void Mobj::onSetup() {}

// Every run control bit that a system flag can hold.
static const s32 RUN_CTRL_ALL = RUN_CTRL_SYSTEM - 1;

void Mobj::releaseScripts() {
    if (as::Context* context = m_MainContext.get()) {
        context->m_HeldRunCtrl &= ~RUN_CTRL_ALL;
    }
    if (as::Context* context = as::ContextHandle(m_SubActionScripts.m_Current.get()).get()) {
        context->m_HeldRunCtrl &= ~RUN_CTRL_ALL;
    }
}

void Mobj::holdScripts() {
    if (as::Context* context = m_MainContext.get()) {
        context->m_HeldRunCtrl |= RUN_CTRL_ALL;
    }
    if (as::Context* context = as::ContextHandle(m_SubActionScripts.m_Current.get()).get()) {
        context->m_HeldRunCtrl |= RUN_CTRL_ALL;
    }
}

void Mobj::onActivate() {}

void Mobj::onDeactivate() {}

// FAKE: noinline: the game calls it from both places.
__attribute__((noinline)) static bool HasFunction(as::ScriptHandle script, const char* name) {
    if (name == nullptr) {
        return false;
    }
    as::Manager* mgr = as::g_Manager;
    std::string decl = FunctionDecl(name);
    const char* declStr = decl.c_str();
    return mgr->findFunction(script.get(), declStr, nullptr, false) != nullptr;
}

static void RunFirstFunction(chr::ScriptFunc* func, const char* name, const char* altName,
                             const char* fallback, const as::ScriptHandle& script) {
    // FAKE: Retake makes the handle again, so that all the ways in which no script is found end in one place.
    as::ScriptHandle module = as::Retake(script);
    const char* chosen = name;
    if (!HasFunction(as::ScriptHandle(module.get()), name)) {
        chosen = HasFunction(as::ScriptHandle(module.get()), altName) ? altName : fallback;
    }
    func->set(name, chosen, as::ScriptHandle(script.get()), true, false, nullptr);
}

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
                    nn::g3d::TextureRef found =
                        gfx::g_Manager->m_TextureLibrary->findTexture(4, texStr, std::string(""));
                    if (found.pTextureView != nullptr && found.descriptorSlot.IsValid()) {
                        nn::g3d::TextureRef ref = {found.pTextureView, found.descriptorSlot};
                        material->SetTexture(j, ref);
                    }
                }
            }
        }
    }
}

/** Puts the texture `textureName` in place of the one the material `materialName` has under the same name. */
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
                // FAKE: the character goes through an s32, so that it is read as an unsigned byte.
                s32 ch = c;
                FAKE_VALUE(ch);
                if ((ch & 0x80) == 0) {
                    ss << static_cast<char>(ch);
                } else {
                    ss << std::hex << ch;
                }
            }
            std::string key = ss.str();
            nn::g3d::TextureRef found =
                gfx::g_Manager->m_TextureLibrary->findTexture(4, key, std::string(""));
            if (found.pTextureView != nullptr && found.descriptorSlot.IsValid()) {
                nn::g3d::TextureRef ref = {found.pTextureView, found.descriptorSlot};
                material->SetTexture(i, ref);
            }
        }
    }
}

}  // namespace mobj
}  // namespace fld
}  // namespace wld

// ---------------------------------------------------------------------------------------------------------------------
// The battle: its start, its frame and its end (wld::btl::BattleWork). It stands in this file because the code only
// matches the game's when it is compiled together with the map objects.
// Unknown: where the game's own file ends.
// ---------------------------------------------------------------------------------------------------------------------

namespace wld {
namespace btl {

// The battle's work, and the pointer every battle function reads.
static BattleWork s_BattleWork;
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) BattleWork* g_BattleWork;
BattleWork* g_BattleWork = &s_BattleWork;

using unit::BTLUNIT;

// The battle's UI manager, owned (Initialize creates it, Finalize deletes it).
static ui::Manager* s_UIManager;

// The battle's own pools: a 0x68400-byte unit pool with its 0x80-byte index table, a 0xa0000-byte part pool
// with its 0x200-byte index table.
util::FastAllocLite<unit::BTLUNIT, 0> g_UnitPool;
util::FastAllocLite<unit::UNITPARTS, 0> g_PartsPool;

/** The time the battle's frame started, cleared by the static initializer. */
nn::os::Tick unit::g_FrameStartTick(0);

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
        info.reserved_0 = 0;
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
        info.m_SubStageModelName = "";
        info.m_EndPartyKind = 0;
    }
    g_BattleWork->m_FieldBattleInfoIndex = 0;
    g_BattleWork->m_ContinueFieldBGM = false;
}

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
        g_BattleWork->m_BattleFlags |= BATTLEFLAG_END;
    }
}

// FAKE: always_inline: the game has both uses in BattleWork::main inlined.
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

bool BattleWork::main() {
    if (!m_Running) {
        UpdateBattleManagersAndUI(this, false);
        return true;
    }

    sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Scale = m_GameSpeed;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && (unit->m_UnitFlags & unit::UNITFLAG_Broken)) {
            unit::BattleUnitDelete(unit, false);
        }
    }

    BtlPadUpdate(&g_BtlPads[0], 0);
    m_Command->seqMain();
    ACWork* ac = m_AC;
    // FAKE: the guard's input is a pad of its own, declared apart from BtlPad.
    BtlPadUpdate(reinterpret_cast<BtlPad*>(&ac->m_GuardInput), 0);
    BattleActionCommandGuardMain(ac);
    // The action command runs while it has a main function; its display only then.
    if (ac->m_MainFunc != nullptr) {
        if (!(ac->m_MainFunc() & 1)) {
            ac->m_MainFunc = nullptr;
        }
        if (ac->m_DispFunc != nullptr) {
            // FAKE: the display function is declared without the battle work it is given.
            reinterpret_cast<void (*)(BattleWork*)>(ac->m_DispFunc)(g_BattleWork);
        }
    }

    m_StageWork->main();
    BattleAcHelpMain();
    m_Audience->main();
    BattleBreakSlot_Main();

    UpdateBattleManagersAndUI(this, true);

    return g_BattleWork->m_SeqStage != BATTLE_STAGE_DONE;
}

/** Ends the battle system: its windows, camera and pools. */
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

template <>
ui::UICaption* ui::Manager::getUI<ui::UICaption>() {
    return DynamicCast<UICaption>(m_UIs[UI_INDEX_CAPTION].get());
}

void BattleWork::onEnterField() {
    s_UIManager->getUI<ui::UICaption>()->entry();
    for (s32 i = 0; i < 4; i++) {
        FieldBattleInfo& info = m_FieldBattleInfos[i];
        info.reserved_0 = 0;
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
        info.m_SubStageModelName = "";
        info.m_EndPartyKind = 0;
    }
    m_FieldBattleInfoIndex = 0;
    pouch::g_PouchData->encount.flags.battleFlag = false;
    pouch::g_PouchData->encount.flags.majinaiCoinUpDisabled = false;
}

void BattleWork::onExitField() {
    s_UIManager->getUI<ui::UICaption>()->release();
    BattleSetData* set = pouch::g_PouchData->encount.battleInfo.m_SetData;
    if (set == nullptr) {
        return;
    }
    // The badges that the enemies stole from the party go into the stock of the badge shop.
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

/** Empties an entry of the command ring. */
static inline void ClearRing(CommandRingItem& p) {
    p.m_Kind = 0;
    p.m_Enable = false;
    p.m_Layout[0] = '\0';
    p.m_Icon = nullptr;
    p.m_Disable = 0;
}

/** Empties a weapon entry of the command menu. */
static inline void ClearWeapon(CommandWeapon& p) {
    p.m_Weapon = nullptr;
    p.m_Enable = false;
    p.m_Name[0] = '\0';
    p.m_Icon = nullptr;
    p.m_ItemIndex = 0;
    p.m_ItemId[0] = '\0';
    p.m_Disable = 0;
}

/** Empties an entry of the tactics menu. */
static inline void ClearOperation(CommandOperation& p) {
    p.m_Kind = 0;
    p.m_Enable = false;
    p.m_Disable = 0;
    p.m_Name[0] = '\0';
    p.m_Icon = nullptr;
    p.m_Help = nullptr;
    p.m_Cost = 0;
}

/** Empties an entry of the partner menu. */
static inline void ClearChangeParty(CommandParty& p) {
    p.m_Kind.assign("UNITKIND_NULL");
    p.m_Enable = false;
    p.m_Name = nullptr;
    p.m_Icon = nullptr;
    p.m_Help = nullptr;
    p.m_Cost = 0;
    p.m_Count = 0;
}

/** Empties an entry of the menu for several items. */
static inline void ClearMultiItem(CommandMultiItem& p) {
    p.m_Enable = false;
    p.m_Name[0] = '\0';
    p.m_Help = nullptr;
    p.m_Icon = nullptr;
    p.m_Kind = 0;
    p.m_Cost = 0;
    p.m_Disable = 0;
}

/** Empties an entry of the Tattle Log menu. */
static inline void ClearMonosiri(CommandMonosiri& p) {
    p.m_Enable = false;
    p.m_Disable = 0;
    p.m_Name[0] = '\0';
    p.m_Id = 0;
    p.m_Help = nullptr;
    p.m_Icon = nullptr;
}

/** Puts a level up object back to the start: no place, size 1. */
static inline void ClearLvupObject(CommandWork::LvupObject& p) {
    p.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
    p.m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    p.reserved_20 = 0;
    p.reserved_28 = 0;
    p.reserved_30 = 0;
    p.m_ParamDisp = 0;
    p.reserved_3c = 0;
    p.reserved_40 = 0;
    p.reserved_44 = false;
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
    m_InputReady = false;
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
    reserved_1df4 = 0;
    reserved_1df8 = 0;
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

// FAKE: defined here and not in the header: the four handles' vtables belong to this file.
mobj::MobjHandle::~MobjHandle() {}
item::ItemHandle::~ItemHandle() {}
unit::ModelHandle::~ModelHandle() {}
effect::EffectHandle::~EffectHandle() {}

/** The battle's stage, and the map in front of it. */
static inline void EntryMainMap(map::Manager* manager, const char* model) {
    map::Map* map = new map::Map(manager, manager->m_BattleWork);
    map->init("main", model, false);
    manager->m_ChrList.push_back(*map);
    manager->m_Main = map;
}

/** Adds the second model `model` of the stage. */
static inline void EntrySubMap(map::Manager* manager, const char* model) {
    map::Map* map = new map::Map(manager, manager->m_BattleWork);
    map->init("sub", model, true);
    manager->m_ChrList.push_back(*map);
    manager->m_Sub = map;
}

void BattleSetUnitPtr(BattleWork* work, s32 id, unit::BTLUNIT* unit);

/** Whether the battle stage has render parameters of its own for the battle set's stage. */
static inline bool HasStageParam(FieldBattleInfo* info) {
    const char* stageId = info->m_SetData->m_BgSetAttack->m_StageId;
    if (stageId == nullptr || stageId[0] == '\0') {
        return false;
    }
    static const char* const s_StagePrefixes[4] = {"bti_01", "bti_02", "bti_03", "bti_04"};
    char buf[256];
    std::sprintf(buf, "%s_%s", s_StagePrefixes[pouch::g_PouchData->batStageSet], stageId);
    std::string name(buf);
    return scene::g_StartupData->hasProperty(0, name.c_str(), name.size());
}

/**
 * Puts a new stage work in its starting state: every object cleared, no scripts, attacks or weapons, the
 * nozzles and the fog reset.
 */
static inline void ResetStageWork(StageWork* work) {
    for (s32 i = 0; i < STAGE_OBJECT_MAX; i++) {
        work->m_Objects[i].clear();
    }
    work->reserved_2000[0] = 0;
    work->reserved_2000[1] = 0;
    work->reserved_2000[2] = 0;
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
// FAKE: in seq_phase.cpp, so that they are calls until the link.
__attribute__((visibility("hidden"))) void ClearACResult(ACWork* ac);
__attribute__((visibility("hidden"))) void ClearACTargets(ACWork* ac);

/** Parts of the action command work's reset. */
static inline void ClearACMove(ACWork* ac) {
    ac->reserved_8a0[0] = 0;
    ac->reserved_8a0[1] = 0;
    ac->reserved_8a0[2] = 0;
    ac->reserved_8a0[3] = 0;
}

/** Clears the acrobatics part of the action command. */
static inline void ClearAcrobat(ACWork* ac) {
    ac->m_AcrobatFrame = 0.0f;
    ac->m_AcrobatStart = 0;
    ac->m_AcrobatEnd = 0;
    ac->m_AcrobatFrameMax = 0;
    ac->m_AcrobatUnit = 0;
    ac->m_AcrobatResult = 0;
    ac->m_AcrobatNgFrame = 0;
    ac->m_AcrobatResultAcrobat = 0;
    ac->m_AcrobatActive = false;
}

/** The camera's first mode, by who strikes first. */
static inline void SetInitMode(BattleCamera* cam, s32 firstAttack) {
    if (static_cast<u32>(firstAttack) > FIRSTATTACK_MONSTER_ATTACK) {
        return;
    }
    switch (firstAttack) {
    case FIRSTATTACK_NOTHING:
        cam->m_Mode = camera::BTL_CAMERA_MODE_ENCOUNTER_REGULAR;
        return;
    case FIRSTATTACK_MARIO_NORMAL_JUMP:
    case FIRSTATTACK_MARIO_KURURIN_JUMP:
    case FIRSTATTACK_MARIO_JYABARA_JUMP:
    case FIRSTATTACK_MARIO_NORMAL_HAMMER:
    case FIRSTATTACK_MARIO_KAITEN_HAMMER:
    case FIRSTATTACK_MARIO_ULTRA_HAMMER:
    case FIRSTATTACK_PARTY_KOURA_ATTACK:
    case FIRSTATTACK_PARTY_BOMB_ATTACK:
        cam->m_Mode = camera::BTL_CAMERA_MODE_ENCOUNTER_GOOD;
        return;
    case FIRSTATTACK_MONSTER_ATTACK:
        cam->m_Mode = camera::BTL_CAMERA_MODE_ENCOUNTER_BAD;
        return;
    }
}

void BattleWork::init(FieldBattleInfo* info) {
    m_Active = false;
    m_Running = false;
    m_Turn = 0;
    m_FireCheckStep = 0;
    m_SeqStage = BATTLE_STAGE_INIT;
    // Kept (possibly original): the loop is unrolled in the game.
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < 3; i++) {
        // FAKE: the two fields before m_Defeated as one word.
        *reinterpret_cast<u64*>(&m_Alliances[i]) = 0;
        m_Alliances[i].m_Defeated = false;
    }
    std::memset(m_Units, 0, sizeof(m_Units) + sizeof(m_UnitOrder) + sizeof(m_PhaseMoveTable) +
                              sizeof(m_AttackUnitId) + sizeof(m_LectureUnitId) +
                              sizeof(m_BattleFlags) + sizeof(m_BattleFlags2) + sizeof(m_SeqWaitTimer) +
                              sizeof(m_StoredExp) + sizeof(m_ShownExp) + sizeof(m_ExpCountTime) +
                              sizeof(m_SeqInit) + sizeof(m_SeqFirstAct) + sizeof(m_SeqTurn) +
                              sizeof(m_Phase) + sizeof(m_SeqMove) + sizeof(m_SeqAct) +
                              sizeof(m_SeqEnd));
    m_BattleFlags = 0;
    m_FieldBattleInfo = nullptr;
    // FAKE: the four flags of the status window as one word.
    *reinterpret_cast<u32*>(&m_StatusWindowEpilogue) = 0;
    m_StatusWindowAPRecovery = false;
    reserved_18ec = 0;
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
    reserved_24b8 = 0;
    m_NanikaLuckEvent.reset();
    // Kept (possibly original): the loop is unrolled in the game.
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < 4; i++) {
        m_ReserveItems[i].assign("ITEM_NULL");
    }
    m_FirstActSe.Invalidate();
    m_SacFrankliACResult = 0;
    m_LectureFlags = 0;
    m_LectureMessage = 0;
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
    // FAKE: the address is taken before the memset.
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
    ac->m_ResultACDefence = 0;
    ac->m_ResultCountAC = 0;
    ClearACMove(ac);
    ac->m_Step = 0;
    ac->m_Unit = nullptr;
    ac->m_Flags = 0;
    ac->m_Delay = 0.0f;
    ac->m_MainFunc = nullptr;
    ac->m_ResultFunc = nullptr;
    ac->m_DispFunc = nullptr;
    ac->m_StopFunc = nullptr;
    ClearACResult(ac);
    // FAKE: a member of type math::Vec3 would be cleared by the constructor too.
    reinterpret_cast<math::Vec3&>(ac->reserved_8c0) = fld::item::SetupZeroPos();
    ac->reserved_8d0 = 0;
    ac->reserved_8d8 = 0;
    ac->m_Weapon = nullptr;
    ClearACTargets(ac);
    ac->m_AttackAC = 0;
    // FAKE: the flags from m_TargetPositionSet to m_CounterButtonMode as two words.
    *reinterpret_cast<u32*>(&ac->m_TargetPositionSet) = 0;
    *reinterpret_cast<u16*>(&ac->m_GuardButtonMode) = 0;
    ClearAcrobat(ac);
    std::memset(&ac->m_PartyGuardTime, 0, 4 * sizeof(f32));
    ac->reserved_4a98[0].reset();
    ac->reserved_4a98[1].reset();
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
    // Kept (possibly original): the loop is unrolled in the game.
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
    g_BattleWork->m_BattleFlags2 |= BATTLEFLAG2_STAR_POINT_DISP;

    EntryMainMap(m_MapManager, info->m_StageModelName.c_str());
    const char* subModel = info->m_SubStageModelName.c_str();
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

/** Empties the audience's work. */
// FAKE: noinline: the game calls it; its callers would inline it otherwise.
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
        item.m_Item.reset();
        item.m_Mobj.reset();
        item.m_UnitModel.reset();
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
    reserved_2f394 = 0;
    m_MonsterPhaseCount = 0;
    m_PhaseReactionStep = 0;
    m_PresentItem = "ITEM_NULL";
    m_PresentResult = 0;
    m_PresentTargetId = 0;
    m_ItemThrowCount = 0;
    m_ItemThrowMax = 0;
    m_PresentHitCount = 0;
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
    m_FuseBombNum = 0;
    m_FuseBombPosition = fld::item::SetupZeroPos();
    m_FuseSound.clear();
    m_FrameCount = 0;
}

// What a request to slide Mario's status bar in or out leaves of ui::hud::StatusWork::flags.
static const u16 STATUS_KEEP_ON_CLOSE =
    static_cast<u16>(~(::ui::hud::STATUS_OPENING | ::ui::hud::STATUS_CLOSING | ::ui::hud::STATUS_OPEN_PENDING |
                       ::ui::hud::STATUS_CLOSE_PENDING));
static const u16 STATUS_KEEP_ON_OPEN = STATUS_KEEP_ON_CLOSE & ~::ui::hud::STATUS_COINS_ALONE;

/** Starts the battle of the field's set: the cursors of the menus, the reels, the stage and the units. */
void BattleWork::start() {
    static const s32 s_Reel0Cards[8] = {0, 1, 2, 1, 2, 0, 3, 4};
    static const s32 s_Reel1Cards[8] = {3, 1, 0, 1, 4, 2, 0, 2};
    static const s32 s_Reel2Cards[5] = {0, 1, 2, 3, 4};

    BattleSetData* setData = g_BattleWork->m_FieldBattleInfo->m_SetData;
    g_BattleWork->m_SeqStage = BATTLE_STAGE_INIT;
    g_BattleWork->m_SeqInit = BTLSEQ_INIT_START;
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

    if (setData->m_Flags & BATTLESET_FLAG_AC_MASTER) {
        g_BattleWork->m_BattleFlags |= BATTLE_FLAG_AC_MASTER;
        // The pouch is saved as it was and the copy in use is refilled; the badge lists are
        // cleared through the pointer read for the save.
        pouch::PouchData* saved = pouch::g_PouchData;
        pouch::g_PushedPouch = *saved;

        pouch::PouchData* pouch = pouch::g_PouchData;
        s16 prevHp = pouch->hp;
        pouch->hp = pouch->maxHp;
        if (prevHp >= 1 && pouch->maxHp <= 0) {
            if (!pouch->inBattle) {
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
    // FAKE: `__builtin_constant_p(side)` is always false; it keeps the second test of `side`.
    u32 side = pouch::g_PouchData->side;
    if (side == pouch::SIDE_MARIO || __builtin_constant_p(side)) {
        u16 flags = ::ui::hud::g_StatusWork.flags;
        if (flags & ::ui::hud::STATUS_OPENED) {
            flags = (flags & (STATUS_KEEP_ON_OPEN & ~::ui::hud::STATUS_OPENED)) | (::ui::hud::STATUS_OPENING | ::ui::hud::STATUS_OPEN_PENDING);
            ::ui::hud::g_StatusWork.flags = flags;
        } else if (flags & ::ui::hud::STATUS_OPENING) {
            flags = (flags & STATUS_KEEP_ON_OPEN) | (::ui::hud::STATUS_OPENING | ::ui::hud::STATUS_OPEN_PENDING);
            ::ui::hud::g_StatusWork.flags = flags;
        }
        if (flags & ::ui::hud::STATUS_CLOSED) {
            ::ui::hud::g_StatusWork.flags =
                (flags & (STATUS_KEEP_ON_CLOSE & ~::ui::hud::STATUS_CLOSED)) | (::ui::hud::STATUS_CLOSING | ::ui::hud::STATUS_CLOSE_PENDING);
        } else if (flags & ::ui::hud::STATUS_CLOSING) {
            ::ui::hud::g_StatusWork.flags =
                (flags & STATUS_KEEP_ON_CLOSE) | (::ui::hud::STATUS_CLOSING | ::ui::hud::STATUS_CLOSE_PENDING);
        }
    }
    if (side == pouch::SIDE_MARIO) {
        bool lesson = g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER;
        u16 set = lesson ? ::ui::hud::STATUS_CLOSING | ::ui::hud::STATUS_CLOSE_PENDING
                         : ::ui::hud::STATUS_OPENING | ::ui::hud::STATUS_OPEN_PENDING;
        u16 mask = lesson ? STATUS_KEEP_ON_CLOSE : STATUS_KEEP_ON_OPEN;
        // FAKE: both values pass an empty asm, the mask's volatile, so that the flags stored above are
        // stored and read again.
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

/** Ends the battle: deletes the units, keeps a record of the last won battles and stops what still runs. */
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
    if (!(pouch->encount.entry.flag & ENCOUNTFLAG_NO_DEAD) && !pouch->encount.flags.majinaiCoinUpDisabled) {
        BattleSetData* setData = pouch->encount.battleInfo.m_SetData;
        bool hasItem = false;
        for (s32 i = 0; i < 8; i++) {
            if (setData->m_StolenItem[i] != "ITEM_NULL") {
                hasItem = true;
            }
        }
        if (g_BattleWork->m_FieldBattleInfo->m_Result == BATTLERESULT_WIN && !hasItem) {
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

static data::ENTRYUNIT s_MarioEntryUnit = {"マリオ", unit::BTL_BELONG_PLAYER, seq::UNITMOVEPHASE_PLAYER,
    math::Vec3(-100.0f, 0.0f, -5.0f)};
static data::ENTRYUNIT s_SystemEntryUnit = {"システム", unit::BTL_BELONG_PLAYER, seq::UNITMOVEPHASE_PLAYER,
    math::Vec3(0.0f, 0.0f, 0.0f)};
/** The partners' entries. */
extern data::ENTRYUNIT g_PartyEntryUnits[PARTY_KEEP_MAX];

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
        // FAKE: the units of a battle group are declared twice (BattleSetUnit and ENTRYUNIT).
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
            unit->m_UnitFlags |= unit::UNITFLAG_ItemStolen;
            setData->m_StolenItem[unit->m_PartyNumber] = "ITEM_NULL";
            setData->m_StolenWork[unit->m_PartyNumber] = 0;
        } else if ((setData->m_Flags & BATTLESET_FLAG_NO_POSSESSION_ITEM) == 0 && setData->m_PossessionItem[i] != "ITEM_NULL") {
            unit->m_PossessionItem = setData->m_PossessionItem[i];
            unit->equipItems(1, unit->m_PossessionItem.c_str(), false);
        }
        // FAKE: the pointer to the unit's item list is kept as a word.
        unit->m_ItemList = reinterpret_cast<const unit::UnitItemEntry*>(setData->m_PartyWork[i]);
        unit->m_Hp = unit->m_MaxHp;
        unit->m_Fp = unit->m_MaxFp;
    }

    g_BattleWork->m_AttackUnitId = -1;
    g_BattleWork->m_BadgeEquippedFlags = 0;
    std::string id;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        id = pouch->equipBadges[i];
        if (id == "ITEM_BADGE_QUICK_CHANGE") {
            g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_QUICK_CHANGE;
        } else if (id == "ITEM_BADGE_HP_MIERU") {
            g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_HP_MIERU;
        } else if (id == "ITEM_BADGE_TIMING_OSHIEERU") {
            g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_TIMING_OSHIEERU;
        } else if (id == "ITEM_BADGE_HEART_DERU") {
            g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_HEART_DERU;
        } else if (id == "ITEM_BADGE_FLOWER_DERU") {
            g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_FLOWER_DERU;
        } else if (id == "ITEM_BADGE_COIN_COIN") {
            g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_COIN_COIN;
        } else if (id == "ITEM_BADGE_PIKKYORO_R") {
            g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_PIKKYORO_R;
        } else if (id == "ITEM_BADGE_PIKKYORO_B") {
            g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_PIKKYORO_B;
        } else if (id == "ITEM_BADGE_PIKKYORO_G") {
            g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_PIKKYORO_G;
        } else if (id == "ITEM_BADGE_PIKKYORO_Y") {
            g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_PIKKYORO_Y;
        } else if (id == "ITEM_BADGE_PIKKYORO_P") {
            g_BattleWork->m_BadgeEquippedFlags |= BATTLE_BADGE_PIKKYORO_P;
        }
    }
    return true;
}

BTLUNIT* GetParty(BattleWork*) {
    return g_BattleWork->getParty();
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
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
        party->getStatus(STATUS_BIG, &value, &turns);
        if (value != 0) {
            party->m_Big = true;
        }
        party->getStatus(STATUS_SMALL, &value, &turns);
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

s32 BattleWork::getPartyId(std::string kind) {
    if (kind == "UNITKIND_PARTY_CHRISTINE" || kind == "UNITKIND_ENEMY_LECTURE_CHRISTINE" ||
        kind == "UNITKIND_ENEMY_GULLIBLE_CHRISTINE" || kind == "UNITKIND_ENEMY_FAKER_CHRISTINE") {
        return pouch::PARTY_CHRISTINE;
    }
    if (kind == "UNITKIND_PARTY_NOKOTAROU" || kind == "UNITKIND_ENEMY_GULLIBLE_NOKOTAROU" ||
        kind == "UNITKIND_ENEMY_FAKER_NOKOTAROU") {
        return pouch::PARTY_NOKOTARO;
    }
    if (kind == "UNITKIND_PARTY_YOSHI" || kind == "UNITKIND_ENEMY_GULLIBLE_YOSHI" ||
        kind == "UNITKIND_ENEMY_FAKER_YOSHI") {
        return pouch::PARTY_YOSHI;
    }
    if (kind == "UNITKIND_PARTY_CLAUDA" || kind == "UNITKIND_ENEMY_GULLIBLE_CLAUDA" ||
        kind == "UNITKIND_ENEMY_FAKER_CLAUDA") {
        return pouch::PARTY_CLOUD;
    }
    if (kind == "UNITKIND_PARTY_VIVIAN" || kind == "UNITKIND_ENEMY_FAKER_VIVIAN") {
        return pouch::PARTY_VIVIAN;
    }
    if (kind == "UNITKIND_PARTY_BARREL" || kind == "UNITKIND_ENEMY_FAKER_BARREL") {
        return pouch::PARTY_BARREL;
    }
    if (kind == "UNITKIND_PARTY_CHUCHURINA" || kind == "UNITKIND_ENEMY_FAKER_CHUCHURINA") {
        return pouch::PARTY_CHUCHULINA;
    }
    // UNITKIND_NULL is compared too, but every other name gives 0 as well.
    (void)(kind == "UNITKIND_NULL");
    return 0;
}

std::string BattleWork::getPartyKind(s32 partyId) {
    switch (partyId) {
    case pouch::PARTY_CHRISTINE:
        return "UNITKIND_PARTY_CHRISTINE";
    case pouch::PARTY_NOKOTARO:
        return "UNITKIND_PARTY_NOKOTAROU";
    case pouch::PARTY_BARREL:
        return "UNITKIND_PARTY_BARREL";
    case pouch::PARTY_YOSHI:
        return "UNITKIND_PARTY_YOSHI";
    case pouch::PARTY_CLOUD:
        return "UNITKIND_PARTY_CLAUDA";
    case pouch::PARTY_VIVIAN:
        return "UNITKIND_PARTY_VIVIAN";
    case pouch::PARTY_CHUCHULINA:
        return "UNITKIND_PARTY_CHUCHURINA";
    default:
        return "UNITKIND_NULL";
    }
}

/** Takes the entry `index` out of m_AfterReactions, moving the later ones up. */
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

/** The entry `index` of the data table of `unit`, or null (BTLUNIT::getData's search). */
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

void BattleWork::consumeReserveItems() {
    for (std::string& item : m_ReserveItems) {
        if (item != "ITEM_NULL") {
            pouch::g_PouchData->removeItem(item.c_str());
        }
        item = "ITEM_NULL";
    }
}

/** The value `name` of the battle's parameter table. It must be there. */
static inline f32 FindBtlParamValue(const char* name) {
    data::ParamData* param =
        static_cast<data::ParamData*>(data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum");
    while (param->m_Name == nullptr || std::strcmp(param->m_Name, name) != 0) {
        param++;
    }
    return param->m_Value;
}

u8 BattleWork::checkMajinai() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    u8 ret = 0;
    if (pouch->majinaiCount == 0) {
        return ret;
    }
    if (pouch->majinaiLeft < 0) {
        pouch->majinaiEffect = 0;
        s32 base = static_cast<s32>(data::GetParamData("MAJINAI_TURN_BASE", 0)->m_Value);
        s32 rnd = static_cast<s32>(data::GetParamData("MAJINAI_TURN_RND", 0)->m_Value);
        s32 extra = (rnd != 0) ? std::uniform_int_distribution<s32>(0, std::abs(rnd) - 1)(math::g_RandomEngine) : 0;
        pouch->majinaiLeft = static_cast<s8>(base + extra - 1);
        return ret;
    }
    if (pouch->majinaiEffect != 0) {
        return pouch->majinaiEffect;
    }
    pouch->majinaiLeft--;
    if (pouch->majinaiLeft > 0) {
        return ret;
    }
    pouch->majinaiLeft = 0;
    if ((m_FieldBattleInfo->m_SetData->m_Flags & BATTLESET_FLAG_MAJINAI_EVENT_RATE) != 0) {
        s32 powerRate = static_cast<s32>(data::GetParamData("MJEFF_POWER_UP_RATE_EVENT", 0)->m_Value);
        s32 defRate = static_cast<s32>(data::GetParamData("MJEFF_DEFENCE_UP_RATE_EVENT", 0)->m_Value);
        f32 expRate = data::GetParamData("MJEFF_EXP_UP_RATE_EVENT", 0)->m_Value;
        expRate = pouch::g_PouchData->level < 99 ? expRate : 0.0f;
        s32 total = powerRate + defRate + static_cast<s32>(expRate);
        s32 r = (total != 0) ? std::uniform_int_distribution<s32>(0, std::abs(total) - 1)(math::g_RandomEngine) : 0;
        if (r < powerRate) {
            return pouch->majinaiEffect = MAJINAI_POWER_UP;
        } else if (r < powerRate + defRate) {
            return pouch->majinaiEffect = MAJINAI_DEFENCE_UP;
        } else {
            return pouch->majinaiEffect = MAJINAI_EXP_UP;
        }
    } else {
        s32 powerRate = static_cast<s32>(data::GetParamData("MJEFF_POWER_UP_RATE_NORMAL", 0)->m_Value);
        s32 defRate = static_cast<s32>(data::GetParamData("MJEFF_DEFENCE_UP_RATE_NORMAL", 0)->m_Value);
        f32 expRate = data::GetParamData("MJEFF_EXP_UP_RATE_NORMAL", 0)->m_Value;
        s32 coinRate = static_cast<s32>(data::GetParamData("MJEFF_COIN_UP_RATE_NORMAL", 0)->m_Value);
        expRate = pouch::g_PouchData->level < 99 ? expRate : 0.0f;
        // FAKE: always coinRate; written so that the total's last addition keeps its order.
        coinRate = __builtin_constant_p(coinRate) ? 0 : coinRate;
        s32 total = powerRate + defRate + static_cast<s32>(expRate) + coinRate;
        s32 r = (total != 0) ? std::uniform_int_distribution<s32>(0, std::abs(total) - 1)(math::g_RandomEngine) : 0;
        if (r < powerRate) {
            return pouch->majinaiEffect = MAJINAI_POWER_UP;
        } else if (r < powerRate + defRate) {
            return pouch->majinaiEffect = MAJINAI_DEFENCE_UP;
        } else if (r < powerRate + defRate + coinRate) {
            return pouch->majinaiEffect = MAJINAI_COIN_UP;
        } else {
            return pouch->majinaiEffect = MAJINAI_EXP_UP;
        }
    }
}

namespace unit {
extern __attribute__((visibility("hidden"))) res::ResHandle g_CommonScript;
}

/** How many badges of the kind `name` are worn. */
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

/** (x, y, z) with w cleared again by the copy into the item's parameters. */
static inline math::Vec3 DropPos(const math::Vec3& base, f32 y) {
    return math::Vec3(nn::util::neon::VectorZeroW(nn::util::neon::VectorSetLanes(base.get_x(), y, base.get_z())));
}

/** Drops an item into the field, one that vanishes after a while. */
static inline fld::item::ItemHandle DropFieldItem(const char* itemId, const math::Vec3& pos, f32 dir, f32 moveSpeed) {
    fld::item::SetupParam param;
    param.itemId = itemId;
    param.name = "dropitem";
    param.pos = pos;
    param.dir = dir;
    param.moveSpeed = moveSpeed;
    param.vanishType = fld::item::VANISH_TYPE_TIME;
    param.entryType = fld::item::ENTRY_TYPE_DROP;
    param.fromType = fld::item::FROM_TYPE_ENEMY;
    return fld::g_Manager->m_ItemManager->entry(&param);
}

// FAKE: an empty std::function that is never destroyed (as in party.cpp), for a call of
// as::Manager::executeContext that the game has inlined in BattleWork::drop.
struct EmptyReturnCallback {
    union {
        std::function<void(as::Context*)> func;
    };
    EmptyReturnCallback() : func() {}
    ~EmptyReturnCallback() {}
};

/** Gives the coin event its arguments and starts it. */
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
    if (setData.m_Flags & BATTLESET_FLAG_COIN_UP) {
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
        param.vanishType = fld::item::VANISH_TYPE_TIME;
        param.entryType = fld::item::ENTRY_TYPE_DROP;
        param.fromType = fld::item::FROM_TYPE_ENEMY;
        fld::g_Manager->m_ItemManager->entry(&param);
    } else if (coinCount == 0 && fpCount == 0 && hpCount == 0) {
        f32 dir = std::uniform_real_distribution<f32>(0.0f, 360.0f)(math::g_RandomEngine);
        fld::item::SetupParam param;
        param.itemId = "ITEM_USE_COIN";
        param.name = "dropitem";
        param.pos = DropPos(npcPos, dropY);
        param.dir = dir;
        param.moveSpeed = 0.1f;
        param.vanishType = fld::item::VANISH_TYPE_TIME;
        param.entryType = fld::item::ENTRY_TYPE_DROP;
        param.fromType = fld::item::FROM_TYPE_ENEMY;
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

/** Vec3::Zero() with its w cleared: each vector member starts as its x, y and z. */
static inline math::Vec3 ZeroXYZ() {
    return math::Vec3(nn::util::neon::VectorZeroW(math::Vec3::Zero()._v));
}

// FAKE: noinline keeps the call in Initialize, as in the game.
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

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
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
    std::memset(&m_WorkCount, 0, 8 * sizeof(f32));
    m_MoveDelta = math::Vec3::Zero();
    m_MoveGravity = 0.0f;
    m_MoveType = 0;
    m_ShellTurn = 0;
    m_FloatPhase = 0.0f;
    m_FloatOffsetY = 0.0f;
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

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) bool BattleWork::updateStatusWindow() {
    // Returns whether the window is to be shown. It is only used in a battle or while one starts: the field is in a
    // battle, an NPC has started one or it is being started, or the pouch says that there is one.
    fld::Manager* field = fld::g_Manager;
    if (field != nullptr && !field->m_InBattle &&
        static_cast<s32>(field->m_NpcManager->m_BattleEntries.size()) <= 0 && !field->m_BattleStarting &&
        !pouch::g_PouchData->inBattle) {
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
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
        return show;
    }
    // Mario's status bar opens or closes with the window (not while another side is played).
    u16 flags = ::ui::hud::g_StatusWork.flags;
    u16 opened = flags & (::ui::hud::STATUS_OPENING | ::ui::hud::STATUS_OPENED);
    if (show) {
        if (opened != 0 || pouch::g_PouchData->side != pouch::SIDE_MARIO) {
            return true;
        }
        ::ui::hud::StatusChangeFlags(STATUS_KEEP_ON_OPEN, ::ui::hud::STATUS_OPENING | ::ui::hud::STATUS_OPEN_PENDING);
    } else {
        if (opened == 0 || pouch::g_PouchData->side != pouch::SIDE_MARIO) {
            return false;
        }
        ::ui::hud::StatusChangeFlags(STATUS_KEEP_ON_CLOSE, ::ui::hud::STATUS_CLOSING | ::ui::hud::STATUS_CLOSE_PENDING);
    }
    return show;
}

// FAKE: noinline: the game calls it for each of the stage's objects.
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
    reserved_c8[0] = 0;
    reserved_c8[1] = 0;
    reserved_c8[2] = 0;
    reserved_c8[3] = 0;
    m_Mobj.reset();
    m_Shown = false;
}

}  // namespace btl
}  // namespace wld

// The members of gfx::Handle<wld::base::Model> belong to this file.
// Kept (possibly original): explicit instantiation: what used the class here is unknown.
template class gfx::Handle<wld::base::Model>;
