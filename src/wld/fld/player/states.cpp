// The player states' methods. Each state is a file of its own in the game (0x71008e2af8 onward).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

#include "collision/dbg/debug_flag.h"
#include "fade/fade.h"
#include "gfx/anim/anim_set.h"
#include "gfx/script_targets.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/manager.h"
#include "snd/voice.h"
#include "sys/time/manager.h"
#include "wld/cam/manager.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {
RollWork::RollWork() : unused2c(0.0f), unused30(0.0f), unused34(0.0f) {}

namespace state {

Damage::Damage(const char* name, s32 id) : State(name, id) {}

Fall::Fall(const char* name, s32 id) : State(name, id) {}

Hammer::Hammer(const char* name, s32 id) : State(name, id) {}

Idle::Idle(const char* name, s32 id) : State(name, id) {}

Init::Init(const char* name, s32 id) : State(name, id) {}

Jump::Jump(const char* name, s32 id) : State(name, id) {}

KnockBack::KnockBack(const char* name, s32 id) : State(name, id) {}

Ototo::Ototo(const char* name, s32 id) : State(name, id) {}

PlaneMode::PlaneMode(const char* name, s32 id) : State(name, id) {}

JabaraJump::JabaraJump(const char* name, s32 id) : State(name, id) {}

BeginShipMode::BeginShipMode(const char* name, s32 id) : State(name, id) {}

BeginSlitMode::BeginSlitMode(const char* name, s32 id) : State(name, id) {}

EndSlitMode::EndSlitMode(const char* name, s32 id) : State(name, id) {}

BeginRollMode::BeginRollMode(const char* name, s32 id) : State(name, id) {}

EndRollMode::EndRollMode(const char* name, s32 id) : State(name, id) {}

HammerKaiten::HammerKaiten(const char* name, s32 id) : State(name, id) {}

WaterDown::WaterDown(const char* name, s32 id) : State(name, id) {}

WaterUp::WaterUp(const char* name, s32 id) : State(name, id) {}

AirDown::AirDown(const char* name, s32 id) : State(name, id) {}

EndShipMode::EndShipMode(const char* name, s32 id) : State(name, id) {}

Stay::Stay(const char* name, s32 id) : State(name, id) {}

AirUp::AirUp(const char* name, s32 id) : State(name, id) {}

Run::Run(const char* name, s32 id) : State(name, id) {}

Stop::Stop(const char* name, s32 id) : State(name, id) {}

Walk::Walk(const char* name, s32 id) : State(name, id) {}

StyleChange::StyleChange(const char* name, s32 id) : StyleChangeState(name, id) {}

HipAttack::HipAttack(const char* name, s32 id) : State(name, id) {}

PartyAbility::PartyAbility(const char* name, s32 id) : State(name, id) {}

JabaraHitFall::JabaraHitFall(const char* name, s32 id) : State(name, id) {}

JabaraGrab::JabaraGrab(const char* name, s32 id) : State(name, id) {}

KoopaBreath::KoopaBreath(const char* name, s32 id) : State(name, id) {}

YoshiFlying::YoshiFlying(const char* name, s32 id) : State(name, id) {}

HammerKaitenSwing::HammerKaitenSwing(const char* name, s32 id) : State(name, id) {}

void AirDown::exit(Player* player) {
    player->m_FallFromWalk = false;
    if (player->m_HitObj != nullptr) {
        player->m_HitObj->fallFromWalk = false;
    }
    player->m_SystemCtrl->fallLimitY = std::numeric_limits<f32>::infinity();
}

HammerKaiten::~HammerKaiten() {}

KoopaBreath::~KoopaBreath() {}

// 0x71008f0718
void KoopaBreath::exit(Player* player) {
    reset(player);
}

// 0x71008f2a04
JabaraGrab::~JabaraGrab() {}

// 0x71008f2968
void JabaraGrab::postCollision(Player* player) {}

// 0x71008f296c
void JabaraGrab::exit(Player* player) {
    player->m_Direction.m_Flags &= ~chr::DIRECTION_KEEP_SIDE;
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
    player->m_JumpData = data;
    player->m_SystemCtrl->shipModeEnded = true;
}

// 0x71009076d8
HammerKaitenSwing::~HammerKaitenSwing() {}

JabaraJump::~JabaraJump() {}

BeginShipMode::~BeginShipMode() {}

void BeginShipMode::postCollision(Player* player) {}

void BeginShipMode::exit(Player* player) {
    player->m_EraseEffectForPlaceShip = false;
}

EndShipMode::~EndShipMode() {}

void EndShipMode::postCollision(Player* player) {}

void EndShipMode::exit(Player* player) {
    player->m_SystemCtrl->shipModeEnded = true;
    player->m_EraseEffectForPlaceShip = false;
}

BeginSlitMode::~BeginSlitMode() {}

EndSlitMode::~EndSlitMode() {}

BeginRollMode::~BeginRollMode() {}

void BeginRollMode::postCollision(Player* player) {}

EndRollMode::~EndRollMode() {}

void EndRollMode::postCollision(Player* player) {}

void WaterDown::exit(Player* player) {}

void WaterUp::exit(Player* player) {}


void AirUp::enter(Player* player) {
    g_MoveWork.jumpPowerNow = g_MoveWork.jumpPower;
    if (!player->isAnime("紙解除")) {
        player->changeAnime("ジャンプ", 0.0f, 0, false, false);
    }
    if (player->m_Pera->m_Type == chr::PERA_SLIT) {
        player->setSubModelAnime("ジャンプ", true);
    }
    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP;
    player->m_SystemCtrl->jumpCount = 0;
}

void AirUp::exit(Player* player) {
    g_MoveWork.waterRange = 0.0f;
    m_JabaraTime = -1.0f;
}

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

void Damage::enter(Player* player) {
    player->changeAnime("ダメージ", 0.0f, 0, false, false);
    chr::Bound& bound = player->getBound();
    bound.damping = 0.7f;
    bound.start(player->m_Dir, 4.0f / bound.chr->m_Weight);
}

void Damage::update(Player* player) {
    chr::Bound& bound = player->getBound();
    bound.update();
    if (!(bound.chr->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) && !(bound.speed > 0.0f)) {
        player->m_StateManager->change(STATE_STAY);
    }
}

void Jump::update(Player* player) {
    player->m_StateManager->updateHeight();
    player->m_StateManager->updateStickMove();
    player->m_StateManager->updateAirStick();
    if (player->isJabaraJumpData()) {
        static_cast<AirUp*>(player->m_StateManager->m_States[STATE_AIR_UP].get())->m_JabaraTime = 0.0f;
        player->m_JabaraJumping = true;
    }
    player->m_StateManager->change(STATE_AIR_UP);
}

void Stay::postCollision(Player* player) {
    player->m_StateManager->checkGroundChange();
    if (!player->isOnGround() && !(sys::GetActiveSystemFlags() & (sys::SYSTEM_FLAG_MENU | 0x2)) &&
        !player->isDamageEvent(true)) {
        player->m_StateManager->change(STATE_FALL);
        if (player->isCountedFall()) {
            g_MoveWork.fallCount++;
        }
    }
    player->m_StateManager->postCollisionCommon();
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
    player->m_StateManager->checkGroundChange();
    if (!player->isOnGround() && !player->isDamageEvent(true)) {
        player->m_StateManager->change(STATE_FALL);
    }
    player->m_StateManager->postCollisionCommon();
}

void Walk::postCollision(Player* player) {
    player->m_StateManager->checkGroundChange();
    if (!player->isOnGround() && !player->isDamageEvent(true)) {
        player->m_StateManager->change(STATE_FALL);
    }
    player->m_StateManager->postCollisionCommon();
}

void Fall::update(Player* player) {}

void Fall::postCollision(Player* player) {}

void Fall::exit(Player* player) {}

void Hammer::postCollision(Player* player) {
    player->updateHammerHit();
}

void Hammer::exit(Player* player) {
    if (player->m_StopWait->keepFlags & STOP_KEEP_HAMMER) {
        player->m_Hammer->m_Kept = true;
    } else {
        player->endHammer();
    }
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
        player->m_StateManager->updateHeight();
        player->m_StateManager->updateStickMove();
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
    player->m_JumpData = data;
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
    StopWait* stopWait = player->m_StopWait;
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

void Damage::postCollision(Player* player) {}

void Damage::exit(Player* player) {}

void Jump::postCollision(Player* player) {}

void Jump::exit(Player* player) {}

void KnockBack::postCollision(Player* player) {}

void KnockBack::exit(Player* player) {}

void Run::exit(Player* player) {}

void Walk::exit(Player* player) {}

// The fade is passed by value: its temporary keeps a stack slot of its own.
static void StopVoice(snd::Voice* voice, snd::Fade fade) {
    voice->Stop(fade, false);
}

void Ototo::exit(Player* player) {
    if (m_Se.isValid()) {
        StopVoice(m_Se.Get<snd::Voice>(), snd::Fade(0));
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

namespace wld {
namespace fld {
namespace player {
namespace state {

namespace {

// Whether Bowser stands in the 2D stages' water ("BB_Water" boxes), looked for `scale` of his
// height above his feet.
bool IsKoopaInWater(Player* player, f32 scale) {
    PlayerStyle* style = player->m_Style;
    math::Vec3 pos = player->m_Position +
                     math::Vec3(0.0f, (style->m_HitOffsetY + style->m_HitSize.get_y() + style->m_HitSize.get_y()) * scale, 0.0f);
    return !col::g_Manager->findHitShape("BB_Water", pos, 0.0f).empty();
}

// The walk's animation: in water in Bowser's stages, the weak Ototo, the slit mode's approach to
// a gap (and the sub model's walk), and Yoshi's walk under Mario. Walk::enter and Walk::update.
inline __attribute__((always_inline)) void SetWalkAnime(Player* player) {
    if (player->m_Koopa2D &&
        (IsKoopaInWater(player, g_MoveWork.koopaWaterCheckScale) ||
         (player->m_Koopa2D && IsKoopaInWater(player, 0.7f)))) {
        player->changeAnime("歩き(水中床)", 0.0f, 0, false, false);
        return;
    }
    if (player->m_DisablePartyAbility) {
        player->changeAnime("おっとっと弱め", 0.0f, 0, false, false);
        return;
    }
    if (player->isPeraType(chr::PERA_SLIT)) {
        if (g_MoveWork.slitDepth == 0 || static_cast<u32>(g_MoveWork.slitDepth + 4) > 8) {
            player->changeAnime("歩き", 0.0f, 0, false, false);
        } else {
            player->setSlitEnterAnime();
        }
        player->m_SubModel->setMode(0);
        player->m_SubModel->setAnime("歩き", true);
        return;
    }
    if (player->isYoshiRide()) {
        party::Party* yoshi = fld::g_Manager->m_PartyManager->m_Following;
        if (yoshi != nullptr) {
            yoshi->changeAnime("歩き", 0.0f, 0, false, false);
        }
    }
    player->changeAnime("歩き", 0.0f, 0, false, false);
}

}  // namespace

// 0x71005201c8
void Stay::exit(Player* player) {
    if (m_DangerVoice.isValid()) {
        StopVoice(m_DangerVoice.Get<snd::Voice>(), snd::Fade(0));
        m_DangerVoice = snd::Handle();
    }
    // TODO: the stay event keeps running while the event at 0x7102616c78 runs and the field's
    // party manager has no partner following (0x28 -> 0x68 null); the global is not mapped.
    if (Player::isRunning(player->m_StayEvent)) {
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
        SetWalkAnime(player);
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
    if (player->m_InDamageEvent || Player::isRunning(player->m_DamageEvent) ||
        Player::isRunning(player->m_SystemCtrlEvent)) {
        return;
    }
    if (!player->m_UsePushAnime) {
        SetWalkAnime(player);
    }
    if (IsMoonGravity()) {
        if (gfx::ModelAnim* anim = player->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[0]) {
            anim->m_Speed = g_MoveWork.moonSpeedScale;
        }
    }
    if (player->m_SystemCtrl->downDokanWait >= 0.0f) {
        player->m_SystemCtrl->downDokanWait -=
            sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    }
    PlayerStateManager* manager = player->m_StateManager;
    manager->checkModeChange();
    manager = player->m_StateManager;
    if (!manager->m_Changed) {
        Player* owner = manager->m_Player;
        if (!owner->m_InDamageEvent && !Player::isRunning(owner->m_DamageEvent) &&
            !Player::isRunning(owner->m_SystemCtrlEvent)) {
            manager->updateMoveLevel();
            manager = player->m_StateManager;
            manager->updateMoveSpeed();
            manager->updateGroundMove();
            u32 limit = g_ActionParam.ototoCount;
            switch (player->checkEdge()) {
            case 1:
                if (++player->m_SystemCtrl->edgeCount >= limit) {
                    player->m_SystemCtrl->edgeCount = limit;
                }
                break;
            case 2:
                if (player->m_SystemCtrl->edgeCount >= limit) {
                    if (++player->m_SystemCtrl->edgeCount >= limit) {
                        player->m_SystemCtrl->edgeCount = limit;
                    }
                    break;
                }
                player->m_SystemCtrl->edgeCount = 0;
                break;
            default:
                player->m_SystemCtrl->edgeCount = 0;
                break;
            }
        }
    }
    player->m_StateManager->checkArea(player);
    SystemCtrl* ctrl = player->m_SystemCtrl;
    if (ctrl->onDownDokan && ctrl->downDokanWait > 0.0f) {
        math::Vec3 diff = (ctrl->downDokanPos - player->m_Position).XZ();
        f32 step = collision::dbg::g_DebugFlag.m_DownDokanStep;
        if (diff.LengthSquared() > step) {
            diff.Normalize();
            diff *= step;
        }
        player->m_Position += diff;
        if (player->m_HitObj != nullptr) {
            player->m_HitObj->noStepWalls = true;
        }
    } else if (player->m_HitObj != nullptr) {
        player->m_HitObj->noStepWalls = false;
    }
}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
