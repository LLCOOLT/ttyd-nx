// The flight on Yoshi (wld::fld::player::state::YoshiFlying). The link placed it after the spin
// hammer's charge.

#include <algorithm>
#include <cmath>
#include <cstring>

#include "collision/dbg/debug_flag.h"
#include "eft/effect.h"
#include "eft/manager.h"
#include "eft/srt.h"
#include "math/interp.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/voice.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/system.h"

namespace wld {
namespace fld {
namespace player {

// FIXME: two words of the system's key lock (0x7102520818, 0x710252081c; player.cpp).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) extern u32 g_KeyLockRelease;
__attribute__((visibility("hidden"))) extern u32 g_KeyLock;

namespace state {

// hid::Manager::m_PadHold bit of the jump button.
static const u32 PAD_JUMP = 0x1;

// Every emitter of `effect`.
template <typename F>
static void ForEachEmitter(eft::Effect* effect, F func) {
    for (u32 i = 0; i < static_cast<u32>(effect->m_EmitterCount); i++) {
        if (eft::Emitter* emitter = effect->getEmitter(i)) {
            func(emitter);
        }
    }
}

// 0x71008e360c
void YoshiFlying::enter(Player* player) {
    if (player->isYoshiRide() && pouch::g_PouchData->isSlowGo()) {
        player->changeAnime("乗せてふんばりノロノロ", 0, 0.0f, false, false);
    } else {
        player->changeAnime("ジャンプ", 0, 0.0f, false, false);
    }
    // Yoshi jumps too.
    party::Party* yoshi = fld::g_Manager->m_PartyManager->m_Following;
    if (yoshi != nullptr) {
        yoshi->changeAnime("ジャンプ", 0, 0.0f, false, false);
    }
    m_Se = player->playSE("V_YOSB_RideOn_Jump", 1.0f, 0.0f);
    m_Effect = player->entryEffect("Eff_chYOSB_GEN_Sweat", math::Vec3::Zero());
    if (player->m_Direction.isLeft()) {
        ForEachEmitter(m_Effect.m_Effect, [](eft::Emitter* emitter) { emitter->m_Scale->setX(-1.0f); });
    }
    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP;
    player->m_SystemCtrl->jumpCount = 0;
    player->m_Direction.m_CorrectAngle = 0.0f;
    m_Time = 0.0f;
    m_SwingAngle = 1.0f;
    m_SwingHeight = 0.0f;
}

// 0x71008e382c
void YoshiFlying::update(Player* player) {
    m_Time += player->m_Owner->m_Clock->m_Frames;
    f32 height;
    if (!(m_SwingAngle < 360.0f)) {
        height = m_SwingHeight;
    } else {
        // The flight swings up and down once (lower in its second half).
        f32 rate = player->m_Owner->m_Clock->m_Frames;
        f32 sine = std::sin(m_SwingAngle * 0.017453292f);
        f32 step = sine * (m_SwingAngle <= 180.0f ? 0.5f : 0.37f);
        height = m_SwingHeight + rate * step;
        m_SwingAngle = std::min(rate * 7.0f + m_SwingAngle, 360.0f);
        m_SwingHeight = height;
    }
    player->m_SystemCtrl->dispOffsetPos = math::Vec3(0.0f, height * 0.1f - 0.2f, 0.0f);
    player->m_SystemCtrl->dispOffsetMove = math::Vec3::Zero();
    player->m_SystemCtrl->dispOffsetTime = 0.0f;
    // The flight ends without control, under a key lock, in a stop, with the jump button let go
    // or after a second.
    StopWait* stop = player->m_StopWait.get();
    if ((player->m_StatusFlags & chr::STATUS_NO_CTRL) || ((g_KeyLock & ~g_KeyLockRelease) & 2) ||
        stop->isStop() || stop->request || !(hid::g_Manager->m_PadHold & PAD_JUMP) || m_Time > 60.0f) {
        const chr::JumpData* data = player->m_Jump.data;
        std::memcpy(player->m_Jump.params, data->fallParams, sizeof(data->fallParams));
        player->m_Jump.step = 0;
        player->m_Jump.falling = true;
    }
    player->getStateManager()->updateStickMove();
    if (m_Effect.isValid()) {
        eft::Effect* effect = m_Effect.m_Effect;
        f32 camDir = GetCamDir();
        ForEachEmitter(effect, [camDir](eft::Emitter* emitter) { emitter->m_Rotate->setY(-camDir); });
        f32 side = player->m_Direction.isLeft() ? -1.0f : 1.0f;
        ForEachEmitter(m_Effect.m_Effect, [side](eft::Emitter* emitter) { emitter->m_Scale->setX(side); });
    }
    PlayerStateManager* manager = player->getStateManager();
    // FAKE: main tests the flag with `cmp w8, #1` (a bool load carries a 0..1 range and gives cbz):
    // read into an s32 behind FAKE_VALUE, as VAT_WaitAnimeEnd.
    s32 falling = manager->m_Player->m_Jump.falling;
    FAKE_VALUE(falling);
    if (falling == 1) {
        manager->change(STATE_AIR_DOWN);
    }
}

// 0x71008e3b9c
void YoshiFlying::postCollision(Player* player) {
    if (player->isOnGround()) {
        player->m_Flags->action &= ~ACTION_MOVE;
        player->m_StateManager->change(STATE_STAY);
        player->updateDispModel(false);
        // The slippery grounds keep the slide of the last frames.
        u32 material = static_cast<u32>(player->m_HitFootMaterials[0]) - 11;
        bool ice = material < 57 && ((0x100000000008001ull >> material) & 1) != 0;
        collision::dbg::DebugFlag& flags = collision::dbg::g_DebugFlag;
        bool slide = ice || flags.m_SlideAlways;
        bool keep = slide && !flags.m_NoSlide;
        if (!player->m_NoLandSlide && keep) {
            math::Vec3 move;
            if (player->m_MoveHistory.empty()) {
                move._v = math::Vec3Static::Zero()._v;
            } else {
                auto it = player->m_MoveHistory.begin();
                auto end = player->m_MoveHistory.end();
                move._v = math::Vec3Static::Zero()._v;
                for (; it != end; ++it) {
                    move = move + *it;
                }
                move._v = (move / static_cast<f32>(player->m_MoveHistory.size()))._v;
            }
            f32 speed = move.Length();
            f32 scale = 0.1f;
            if (speed > 0.1f) {
                scale = intplGetValue(2, 0.3f, 1.0f, speed, player->getRunSpeed());
            }
            player->setSlideVec(player->m_SlideVecPrev * scale);
        }
        player->m_SystemCtrl->fallLimitY = __builtin_inff();
    }
    player->getStateManager()->postCollisionCommon();
}

// 0x71008e3e8c
void YoshiFlying::exit(Player* player) {
    player->m_SystemCtrl->dispOffsetPos = math::Vec3(0.0f, 0.0f, 0.0f);
    player->m_SystemCtrl->dispOffsetMove = math::Vec3::Zero();
    player->m_SystemCtrl->dispOffsetTime = 0.0f;
    if (m_Se.isValid()) {
        m_Se.Get<snd::Voice>()->Stop(snd::Fade(0), false);
    }
    if (m_Effect.isValid()) {
        eft::g_Manager->fadeEffect(m_Effect.m_Effect);
    }
    m_Effect.m_Effect = nullptr;
    m_Effect.m_Id = 0;
    player->m_YoshiFlyEndValue = 10.0f;
}

YoshiFlying::YoshiFlying(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
