// The spring jump (wld::fld::player::state::JabaraJump): the bellows charge by turning the stick
// while A is held, and the fall after the jump hit a ceiling (JabaraHitFall).

#include <algorithm>
#include <cstring>

#include "collision/hit/check_c_tree.h"
#include "gfx/anim/anim_set.h"
#include "gfx/grass_draw_obj.h"
#include "gfx/manager.h"
#include "nn/os/os_Tick.h"
#include "script/game.h"
#include "snd/data/data.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/fld/chr_views.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

namespace {

/** The first animation of the player's model is still playing. */
bool IsAnimePlaying(Player* player) {
    gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim == nullptr) {
        return false;
    }
    gfx::AnimFrameCtrl* ctrl = anim->m_FrameCtrl;
    return ctrl != nullptr && !(ctrl->m_Frame >= ctrl->m_EndFrame);
}

/** The first animation of the player's model has reached its end (or there is none). */
bool IsAnimeEnded(Player* player) {
    gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get();
    if (anim == nullptr || anim->m_FrameCtrl == nullptr) {
        return true;
    }
    return anim->m_FrameCtrl->m_Frame >= anim->m_FrameCtrl->m_EndFrame;
}

/** The entry `name` of wld::chr::s_jumpData, or null. */
const chr::JumpData* FindJumpData(const char* name) {
    const chr::JumpData* data = static_cast<const chr::JumpData*>(
        g_Wld->m_ChrData.getAs<res::ResElf>()->getSymbol("wld::chr::s_jumpData"));
    if (data == nullptr) {
        return nullptr;
    }
    for (; data->name != nullptr; data++) {
        if (std::strcmp(data->name, name) == 0) {
            return data;
        }
    }
    return nullptr;
}

/**
 * The camera's blend moves to the charge level's (MoveWork::jabaraCameraBlend) by
 * MoveWork::jabaraCameraRate of it a frame.
 */
void SetCameraBlend(s32 level) {
    cam::Manager* manager = g_Wld->m_CamManager;
    f32 target = g_MoveWork.jabaraCameraBlend[level];
    f32 step = target * g_MoveWork.jabaraCameraRate;
    cam::CharacterBlend* blend = manager->m_CharacterBlend;
    blend->m_Target = target;
    blend->m_Step = step;
}

/** The music's volume as the bellows charge (unless in a lecture). */
void SetBellowsVolume(Player* player, f32 volume) {
    if (!player->m_LectureMode) {
        snd::slot::SetVolume("BGM", volume, snd::data::GetDefineData("SND_FADE_BELLOWSMODE_IN")->value.f);
    }
}

}  // namespace

/** Starts to charge the spring jump. */
void JabaraJump::enter(Player* player) {
    player->setDirFromCamera(true);
    player->changeAnime("睨む", 0, 0.0f, false, false);
    m_Se = player->playSE("V_MAR_Bellows_ChargeUp", 1.0f, 0.0f);
    player->m_SubModel->setMode(SubModel::MODE_BELLOWS);
    player->m_SubModel->setAnime("睨む(ループ)", true);
    player->m_Direction.m_CorrectAngle = 0.0f;
    player->m_StatusFlags = (player->m_StatusFlags & ~(chr::STATUS_GROUND | chr::STATUS_JUMP | chr::STATUS_FALL |
                                                       chr::STATUS_AIRBORNE)) |
                            chr::STATUS_GROUND;
    player->m_Flags->action |= ACTION_JABARA_CHARGE;
    m_Step = JABARA_JUMP_STEP_READY;
    m_Finished = false;
}

/**
 * The charge: each turn of the stick (past half a turn) fills it up to m_Duration; at a half and
 * at the whole it moves up a level. Letting A go jumps once it is at the top, falls back to the
 * stay before.
 */
