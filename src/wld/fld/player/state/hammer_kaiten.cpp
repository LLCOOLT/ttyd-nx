// The charge of the spin hammer (wld::fld::player::state::HammerKaiten).

#include <cmath>

#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "sys/system.h"
#include "wld/cam/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {

// FIXME: two words of the system's key lock (0x7102520818, 0x710252081c; player.cpp).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) extern u32 g_KeyLockRelease;
__attribute__((visibility("hidden"))) extern u32 g_KeyLock;

namespace state {

HammerKaiten::~HammerKaiten() {}

// hid::Manager::m_PadHold bit of the hammer button.
static const u32 PAD_HAMMER = 0x2;

// The animations of the charge by the hammer's level: its start, the turning at levels 1, 2
// and 3, and the change to the next level (0x7100eed0a8, 0x7100eed0d8, 0x7100eed108,
// 0x7100eed138, 0x7100eed168, 0x7100eed198; 16-byte entries, by level 1-3).
// FIXME: the tables' strings are not read out yet. Main reaches them with adrp/add (defined in this
// file): hidden, with `direct` lines in data/lto_symbols.txt until they are defined here.
struct LevelAnime {
    const char* name;
    u64 length;
};
extern __attribute__((visibility("hidden"))) const LevelAnime s_KaitenStartAnime[3];
extern __attribute__((visibility("hidden"))) const LevelAnime s_KaitenLv1Anime[3];
extern __attribute__((visibility("hidden"))) const LevelAnime s_KaitenLv1ChargeAnime[3];
extern __attribute__((visibility("hidden"))) const LevelAnime s_KaitenLv2Anime[3];
extern __attribute__((visibility("hidden"))) const LevelAnime s_KaitenLv2ChargeAnime[3];
extern __attribute__((visibility("hidden"))) const LevelAnime s_KaitenLv3Anime[3];

// The hammer's level: the move work's override, or the pouch's.
static s32 GetHammerLevel() {
    s32 level = g_MoveWork.hammerLevel;
    if (level == 0) {
        level = pouch::g_PouchData->getHammerLv();
    }
    return level;
}

// The camera blend moves to the charge level's target.
static void SetCameraBlend(s32 level) {
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    f32 target = g_MoveWork.kaitenCameraBlend[level];
    blend->m_Step = target * g_MoveWork.kaitenCameraRate;
    blend->m_Target = target;
}

// The swing starts at the charge's level.
static void StartSwing(Player* player, s32 level) {
    static_cast<HammerKaitenSwing*>(player->m_StateManager->m_States[STATE_KAITEN_HAMMER_SWING].get())->m_Level =
        level;
    player->m_StateManager->change(STATE_KAITEN_HAMMER_SWING);
}

// 0x71008e2b24
void HammerKaiten::enter(Player* player) {
    player->setDirFromCamera(true);
    player->applyDir(true, false);
    player->changeAnime("睨む", 0, 0.0f, false, false);
    m_Se = player->playSE("V_MAR_HammarR", 1.0f, 0.0f);
    player->m_StatusFlags = (player->m_StatusFlags & 0xffffff78) | chr::STATUS_GROUND;
    player->m_Flags->action |= 0x2;
    m_Step = 0;
    m_Spin.turned = 0.0f;
    m_Spin.active = false;
    m_Spin.done = false;
    m_Spin.frames = 0.0f;
}

// 0x71008e2bec
void HammerKaiten::update(Player* player) {
    if (player->m_StopWait->request) {
        player->m_StateManager->change(STATE_STAY);
        return;
    }
    f32 turns = m_Spin.update(player->m_HitOffsetY, player->m_HitOffsetZ);
    f32 charge = turns - 0.5f;
    f32 maxSpin = m_MaxSpin;
    charge = std::fmin(std::fmax(charge, 0.0f), maxSpin);
    if (m_Step == 0) {
        if (!(hid::g_Manager->m_PadHold & PAD_HAMMER)) {
            player->m_StateManager->change(STATE_STAY);
            return;
        }
        if (turns >= 0.5f) {
            m_Step = 1;
            player->changeAnime(s_KaitenStartAnime[GetHammerLevel() - 1].name, 0, 0.0f, false, false);
            SetCameraBlend(1);
        }
    }
    if (m_Step == 1) {
        if (player->getAnimeFrame(0) >= player->getAnimeEndFrame(0)) {
            player->changeAnime(s_KaitenLv1Anime[GetHammerLevel() - 1].name, 0, 0.0f, false, false);
        }
        if (charge >= m_MaxSpin * 0.5f) {
            player->changeAnime(s_KaitenLv1ChargeAnime[GetHammerLevel() - 1].name, 0, 0.0f, false, false);
            SetCameraBlend(2);
            m_Step++;
        }
        if (!(hid::g_Manager->m_PadHold & PAD_HAMMER)) {
            StartSwing(player, 1);
        }
    }
    if (m_Step == 2) {
        if (player->getAnimeFrame(0) >= player->getAnimeEndFrame(0)) {
            player->changeAnime(s_KaitenLv2Anime[GetHammerLevel() - 1].name, 0, 0.0f, false, false);
        }
        if (charge >= m_MaxSpin) {
            player->changeAnime(s_KaitenLv2ChargeAnime[GetHammerLevel() - 1].name, 0, 0.0f, false, false);
            SetCameraBlend(3);
            m_Step++;
        }
        if (!(hid::g_Manager->m_PadHold & PAD_HAMMER)) {
            StartSwing(player, 2);
        }
    }
    if (m_Step != 3) {
        return;
    }
    if (player->getAnimeFrame(0) >= player->getAnimeEndFrame(0)) {
        player->changeAnime(s_KaitenLv3Anime[GetHammerLevel() - 1].name, 0, 0.0f, false, false);
    }
    if (!(hid::g_Manager->m_PadHold & PAD_HAMMER)) {
        StartSwing(player, 3);
        player->m_SucceededKaitenHammer = true;
    }
}

// 0x71008e3428
void HammerKaiten::postCollision(Player* player) {
    player->getStateManager()->checkGroundChange();
    if (!player->isOnGround() && ((g_KeyLock & ~g_KeyLockRelease) & 2) == 0) {
        player->m_StateManager->change(STATE_FALL);
    }
}

// 0x71008e34d8
void HammerKaiten::exit(Player* player) {
    if (!player->m_InDamageEvent && !Player::isRunning(player->m_DamageEvent) &&
        !Player::isRunning(player->m_SystemCtrlEvent)) {
        player->changeAnime("静止", 0, 0.0f, false, false);
    }
    player->m_Flags->action &= ~0x2u;
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    blend->m_Target = 0.0f;
    blend->m_Step = -g_MoveWork.kaitenCameraEndStep;
    snd::se::Stop(m_Se, snd::Fade(0.0f));
}

HammerKaiten::HammerKaiten(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
