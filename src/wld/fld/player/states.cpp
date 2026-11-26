// The player states' methods. Each state is a file of its own in the game (0x71008e2af8 onward).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

#include "gfx/script_targets.h"
#include "fade/fade.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/manager.h"
#include "snd/voice.h"
#include "sys/time/manager.h"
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
    if (m_Anime != player->m_AnimeNames[0].c_str()) {
        m_Anime = player->m_AnimeNames[0].c_str();
        player->setSubModelAnime(player->m_AnimeNames[0].c_str(), false);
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
    player->m_HitObj->stayPushed = false;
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
