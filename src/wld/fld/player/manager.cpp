// wld::fld::player::state::Idle ... Walk (with Player's edge checks for Ototo), PlayerKey::update and
// wld::fld::player::Manager: one unit in main (0x710051c500-0x7100523420; its basic_string throw stub and
// FastAlloc<Player>'s deferred members end it). Run::update and Walk::update pass Player::isMoonGravity
// its argument (another unit). Split from player.cpp.

#include "fake.h"
#include "wld/chr/kind_cast.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/fld/player/gold_texture.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string_view>
#include "collision/dynamic_tuple.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/relay_point.h"
#include "collision/hit/result_area_hit.h"
#include "gfx/combine_albedo_scene.h"
#include "gfx/model_reflection_component.h"
#include "gfx/model_translucent_renderer.h"
#include "gfx/models/pera_chara.h"
#include "gfx/script_targets.h"
#include "wld/chr/color.h"
#include "wld/chr/pera_model.h"
#include "wld/chr/slit_model_ctrl.h"
#include "math/math.h"
#include "math/matrix.h"
#include "nn/util/util_MathEst.h"
#include "fade/fade.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/sound_signal.h"
#include "snd/effect_signal.h"
#include "sys/time/manager.h"
#include "wld/gfx_obj.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/manager.h"
#include "wld/res/res_script.h"
#include "ui/hud/hud.h"
#include "wld/fld/player/handle.h"
#include "pouch/switch.h"
#include "wld/fld/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
#include "collision/dbg/debug_flag.h"
#include "snd/data/data.h"
#include "snd/gogo_s.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/col/manager.h"
#include <random>
#include <vector>

// FAKE: main keeps checkEdge's cross product out of line in its own copy (0x710051dde0), separate
// from math::Vec3::Cross (0x7100873370), whose address vector.cpp's registration takes directly
// (adrp+add). Calling Vec3::Cross itself here emits a second linkonce copy of it, which sends that
// registration through the GOT. The original helper's name is unknown; the body is Vec3::Cross's.
namespace wld::fld::player {
inline math::Vec3 EdgeCross(const math::Vec3& a, const math::Vec3& b) {
    return math::Vec3(nn::util::neon::VectorCross(a._v, b._v));
}
}  // namespace wld::fld::player
#include "math/random.h"
#include "snd/actor.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "wld/chr/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "collision/hit/shape_obj.h"
#include "collision/hit/shape_obj_manager.h"
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "collision/special_functions.h"
#include "wld/fld/player/activate_shape.h"
#include "gfx/anim/anim_set.h"
#include "gfx/cam/viewproj.h"
#include "gfx/camera.h"
#include "gfx/grass_draw_obj.h"
#include "gfx/manager.h"
#include "gfx/models/batch_obj.h"
#include "math/angle.h"
#include "math/interp.h"
#include "snd/gobj.h"
#include "sys/system.h"
#include "wld/col/hammer_hit.h"
#include "eft/manager.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "snd/voice.h"
#include "player_local.h"
#include "global/c_collision_scene.h"
#include "dbg/draw_manager.h"
#include "gfx/cam/viewproj.h"
#include "gfx/grass_draw_obj.h"
#include "nn/util/util_Color.h"
#include "wld/base/model.h"
#include "gfx/lct/locator.h"
#include "wld/fld/col/manager.h"
#include "math/angle.h"
#include "wld/res/manager.h"
#include "wld/cam/manager.h"
#include "collision/hit/relay_point.h"
#include "math/interp.h"
#include "collision/hit/check_c_tree.h"
#include "collision/mesh/mesh_data.h"
#include "wld/fld/player/hammer.h"
#include <limits>
#include "player_local.h"