void JabaraJump::update(Player* player) {
    if (player->m_StopWait->request) {
        player->m_StateManager->change(STATE_STAY);
        return;
    }
    f32 y = player->m_Key.keys.stickX;
    f32 z = player->m_Key.keys.stickY;
    f32 turns = player->getStateManager()->m_StickSpin.update(y, z);
    f32 extra = turns - 0.5f;
    f32 duration = m_Duration;
    f32 charge = std::fmin(std::fmax(extra, 0.0f), duration);
    if (m_Step == JABARA_JUMP_STEP_READY) {
        if (!(hid::g_Manager->m_PadHold & hid::PAD_A)) {
            player->m_StateManager->change(STATE_STAY);
            return;
        }
        if (turns >= 0.5f) {
            m_Step = JABARA_JUMP_STEP_CHARGE_1;
            player->m_SubModel->setMode(SubModel::MODE_BELLOWS);
            player->m_SubModel->setAnime("構える", true);
            player->changeAnime("ジャバラジャンプタメ1", 0, 0.0f, false, false);
            SetBellowsVolume(player, 0.9f);
            SetCameraBlend(0);
            player->startPartyBye();
        }
    }
    if (m_Step == JABARA_JUMP_STEP_CHARGE_1) {
        if (IsAnimeEnded(player)) {
            player->changeAnime("ジャバラジャンプタメ1静止", 0, 0.0f, false, false);
        }
        if (charge >= m_Duration * 0.5f) {
            player->changeAnime("ジャバラジャンプタメ2", 0, 0.0f, false, false);
            SetBellowsVolume(player, 0.8f);
            SetCameraBlend(1);
            m_Step++;
        }
        if (!(hid::g_Manager->m_PadHold & hid::PAD_A)) {
            player->m_StateManager->change(STATE_JUMP);
        }
    }
    if (m_Step == JABARA_JUMP_STEP_CHARGE_2) {
        if (IsAnimeEnded(player)) {
            player->changeAnime("ジャバラジャンプタメ2静止", 0, 0.0f, false, false);
        }
        if (charge >= m_Duration) {
            player->changeAnime("ジャバラジャンプタメ3", 0, 0.0f, false, false);
            SetBellowsVolume(player, 0.7f);
            SetCameraBlend(2);
            m_Step++;
        }
        if (!(hid::g_Manager->m_PadHold & hid::PAD_A)) {
            player->m_StateManager->change(STATE_JUMP);
        }
    }
    if (m_Step != JABARA_JUMP_STEP_CHARGE_3) {
        return;
    }
    if (IsAnimeEnded(player)) {
        player->changeAnime("ジャバラジャンプタメ3静止", 0, 0.0f, false, false);
    }
    if (hid::g_Manager->m_PadHold & hid::PAD_A) {
        return;
    }
    player->m_SubModel->setMode(SubModel::MODE_BELLOWS);
    player->m_SubModel->setAnime("ジャンプ", true);
    player->playSE("SE_MAR_Bellows_Jump", 1.0f, 0.0f);
    player->playSE("V_MAR_Bellows_Jump", 1.0f, 0.0f);
    m_Finished = true;
    player->m_Jump.data = FindJumpData("mario_jabarajump");
    // The jump starts without its own sound.
    player->m_JumpSE = false;
    player->m_StateManager->change(STATE_JUMP);
    player->m_SucceededJabaraJump = true;
    player->m_JumpSE = true;
}

/** Mario falls where there is no ground. */
void JabaraJump::postCollision(Player* player) {
    player->getStateManager()->checkGroundChange();
    if (!player->isOnGround() && !(sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO)) {
        player->m_StateManager->change(STATE_FALL);
    }
}

/**
 * The music back to its volume (when the jump did not start), the camera's blend back, the
 * stick's turning forgotten; the stay's animation unless an event plays.
 */
void JabaraJump::exit(Player* player) {
    f32 step;
    if (!m_Finished) {
        if (!player->m_LectureMode) {
            snd::slot::SetVolume("BGM", 1.0f, snd::data::GetDefineData("SND_FADE_BELLOWSMODE_OUT")->value.f);
        }
        step = g_MoveWork.jabaraCameraEndStep * -0.1f;
    } else {
        step = -g_MoveWork.jabaraCameraEndStep;
    }
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    blend->m_Target = 0.0f;
    blend->m_Step = step;
    StickSpin& spin = player->getStateManager()->m_StickSpin;
    spin.turned = 0.0f;
    spin.active = false;
    spin.done = false;
    spin.frames = 0.0f;
    if (!player->m_InDamageEvent && !Player::isRunning(player->m_DamageEvent) &&
        !Player::isRunning(player->m_SystemCtrlEvent)) {
        player->changeAnime("静止", 0, 0.0f, false, false);
    }
    player->m_Flags->action &= ~ACTION_JABARA_CHARGE;
    snd::se::Stop(m_Se, snd::Fade(0.0f));
    player->m_SystemCtrl->partyHelloPending = true;
}

