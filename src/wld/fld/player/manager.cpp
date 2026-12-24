// wld::fld::player::state::Idle ... Walk (with Player's edge checks for Ototo), PlayerKey::update and
// wld::fld::player::Manager.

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

// FAKE: the cross product of checkEdge as a function of its own, apart from math::Vec3::Cross, whose body it
// has. The original's name is unknown.
namespace wld::fld::player {
/** The cross product. */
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
// The thread "party_hint_command" of the hint script (src/wld/fld/party/party_hint.cpp).
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) as::ContextHandle g_HintContext;
}  // namespace party
}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {
namespace player {

// The keys that are off in the air: all but the jump, the walk, the access that needs no jump button and what the
// states of the air look for.
const u32 KEYS_OFF_IN_AIR =
    KEY_STATUS | KEYS_MENU | KEY_SHIP_MODE | KEY_SLIT_MODE | KEY_PLANE_MODE | KEY_ACCESS_NO_JUMP | KEY_HAMMER;
// The keys of which one that is pressed turns the others off (PlayerKey::update).
const u32 KEYS_EXCLUSIVE = KEYS_MENU | KEY_ACCESS | KEY_HAMMER | KEY_JUMP;
// The attribute of the map's walls over a drop: Mario staggers at them (Player::checkEdge).
const u32 ATTRIBUTE_EDGE = 0x40;

/** The state names (defined in state_manager.cpp). */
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

/** The state names by id, for drawDebugName. */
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

/** Player::setSlitEnterAnime, for the states here. */
// FAKE: always_inline: the game has the call inlined in Run::enter, Run::update and Walk::enter. Walk::update
// still calls the member.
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
    player->changeAnime(anime, 0, 0.0f, false, false);
}

/** Player::isJabaraJumpData, for the states here. */
// FAKE: the name is hidden from the compiler, which would shorten the comparison otherwise.
inline __attribute__((always_inline)) bool IsJabaraJumpInlined(const Player* player) {
    std::string_view name(player->m_Jump.data->name);
    if (name.size() != 16) {
        return false;
    }
    const char* jabara = "mario_jabarajump";
    // FAKE: keeps `jabara` a value of its own.
    FAKE_VALUE(jabara);
    return std::memcmp(name.data(), jabara, 16) == 0;
}

/**
 * The walk's animation: in water in Bowser's stages, the weak Ototo, the slit mode's approach to
 * a gap (and the sub model's walk), and Yoshi's walk under Mario. Walk::enter and Walk::update.
 * `inlineSlit`: see SetSlitEnterAnime (true for Walk::enter only; Walk::update's call is not cold).
 */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
inline __attribute__((always_inline)) void SetWalkAnime(Player* player, bool inlineSlit) {
    if (IsKoopaInWater(player)) {
        player->changeAnime("歩き(水中床)", 0, 0.0f, false, false);
        return;
    }
    if (player->m_DisablePartyAbility) {
        player->changeAnime("おっとっと弱め", 0, 0.0f, false, false);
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
            player->changeAnime("歩き", 0, 0.0f, false, false);
        }
        player->m_SubModel->setMode(0);
        player->m_SubModel->setAnime("歩き", true);
        return;
    }
    if (player->isYoshiRide()) {
        party::Party* yoshi = fld::g_Manager->m_PartyManager->m_Following;
        if (yoshi != nullptr) {
            yoshi->changeAnime("歩き", 0, 0.0f, false, false);
        }
    }
    player->changeAnime("歩き", 0, 0.0f, false, false);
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

/** Starts the jump: the plain one, the one out of Paper Mode, or the super jump. */
void Jump::enter(Player* player) {
    if (player->m_StateManager->m_Prev == nullptr ||
        (player->m_StateManager->m_Prev->m_Id & ~1) != STATE_WATER_UP) {
        player->getStateManager()->updateJumpData();
    }

    g_MoveWork.jumpPowerNow = g_MoveWork.jumpPower;

    bool paperRelease = false;
    if (player->isAnime("紙解除")) {
        // FAKE: keeps the setting of the flag apart from what follows.
        FAKE_BARRIER();
        paperRelease = true;
    }

    // The other tests call the member: at this one the paper release flag would be threaded through it.
    if (IsJabaraJumpInlined(player)) {
        base::Model* model = player->m_ModelLoads.m_Model.get();
        model->disableSoundSignal(true, true);
        player->changeAnime("ジャンプ", 0, 0.0f, false, false);
        model->enableSoundSignal(true, true);
    } else if (!paperRelease) {
        if (player->isYoshiRide() && pouch::g_PouchData->isSlowGo()) {
            player->changeAnime("乗せてふんばりノロノロ", 0, 0.0f, false, false);
        } else {
            player->changeAnime("ジャンプ", 0, 0.0f, false, false);
        }
    }

    if (player->m_Pera->m_Type == chr::PERA_SLIT) {
        player->m_SubModel->setMode(0);
        player->m_SubModel->setAnime("ジャンプ", true);
    }

    player->m_Flags->action |= ACTION_JUMP;

    if (player->m_Pera->m_Type != chr::PERA_ROLL) {
        f32 stickX = player->isDisableMoveStickX() ? 0.0f : player->m_Key.keys.stickX;
        f32 stickY = player->isDisableMoveStickY() ? 0.0f : player->m_Key.keys.stickY;
        // The slippery grounds, as in AirDown::postCollision.
        u32 material = static_cast<u32>(player->m_HitFootMaterials[0]) - COL_MATERIAL_ICE;
        bool ice = material < ICE_MATERIAL_NUM && ((ICE_MATERIALS >> material) & 1) != 0;
        collision::dbg::DebugFlag& flags = collision::dbg::g_DebugFlag;
        bool slide = ice || flags.m_SlideAlways;
        bool keep = slide && !flags.m_NoSlide;
        if (player->getStateManager()->getStickLevel(stickX, stickY) == 2) {
            if (!keep) {
                player->getStateManager()->updateMoveSpeed();
                f32 speed = player->getMoveSpeedMax();
                player->m_MoveSpeed = speed;
                math::Vec3 moveVec;
                math::MoveDir(moveVec, speed, player->m_Dir);
                player->setSlideVec(moveVec);
            } else {
                // On ice the jump keeps the slide: the run speed scaled by how far the facing
                // turns from it.
                f32 dir = player->m_Dir;
                player->getStateManager()->updateMoveSpeed();
                math::Vec3 dirVec;
                math::MoveDir(dirVec, 1.0f, dir);
                math::Vec3 along = player->m_SlideVecPrev;
                bool sliding = along.Normalize();
                math::Vec3 facing = dirVec;
                if (!sliding) {
                    along = facing;
                }
                f32 rate = 0.5f * facing.Dot(along) + 0.5f;
                f32 speed = player->getRunSpeed() * rate;
                player->m_MoveSpeed = speed;
                math::Vec3 moveVec;
                math::MoveDir(moveVec, speed, player->m_Dir);
                player->setSlideVec(moveVec);
            }
        }
        player->m_NoLandSlide = keep;
    }

    const chr::JumpData* data = player->m_Jump.data;
    g_MoveWork.waterBaseY = player->m_Position.get_y();
    std::memcpy(&player->m_Jump.params, &data->params, sizeof(player->m_Jump.params));
    player->m_Jump.falling = false;
    player->m_Jump.started = false;
    player->m_Jump.step = 0.0f;

    SystemCtrl* system = player->m_SystemCtrl.get();
    if (system->nextJumpSpeed != 0.0f) {
        player->m_Jump.speed() = (system->nextJumpSpeed * 30.0f) / 60.0f;
        system->nextJumpSpeed = 0.0f;
    }

    // FAKE: FAKE_ORDER_FLAG (the or as airborne | rising) and an even branch weight (the push stays in
    // line).
    if (__builtin_expect_with_probability(!(FAKE_ORDER_FLAG(player->m_HitObj->m_Airborne) | player->m_HitObj->m_Rising), 1, 0.5)) {
        SystemCtrl* ctrl = player->m_SystemCtrl.get();
        ctrl->pushSpeed = 0.0f;
        if (player->m_HitObj->isResolved) {
            // The push of the ground the player leaves.
            math::Vec3 push = player->m_HitObj->push;
            math::Vec3 flat(push.get_x(), push.get_y(), push.get_z());
            flat.set_y(0.0f);
            f32 speed = flat.Length();
            if (speed > 0.0f) {
                ctrl->pushDir = math::CalcDir(push.get_x(), push.get_z());
                ctrl->pushSpeed = speed;
                bool boost = false;
                {
                    std::shared_ptr<collision::hit::CheckCTree> tree = g_CollisionScene->m_Scene->m_Tree;
                    if (tree) {
                        CCollisionSceneWiiU* scene = tree->m_MeshData->m_Scene.get();
                        CMeshWiiU* mesh = scene->GetMesh(player->m_HitObj->rideMesh);
                        mobj::MobjHandle handle = mobj::GetHandle(mesh->m_ObjectName.c_str(), mobj::MobjHandle());
                        mobj::Mobj* mobj = handle.get();
                        boost = mobj != nullptr && (mobj->m_AttributeFlags & ATTR_MOVE_SPEED_UNLIMITED) != 0;
                    }
                }
                ctrl->pushBoost = boost;
            }
        }
    }

    if (player->m_StatusFlags & chr::STATUS_GROUND) {
        player->m_SystemCtrl->moveVec = fld::item::SetupZeroPos();
    }

    if (player->isJumpStandData()) {
        player->m_SystemCtrl->moveVec = fld::item::SetupZeroPos();
        player->m_MoveSpeed = 0.0f;
    }

    chr::HitObj* hit = player->m_HitObj;
    hit->m_Rising = true;
    hit->isResolved = false;
    hit->pushCount = 0;
    hit->clearPushes();
    player->m_HitObj->m_Airborne = false;

    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP | STATUS_JUMP_STARTED;

    if (player->m_Pera->m_Type != chr::PERA_DOT && !player->isJabaraJumpData()) {
        player->playJumpSE();
    }

    if (player->m_Koopa2D) {
        auto* st = player->m_StateManager->m_Prev;
        if (st != nullptr && (st->m_Id & ~1) == STATE_WATER_UP) {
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
        } else if (std::string_view(pouch::g_PouchData->mapName.c_str()) == "kpa_03") {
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
    } else if (player->m_Pera->m_Type == chr::PERA_ROLL) {
    } else if (player->m_Pera->m_Type == chr::PERA_DOT) {
        player->playSE("SE_MAR_DotMario_Jump", 1.0f, 0.0f);
    } else if (!player->isJabaraJumpData() && !player->isYoshiRide()) {
        player->playSE("V_MAR_Jump", 1.0f, 0.0f);
    }

    player->getStateManager()->updateHeight();
    player->getStateManager()->updateStickMove();
    player->m_SystemCtrl->fallLimitY = player->m_Position.get_y();
    player->m_SystemCtrl->downDokanWait = 0.0f;

    StickSpin& spin = player->getStateManager()->m_StickSpin;
    spin.turned = 0.0f;
    spin.active = false;
    spin.done = false;
    spin.frames = 0.0f;

    if (IsKoopaInWater(player, g_MoveWork.koopaWaterCheckScale) || IsKoopaInWater(player, 0.7f)) {
        player->m_StateManager->change(STATE_WATER_UP);
        return;
    }

    if (player->isYoshiRide() && !player->isJumpStandData()) {
        player->m_StateManager->change(STATE_YOSHI_FLYING);
    }
}

}  // namespace state

bool Player::checkEdgeGround(math::Vec3* pos) {
    math::Vec3 sum = math::Vec3::Zero();
    s32 count = 0;
    for (const collision::hit::HitInfo* info : m_HitShape->m_HitInfos.m_Units) {
        const collision::result::ResultMeshHit* mesh = info->GetResult<collision::result::ResultMeshHit>();
        if (mesh != nullptr && (mesh->flags & ATTRIBUTE_EDGE) != 0 &&
            (info->m_Place == collision::hit::HIT_PLACE_ONWALL || info->m_Place == collision::hit::HIT_PLACE_FRONT)) {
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
    if ((result.m_Hit.m_Attribute & ATTRIBUTE_EDGE) == 0) {
        return false;
    }
    *pos = result.m_Hit.m_Normal;
    return true;
}

s32 Player::checkEdge() {
    if ((m_StatusFlags & chr::STATUS_NO_CTRL) != 0) {
        return 0;
    }
    if (!isCountedFall()) {
        return 0;
    }
    StopWait* stop = m_StopWait.get();
    if (stop->isStop() || stop->request) {
        return 0;
    }
    if ((m_SystemFlag & sys::GetActiveSystemFlags()) != 0) {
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
            if (g_CollisionScene->checkSegment(&result, segment, nullptr, mask) && !(result.m_Hit.m_Attribute & ATTRIBUTE_EDGE)) {
                return 2;
            }
            segment.m_Start = m_Position;
            segment.m_Start.set_y(segment.m_Start.get_y() + m_HitHeight * 0.5f);
            segment.m_Start = segment.m_Start - side;
            segment.m_End = segment.m_Start + depth;
            if (g_CollisionScene->checkSegment(&result, segment, nullptr, mask) && !(result.m_Hit.m_Attribute & ATTRIBUTE_EDGE)) {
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

/** Mario teeters on an edge, forward or to the side by the stick. */
void Ototo::enter(Player* player) {
    f32 y = player->m_Key.keys.stickX;
    f32 z = player->m_Key.keys.stickY;
    player->m_OtotoStep = 0;
    f32 hitY = std::fabs(y);
    f32 hitZ = std::fabs(z);
    player->reserved_1074 = 0.0f;
    player->m_OtotoFrame = 0.0f;
    player->m_OtotoDepth = false;
    player->changeAnime("おっとっと", 0, 0.0f, false, false);
    if (hitZ > hitY) {
        player->m_OtotoDepth = true;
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

/** The character's paper shows its front face. */
static inline bool IsFrontFace(const chr::Chr& chr) {
    return chr.m_Direction.isFrontFace();
}

/** Teeters on, step by step; the stick makes Mario go over the edge or back. */
void Ototo::update(Player* player) {
    u32 step = player->m_OtotoStep;
    bool releasing = false;
    f32 x = player->m_Key.keys.stickX;
    f32 y = player->m_Key.keys.stickY;
    // A stick coming back to the centre keeps its last direction, shortened.
    if (x != 0.0f || y != 0.0f) {
        f32 length = std::sqrt(x * x + y * y);
        f32 prev =
            math::Vec2(player->m_SystemCtrl->stick.get_x(), player->m_SystemCtrl->stick.get_y()).Length();
        if (prev > 0.0f && length < prev * 0.9f) {
            f32 scale = length / prev;
            x = scale * player->m_SystemCtrl->stick.get_x();
            y = scale * player->m_SystemCtrl->stick.get_y();
            releasing = true;
        }
    }
    if ((x == 0.0f || y == 0.0f) && x != y && std::fabs(x) + std::fabs(y) < 100.0f) {
        if (player->m_SystemCtrl->stick.get_x() == 0.0f && player->m_SystemCtrl->stick.get_y() == 0.0f) {
            player->m_SystemCtrl->stick.set_x(x);
            player->m_SystemCtrl->stick.set_y(y);
        } else {
            player->m_SystemCtrl->stick.set_x(player->m_SystemCtrl->rawStick.get_x());
            player->m_SystemCtrl->stick.set_y(player->m_SystemCtrl->rawStick.get_y());
        }
    } else {
        player->m_SystemCtrl->stick.set_x(x);
        player->m_SystemCtrl->stick.set_y(y);
    }
    player->m_SystemCtrl->rawStick.set_x(x);
    player->m_SystemCtrl->rawStick.set_y(y);
    f32 dx = player->m_SystemCtrl->stick.get_x();
    f32 dy = player->m_SystemCtrl->stick.get_y();
    // A stick held almost sideways counts as sideways; one coming back to the centre is left alone.
    bool steep = !(std::fabs(dx) > std::fabs(dy));
    bool far = !(std::fabs(dy) < 0.375f);
    if (steep || far) {
        releasing = true;
    }
    if (!releasing) {
        if (std::fabs(dy) < 0.1875f) {
            dy = 0.0f;
        } else {
            dy *= 0.5f;
        }
    }
    player->m_SystemCtrl->stickAngle =
        WrapAngle(StickAngle(dx, -dy) + player->m_ModelLoads.m_Model->getCamAngle());
    if (step <= 1) {
        player->m_2ndRot = math::Vec3(0.0f, 0.0f, 0.0f);
        f32 dir = player->m_Direction.isLeft() ? 1.0f : -1.0f;
        if (player->m_OtotoDepth) {
            player->m_2ndRot.set_x(player->m_2ndRot.get_x() + dir * g_ActionParam.ototoRotX);
            if (!IsFrontFace(*player)) {
                dir = -dir;
            }
            f32 rot = g_ActionParam.ototoRotY;
            f32 edgeSpeed = player->m_SystemCtrl->edgeSpeed;
            player->m_2ndRot.set_y(dir * (edgeSpeed > rot ? edgeSpeed : rot));
        } else if (player->m_SystemCtrl->edgeSpeed != 0.0f) {
            player->m_2ndRot.set_y(dir * player->m_SystemCtrl->edgeSpeed);
        }
        step = 1;
    }
    player->m_OtotoStep = step;
    player->m_OtotoFrame += 1.0f;
    bool end = false;
    if (player->isOtotoEdge()) {
        bool pressed = (player->m_Key.keys.trigger & (KEY_ACCESS_NO_JUMP | KEY_HAMMER | KEY_JUMP)) != 0;
        bool enabled = (player->m_Key.disabled & (KEY_ACCESS_NO_JUMP | KEY_HAMMER | KEY_JUMP)) == 0;
        end = pressed && enabled;
    } else if (player->m_OtotoFrame >= static_cast<f32>(g_ActionParam.ototoWait)) {
        end = true;
    }
    if ((player->m_StatusFlags & chr::STATUS_GROUND) && !end) {
        return;
    }
    m_Locked = false;
    player->changeAnime("静止", 0, 0.0f, false, false);
    player->m_StateManager->change(STATE_STAY);
    player->getStateManager()->checkModeChange();
}

/** Starts the running animation, which depends on Yoshi, the water and Paper Mode. */
void Run::enter(Player* player) {
    if (!player->m_UsePushAnime) {
        if (IsKoopaInWater(player)) {
            player->changeAnime("歩き(水中床)", 0, 0.0f, false, false);
        } else if (player->m_DisablePartyAbility) {
            player->changeAnime("おっとっと弱め", 0, 0.0f, false, false);
        } else if (player->isPeraType(chr::PERA_SLIT)) {
            if (g_MoveWork.slitDepth != 0 && static_cast<u32>(g_MoveWork.slitDepth + 4) <= 8) {
                SetSlitEnterAnime(player);
            } else {
                math::Vec3 move = player->getDirVec() * player->m_MoveSpeed;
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
                player->changeAnime(anime, 0, 0.0f, false, false);
            }
            player->m_SubModel->setMode(0);
            player->m_SubModel->setAnime("走り", true);
        } else {
            if (player->isYoshiRide()) {
                party::Party* yoshi = fld::g_Manager->m_PartyManager->m_Following;
                if (yoshi != nullptr) {
                    yoshi->changeAnime("走り", 0, 0.0f, false, false);
                }
            }
            player->changeAnime("走り", 0, 0.0f, false, false);
        }
    }
    player->m_StatusFlags &= ~STATUS_IN_AIR_MASK;
    player->m_Flags->action &= ~ACTION_MODE_CHANGE;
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


/** Runs by the stick: the animation, the speed and the next state. */
void Run::update(Player* player) {
    if (player->m_InDamageEvent || Player::isRunning(player->m_DamageEvent) ||
        Player::isRunning(player->m_SystemCtrlEvent)) {
        return;
    }
    if (!player->m_UsePushAnime) {
        if (IsKoopaInWater(player, g_MoveWork.koopaWaterCheckScale) || IsKoopaInWater(player, 0.7f)) {
            player->changeAnime("歩き(水中床)", 0, 0.0f, false, false);
        } else if (player->m_DisablePartyAbility) {
            player->changeAnime("おっとっと弱め", 0, 0.0f, false, false);
        } else if (player->isPeraType(chr::PERA_SLIT)) {
            if (g_MoveWork.slitDepth != 0 && static_cast<u32>(g_MoveWork.slitDepth + 4) <= 8) {
                SetSlitEnterAnime(player);
            } else {
                math::Vec3 vel = player->getDirVec() * player->m_MoveSpeed;
                f32 rad = -player->getCameraAngle() * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
                f32 s = std::sin(rad);
                f32 c = std::cos(rad);
                f32 side = std::fabs(c * vel.get_x() - s * vel.get_z());
                player->changeAnime(!(side <= player->getWalkSpeed()) ? "走り" : "走り前後", 0, 0.0f, false, false);
                player->setSubModelAnime("走り", true);
            }
        } else {
            if (player->isYoshiRide()) {
                party::Party* yoshi = fld::g_Manager->m_PartyManager->m_Following;
                if (yoshi != nullptr) {
                    yoshi->changeAnime("走り", 0, 0.0f, false, false);
                }
                player->changeAnime("走り", 0, 0.0f, false, false);
            } else if (player->m_Direction.m_PeraType == chr::PeraType_DotMode && m_TurnTime > 0.0f) {
                player->changeAnime("方向転換", 0, 0.0f, false, false);
            } else {
                player->changeAnime("走り", 0, 0.0f, false, false);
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
    if (player->m_Direction.m_PeraType == chr::PeraType_DotMode) {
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

/** Mario stands still: the animation, and the partner back after the boat. */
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
    f32 stickX = sticks[0];
    f32 stickY = sticks[1];
    s32 stickLevel = player->getStateManager()->getStickLevel(player->isDisableMoveStickX() ? 0.0f : stickX,
                                                              player->isDisableMoveStickY() ? 0.0f : stickY);
    m_AnimeWait = 0;
    bool danger = false;
    if (!(player->m_StatusFlags & chr::STATUS_NO_PINCH)) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        // FAKE: bitwise `&`: both sides are always tested.
        if ((pouch->hp <= 5 & pouch->hp < pouch->maxHp) && !player->m_DisablePinchAnim) {
            danger = true;
        }
    }

    s32 peraType = player->m_Pera->m_Type;
    if (peraType == chr::PERA_SLIT) {
        if (stickLevel != 0) {
            m_AnimeWait = 4;
        } else {
            player->changeAnime("静止", 0, 0.0f, false, false);
            player->m_SubModel->setMode(0);
            player->m_SubModel->setAnime("静止", true);
        }
        g_MoveWork.slitStopCount = 2;
    } else if (countedFall && !player->m_LectureMode) {
        if (player->m_StopWait->request ? (player->m_StateManager->m_Prev != nullptr &&
                                           player->m_StateManager->m_Prev->m_Id == STATE_AIR_DOWN)
                                        : !Player::isRunning(player->m_StayEvent)) {
            player->changeAnime(danger ? "静止(ヘロヘロ)" : "静止", 0, 4.0f, false, false);
            if (!player->m_StopWait->isStop() && danger) {
                m_DangerVoice = player->playSE("V_MAR_Danger", 1.0f, 0.0f);
            }
        }
    } else if (player->isYoshiRide()) {
        if (stickLevel != 0) {
            m_AnimeWait = 2;
        } else {
            player->changeAnime("静止", 0, 0.0f, false, false);
        }
    } else if (peraType == chr::PERA_BACKGROUND) {
        player->changeAnime(danger ? "静止(ヘロヘロ)" : "静止", 0, 4.0f, false, false);
    } else {
        player->changeAnime("静止", 0, 0.0f, false, false);
    }

    if (player->isYoshiRide()) {
        party::Party* yoshi = fld::g_Manager->m_PartyManager->m_Following;
        if (yoshi != nullptr) {
            yoshi->changeAnime("静止", 0, 0.0f, false, false);
        }
    }

    m_DangerTime = -1.0f;
    State* prev = player->m_StateManager->m_Prev;
    if (prev != nullptr) {
        if (prev->m_Id == STATE_HAMMER && !player->m_MinigameSlitMode && player->isPlainStage()) {
            m_DangerTime = 0.0f;
        }
        prev = player->m_StateManager->m_Prev;
        if (prev != nullptr && prev->m_Id == STATE_AIR_DOWN && !player->m_MinigameSlitMode &&
            (player->m_StatusFlags & chr::STATUS_AIRBORNE) && countedFall) {
            m_DangerTime = 0.0f;
        }
    }
    // Main re-reads the paper type here and compares it with 1 (the duct mode), not the dot mode.
    if (player->m_Pera->m_Type == chr::PERA_DUCT) {
        m_DangerTime = -1.0f;
    }

    player->m_StatusFlags = (player->m_StatusFlags & ~(STATUS_IN_AIR_MASK | chr::STATUS_NO_HIP_ATTACK | chr::STATUS_GROUND)) | chr::STATUS_GROUND;
    player->m_Flags->action &= ~ACTION_MODE_CHANGE;
    if (player->m_JumpDataOnce) {
        player->m_JumpDataOnce = false;
        player->m_Jump.data = FindJumpData(player->m_Style->m_JumpDataName);
    }
    player->m_SystemCtrl->pushSpeed = 0.0f;

    // The landing squash.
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

/** Waits for the stick and the buttons; the held button starts the spin hammer. */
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
        player->changeAnime("静止", 0, 0.0f, false, false);
    }
    if (m_AnimeWait > 0 && --m_AnimeWait == 0) {
        if (player->m_Pera->m_Type == chr::PERA_SLIT) {
            player->changeAnime("静止", 0, 0.0f, false, false);
            player->m_SubModel->setMode(0);
            player->m_SubModel->setAnime("静止", true);
        } else if (player->isYoshiRide()) {
            player->changeAnime("静止", 0, 0.0f, false, false);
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

/** Ends what standing started: the danger voice, the event, the tilt to the ground. */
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

/** Starts the walking animation. */
void Walk::enter(Player* player) {
    if (!player->m_UsePushAnime) {
        SetWalkAnime(player, true);
    }
    player->m_StatusFlags &= ~STATUS_IN_AIR_MASK;
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    if (blend->m_NextStep != 0.0f) {
        blend->m_Step = blend->m_NextStep;
        blend->m_Target = blend->m_NextTarget;
        blend->m_NextStep = 0.0f;
        blend->m_NextTarget = 0.0f;
    }
}

/** Walks by the stick: the animation, the speed and the next state. */
void Walk::update(Player* player) {
    // Kept (possibly original): __builtin_expect: the walk goes on in most frames.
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

void PlayerKey::update(Player* player) {
    if ((player->m_StatusFlags & chr::STATUS_NO_CTRL) != 0 || (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO) != 0) {
        keys.mask = 0xffffffff;
        keys.keep = KEY_PARTY_ABILITY_HOLD;
    } else {
        keys.keep = 0;
        keys.mask = player->m_Style->m_KeyMask | modeMask;
        s32 jump = player->getStateManager()->isStartJump();
        if ((player->m_StatusFlags & chr::STATUS_GROUND) == 0 || jump) {
            u32 mask = keys.mask | KEYS_OFF_IN_AIR;
            keys.mask = mask;
            if (player->isPeraType(chr::PERA_SLIT) && jump) {
                mask &= ~KEY_SLIT_MODE;
                keys.mask = mask;
            }
            if ((player->m_MinigameMode && player->isState(STATE_PLANE_MODE)) || player->m_Koopa2D) {
                keys.mask = mask & ~KEY_MENU;
            } else if (player->isState(STATE_PLANE_MODE) &&
                       static_cast<state::PlaneMode*>(player->m_StateManager->m_States[STATE_PLANE_MODE].get())
                               ->m_Step == state::PLANE_STEP_SHORTCUT) {
                keys.mask = mask & ~(KEYS_SHORTCUT | KEY_QUICK_MENU | KEY_MENU);
            }
        } else if (!player->isFree() || (player->m_Flags->event & (EVENT_FIELD_STOP | EVENT_ITEMGET | EVENT_EVENT | EVENT_TALK | EVENT_EXIT | EVENT_ENTER)) != 0 ||
                   (player->m_Flags->action & (ACTION_MODE_CHANGE | ACTION_JABARA_CHARGE | ACTION_HIP_ATTACK | ACTION_AWAWA | ACTION_HAMMER)) != 0 || sys::GetActiveSystemFlags() != 0) {
            u32 mask = keys.mask | KEYS_MENU;
            keys.mask = mask;
            if (player->m_LectureMode) {
                keys.mask = mask & ~KEY_PARTY_ABILITY;
            }
        }
        if ((player->m_Flags->action & ACTION_HAMMER) != 0) {
            keys.mask |= KEY_QUICK_MENU | KEY_PARTY_ABILITY | KEY_MENU | KEY_PARTY_HINT | KEY_ACCESS_NO_JUMP | KEY_HAMMER |
                         KEY_JUMP;
        }
        keys.mask |= g_Manager->m_Param->isYAccessWalk() ? KEY_JUMP : KEY_ACCESS_NO_JUMP;
        if (player->m_LectureMode) {
            keys.mask |= player->m_LectureMask;
        }
    }
    shared.control->update(&keys);

    u32 trigger = keys.trigger;
    disabled = 0;
    if ((trigger & KEY_JUMP) != 0 && player->isDisableJump()) {
        disabled |= KEY_JUMP;
    }
    u32 hold = keys.hold;
    if ((hold & KEY_ACCESS) != 0 && player->isDisableAccess()) {
        disabled |= hold & KEY_ACCESS;
    }
    if ((hold & KEY_WALK) != 0 && player->isDisableWalk()) {
        disabled |= KEY_WALK;
    }
    if ((trigger & KEY_HAMMER) != 0 && player->isDisableHammer()) {
        disabled |= trigger & KEY_HAMMER;
    }
    u32 off = disabled;
    // An access turns off the menus. Of these two masks only the bits of KEY_ACCESS matter.
    if ((off & 0xaaaaaaaa) == 0 && (trigger & KEY_ACCESS) != 0) {
        u32 walk = g_Manager->m_Param->isYAccessWalk() ? (off | KEY_WALK) : off;
        off = (walk & 0x55555555) | KEYS_MENU;
        disabled = off;
    }
    // An action pressed but not turned off turns the others off.
    bool hammerFree = (trigger & KEY_HAMMER) == 0 || (off & KEY_HAMMER) != 0;
    u32 afterHammer = hammerFree ? off : ((off & ~KEYS_EXCLUSIVE) | (KEYS_EXCLUSIVE & ~KEY_HAMMER));
    bool jumpFree = (afterHammer & KEY_JUMP) != 0 || (trigger & KEY_JUMP) == 0;
    u32 afterJump = jumpFree ? afterHammer : ((off & ~KEYS_EXCLUSIVE) | (KEYS_EXCLUSIVE & ~KEY_JUMP));
    bool abilityFree = (afterJump & KEY_PARTY_ABILITY) != 0 || (trigger & KEY_PARTY_ABILITY) == 0;
    u32 afterParty =
        abilityFree ? afterJump : ((afterJump & ~KEYS_EXCLUSIVE) | (KEYS_EXCLUSIVE & ~KEY_PARTY_ABILITY));
    bool hintFree = (afterParty & KEY_PARTY_HINT) != 0 || (trigger & KEY_PARTY_HINT) == 0;
    if (!hintFree) {
        afterParty = (afterJump & ~KEYS_EXCLUSIVE) | (KEYS_EXCLUSIVE & ~KEY_PARTY_HINT);
    }
    bool quickMenuFree = (afterParty & KEY_QUICK_MENU) != 0 || (trigger & KEY_QUICK_MENU) == 0;
    u32 result = quickMenuFree ? afterParty : ((afterParty & ~KEYS_EXCLUSIVE) | (KEYS_EXCLUSIVE & ~KEY_QUICK_MENU));
    bool menuFree = (result & (KEYS_SHORTCUT | KEY_MENU)) != 0 || (trigger & (KEYS_SHORTCUT | KEY_MENU)) == 0;
    if (!menuFree) {
        result = (afterParty & ~KEYS_EXCLUSIVE) | (KEYS_EXCLUSIVE & ~(KEYS_SHORTCUT | KEY_MENU));
    }
    if (!hammerFree || !jumpFree || !abilityFree || !hintFree || !quickMenuFree || !menuFree) {
        disabled = result;
    }
    if (forceTimer > 0) {
        disabled = forceMask | result;
        forceTimer--;
    } else {
        forceMask = 0;
    }
}

Manager::~Manager() {
    m_Pool.Finalize();
}

Manager* Manager::create(cam::RoadData* road) {
    Manager* manager = new Manager(road);
    g_Manager = manager;
    return manager;
}

void Manager::remove(chr::Chr* chr) {
    m_ChrList.erase(*chr);
    Player* player = chr::KindCast<Player>(chr);
    player->~Player();
    m_Pool.Free(player);
}

void Manager::drawDebugName() {
    if (m_DrawDebugName > 0) {
        dbg::g_DrawManager->m_Style2D->m_Mode = 0;
        dbg::g_DrawManager->m_Style2D->m_Color = math::Vec4(0.0f, 0.0f, 0.0f, 0.8f);
        std::list<chr::Chr*> chrs = getChrList();
        std::list<std::list<chr::Chr*>> groups;
        for (chr::Chr*& chr : chrs) {
            bool joined;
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
                nn::util::Vector3f screen;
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
    if (state::PlaneMode::s_Params.m_DebugDraw) {
        dbg::g_DrawManager->m_Style->m_Enabled = true;
        dbg::g_DrawManager->m_Style->m_Color = math::Vec4(1.0f, 0.0f, 0.0f, 0.8f);
        dbg::g_DrawManager->m_Style->m_Color = math::Vec4(0.0f, 0.0f, 1.0f, 0.8f);
    }
}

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

void Manager::encountStop(bool stop, const char* name) {
    Player* player = find(name);
    if (player == nullptr) {
        return;
    }
    if (stop) {
        m_EncountPos._v = vsetq_lane_f32(0.0f, player->m_Position._v, 3);
        StopWait* stopWait = player->m_StopWait.get();
        if ((stopWait->isStop() || stopWait->request) && stopWait->priority < 0x400) {
            player->m_Flags->event |= EVENT_BATTLE;
            player->m_Flags->event |= EVENT_BATTLE_NO_MUTEKI;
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
            player->m_HitShape->m_Enabled = false;
            player->setCheckToHitMap(false);
        }
        player->m_SystemCtrl->type = SYSTEM_CTRL_ENCOUNT;
    } else {
        if ((player->m_Flags->event & EVENT_BATTLE) == 0) {
            player->m_Position = m_EncountPos;
        }
        player->m_StopWait->keepFlags &= ~STOP_KEEP_HAMMER;
        player->m_StopWait->restart(player, "Encount Stop", false);
        player->m_Flags->event &= ~EVENT_BATTLE;
        player->m_Flags->event &= ~EVENT_BATTLE_NO_MUTEKI;
        player->m_StatusFlags &= ~chr::STATUS_NO_HIT_MAP;
        player->m_HitShape->m_Enabled = true;
        player->setCheckToHitMap(true);
        player->m_SystemCtrl->dispOffsetMove = math::Vec3::Zero();
        player->m_SystemCtrl->dispOffsetTime = 0.0f;
        player->m_SystemCtrl->dispOffsetPos = math::Vec3::Zero();
    }
}

const char* Manager::DebugInfo::GetName() const {
    return "";
}

/** The debug list has no group. */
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

inline Manager::Manager(cam::RoadData* road)
    : chr::Manager(road),
      m_Param(nullptr),
      m_DebugInfo(),
      m_EncountPos(math::Vec3::Zero()) {
    m_Pool.Initialize(1, 0x20);
    m_DebugInfo.reserved_8 = 0;
    m_DebugInfo.reserved_c = false;
    m_DebugInfo.m_CorrectAngle = true;
    m_DebugInfo.m_HammerTurn = true;
    m_DebugInfo.m_HammerSide = true;
    m_DebugInfo.m_HammerSideClamp = true;
    m_DebugInfo.m_HammerFrontClamp = true;
    m_DebugInfo.m_HammerTurnFrame = 5.0f;
    m_DebugInfo.m_HammerPrevStick = false;
    m_DebugInfo.reserved_19 = false;
    m_DebugInfo.reserved_1a = false;
    m_DebugInfo.reserved_1b = true;
    m_DebugInfo.reserved_1d = false;
    m_DebugInfo.reserved_1c = false;
    m_DebugInfo.reserved_1e = false;
    m_DebugInfo.reserved_20 = false;
    m_DebugInfo.reserved_21 = false;
    m_DebugInfo.m_HammerPeraMargin = 40.0f;
    m_DebugInfo.reserved_28 = nullptr;
    m_DebugInfo.reserved_30 = true;
    m_DebugInfo.reserved_34 = 4.0f;
    m_DebugInfo.reserved_38 = 0.005f;
    m_DebugInfo.reserved_40 = math::Vec3(0.0f, 0.0f, 0.0f);
    m_DebugInfo.reserved_50 = 0.0f;
    m_DebugInfo.reserved_54 = 0.0f;
    m_DebugInfo.reserved_58 = 0.0f;
    m_DebugInfo.reserved_5c = 0.0f;
    m_DebugInfo.m_CorrectAngleLimit = 20.0f;
    m_DebugInfo.m_HammerTurnStep = 20.0f;
    m_DebugInfo.m_HammerTurnLimit = 20.0f;
    m_DebugInfo.reserved_6c = -1.0f;
    m_DebugInfo.reserved_70 = -1.0f;
    m_DebugInfo.reserved_74 = -1;
    m_DebugInfo.reserved_78 = -1.0f;
    m_DebugInfo.reserved_7c = 6.0f;
    m_DebugInfo.reserved_80 = true;
    m_DebugInfo.reserved_84 = 4.0f;
    m_DebugInfo.reserved_88 = 6.0f;
    m_DebugInfo.reserved_8c = 0.4f;
    m_DebugInfo.reserved_90 = 0.45f;
    m_DebugInfo.reserved_94 = 1.0f;
    m_DebugInfo.reserved_98 = 0.875f;
    m_DebugInfo.reserved_9c = false;
    m_DebugInfo.reserved_a4 = 300.0f;
    m_DebugInfo.reserved_a0 = 480.0f;
    m_DebugInfo.reserved_a8 = 2;
    m_DebugInfo.reserved_ac = 18.0f;
    m_DebugInfo.m_SleepMsec = 150000.0f;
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

/** Moves Mario by the jump and the stick. The super jump goes to its own state. */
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

/** Mario falls where there is no ground. */
void Stay::postCollision(Player* player) {
    player->getStateManager()->checkGroundChange();
    if (!player->isOnGround() && !(sys::GetActiveSystemFlags() & (sys::SYSTEM_FLAG_MENU | sys::SYSTEM_FLAG_BERO)) &&
        !player->isDamageEvent(true)) {
        player->m_StateManager->change(STATE_FALL);
        if (player->isCountedFall()) {
            g_MoveWork.fallCount++;
        }
    }
    player->getStateManager()->postCollisionCommon();
}

/** Mario is thrown back; the slide of before ends. */
void KnockBack::enter(Player* player) {
    player->setSlideVec(math::Vec3Static::Zero());
    player->setSlideVec(math::Vec3Static::Zero());
}

/** Back to standing once Mario lies still. */
void KnockBack::update(Player* player) {
    chr::Bound& bound = player->getBound();
    bound.update();
    if (!(bound.chr->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) && !(bound.speed > 0.0f)) {
        player->m_StateManager->change(STATE_STAY);
    }
}

/** Mario falls where there is no ground. */
void Run::postCollision(Player* player) {
    player->getStateManager()->checkGroundChange();
    if (!player->isOnGround() && !player->isDamageEvent(true)) {
        player->m_StateManager->change(STATE_FALL);
    }
    player->getStateManager()->postCollisionCommon();
}

/** Mario falls where there is no ground. */
void Walk::postCollision(Player* player) {
    player->getStateManager()->checkGroundChange();
    if (!player->isOnGround() && !player->isDamageEvent(true)) {
        player->m_StateManager->change(STATE_FALL);
    }
    player->getStateManager()->postCollisionCommon();
}

/** Puts the hammer away once the stop no longer keeps it, and counts how long Mario stands. */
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

/** A script or the system stops Mario: the stick, the slide and the paper model's animation stand still. */
void Stop::enter(Player* player) {
    player->m_SlitFrame = 0;
    m_EndHammer = (player->m_StopWait->keepFlags & STOP_KEEP_HAMMER) != 0;
    player->m_Flags->event |= EVENT_FIELD_STOP;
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
    player->m_Flags->action &= ~ACTION_JUMP;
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

/** Mario can move again: the hammer, the slide and the flags of the stop are cleared. */
void Stop::exit(Player* player) {
    if (m_EndHammer) {
        player->endHammer();
        m_EndHammer = false;
    }
    player->m_StopWait->keepFlags &= ~STOP_KEEP_HAMMER;
    const math::Vec3 zero = math::Vec3Static::Zero();
    player->setSlideVec(zero);
    player->setSlideVecFree(math::Vec3Static::Zero());
    player->m_Flags->event &= ~EVENT_FIELD_STOP;
    player->m_Flags->event &= ~EVENT_STEALTH;
    player->m_Flags->action &= ~ACTION_MENU;
    player->m_SystemCtrl->type = SYSTEM_CTRL_NONE;
    gfx::filters::Silhouette* silhouette = g_Wld->m_GfxObj->m_PlayerSilhouette;
    if ((silhouette->m_HideFlags & gfx::RenderObj::HIDE_MASK) != 0) {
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

/** Stops the teetering with its sound and its tilt. */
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

/** Sets the ground flags by the height Mario started at. */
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

// FAKE: a pointer to the reset of the settings' unique_ptr, which keeps it a function of its own for
// Manager::entry and ~Manager.
__attribute__((used)) void (std::unique_ptr<wld::fld::player::PlayerParam>::*const s_KeepParamReset)(
    wld::fld::player::PlayerParam*) noexcept = &std::unique_ptr<wld::fld::player::PlayerParam>::reset;

}  // namespace