namespace wld {
namespace fld {
namespace party {
// The thread "party_hint_command" of the hint script (src/unknown/7100aa3148.cpp).
extern __attribute__((visibility("hidden"))) as::ContextHandle g_HintContext;
}  // namespace party
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// Bits of Flags::event the encounter's stop sets.
const u32 EVENT_ENCOUNT_STOP = 0x400;
const u32 EVENT_ENCOUNT = 0x800000;

// FIXME: two words of the system's key lock (0x7102520818, 0x710252081c; not mapped). Bit 1 of
// what is locked and not released stops the player's keys.
__attribute__((visibility("hidden"))) extern u32 g_KeyLockRelease;
__attribute__((visibility("hidden"))) extern u32 g_KeyLock;

// The keys of the actions the player stops while it is not free.
const u32 KEY_MASK_ACTIONS = 0xf1e0;

// The state names (defined in state_manager.cpp).
std::string_view StateNameIdle();
std::string_view StateNameInit();
std::string_view StateNameStay();
std::string_view StateNameWalk();
std::string_view StateNameRun();
std::string_view StateNameJump();
std::string_view StateNameFall();
std::string_view StateNameAirUp();
std::string_view StateNameAirDown();
std::string_view StateNameHammer();
std::string_view StateNameDamage();
std::string_view StateNameStop();
std::string_view StateNameOtoto();
std::string_view StateNameKnockBack();
std::string_view StateNamePlaneMode();
std::string_view StateNameStyleChange();
std::string_view StateNameHipAttack();
std::string_view StateNamePartyAbility();
std::string_view StateNameHammerKaiten();
std::string_view StateNameYoshiFlying();
std::string_view StateNameKoopaBreath();
std::string_view StateNameJabaraJump();
std::string_view StateNameJabaraHitFall();
std::string_view StateNameJabaraGrab();
std::string_view StateNameBeginShipMode();
std::string_view StateNameEndShipMode();
std::string_view StateNameBeginSlitMode();
std::string_view StateNameEndSlitMode();
std::string_view StateNameBeginRollMode();
std::string_view StateNameEndRollMode();
std::string_view StateNameWaterUp();
std::string_view StateNameWaterDown();
std::string_view StateNameHammerKaitenSwing();

// The state names by id, for drawDebugName (main defines the table in this unit: adrp/add).
std::string_view (*const sStateNames[STATE_NUM])() = {
    StateNameIdle,
    StateNameInit,
    StateNameStay,
    StateNameWalk,
    StateNameRun,
    StateNameJump,
    StateNameFall,
    StateNameAirUp,
    StateNameAirDown,
    StateNameHammer,
    StateNameDamage,
    StateNameStop,
    StateNameOtoto,
    StateNameKnockBack,
    StateNamePlaneMode,
    StateNameStyleChange,
    StateNameHipAttack,
    StateNamePartyAbility,
    StateNameHammerKaiten,
    StateNameYoshiFlying,
    StateNameKoopaBreath,
    StateNameJabaraJump,
    StateNameJabaraHitFall,
    StateNameJabaraGrab,
    StateNameBeginShipMode,
    StateNameEndShipMode,
    StateNameBeginSlitMode,
    StateNameEndSlitMode,
    StateNameBeginRollMode,
    StateNameEndRollMode,
    StateNameWaterUp,
    StateNameWaterDown,
    StateNameHammerKaitenSwing,
};

namespace state {

namespace {

// Player::setSlitEnterAnime (0x7100539044, the Player unit) as main inlines it here.
// FAKE: always_inline (docs/FAKES.md): main inlines the call in Run::enter, Run::update and Walk::enter;
// ThinLTO's cold call-site threshold (45, cost 100) keeps ours out of line. Walk::update still calls the
// member: some module must import it, or its strings stay private and its table becomes relative.
__attribute__((always_inline)) inline void SetSlitEnterAnime(Player* player) {
    const char* anime;
    switch (g_MoveWork.slitDepth) {
    case -1:
        anime = "隙間入る手前1";
        break;
    case -2:
        anime = "隙間入る手前2";
        break;
    case -3:
    case -4:
        anime = "隙間入る手前3";
        break;
    case 1:
        anime = "隙間入る奥1";
        break;
    case 2:
        anime = "隙間入る奥2";
        break;
    case 3:
    case 4:
        anime = "隙間入る奥3";
        break;
    default:
        return;
    }
    player->changeAnime(anime, 0.0f, 0, false, false);
}

// Player::isYoshiRide as main has it where ThinLTO inlined it from style.cpp: the name is compared
// by loads from the literal.
// FAKE: the opaque literal pointer stands for the cross-unit inlining (docs/FAKES.md).
inline __attribute__((always_inline)) bool IsYoshiRideInlined(const Player* player) {
    std::string_view name(player->m_Style->m_Name);
    if (name.size() != 14) {
        return false;
    }
    const char* yoshiRide = "MarioYoshiRide";
    FAKE_VALUE(yoshiRide);
    return std::memcmp(name.data(), yoshiRide, 14) == 0;
}

// Player::isJabaraJumpData and isJumpStandData as main has them inlined from style.cpp.
// FAKE: the opaque literal pointers, as for IsYoshiRideInlined (docs/FAKES.md).
inline __attribute__((always_inline)) bool IsJabaraJumpInlined(const Player* player) {
    std::string_view name(player->m_Jump.data->name);
    if (name.size() != 16) {
        return false;
    }
    const char* jabara = "mario_jabarajump";
    FAKE_VALUE(jabara);
    return std::memcmp(name.data(), jabara, 16) == 0;
}

inline __attribute__((always_inline)) bool IsJumpStandInlined(const Player* player) {
    std::string_view name(player->m_Jump.data->name);
    if (name.size() != 15) {
        return false;
    }
    const char* stand = "mario_jumpstand";
    FAKE_VALUE(stand);
    return std::memcmp(name.data(), stand, 15) == 0;
}

// The walk's animation: in water in Bowser's stages, the weak Ototo, the slit mode's approach to
// a gap (and the sub model's walk), and Yoshi's walk under Mario. Walk::enter and Walk::update.
// `inlineSlit`: see SetSlitEnterAnime (true for Walk::enter only; Walk::update's call is not cold).
inline __attribute__((always_inline)) void SetWalkAnime(Player* player, bool inlineSlit) {
    if (IsKoopaInWater(player)) {
        player->changeAnime("歩き(水中床)", 0.0f, 0, false, false);
        return;
    }
    if (player->m_DisablePartyAbility) {
        player->changeAnime("おっとっと弱め", 0.0f, 0, false, false);
        return;
    }
    if (player->isPeraType(chr::PERA_SLIT)) {
        if (g_MoveWork.slitDepth != 0 && static_cast<u32>(g_MoveWork.slitDepth + 4) <= 8) {
            if (inlineSlit) {
                SetSlitEnterAnime(player);
            } else {
                player->setSlitEnterAnime();
            }
        } else {
            player->changeAnime("歩き", 0.0f, 0, false, false);
        }
        player->m_SubModel->setMode(0);
        player->m_SubModel->setAnime("歩き", true);
        return;
    }
    // Main inlines Player::isYoshiRide (style.cpp, at link time) in Walk::update, not in Walk::enter.
    if (player->isYoshiRide()) {
        party::Party* yoshi = fld::g_Manager->m_PartyManager->m_Following;
        if (yoshi != nullptr) {
            yoshi->changeAnime("歩き", 0.0f, 0, false, false);
        }
    }
    player->changeAnime("歩き", 0.0f, 0, false, false);
}

}  // namespace

}  // namespace state

}  // namespace player
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {
namespace state {

// 0x710051c580
void Jump::enter(Player* player) {
    if (player->m_StateManager->m_Prev == nullptr ||
        (player->m_StateManager->m_Prev->m_Id & ~1) != 0x1e) {
        player->getStateManager()->updateJumpData();
    }

    g_MoveWork.jumpPowerNow = g_MoveWork.jumpPower;

    bool paperRelease = player->isAnime("紙解除");

    if (IsJabaraJumpInlined(player)) {
        base::Model* model = player->m_ModelLoads.m_Model.get();
        model->disableSoundSignal(true, true);
        player->changeAnime("ジャンプ", 0.0f, 0, false, false);
        model->enableSoundSignal(true, true);
    } else if (!paperRelease) {
        if (IsYoshiRideInlined(player) && pouch::g_PouchData->isSlowGo()) {
            player->changeAnime("乗せてふんばりノロノロ", 0.0f, 0, false, false);
        } else {
            player->changeAnime("ジャンプ", 0.0f, 0, false, false);
        }
    }

    if (player->m_Pera->m_Type == chr::PERA_SLIT) {
        player->m_SubModel->setMode(0);
        player->m_SubModel->setAnime("ジャンプ", true);
    }

    *reinterpret_cast<u32*>(player->m_Flags.get()) |= 1;

    if (player->m_Pera->m_Type != chr::PERA_BACKGROUND) {
        f32 stickX = (player->m_DisableMoveStickX | player->m_DisableMoveStickXSys) ? 0.0f : player->m_HitOffsetY;
        f32 stickY = (player->m_DisableMoveStickY | player->m_DisableMoveStickYSys) ? 0.0f : player->m_HitOffsetZ;
        u32 attr = player->m_AttributeFlags;
        bool slide = ((attr >= 11 && (attr - 11) < 0x39 && ((0x100000000008001ull >> (attr - 11)) & 1) != 0) ||
                      collision::dbg::g_DebugFlag.m_SlideAlways) &&
                     !collision::dbg::g_DebugFlag.m_NoSlide;
        if (player->getStateManager()->getStickLevel(stickX, stickY) == 2) {
            if (slide) {
                // On ice the jump keeps the slide: the run speed scaled by how far the facing
                // turns from it.
                f32 dir = player->m_Dir;
                player->getStateManager()->updateMoveSpeed();
                math::Vec3 dirVec;
                math::MoveDir(dirVec, 1.0f, dir);
                math::Vec3 prev = player->m_SlideVecPrev;
                math::Vec3 along = dirVec;
                if (prev.Dot(prev) != 0.0f) {
                    prev.Normalize();
                    along = prev;
                }
                f32 speed = player->getRunSpeed() * (0.5f * dirVec.Dot(along) + 0.5f);
                player->m_MoveSpeed = speed;
                math::Vec3 moveVec;
                math::MoveDir(moveVec, speed, player->m_Dir);
                player->m_SlideVec = moveVec.XZ();
                player->m_SlideVecPrev = moveVec.XZ();
            } else {
                player->getStateManager()->updateMoveSpeed();
                f32 speed = player->getMoveSpeedMax();
                player->m_MoveSpeed = speed;
                math::Vec3 moveVec;
                math::MoveDir(moveVec, speed, player->m_Dir);
                player->m_SlideVec = moveVec.XZ();
                player->m_SlideVecPrev = moveVec.XZ();
            }
        }
        player->m_NoLandSlide = slide;
    }

    g_MoveWork.waterBaseY = player->m_Position.get_y();
    player->m_Jump.falling = false;
    player->m_Jump.started = false;
    player->m_Jump.step = 0.0f;
    for (s32 i = 0; i < 4; i++) {
        player->m_Jump.params[i] = player->m_Jump.data->params[i];
    }

    f32* sys44 = reinterpret_cast<f32*>(reinterpret_cast<u8*>(player->m_SystemCtrl.get()) + 0x44);
    if (*sys44 != 0.0f) {
        player->m_Jump.params[0] = (*sys44 * 30.0f) / 60.0f;
        *sys44 = 0.0f;
    }

    u8* hitObj = reinterpret_cast<u8*>(player->m_HitObj);
    if (hitObj[0x12ce0] == 0 && hitObj[0x12ce1] == 0) {
        player->m_SystemCtrl->pushSpeed = 0.0f;
        if (hitObj[0x20] != 0) {
            math::Vec3 v = *reinterpret_cast<const math::Vec3*>(hitObj + 0x60);
            v.set_y(0.0f);
            f32 len = v.Length();
            if (len > 0.0f) {
                f32 ang = math::CalcDir(v.get_x(), v.get_z());
                player->m_SystemCtrl->pushDir = ang;
                player->m_SystemCtrl->pushSpeed = len;
            }
            // Also check mobj at hitObj + 0x24
            // The push is boosted on a map object of attribute bit 30 (the tree is held while it
            // is looked at).
            std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
            bool boost = false;
            if (tree) {
                s32 partId = *reinterpret_cast<const s32*>(reinterpret_cast<u8*>(player->m_HitObj) + 0x24);
                CCollisionSceneWiiU* scene = tree->m_MeshData->m_Scene.get();
                CMeshWiiU* mesh = (static_cast<u32>(partId) < scene->m_Model.m_MeshCount)
                                      ? &scene->m_Model.m_Meshes[partId]
                                      : scene->m_Model.m_ExtraMeshes[partId - scene->m_Model.m_MeshCount];
                mobj::MobjHandle h = mobj::GetHandle(mesh->m_Name, mobj::MobjHandle());
                mobj::Mobj* mobj = h.get();
                boost = mobj != nullptr && (mobj->m_AttributeFlags & 0x40000000u) != 0;
            }
            player->m_SystemCtrl->pushBoost = static_cast<f32>(boost);
        }
    }

    if (player->m_StatusFlags & chr::STATUS_GROUND) {
        *reinterpret_cast<math::Vec3*>(reinterpret_cast<u8*>(player->m_SystemCtrl.get()) + 0x50) =
            fld::item::SetupZeroPos();
    }

    if (IsJumpStandInlined(player)) {
        *reinterpret_cast<math::Vec3*>(reinterpret_cast<u8*>(player->m_SystemCtrl.get()) + 0x50) =
            fld::item::SetupZeroPos();
        player->m_MoveSpeed = 0.0f;
    }

    hitObj[0x12ce0] = 1;
    hitObj[0x20] = 0;
    *reinterpret_cast<math::Vec3*>(hitObj + 0x60) = math::Vec3();
    *reinterpret_cast<math::Vec3*>(hitObj + 0x70) = math::Vec3();
    *reinterpret_cast<math::Vec3*>(hitObj + 0x80) = math::Vec3();
    *reinterpret_cast<math::Vec3*>(hitObj + 0x90) = math::Vec3();
    *reinterpret_cast<math::Vec3*>(hitObj + 0xa0) = math::Vec3();
    *reinterpret_cast<u32*>(hitObj + 0xb0) = 0;
    hitObj[0x12ce1] = 0;

    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP | 0x100;

    if (player->m_Pera->m_Type != chr::PERA_DOT && !IsJabaraJumpInlined(player)) {
        player->updateHitShape();
    }

    if (player->m_Koopa2D) {
        auto* st = player->m_StateManager->m_Prev;
        if (st != nullptr && (st->m_Id & ~1) == 0x1e) {
            switch (player->getKoopa2DLevel()) {
            case 0:
                player->playSE("SE_KPA_Jump_2D_Small_Water", 1.0f, 0.0f);
                break;
            case 1:
                player->playSE("SE_KPA_Jump_2D_Water", 1.0f, 0.0f);
                break;
            case 2:
                player->playSE("SE_KPA_Jump_2D_Large1_Water", 1.0f, 0.0f);
                break;
            case 3:
                player->playSE("SE_KPA_Jump_2D_Large2_Water", 1.0f, 0.0f);
                break;
            }
        } else if (std::string_view(pouch::g_PouchData->stageName.c_str()) == "kpa_30") {
            switch (player->getKoopa2DLevel()) {
            case 0:
                player->playSE("SE_KPA_Jump_2D_Small_Seabed", 1.0f, 0.0f);
                break;
            case 1:
                player->playSE("SE_KPA_Jump_2D_Seabed", 1.0f, 0.0f);
                break;
            case 2:
                player->playSE("SE_KPA_Jump_2D_Large1_Seabed", 1.0f, 0.0f);
                break;
            case 3:
                player->playSE("SE_KPA_Jump_2D_Large2_Seabed", 1.0f, 0.0f);
                break;
            }
        } else {
            switch (player->getKoopa2DLevel()) {
            case 0:
                player->playSE("SE_KPA_Jump_2D_Small", 1.0f, 0.0f);
                break;
            case 1:
                player->playSE("SE_KPA_Jump_2D", 1.0f, 0.0f);
                break;
            case 2:
                player->playSE("SE_KPA_Jump_2D_Large1", 1.0f, 0.0f);
                break;
            case 3:
                player->playSE("SE_KPA_Jump_2D_Large2", 1.0f, 0.0f);
                break;
            }
        }
    } else if (pouch::g_PouchData->side == 2) {
        player->playSE("V_KPA_Jump", 1.0f, 0.0f);
    } else if (player->m_Pera->m_Type == chr::PERA_BACKGROUND) {
    } else if (player->m_Pera->m_Type == chr::PERA_DOT) {
        player->playSE("SE_MAR_DotMario_Jump", 1.0f, 0.0f);
    } else if (!IsJabaraJumpInlined(player) &&
               !IsYoshiRideInlined(player)) {
        player->playSE("V_MAR_Jump", 1.0f, 0.0f);
    }

    player->getStateManager()->updateHeight();
    player->getStateManager()->updateStickMove();
    player->m_SystemCtrl->fallLimitY = player->m_Position.get_y();
    *reinterpret_cast<u32*>(reinterpret_cast<u8*>(player->m_SystemCtrl.get()) + 0x22c) = 0;

    u8* sm = reinterpret_cast<u8*>(player->m_StateManager.get());
    *reinterpret_cast<u32*>(sm + 0xa0) = 0;
    sm[0xa4] = 0;
    sm[0xac] = 0;
    *reinterpret_cast<u32*>(sm + 0xa8) = 0;

    if (IsKoopaInWater(player, g_MoveWork.koopaWaterCheckScale) || IsKoopaInWater(player, 0.7f)) {
        player->m_StateManager->change(STATE_WATER_UP);
        return;
    }

    if (IsYoshiRideInlined(player) && !IsJumpStandInlined(player)) {
        player->m_StateManager->change(static_cast<PlayerStateId>(0x13));
    }
}

}  // namespace state

// 0x710051d850
bool Player::checkEdgeGround(math::Vec3* pos) {
    math::Vec3 sum = math::Vec3::Zero();
    s32 count = 0;
    for (const collision::hit::HitInfo* info : m_HitShape->hitInfos().m_Units) {
        const collision::result::ResultMeshHit* mesh = info->GetResult<collision::result::ResultMeshHit>();
        if (mesh != nullptr && (mesh->flags & 0x40) != 0 && (info->m_Group == 8 || info->m_Group == 2)) {
            const collision::result::ResultMeshHit* hit = info->GetResult<collision::result::ResultMeshHit>();
            sum += hit != nullptr ? hit->normal : math::Vec3(0.0f, 0.0f, 0.0f);
            count++;
        }
    }
    if (count > 0) {
        *pos = sum / static_cast<f32>(count);
        return true;
    }
    if (m_StateManager->m_Current == nullptr || m_StateManager->m_Current->m_Id != STATE_OTOTO) {
        return false;
    }
    math::Vec3 start = m_Position;
    start.set_y(start.get_y() + m_HitHeight * 0.5f);
    math::Vec3 end = start;
    math::MoveDir(end, m_HitWidth + 0.1f, m_Dir);
    CollisionSegment segment(start, end);
    CollisionResult result;
    u64 mask = getCollisionMask();
    if (!g_CollisionScene->checkSegment(&result, segment, nullptr, mask)) {
        return false;
    }
    if ((result.m_Hit.m_Attribute & 0x40) == 0) {
        return false;
    }
    *pos = result.m_Hit.m_Normal;
    return true;
}

// 0x710051daa0
s32 Player::checkEdge() {
    if ((m_StatusFlags & 0x40000) != 0) {
        return 0;
    }
    if (!isCountedFall()) {
        return 0;
    }
    StopWait* stop = m_StopWait.get();
    if (stop->isStop() || stop->request) {
        return 0;
    }
    if ((m_SystemFlag & (g_KeyLockRelease & ~g_KeyLock)) != 0) {
        return 0;
    }
    if ((getKey().keys.hold & KEY_WALK) == 0) {
        return 0;
    }
    math::Vec3 ground(0.0f, 0.0f, 0.0f);
    if (checkEdgeGround(&ground)) {
        math::Vec3 up(0.0f, 1.0f, 0.0f);
        math::Vec3 side;
        side = EdgeCross(up, ground);
        math::Vec3 normal = ground;
        side *= m_HitWidth * 0.5f;
        math::Vec3 center = m_Position;
        center.set_y(center.get_y() + m_HitHeight * 0.5f);
        {
            CollisionSegment segment;
            CollisionResult result;
            math::Vec3 depth = normal * -1.0f * g_ActionParam.ototoSideDepth;
            segment.m_Start = center + side;
            segment.m_End = center + side + depth;
            u64 mask = getCollisionMask();
            if (g_CollisionScene->checkSegment(&result, segment, nullptr, mask) && !(result.m_Hit.m_Attribute & 0x40)) {
                return 2;
            }
            segment.m_Start = m_Position;
            segment.m_Start.set_y(segment.m_Start.get_y() + m_HitHeight * 0.5f);
            segment.m_Start = segment.m_Start - side;
            segment.m_End = segment.m_Start + depth;
            if (g_CollisionScene->checkSegment(&result, segment, nullptr, mask) && !(result.m_Hit.m_Attribute & 0x40)) {
                return 2;
            }
        }
        f32 dx = 0.0f;
        f32 dz = 0.0f;
        math::MoveDir(dx, dz, 1.0f, m_SystemCtrl->stickAngle);
        math::Vec3 stickDir;
        stickDir.set_x(dx);
        stickDir.set_z(dz);
        f32 cosLimit = nn::util::CosEst(nn::util::DegreeToRadian(180.0f - g_ActionParam.ototoStickAngle * 0.5f));
        if (normal.Dot(stickDir) <= cosLimit) {
            return 1;
        }
    }
    return 2;
}

// 0x710051dc20
bool Player::isOtotoEdge() {
    s32 edge = checkEdge();
    if (edge == 1) {
        return true;
    }
    if (edge == 2 && m_SystemCtrl->edgeCount >= g_ActionParam.ototoCount) {
        return true;
    }
    return false;
}

namespace state {

// 0x710051dc74
void Ototo::enter(Player* player) {
    f32 y = player->m_HitOffsetY;
    f32 z = player->m_HitOffsetZ;
    player->m_OtotoPos[0] = 0.0f;
    f32 hitY = std::fabs(y);
    f32 hitZ = std::fabs(z);
    player->m_OtotoPos[1] = 0.0f;
    player->m_OtotoPos[2] = 0.0f;
    player->m_OtotoSide = false;
    player->changeAnime("おっとっと", 0.0f, 0, false, false);
    if (hitZ > hitY) {
        player->m_OtotoSide = true;
    }
    player->m_Direction.m_CorrectAngle = 0.0f;
    math::Vec3 ground(0.0f, 0.0f, 0.0f);
    f32 offset = g_ActionParam.ototoOffset;
    bool hasGround = player->checkEdgeGround(&ground);
    player->m_SystemCtrl->edgeFrame = 0;
    if (hasGround) {
        math::Vec3 side = player->getCameraSideVec();
        math::Vec3 pos = player->m_Position;
        CollisionSegment seg;
        f32 sx = pos.get_x() - offset * ground.get_x();
        f32 sz = pos.get_z() - offset * ground.get_z();
        CollisionResult result;
        math::Vec3 start(sx, pos.get_y() + player->m_HitHeight * 0.5f, sz);
        seg.m_Start = start;
        seg.m_End = start + side * 2.0f;
        u64 mask = player->getCollisionMask();
        g_CollisionScene->checkSegment(&result, seg, nullptr, mask);
        player->m_SystemCtrl->edgeCount = 0;
        player->m_MoveSpeed = 0.0f;
        player->m_SystemCtrl->dispOffsetPos.set_x(offset * -ground.get_x());
        player->m_SystemCtrl->dispOffsetPos.set_z(offset * -ground.get_z());
    } else {
        player->m_SystemCtrl->edgeCount = 0;
        player->m_MoveSpeed = 0.0f;
    }
    player->m_Flags->action |= ACTION_OTOTO;
    m_Locked = true;
    player->setSlideVec(math::Vec3Static::Zero());
    player->setSlideVec(math::Vec3Static::Zero());
    m_Se = player->playSE("V_MAR_StaggerA", 1.0f, 0.0f);
}

// 0x710051df48
void Ototo::update(Player* player) {
    u32 step = player->m_OtotoStep;
    f32 angle;
    {
        SystemCtrl* ctrl = player->m_SystemCtrl.get();
        bool releasing = false;
        f32 x = player->m_HitOffsetY;
        f32 y = player->m_HitOffsetZ;
        if (x != 0.0f || y != 0.0f) {
            f32 length = std::sqrt(x * x + y * y);
            f32 prev = math::Vec2(ctrl->stick.get_x(), ctrl->stick.get_y()).Length();
            if (prev > 0.0f && length < prev * 0.9f) {
                bool noX = player->m_DisableMoveStickX | player->m_DisableMoveStickXSys;
                bool noY = player->m_DisableMoveStickY | player->m_DisableMoveStickYSys;
                x = noX ? 0.0f : (length / prev) * player->m_SystemCtrl->stick.get_x();
                y = noY ? 0.0f : (length / prev) * player->m_SystemCtrl->stick.get_y();
                releasing = true;
            }
        }
        bool oneAxis = y == 0.0f || x == 0.0f;
        ctrl = player->m_SystemCtrl.get();
        if (!oneAxis || x == y || std::fabs(y) + std::fabs(x) >= 100.0f) {
            ctrl->stick.set_x(x);
            ctrl->stick.set_y(y);
        } else if (ctrl->stick.get_x() == 0.0f && ctrl->stick.get_y() == 0.0f) {
            ctrl->stick.set_x(x);
            ctrl->stick.set_y(y);
        } else {
            ctrl->stick.set_x(ctrl->rawStick.get_x());
            ctrl->stick.set_y(ctrl->rawStick.get_y());
        }
        player->m_SystemCtrl->rawStick.set_x(x);
        player->m_SystemCtrl->rawStick.set_y(y);
        bool noX = player->m_DisableMoveStickX | player->m_DisableMoveStickXSys;
        bool noY = player->m_DisableMoveStickY | player->m_DisableMoveStickYSys;
        f32 dx = noX ? 0.0f : player->m_SystemCtrl->stick.get_x();
        f32 dy = noY ? 0.0f : player->m_SystemCtrl->stick.get_y();
        if (player->m_Koopa2D || player->m_Pera->m_Type == chr::PERA_BACKGROUND) {
            dy = 0.0f;
        }
        if (!releasing && std::fabs(dy) < std::fabs(dx) && std::fabs(dy) < 0.375f) {
            dy = std::fabs(dy) >= 0.1875f ? dy * 0.5f : 0.0f;
        }
        f32 len = math::Vec2(dx, dy).Length();
        if (len < player->m_StickParam->runLevel && len < player->m_StickParam->walkLevel) {
            angle = -1.0f;
        } else {
            f32 stickAngle = (dx == 0.0f && dy == 0.0f) ? 0.0f : math::Atan2Deg(dx, -dy);
            angle = WrapAngle(stickAngle + player->m_ModelLoads.m_Model->getCamAngle());
        }
    }
    player->m_SystemCtrl->stickAngle = angle;
    if (step <= 1) {
        player->m_2ndRot.set_x(0.0f);
        player->m_2ndRot.set_y(0.0f);
        f32 dir = player->m_Direction.isLeft() ? 1.0f : -1.0f;
        if (player->m_OtotoMove) {
            player->m_2ndRot.set_x(player->m_2ndRot.get_x() + dir * g_ActionParam.ototoRotX);
            if (!player->m_Direction.isFrontFace()) {
                dir = -dir;
            }
            player->m_2ndRot.set_y(
                dir * std::max(player->m_SystemCtrl->edgeSpeed, g_ActionParam.ototoRotY));
        } else if (player->m_SystemCtrl->edgeSpeed != 0.0f) {
            player->m_2ndRot.set_y(dir * player->m_SystemCtrl->edgeSpeed);
        }
    }
    player->m_OtotoStep = 1;
    player->m_OtotoFrame += 1.0f;
    s32 edge = player->checkEdge();
    if (edge == 1 || (edge == 2 && player->m_SystemCtrl->edgeCount >= g_ActionParam.ototoCount)) {
        if ((player->m_StatusFlags & chr::STATUS_GROUND) &&
            !((player->m_Buttons & 0xd) != 0 && (player->m_DisabledButtons & 0xd) == 0)) {
            return;
        }
    } else if (player->m_OtotoFrame < static_cast<f32>(g_ActionParam.ototoWait)) {
        if (player->m_StatusFlags & chr::STATUS_GROUND) {
            return;
        }
    }
    m_Locked = false;
    player->changeAnime("静止", 0.0f, 0, false, false);
    player->m_StateManager->change(STATE_STAY);
    player->getStateManager()->checkModeChange();
}

// 0x710051e690
void Run::enter(Player* player) {
    if (!player->m_UsePushAnime) {
        if (IsKoopaInWater(player)) {
            player->changeAnime("歩き(水中床)", 0.0f, 0, false, false);
        } else if (player->m_DisablePartyAbility) {
            player->changeAnime("おっとっと弱め", 0.0f, 0, false, false);
        } else if (player->isPeraType(chr::PERA_SLIT)) {
            if (g_MoveWork.slitDepth != 0 && static_cast<u32>(g_MoveWork.slitDepth + 4) <= 8) {
                SetSlitEnterAnime(player);
            } else {
                math::Vec3 move = player->getDirVec() * player->m_MoveSpeed;
                // Model::getCamAngle written out: main inlines it here (the call stays out of line in
                // ours), through the handle's unchecked operator->.
                const base::Model* model = player->m_ModelLoads.m_Model.operator->();
                f32 camAngle;
                if (model->m_CamManager != nullptr) {
                    camAngle = -model->m_CamManager->current()->m_ViewAngleY;
                } else {
                    const gfx::cam::View* view = model->m_Scene->m_Camera->m_View;
                    camAngle = math::AngleABf(view->m_Eye.GetX(), view->m_Eye.GetZ(), view->m_At.GetX(),
                                              view->m_At.GetZ());
                }
                f32 angle = -camAngle * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
                f32 s = std::sin(angle);
                f32 c = std::cos(angle);
                const char* anime =
                    !(std::abs(c * move.get_x() - s * move.get_z()) <= player->getWalkSpeed())
                        ? "走り"
                        : "走り前後";
                player->changeAnime(anime, 0.0f, 0, false, false);
            }
            player->m_SubModel->setMode(0);
            player->m_SubModel->setAnime("走り", true);
        } else {
            if (player->isYoshiRide()) {
                party::Party* yoshi = fld::g_Manager->m_PartyManager->m_Following;
                if (yoshi != nullptr) {
                    yoshi->changeAnime("走り", 0.0f, 0, false, false);
                }
            }
            player->changeAnime("走り", 0.0f, 0, false, false);
        }
    }
    player->m_StatusFlags &= ~0x186u;
    player->m_Flags->action &= ~0x40u;
    player->m_SlitFrame = 0;
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    if (blend->m_NextStep != 0.0f) {
        blend->m_Step = blend->m_NextStep;
        blend->m_Target = blend->m_NextTarget;
        blend->m_NextStep = 0.0f;
        blend->m_NextTarget = 0.0f;
    }
    f32 dir = player->m_Dir;
    m_TurnTime = 0.0f;
    m_Dir = dir;
}


// 0x710051ea40
void Run::update(Player* player) {
    if (player->m_InDamageEvent || Player::isRunning(player->m_DamageEvent) ||
        Player::isRunning(player->m_SystemCtrlEvent)) {
        return;
    }
    if (!player->m_UsePushAnime) {
        if (IsKoopaInWater(player, g_MoveWork.koopaWaterCheckScale) || IsKoopaInWater(player, 0.7f)) {
            player->changeAnime("歩き(水中床)", 0.0f, 0, false, false);
        } else if (player->m_DisablePartyAbility) {
            player->changeAnime("おっとっと弱め", 0.0f, 0, false, false);
        } else if (player->isPeraType(chr::PERA_SLIT)) {
            if (g_MoveWork.slitDepth != 0 && static_cast<u32>(g_MoveWork.slitDepth + 4) <= 8) {
                SetSlitEnterAnime(player);
            } else {
                math::Vec3 vel = player->getDirVec() * player->m_MoveSpeed;
                f32 rad = -player->getCameraAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
                f32 s = std::sin(rad);
                f32 c = std::cos(rad);
                f32 side = std::fabs(c * vel.get_x() - s * vel.get_z());
                player->changeAnime(!(side <= player->getWalkSpeed()) ? "走り" : "走り前後", 0.0f, 0, false, false);
                player->setSubModelAnime("走り", true);
            }
        } else {
            if (player->isYoshiRide()) {
                party::Party* yoshi = fld::g_Manager->m_PartyManager->m_Following;
                if (yoshi != nullptr) {
                    yoshi->changeAnime("走り", 0.0f, 0, false, false);
                }
                player->changeAnime("走り", 0.0f, 0, false, false);
            } else if (player->m_Direction.m_PeraType == 11 && m_TurnTime > 0.0f) {
                player->changeAnime("方向転換", 0.0f, 0, false, false);
            } else {
                player->changeAnime("走り", 0.0f, 0, false, false);
            }
        }
    }
    if (player->isMoonGravity()) {
        if (gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get()) {
            anim->m_Speed = g_MoveWork.moonSpeedScale;
        }
    }
    if (player->m_SystemCtrl->downDokanWait >= 0.0f) {
        player->m_SystemCtrl->downDokanWait -=
            sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    }
    PlayerStateManager* manager = player->getStateManager();
    manager->checkModeChange();
    manager = player->getStateManager();
    if (!manager->m_Changed) {
        Player* owner = manager->m_Player;
        if (!owner->m_InDamageEvent && !Player::isRunning(owner->m_DamageEvent) &&
            !Player::isRunning(owner->m_SystemCtrlEvent)) {
            manager->updateMoveLevel();
            manager = player->getStateManager();
            manager->updateMoveSpeed();
            manager->updateGroundMove();
            s32 edge = player->checkEdge();
            if (edge == 1 || (edge == 2 && player->m_SystemCtrl->edgeCount >= g_ActionParam.ototoCount)) {
                player->m_SystemCtrl->edgeCount++;
                if (player->m_SystemCtrl->edgeCount >= g_ActionParam.ototoCount) {
                    player->m_SystemCtrl->edgeCount = g_ActionParam.ototoCount;
                }
            } else {
                player->m_SystemCtrl->edgeCount = 0;
            }
            player->m_SlitFrame++;
        }
    }
    player->getStateManager()->checkArea(player);
    SystemCtrl* ctrl = player->m_SystemCtrl.get();
    if (ctrl->onDownDokan && ctrl->downDokanWait > 0.0f) {
        math::Vec3 pos = player->m_Position;
        math::Vec3 diff = ctrl->downDokanPos - pos;
        diff.set_y(0.0f);
        f32 step = collision::dbg::g_DebugFlag.m_DownDokanStep;
        if (diff.LengthSquared() > step) {
            diff.Normalize();
            diff *= step;
        }
        pos += diff;
        player->m_Position = math::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
        if (player->m_HitObj != nullptr) {
            player->m_HitObj->noStepWalls = true;
        }
    } else if (player->m_HitObj != nullptr) {
        player->m_HitObj->noStepWalls = false;
    }
    if (player->m_Direction.m_PeraType == 11) {
        math::Vec3 dir = fld::item::SetupZeroPos();
        math::MoveDir(dir, 1.0f, m_Dir);
        f32 dot = dir.get_x() * player->getDirVec().get_x();
        m_TurnTime -= sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        if (m_TurnTime < 0.0f) {
            if (m_TurnTime < -10.0f && dot < 0.0f) {
                m_TurnTime = 8.0f;
            }
        } else if (dot < 0.0f) {
            m_TurnTime = 0.0f;
        }
        m_Dir = player->m_Dir;
    }
}

// 0x710051f24c
void Stay::enter(Player* player) {
    // Back from the ship mode without an immediate end: the partner comes back (again, when it
    // is hidden or still saying goodbye).
    if (player->m_SystemCtrl->shipModeEnded) {
        player->m_SystemCtrl->shipModeEnded = false;
        if (!player->m_SystemCtrl->immediateEnd) {
            party::Party* party = fld::g_Manager->m_PartyManager->m_Following;
            if (party != nullptr && (!party->isVisible() || Player::isRunning(player->m_PartyByeEvent))) {
                player->startPartyHello();
            }
        }
    }
    player->m_SystemCtrl->immediateEnd = false;
    if (player->m_JabaraJumping) {
        if (!player->m_LectureMode) {
            snd::slot::SetVolume("BGM", 1.0f, snd::data::GetDefineData("SND_FADE_BELLOWSMODE_OUT")->value.f);
        }
        player->m_JabaraJumping = false;
    }

    bool countedFall = player->isCountedFall();
    float32x4_t sticks = hid::g_Manager->m_Sticks;
    // Both lanes are taken out before the disable tests, so main moves lane 1 out of q0 first.
    f32 stickX = sticks[0];
    f32 stickY = sticks[1];
    s32 stickLevel = player->getStateManager()->getStickLevel(player->isDisableMoveStickX() ? 0.0f : stickX,
                                                              player->isDisableMoveStickY() ? 0.0f : stickY);
    m_AnimeWait = 0;
    bool danger = false;
    if (!(player->m_StatusFlags & chr::STATUS_NO_PINCH)) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        if (pouch->hp <= 5 && pouch->hp < pouch->maxHp && !player->m_DisablePinchAnim) {
            danger = true;
        }
    }

    s32 peraType = player->m_Pera->m_Type;
    if (peraType == chr::PERA_SLIT) {
        if (stickLevel != 0) {
            m_AnimeWait = 4;
        } else {
            player->changeAnime("静止", 0.0f, 0, false, false);
            player->m_SubModel->setMode(0);
            player->m_SubModel->setAnime("静止", true);
        }
        g_MoveWork.slitStopCount = 2;  // set on both paths in main
    } else if (countedFall && !player->m_LectureMode) {
        if (player->m_StopWait->request ? (player->m_StateManager->m_Prev != nullptr &&
                                           player->m_StateManager->m_Prev->m_Id == STATE_AIR_DOWN)
                                        : !Player::isRunning(player->m_StayEvent)) {
            player->changeAnime(danger ? "静止(ヘロヘロ)" : "静止", 4.0f, 0, false, false);
            if (!player->m_StopWait->isStop() && danger) {
                m_DangerVoice = player->playSE("V_MAR_Danger", 1.0f, 0.0f);
            }
        }
    } else if (player->isYoshiRide()) {
        if (stickLevel != 0) {
            m_AnimeWait = 2;
        } else {
            player->changeAnime("静止", 0.0f, 0, false, false);
        }
    } else if (peraType == chr::PERA_BACKGROUND) {
        player->changeAnime(danger ? "静止(ヘロヘロ)" : "静止", 4.0f, 0, false, false);
    } else {
        player->changeAnime("静止", 0.0f, 0, false, false);
    }

    if (player->isYoshiRide()) {
        party::Party* yoshi = fld::g_Manager->m_PartyManager->m_Following;
        if (yoshi != nullptr) {
            yoshi->changeAnime("静止", 0.0f, 0, false, false);
        }
    }

    m_DangerTime = -1.0f;
    State* prev = player->m_StateManager->m_Prev;
    if (prev != nullptr) {
        if (prev->m_Id == STATE_HAMMER && !player->m_MinigameSlitMode &&
            player->m_Pera->m_Type != chr::PERA_BACKGROUND && !player->m_Koopa2D) {
            m_DangerTime = 0.0f;
            prev = player->m_StateManager->m_Prev;
        }
        if (prev != nullptr && prev->m_Id == STATE_AIR_DOWN && !player->m_MinigameSlitMode &&
            (player->m_StatusFlags & chr::STATUS_AIRBORNE) && countedFall) {
            m_DangerTime = 0.0f;
        }
    }
    // Main re-reads the paper type here and compares it with 1 (the duct mode), not the dot mode.
    if (player->m_Pera->m_Type == chr::PERA_DUCT) {
        m_DangerTime = -1.0f;
    }

    player->m_StatusFlags = (player->m_StatusFlags & ~0x587u) | chr::STATUS_GROUND;
    player->m_Flags->action &= ~0x40u;
    if (player->m_JumpDataOnce) {
        player->m_JumpDataOnce = false;
        player->m_Jump.data = FindJumpData(player->m_Style->m_JumpDataName);
    }
    player->m_SystemCtrl->pushSpeed = 0.0f;

    // The landing squash. The tests are written land, dash, walk: the chain becomes one switch, and main
    // compares walk (3), dash (4), then land (8) with land as the fall-through.
    State* prevState = player->m_StateManager->m_Prev;
    if (prevState != nullptr) {
        if (prevState->m_Id == STATE_AIR_DOWN) {
            if (player->m_BounceEnabled) {
                player->m_Bouncing = true;
                player->m_BounceLoop = g_MoveWork.landBounceLoop;
                player->m_BounceScaleX = g_MoveWork.landBounceScaleX;
                player->m_BounceScaleY = g_MoveWork.landBounceScaleY;
                player->m_BounceFrame = 0.0f;
                player->m_BounceTime = 0.0f;
                player->m_BounceSpeed = g_MoveWork.landBounceSpeed;
            }
        } else if (prevState->m_Id == STATE_RUN) {
            if (player->m_BounceEnabled) {
                player->m_Bouncing = true;
                player->m_BounceLoop = g_MoveWork.dashBounceLoop;
                player->m_BounceScaleX = g_MoveWork.dashBounceScaleX;
                player->m_BounceScaleY = g_MoveWork.dashBounceScaleY;
                player->m_BounceFrame = 0.0f;
                player->m_BounceTime = 0.0f;
                player->m_BounceSpeed = g_MoveWork.dashBounceSpeed;
            }
        } else if (prevState->m_Id == STATE_WALK) {
            if (player->m_BounceEnabled) {
                player->m_Bouncing = true;
                player->m_BounceLoop = g_MoveWork.walkBounceLoop;
                player->m_BounceScaleX = g_MoveWork.walkBounceScaleX;
                player->m_BounceScaleY = g_MoveWork.walkBounceScaleY;
                player->m_BounceTime = 0.0f;
                player->m_BounceSpeed = g_MoveWork.walkBounceSpeed;
            }
        }
    }
    player->startStayEvent();
    m_EventStarted = true;
}

// 0x710051f88c
void Stay::update(Player* player) {
    if (!m_EventStarted) {
        g_MoveWork.fallCount = 0;
    }
    if (m_DangerTime >= 0.0f && player->m_StateManager->m_Prev != nullptr &&
        player->m_StateManager->m_Prev->m_Id == STATE_HAMMER) {
        // The spin hammer needs the second hammer or better.
        if ((hid::g_Manager->m_PadHold & hid::PAD_B) && pouch::g_PouchData->getHammerLv() >= 2) {
            m_DangerTime += 2.0f;
            if (m_DangerTime > 0.0f) {
                g_MoveWork.fallCount = 0;
                player->m_StateManager->change(STATE_KAITEN_HAMMER_START);
                return;
            }
        } else {
            m_DangerTime = -1.0f;
        }
    }
    if (m_DangerTime >= 0.0f && player->m_StateManager->m_Prev != nullptr &&
        player->m_StateManager->m_Prev->m_Id == STATE_AIR_DOWN) {
        // The spring jump needs the third boots.
        if ((hid::g_Manager->m_PadHold & hid::PAD_A) && pouch::g_PouchData->getBootsLv() == 3) {
            m_DangerTime += 2.0f;
            if (m_DangerTime >= 0.0f && (hid::g_Manager->m_PadHold & hid::PAD_A)) {
                PlayerStateManager* mgr = player->getStateManager();
                if (mgr->m_StickSpin.turned / 360.0f >= g_MoveWork.jabaraSpinMin) {
                    mgr->m_StickSpin.active = false;
                    mgr->m_StickSpin.done = false;
                    mgr->m_StickSpin.frames = 0.0f;
                    mgr->m_StickSpin.turned = g_MoveWork.jabaraSpinDefault * 360.0f;
                    player->getStateManager()->change(STATE_JABARA_JUMP);
                    g_MoveWork.fallCount = 0;
                    return;
                }
            }
            if (m_DangerTime > 2.0f) {
                PlayerStateManager* mgr = player->getStateManager();
                mgr->m_StickSpin.turned = 0.0f;
                mgr->m_StickSpin.active = false;
                mgr->m_StickSpin.done = false;
                mgr->m_StickSpin.frames = 0.0f;
                player->getStateManager()->change(STATE_JABARA_JUMP);
                g_MoveWork.fallCount = 0;
                return;
            }
        } else {
            m_DangerTime = -1.0f;
        }
    }

    if (player->m_DisablePinchAnim &&
        std::string_view(player->m_ModelLoads.m_AnimeNames[0].c_str()) == "静止(ヘロヘロ)") {
        player->changeAnime("静止", 0.0f, 0, false, false);
    }
    if (m_AnimeWait > 0 && --m_AnimeWait == 0) {
        if (player->m_Pera->m_Type == chr::PERA_SLIT) {
            player->changeAnime("静止", 0.0f, 0, false, false);
            player->m_SubModel->setMode(0);
            player->m_SubModel->setAnime("静止", true);
        } else if (player->isYoshiRide()) {
            player->changeAnime("静止", 0.0f, 0, false, false);
        }
    }
    player->m_HitObj->stayTime = std::min(
        player->m_HitObj->stayTime + sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate,
        1000.0f);
    if (player->m_SystemCtrl->onDownDokan) {
        player->m_SystemCtrl->downDokanWait = collision::dbg::g_DebugFlag.m_DownDokanWait;
    }
    player->m_SystemCtrl->staying = collision::dbg::g_DebugFlag.m_StayFlag && m_EventStarted;

    PlayerStateManager* manager = player->getStateManager();
    manager->checkModeChange();
    manager = player->getStateManager();
    if (!manager->m_Changed) {
        Player* owner = manager->m_Player;
        if (!owner->m_InDamageEvent && !Player::isRunning(owner->m_DamageEvent) &&
            !Player::isRunning(owner->m_SystemCtrlEvent)) {
            manager->updateMoveLevel();
            manager = player->getStateManager();
            manager->updateMoveSpeed();
            manager->updateGroundMove();
        }
    }
    player->getStateManager()->checkArea(player);
    SystemCtrl* ctrl = player->m_SystemCtrl.get();
    if (ctrl->onDownDokan && ctrl->downDokanWait > 0.0f) {
        math::Vec3 pos = player->m_Position;
        math::Vec3 diff = ctrl->downDokanPos - pos;
        diff.set_y(0.0f);
        f32 step = collision::dbg::g_DebugFlag.m_DownDokanStep;
        if (diff.LengthSquared() > step) {
            diff.Normalize();
            diff *= step;
        }
        pos += diff;
        player->m_Position = math::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
        if (player->m_HitObj != nullptr) {
            player->m_HitObj->noStepWalls = true;
        }
    } else if (player->m_HitObj != nullptr) {
        player->m_HitObj->noStepWalls = false;
    }

    if (!player->m_StopWait->isStop() &&
        std::string_view(player->m_ModelLoads.m_AnimeNames[0].c_str()) == "静止(ヘロヘロ)") {
        gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
        if (anim == nullptr || anim->m_IsLooped) {
            m_DangerVoice = player->playSE("V_MAR_Danger", 1.0f, 0.0f);
        }
    }
    m_EventStarted = false;
}

// 0x71005201c8
void Stay::exit(Player* player) {
    if (m_DangerVoice.isValid()) {
        m_DangerVoice.Get<snd::Voice>()->Stop(snd::Fade(0), false);
        m_DangerVoice = snd::Handle();
    }
    // The stay event keeps running while the partner's hint script runs and no partner follows.
    if (!(Player::isRunning(party::g_HintContext) && fld::g_Manager->m_PartyManager->m_Following == nullptr) &&
        Player::isRunning(player->m_StayEvent)) {
        as::g_Manager->stopContext(player->m_StayEvent, true);
    }
    if (player->m_UseFootNormal) {
        player->m_2ndRot = math::Vec3::Zero();
    }
    player->m_UseFootNormal = false;
    if (player->m_StateManager->m_Request != STATE_STOP) {
        player->m_HitObj->stayTime = 0.0f;
    }
    player->m_SystemCtrl->staying = false;
}

// 0x71005209cc
void Walk::enter(Player* player) {
    if (!player->m_UsePushAnime) {
        // The slit mode's approach is inline here (the table at 0x7100ed3968).
        SetWalkAnime(player, true);
    }
    player->m_StatusFlags &= ~0x186u;
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    if (blend->m_NextStep != 0.0f) {
        blend->m_Step = blend->m_NextStep;
        blend->m_Target = blend->m_NextTarget;
        blend->m_NextStep = 0.0f;
        blend->m_NextTarget = 0.0f;
    }
}

// 0x7100520c70
void Walk::update(Player* player) {
    // FAKE: __builtin_expect (docs/FAKES.md): without it SetWalkAnime's isYoshiRide call is a cold site
    // (under 2% of the entry, threshold 45 against its cost 70) and ThinLTO leaves it out of line.
    if (__builtin_expect(player->m_InDamageEvent || Player::isRunning(player->m_DamageEvent) ||
                             Player::isRunning(player->m_SystemCtrlEvent),
                         0)) {
        return;
    }
    if (!player->m_UsePushAnime) {
        SetWalkAnime(player, false);
    }
    if (player->isMoonGravity()) {
        if (gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get()) {
            anim->m_Speed = g_MoveWork.moonSpeedScale;
        }
    }
    if (player->m_SystemCtrl->downDokanWait >= 0.0f) {
        player->m_SystemCtrl->downDokanWait -=
            sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    }
    PlayerStateManager* manager = player->getStateManager();
    manager->checkModeChange();
    manager = player->getStateManager();
    if (!manager->m_Changed) {
        Player* owner = manager->m_Player;
        if (!owner->m_InDamageEvent && !Player::isRunning(owner->m_DamageEvent) &&
            !Player::isRunning(owner->m_SystemCtrlEvent)) {
            manager->updateMoveLevel();
            manager = player->getStateManager();
            manager->updateMoveSpeed();
            manager->updateGroundMove();
            s32 edge = player->checkEdge();
            if (edge == 1 || (edge == 2 && player->m_SystemCtrl->edgeCount >= g_ActionParam.ototoCount)) {
                player->m_SystemCtrl->edgeCount++;
                if (player->m_SystemCtrl->edgeCount >= g_ActionParam.ototoCount) {
                    player->m_SystemCtrl->edgeCount = g_ActionParam.ototoCount;
                }
            } else {
                player->m_SystemCtrl->edgeCount = 0;
            }
        }
    }
    player->getStateManager()->checkArea(player);
    SystemCtrl* ctrl = player->m_SystemCtrl.get();
    if (ctrl->onDownDokan && ctrl->downDokanWait > 0.0f) {
        math::Vec3 pos = player->m_Position;
        math::Vec3 diff = ctrl->downDokanPos - pos;
        diff.set_y(0.0f);
        f32 step = collision::dbg::g_DebugFlag.m_DownDokanStep;
        if (diff.LengthSquared() > step) {
            diff.Normalize();
            diff *= step;
        }
        pos += diff;
        player->m_Position = math::Vec3(pos.get_x(), pos.get_y(), pos.get_z());
        if (player->m_HitObj != nullptr) {
            player->m_HitObj->noStepWalls = true;
        }
    } else if (player->m_HitObj != nullptr) {
        player->m_HitObj->noStepWalls = false;
    }
}

}  // namespace state

// Not static: a local function would have its pointer argument promoted to the two fields, which
// loads them in field order (flags first); main loads m_YAccess first.
inline bool YAccessWalk(const PlayerParam* param) {
    bool on = param->m_YAccess != 0;
    bool walk = (param->m_YAccessFlags & 8) != 0;
    return on && walk;
}

// 0x7100521304
void PlayerKey::update(Player* player) {
    if ((player->m_StatusFlags & chr::STATUS_NO_CTRL) != 0 || ((g_KeyLock & ~g_KeyLockRelease) & 2) != 0) {
        keys.mask = 0xffffffff;
        keys.keep = 0x20000;
    } else {
        keys.keep = 0;
        keys.mask = player->m_Style->m_KeyMask | modeMask;
        bool jump = player->getStateManager()->isStartJump();
        if ((player->m_StatusFlags & chr::STATUS_GROUND) == 0 || jump) {
            u32 mask = keys.mask | 0x1ffec;
            keys.mask = mask;
            if (player->isPeraType(chr::PERA_SLIT) & jump) {
                mask &= ~0x400u;
                keys.mask = mask;
            }
            if ((player->m_MinigameMode && player->isState(STATE_PLANE_MODE)) || player->m_Koopa2D) {
                keys.mask = mask & ~0x40u;
            } else if (player->isState(STATE_PLANE_MODE) &&
                       static_cast<state::PlaneMode*>(player->m_StateManager->m_States[STATE_PLANE_MODE].get())
                               ->m_Step == 7) {
                keys.mask = mask & 0xffff0ebf;
            }
        } else if (!player->isFree() || (player->m_Flags->event & 0x209e) != 0 ||
                   (player->m_Flags->action & 0x7a) != 0 || (g_KeyLock & ~g_KeyLockRelease) != 0) {
            u32 mask = keys.mask | KEY_MASK_ACTIONS;
            keys.mask = mask;
            if (player->m_LectureMode) {
                keys.mask = mask & ~0x80u;
            }
        }
        u32 mask = keys.mask;
        if ((player->m_Flags->action & 2) != 0) {
            mask |= 0x1ed;
            keys.mask = mask;
        }
        PlayerParam* param = g_Manager->m_Param.get();
        u32 access = YAccessWalk(param) ? 1 : 8;
        keys.mask = access | mask;
        if (player->m_LectureMode) {
            keys.mask = player->m_LectureMask | access | mask;
        }
    }
    control->update(&keys);

    u32 trigger = keys.trigger;
    u32 off = 0;
    disabled = 0;
    if ((trigger & KEY_JUMP) != 0 && player->m_DisableJump) {
        off = KEY_JUMP;
        disabled = off;
    }
    u32 hold = keys.hold;
    if ((hold & KEY_ACCESS) != 0 && player->m_DisableAccess) {
        off |= hold & KEY_ACCESS;
        disabled = off;
    }
    if ((hold & KEY_WALK) != 0 && player->m_DisableWalk) {
        off |= KEY_WALK;
        disabled = off;
    }
    if ((trigger & KEY_HAMMER) != 0 && player->m_DisableHammer) {
        off |= trigger & KEY_HAMMER;
        disabled = off;
    }
    if ((off & 0xaaaaaaaa) == 0 && (trigger & KEY_ACCESS) != 0) {
        PlayerParam* param = g_Manager->m_Param.get();
        u32 walk = YAccessWalk(param) ? (off | KEY_WALK) : off;
        off = (walk & 0x55555555) | KEY_MASK_ACTIONS;
        disabled = off;
    }
    // An action pressed but not turned off turns the others off.
    bool hammerFree = (trigger & KEY_HAMMER) == 0 || (off & KEY_HAMMER) != 0;
    u32 afterHammer = hammerFree ? off : ((off & 0xffff0e10) | 0xf1eb);
    bool jumpFree = (afterHammer & KEY_JUMP) != 0 || (trigger & KEY_JUMP) == 0;
    u32 afterJump = jumpFree ? afterHammer : ((off & 0xffff0e10) | 0xf1ee);
    bool free80 = (afterJump & 0x80) != 0 || (trigger & 0x80) == 0;
    u32 after80 = free80 ? afterJump : ((afterJump & 0xffff0e10) | 0xf16f);
    bool free20 = (after80 & 0x20) != 0 || (trigger & 0x20) == 0;
    if (!free20) {
        after80 = (afterJump & 0xffff0e10) | 0xf1cf;
    }
    bool free100 = (after80 & 0x100) != 0 || (trigger & 0x100) == 0;
    u32 result = free100 ? after80 : ((after80 & 0xffff0e10) | 0xf0ef);
    bool freeF040 = (result & 0xf040) != 0 || (trigger & 0xf040) == 0;
    if (!freeF040) {
        result = (after80 & 0xffff0e10) | 0x1af;
    }
    if (!hammerFree || !jumpFree || !free80 || !free20 || !free100 || !freeF040) {
        disabled = result;
    }
    if (forceTimer > 0) {
        disabled = forceMask | result;
        forceTimer--;
    } else {
        forceMask = 0;
    }
}

// 0x7100521710
Manager::~Manager() {
    m_Pool.Finalize();
}

// 0x7100521938
Manager* Manager::create(cam::RoadData* road) {
    Manager* manager = new Manager(road);
    // FAKE: see docs/FAKES.md (player Manager::create).
    FAKE_VALUE(manager);
    g_Manager = manager;
    return manager;
}

// 0x7100521c58
void Manager::remove(chr::Chr* chr) {
    m_ChrList.erase(*chr);
    Player* player = chr::KindCast<Player>(chr);
    player->~Player();
    m_Pool.Free(player);
}

// 0x7100521dd4
void Manager::drawDebugName() {
    if (m_DrawDebugName > 0) {
        dbg::g_DrawManager->m_Style2D->m_Mode = 0;
        dbg::g_DrawManager->m_Style2D->m_Color = math::Vec4(0.0f, 0.0f, 0.0f, 0.8f);
        std::list<chr::Chr*> chrs = getChrList();
        std::list<std::list<chr::Chr*>> groups;
        for (chr::Chr*& chr : chrs) {
            bool joined;  // declared before the range test (its lifetime starts first, as in main)
            {
                math::Vec3 pos = chr->m_Position;
                if (!isDebugDrawRange(pos) || !isDebugDrawTarget(chr)) {
                    continue;
                }
            }
            joined = false;
            for (std::list<chr::Chr*>& group : groups) {
                math::Vec3 d = group.front()->m_Position - chr->m_Position;
                if (d.LengthSquared() <= 1.0f) {
                    group.push_back(chr);
                    joined = true;
                    break;
                }
            }
            if (!joined) {
                std::list<chr::Chr*> group;
                group.push_back(chr);
                groups.push_back(group);
            }
        }
        for (std::list<chr::Chr*>& group : groups) {
            // The group's screen position (the text drawn at it is left out of the release build).
            {
                nn::util::Vector3f screen;  // not zeroed (main stores nothing to it before the call)
                math::Vec3 world = group.front()->m_Position;
                group.front()->m_ModelLoads.m_Model->m_Scene->m_Camera->calcScreenPos(
                    static_cast<math::Vec3*>(&screen), world);
            }
            for (chr::Chr*& chr : group) {
                std::string text;
                std::string state = "";
                if (!chr->m_ModelLoads.m_Model->m_Visible) {
                    state += "Hide";
                }
                if (chr->isCheckToHitMapLower() && !chr->isDrawn()) {
                    if (state != "") {
                        state += ", ";
                    }
                    state += "Fly";
                }
                if (state != "") {
                    state = " - " + state;
                }
                const char* id = chr->getId();
                text = std::string(chr->m_Name) + (id != nullptr ? "  [" + std::string(id) + "]" : "") + state;
                if (m_DrawDebugNameState) {
                    text += "\n";
                    text += "State[";
                    text += sStateNames[static_cast<u32>(static_cast<Player*>(chr)->m_StateManager->m_Current->m_Id)]().data();
                    text += "]";
                }
                (void)text;
            }
        }
    }
    // The plane mode's debug colours (what is drawn with them is left out of the release build).
    if (state::PlaneMode::s_Params.m_Unused22) {
        dbg::g_DrawManager->m_Style->m_Enabled = true;
        dbg::g_DrawManager->m_Style->m_Color = math::Vec4(1.0f, 0.0f, 0.0f, 0.8f);
        dbg::g_DrawManager->m_Style->m_Color = math::Vec4(0.0f, 0.0f, 1.0f, 0.8f);
    }
}

// 0x710052292c
PlayerHandle Manager::entry() {
    pouch::g_PouchData->side = pouch::g_PouchData->requestSide;
    Player* player = new (m_Pool.Alloc()) Player(this);
    player->setupStyle();
    const char* model = pouch::g_PouchData->side == pouch::SIDE_KOOPA ? "P_KPA" : "P_MAR";
    if (pouch::g_PouchData->side == pouch::SIDE_PEACH) {
        model = "P_PCH";
    }
    player->init("mario", model);
    m_ChrList.push_back(*player);
    m_Param = std::unique_ptr<PlayerParam>(new PlayerParam(player));
    return PlayerHandle(player);
}

// 0x7100522abc
PlayerHandle Manager::getPlayer() {
    chr::Chr* chr = &m_ChrList.front();
    const chr::ChrType* type = static_cast<const chr::ChrType*>(chr->getDefaultParam());
    const chr::ChrType* target = Player::GetStaticType();
    Player* player = static_cast<Player*>(chr);
    if (type != target) {
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
        if (type == nullptr) {
            player = nullptr;
        }
    }
    return PlayerHandle(player);
}

// 0x7100522c20
void Manager::encountStop(bool stop, const char* name) {
    Player* player = find(name);
    if (player == nullptr) {
        return;
    }
    if (stop) {
        m_EncountPos._v = vsetq_lane_f32(0.0f, player->m_Position._v, 3);
        StopWait* stopWait = player->m_StopWait.get();
        if ((stopWait->isStop() || stopWait->request) && stopWait->priority < 0x400) {
            player->m_Flags->event |= EVENT_ENCOUNT_STOP;
            player->m_Flags->event |= EVENT_ENCOUNT;
        }
        bool wait = false;
        if (State* state = player->m_StateManager->m_Current) {
            switch (state->m_Id) {
            case STATE_STYLE_CHANGE:
            case STATE_KAITEN_HAMMER_START:
            case STATE_JABARA_JUMP:
            case STATE_SHIP_MODE_START:
            case STATE_SHIP_MODE_END:
            case STATE_SLIT_MODE_START:
            case STATE_SLIT_MODE_END:
            case STATE_ROLL_MODE_START:
            case STATE_ROLL_MODE_END:
                wait = true;
                break;
            default:
                break;
            }
        }
        if (wait) {
            player->m_StopWait->requestStop(player, "Encount Stop", as::ContextHandle(), false, false,
                                            0x400, true, true, false, true);
        } else {
            player->m_StopWait->requestStop(player, "Encount Stop", as::ContextHandle(), false, false,
                                            0x400, false, true, false, true);
            player->m_StatusFlags |= chr::STATUS_NO_HIT_MAP;
            player->m_HitShape->enabled = false;
            player->setCheckToHitMap(false);
        }
        player->m_SystemCtrl->type = SYSTEM_CTRL_ENCOUNT;
    } else {
        if ((player->m_Flags->event & EVENT_ENCOUNT_STOP) == 0) {
            player->m_Position = m_EncountPos;
        }
        player->m_StopWait->keepFlags &= ~STOP_KEEP_HAMMER;
        player->m_StopWait->restart(player, "Encount Stop", false);
        player->m_Flags->event &= ~EVENT_ENCOUNT_STOP;
        player->m_Flags->event &= ~EVENT_ENCOUNT;
        player->m_StatusFlags &= ~chr::STATUS_NO_HIT_MAP;
        player->m_HitShape->enabled = true;
        player->setCheckToHitMap(true);
        player->m_SystemCtrl->dispOffsetMove = math::Vec3::Zero();
        player->m_SystemCtrl->dispOffsetTime = 0.0f;
        player->m_SystemCtrl->dispOffsetPos = math::Vec3::Zero();
    }
}

// The vtable's key function: with the manager's functions, as in main (create reaches the
// vtable directly).
// 0x7100522f20
const char* Manager::DebugInfo::GetName() const {
    return "";
}

// 0x7100522f2c
const char* Manager::DebugInfo::GetGroup() const {
    return "";
}

Player* Manager::find(const char* name) {
    for (chr::Chr& chr : m_ChrList) {
        if (std::strcmp(chr.m_Name, name) == 0) {
            // The character's type node, then its bases, until Player's.
            const chr::ChrType* type = static_cast<const chr::ChrType*>(chr.getDefaultParam());
            const chr::ChrType* target = Player::GetStaticType();
            if (type != target) {
                do {
                    type = type->m_Parent;
                } while (type != nullptr && type != target);
            }
            return type != nullptr ? static_cast<Player*>(&chr) : nullptr;
        }
    }
    return nullptr;
}

// The constructor is inline in create (0x7100521938).
inline Manager::Manager(cam::RoadData* road)
    : chr::Manager(road),
      m_Param(nullptr),
      m_DebugInfo(),
      unk_80(false),
      unk_81(false),
      m_HammerPeraMargin(0.0f),
      unk_88(nullptr),
      unk_90(false),
      unk_94(0.0f),
      unk_98(0.0f),
      unk_a0(),
      unk_b0(),
      m_CorrectAngle(0.0f),
      m_HammerTurnStep(0.0f),
      m_HammerTurnLimit(0.0f),
      unk_cc(0.0f),
      unk_d0(0.0f),
      unk_d4(0),
      unk_d8(0.0f),
      unk_dc(0.0f),
      unk_e0(false),
      unk_e4(0.0f),
      unk_e8(0.0f),
      unk_ec(0.0f),
      unk_f0(0.0f),
      unk_f4(0.0f),
      unk_f8(0.0f),
      unk_fc(false),
      unk_100(0.0f),
      unk_104(0.0f),
      unk_108(0),
      unk_10c(0.0f),
      m_SleepMsec(0.0f),
      unk_114(0),
      unk_118(nullptr),
      m_EncountPos(math::Vec3::Zero()) {
    m_Pool.Initialize(1, 0x20);
    m_DebugInfo.unk_8 = 0;
    m_DebugInfo.unk_c = false;
    m_DebugInfo.m_CorrectAngle = true;
    m_DebugInfo.m_HammerTurn = true;
    m_DebugInfo.m_HammerSide = true;
    m_DebugInfo.m_HammerSideClamp = true;
    m_DebugInfo.m_HammerFrontClamp = true;
    m_DebugInfo.m_HammerTurnFrame = 5.0f;
    m_DebugInfo.m_HammerPrevStick = true;
    m_DebugInfo.unk_1c = false;
    m_DebugInfo.unk_1d = false;
    m_DebugInfo.unk_1e = false;
    unk_80 = false;
    unk_81 = false;
    m_HammerPeraMargin = 40.0f;
    unk_88 = nullptr;
    unk_90 = true;
    unk_94 = 4.0f;
    unk_98 = 0.005f;
    m_CorrectAngle = 20.0f;
    m_HammerTurnStep = 20.0f;
    m_HammerTurnLimit = 20.0f;
    unk_cc = -1.0f;
    unk_d0 = -1.0f;
    unk_d4 = -1;
    unk_d8 = -1.0f;
    unk_dc = 6.0f;
    unk_e0 = true;
    unk_e4 = 4.0f;
    unk_e8 = 6.0f;
    unk_ec = 0.4f;
    unk_f0 = 0.45f;
    unk_f4 = 1.0f;
    unk_f8 = 0.875f;
    unk_fc = false;
    unk_100 = 480.0f;
    unk_104 = 300.0f;
    unk_108 = 2;
    unk_10c = 18.0f;
    m_SleepMsec = 150000.0f;
    unk_a0 = math::Vec3(0.0f, 0.0f, 0.0f);
    unk_b0 = math::Vec3(0.0f, 0.0f, 0.0f);
}

namespace state {

Idle::Idle(const char* name, s32 id) : State(name, id) {}

Init::Init(const char* name, s32 id) : State(name, id) {}

Jump::Jump(const char* name, s32 id) : State(name, id) {}

KnockBack::KnockBack(const char* name, s32 id) : State(name, id) {}

Ototo::Ototo(const char* name, s32 id) : State(name, id) {}

Stay::Stay(const char* name, s32 id) : State(name, id) {}

Run::Run(const char* name, s32 id) : State(name, id) {}

Stop::Stop(const char* name, s32 id) : State(name, id) {}

Walk::Walk(const char* name, s32 id) : State(name, id) {}

void Stop::postCollision(Player* player) {
    if (player->isOnGround()) {
        player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_GROUND;
    }
    if (m_EndHammer) {
        player->updateHammerHit();
    }
    if (m_Anime != player->m_ModelLoads.m_AnimeNames[0].c_str()) {
        m_Anime = player->m_ModelLoads.m_AnimeNames[0].c_str();
        player->setSubModelAnime(player->m_ModelLoads.m_AnimeNames[0].c_str(), false);
    }
}

void Jump::update(Player* player) {
    player->getStateManager()->updateHeight();
    player->getStateManager()->updateStickMove();
    player->getStateManager()->updateAirStick();
    if (player->isJabaraJumpData()) {
        static_cast<AirUp*>(player->m_StateManager->m_States[STATE_AIR_UP].get())->m_JabaraTime = 0.0f;
        player->m_JabaraJumping = true;
    }
    player->m_StateManager->change(STATE_AIR_UP);
}

void Stay::postCollision(Player* player) {
    player->getStateManager()->checkGroundChange();
    if (!player->isOnGround() && !(sys::GetActiveSystemFlags() & (sys::SYSTEM_FLAG_MENU | 0x2)) &&
        !player->isDamageEvent(true)) {
        player->m_StateManager->change(STATE_FALL);
        if (player->isCountedFall()) {
            g_MoveWork.fallCount++;
        }
    }
    player->getStateManager()->postCollisionCommon();
}

void KnockBack::enter(Player* player) {
    player->setSlideVec(math::Vec3Static::Zero());
    player->setSlideVec(math::Vec3Static::Zero());
}

void KnockBack::update(Player* player) {
    chr::Bound& bound = player->getBound();
    bound.update();
    if (!(bound.chr->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) && !(bound.speed > 0.0f)) {
        player->m_StateManager->change(STATE_STAY);
    }
}

void Run::postCollision(Player* player) {
    player->getStateManager()->checkGroundChange();
    if (!player->isOnGround() && !player->isDamageEvent(true)) {
        player->m_StateManager->change(STATE_FALL);
    }
    player->getStateManager()->postCollisionCommon();
}

void Walk::postCollision(Player* player) {
    player->getStateManager()->checkGroundChange();
    if (!player->isOnGround() && !player->isDamageEvent(true)) {
        player->m_StateManager->change(STATE_FALL);
    }
    player->getStateManager()->postCollisionCommon();
}

void Stop::update(Player* player) {
    if (m_EndHammer && !(player->m_StopWait->keepFlags & STOP_KEEP_HAMMER)) {
        player->endHammer();
        m_EndHammer = false;
    }
    if (!player->m_StopWait->restarting) {
        chr::HitObj* hit = player->m_HitObj;
        hit->stayTime = std::min(
            hit->stayTime + sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate, 1000.0f);
    }
}

void Stop::enter(Player* player) {
    player->m_SlitFrame = 0;
    m_EndHammer = (player->m_StopWait->keepFlags & STOP_KEEP_HAMMER) != 0;
    player->m_Flags->event |= EVENT_STOP;
    g_Manager->m_Param->reset();
    player->m_SystemCtrl->stopTime = 0.0f;
    if (player->m_StopWait->keepFlags == 1 && !(player->m_StatusFlags & chr::STATUS_GROUND)) {
        player->getStateManager()->updateHeight();
        player->getStateManager()->updateStickMove();
    }
    if (!player->m_FixAnime) {
        player->setSubModelAnime("静止", true);
    }
    m_Anime = "";
    player->m_HitObj->m_Rising = false;
    player->m_Flags->action &= ~ACTION_MOVE;
    const char* name = player->m_Style->m_JumpDataName;
    const chr::JumpData* data = static_cast<const chr::JumpData*>(
        g_Wld->m_ChrData.getAs<res::ResElf>()->getSymbol("wld::chr::s_jumpData"));
    if (data != nullptr) {
        for (;; data++) {
            if (data->name == nullptr) {
                data = nullptr;
                break;
            }
            if (std::strcmp(data->name, name) == 0) {
                break;
            }
        }
    }
    player->m_Jump.data = data;
    if (!m_EndHammer) {
        player->m_Direction.m_CorrectAngle = 0.0f;
    }
    if (!player->m_StopWait->silhouette) {
        g_Wld->m_GfxObj->m_PlayerSilhouette->setHiddenByScript(true);
    }
    if (player->m_Pera->m_Type == chr::PERA_ROLL) {
        player->resetRoll();
    }
}

void Stop::exit(Player* player) {
    if (m_EndHammer) {
        player->endHammer();
        m_EndHammer = false;
    }
    player->m_StopWait->keepFlags &= ~STOP_KEEP_HAMMER;
    const math::Vec3 zero = math::Vec3Static::Zero();
    player->setSlideVec(zero);
    player->setSlideVecFree(math::Vec3Static::Zero());
    player->m_Flags->event &= ~EVENT_STOP;
    player->m_Flags->event &= ~EVENT_STOP_WAIT;
    player->m_Flags->action &= ~ACTION_STOP;
    player->m_SystemCtrl->type = SYSTEM_CTRL_NONE;
    gfx::filters::Silhouette* silhouette = g_Wld->m_GfxObj->m_PlayerSilhouette;
    if ((silhouette->m_HideFlags & 7) != 0) {
        silhouette->m_FadeAlpha = 1.0f;
        silhouette->m_FadeTime = 0.0f;
        silhouette->m_FadeElapsed = 0.0f;
        silhouette->m_FadeState = 2;
    }
    silhouette->setHiddenByScript(false);
    StopWait* stopWait = player->m_StopWait.get();
    stopWait->silhouette = false;
    stopWait->keepStar = false;
    if (player->m_StateManager->m_Request != STATE_STAY) {
        player->m_HitObj->stayTime = 0.0f;
    }
    if (player->m_Pera->m_Type == chr::PERA_ROLL) {
        player->resetRoll();
    }
}

void Idle::enter(Player* player) {
    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_GROUND;
}

void Idle::update(Player* player) {}

void Idle::postCollision(Player* player) {}

void Idle::exit(Player* player) {}

void Init::enter(Player* player) {}

void Init::update(Player* player) {}

void Init::postCollision(Player* player) {}

void Init::exit(Player* player) {}

void Jump::postCollision(Player* player) {}

void Jump::exit(Player* player) {}

void KnockBack::postCollision(Player* player) {}

void KnockBack::exit(Player* player) {}

void Run::exit(Player* player) {}

void Walk::exit(Player* player) {}

void Ototo::exit(Player* player) {
    if (m_Se.isValid()) {
        m_Se.Get<snd::Voice>()->Stop(snd::Fade(0), false);
    }
    player->m_SystemCtrl->dispOffsetPos.set_x(0.0f);
    player->m_SystemCtrl->dispOffsetPos.set_z(0.0f);
    player->m_2ndRot = math::Vec3();
    player->stopSE("Ototo");
    player->m_Flags->action &= ~ACTION_OTOTO;
}

void Ototo::postCollision(Player* player) {
    if (player->m_StatusFlags & chr::STATUS_GROUND) {
        player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_GROUND;
    } else if (player->m_Position.get_y() < player->m_SetPos.get_y()) {
        player->m_StatusFlags =
            (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP | chr::STATUS_FALL;
    } else {
        player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP;
    }
}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld

namespace {

// FAKE: main keeps the settings' reset out of line for Manager::entry and ~Manager (0x710052292c,
// 0x7100521710), which are not matched yet; libc++ marks reset exclude_from_explicit_instantiation,
// so a used member pointer emits it here (0x71005231c0). Drop once its callers call it.
__attribute__((used)) void (std::unique_ptr<wld::fld::player::PlayerParam>::*const s_KeepParamReset)(
    wld::fld::player::PlayerParam*) noexcept = &std::unique_ptr<wld::fld::player::PlayerParam>::reset;

}  // namespace