/**
 * The hit on the ceiling: the clash's animation, sound and smoke, the screen shakes and the fall
 * starts.
 */
void JabaraHitFall::enter(Player* player) {
    player->changeAnime("ジャバラジャンプ激突1", 0, 0.0f, false, false);
    player->m_SubModel->setMode(SubModel::MODE_BELLOWS);
    player->m_SubModel->setAnime("ジャンプ", true);
    gfx::cam::Shake::Channel& shake = cam::GetCamera()->m_Shake->m_Channels[0];
    shake.m_Width = 0.1f;
    shake.m_Height = 0.1f;
    shake.m_Count = 6.0f;
    shake.m_Frames = 6.0f;
    shake.m_Type = gfx::cam::Shake::TYPE_DEFAULT;
    snd::se::Play("SE_MAR_BellowsJump_Clash", "SE_MAR_BellowsJump_Clash", snd::Fade(0.0f), 0.0f, 1.0f, 0,
                  0x10001, 0);
    player->entryEffect("Eff_MAR_FLD_Ceiling_Smoke", math::Vec3(0.0f, player->m_HitHeight, 0.0f));
    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP;
    m_Step = JABARA_FALL_STEP_CRASH;
    m_Time = 0;
    m_Landed = false;
    m_WaitTime = 0.0f;
}

/**
 * Mario hangs flattened under the ceiling, comes off it and falls until postCollision finds the ground; there he
 * lies a moment and jumps up. A or B ends it earlier.
 */
void JabaraHitFall::update(Player* player) {
    m_Time += nn::os::ConvertToTimeSpan(sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_DeltaTicks).m_NanoSeconds /
              1000000;
    switch (m_Step) {
    case JABARA_FALL_STEP_CRASH:
        if (IsAnimePlaying(player)) {
            break;
        }
        player->changeAnime("ジャバラジャンプ激突2", 0, 0.0f, false, false);
        m_Time = 0;
        m_Step++;
        break;
    case JABARA_FALL_STEP_STICK:
        if (m_Time <= 300) {
            return;
        }
        player->changeAnime("ジャバラジャンプ激突3", 0, 0.0f, false, false);
        m_Step++;
        break;
    case JABARA_FALL_STEP_COME_OFF:
        if (IsAnimePlaying(player)) {
            break;
        }
        player->changeAnime("ジャバラジャンプ激突落下1", 0, 0.0f, false, false);
        m_Step++;
        break;
    case JABARA_FALL_STEP_DROP: {
        if (IsAnimePlaying(player)) {
            break;
        }
        player->changeAnime("ジャバラジャンプ激突落下2", 0, 0.0f, false, false);
        player->m_StatusFlags =
            (player->m_StatusFlags & ~(chr::STATUS_JUMP | chr::STATUS_FALL)) | chr::STATUS_FALL;
        player->m_HitObj->m_Rising = false;
        chr::HitObj* hit = player->m_HitObj;
        hit->isResolved = false;
        hit->m_Airborne = true;
        hit->pushCount = 0;
        hit->clearPushes();
        // The jump goes on from its fall words, stepped until it falls faster than 0.3.
        std::memmove(player->m_Jump.params, player->m_Jump.data->fallParams, sizeof(player->m_Jump.params));
        player->m_Jump.falling = true;
        player->m_Jump.step = 0;
        f32 accelStep = player->m_Jump.params[3];
        while (player->m_Jump.params[0] > -0.3f) {
            player->m_Jump.step += 1.0f;
            if (static_cast<s32>(player->m_Jump.step) & 1) {
                player->m_Jump.params[2] += accelStep;
                player->m_Jump.params[1] += player->m_Jump.params[2];
                player->m_Jump.params[0] += player->m_Jump.params[1];
            }
        }
        m_Step++;
        m_Played = false;
        break;
    }
    case JABARA_FALL_STEP_FALL:
        player->getStateManager()->updateHeight();
        if (hid::g_Manager->m_PadTrigger & (hid::PAD_A | hid::PAD_B)) {
            player->m_Jump.data = FindJumpData(player->m_Style->m_JumpDataName);
            player->m_SystemCtrl->partyHelloPending = true;
            player->m_StateManager->change(STATE_FALL);
            player->playSE("V_MAR_Bellows_JumpCancel", 1.0f, 0.0f);
        }
        if (!m_Played) {
            CollisionSegment seg(player->m_Position, player->m_Position - math::Vec3(0.0f, 2.8f, 0.0f));
            CollisionResult result;
            if (g_CollisionScene->checkSegment(&result, seg, nullptr, player->getCollisionMask())) {
                snd::Handle handle = player->m_ModelLoads.m_Model->m_SoundSignal;
                if (handle.isValid()) {
                    snd::SoundSignal::StopAnimeAll(static_cast<snd::SoundSignal*>(handle.GetPtr()), 33.0f, false);
                }
                m_Played = true;
            }
        }
        break;
    case JABARA_FALL_STEP_LAND:
        if (gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0].get()) {
            anim->m_Speed = 0.0f;
        }
        player->m_ModelLoads.m_Model->setAnimeFrame(0.0f, 0);
        m_Time = 0;
        m_Step++;
        break;
    case JABARA_FALL_STEP_WAIT: {
        if (m_Time > 300 || (hid::g_Manager->m_PadTrigger & (hid::PAD_A | hid::PAD_B))) {
            m_Time = 0;
            player->m_Jump.data = FindJumpData(player->m_Style->m_JumpDataName);
            player->m_SystemCtrl->partyHelloPending = true;
            player->m_StateManager->change(STATE_JUMP);
        }
        auto* manager = gfx::g_Manager;
        math::Vec3 pos;
        gfx::CopyInfluencerPos(pos, player->m_Position);
        f32 radius = manager->m_GobjManager->m_MapParams[0];
        auto* renderer = manager->m_GobjManager->m_Manager->m_Renderer;
        if (gfx::GrassDrawObj* grass = renderer->find<gfx::GrassDrawObj>("Grass")) {
            grass->addInfluencer(AsFloat3(pos), radius, 1);
        }
        break;
    }
    default:
        return;
    }
    if (m_Step == JABARA_FALL_STEP_FALL) {
        f32 waitTime = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate + m_WaitTime;
        m_WaitTime = waitTime;
        f32 y = player->m_Position.get_y();
        f32 bottom = std::shared_ptr<collision::hit::CheckCTree>(g_CollisionScene->m_Scene->m_Tree)
                         ->m_MeshData->m_Scene->m_Mesh.m_Min.get_y();
        if (waitTime >= 180.0f && y < bottom - 5.0f && !g_MoveWork.fallProof) {
            player->m_SetPosPrev = player->m_SetPos;
            player->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
            player->m_SetPos = math::Vec3(0.0f, 0.0f, 0.0f);
            if (player->m_HitObj != nullptr) {
                player->m_HitObj->setPos(player->m_Position);
            }
            if (player->m_GroundInfo != nullptr) {
                player->m_GroundInfo->isResolved = false;
            }
            m_WaitTime = 0.0f;
        }
    }
}

/** The landing ends the fall. */
void JabaraHitFall::postCollision(Player* player) {
    if (m_Step != JABARA_FALL_STEP_FALL) {
        return;
    }
    if (player->isOnGround()) {
        player->m_Flags->action &= ~ACTION_JUMP;
        m_Landed = true;
        player->m_LandingSE = false;
        player->playSE("SE_MAR_Bellows_Landing", 1.0f, 0.0f);
        player->playLanding(false);
        player->m_LandingSE = true;
        snd::ResetSeqVoice("SE_MAR_Bellows_Swing");
    }
    player->getStateManager()->postCollisionCommon();
    if (m_Step == JABARA_FALL_STEP_FALL && m_Landed) {
        m_Step = JABARA_FALL_STEP_LAND;
    }
}

/** The music back, the style's jump again; in a battle the partner says hello. */
void JabaraHitFall::exit(Player* player) {
    if (!player->m_LectureMode) {
        snd::slot::SetVolume("BGM", 1.0f, snd::data::GetDefineData("SND_FADE_BELLOWSMODE_OUT")->value.f);
    }
    player->m_Jump.data = FindJumpData(player->m_Style->m_JumpDataName);
    if (fld::g_Manager->isBattle() && player->m_SystemCtrl->partyHelloPending) {
        player->m_SystemCtrl->partyHelloPending = false;
        player->startPartyHello();
    }
}

JabaraJump::JabaraJump(const char* name, s32 id) : PlayerState(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
