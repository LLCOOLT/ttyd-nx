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

namespace state {

HammerKaiten::~HammerKaiten() {}

/** An animation's name and its length. */
struct LevelAnime {
    const char* name;
    u64 length;
};
#define LEVEL_ANIME(name) {name, sizeof(name) - 1}

// The animations of the charge, each by the hammer's level (1 to 3, indexed by level - 1).

/** The start of the charge. */
static const LevelAnime s_KaitenStartAnime[3] = {
    LEVEL_ANIME("かいてんハンマーLv1タメ1"),
    LEVEL_ANIME("かいてんハンマーLv2タメ1"),
    LEVEL_ANIME("かいてんハンマーLv3タメ1"),
};
/** Held at the first level. */
static const LevelAnime s_KaitenLv1Anime[3] = {
    LEVEL_ANIME("かいてんハンマーLv1タメ1静止"),
    LEVEL_ANIME("かいてんハンマーLv2タメ1静止"),
    LEVEL_ANIME("かいてんハンマーLv3タメ1静止"),
};
/** On to the second level. */
static const LevelAnime s_KaitenLv1ChargeAnime[3] = {
    LEVEL_ANIME("かいてんハンマーLv1タメ2"),
    LEVEL_ANIME("かいてんハンマーLv2タメ2"),
    LEVEL_ANIME("かいてんハンマーLv3タメ2"),
};
/** Held at the second level. */
static const LevelAnime s_KaitenLv2Anime[3] = {
    LEVEL_ANIME("かいてんハンマーLv1タメ2静止"),
    LEVEL_ANIME("かいてんハンマーLv2タメ2静止"),
    LEVEL_ANIME("かいてんハンマーLv3タメ2静止"),
};
/** On to the third level. */
static const LevelAnime s_KaitenLv2ChargeAnime[3] = {
    LEVEL_ANIME("かいてんハンマーLv1タメ3"),
    LEVEL_ANIME("かいてんハンマーLv2タメ3"),
    LEVEL_ANIME("かいてんハンマーLv3タメ3"),
};
/** Held at the third level. */
static const LevelAnime s_KaitenLv3Anime[3] = {
    LEVEL_ANIME("かいてんハンマーLv1タメ3静止"),
    LEVEL_ANIME("かいてんハンマーLv2タメ3静止"),
    LEVEL_ANIME("かいてんハンマーLv3タメ3静止"),
};
#undef LEVEL_ANIME

/** The hammer's level: the move work's override, or the pouch's. */
static s32 GetHammerLevel() {
    s32 level = g_MoveWork.hammerLevel;
    if (level == 0) {
        level = pouch::g_PouchData->getHammerLv();
    }
    return level;
}

/** The camera blend moves to the charge level's target. */
static void SetCameraBlend(s32 level) {
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    f32 target = g_MoveWork.kaitenCameraBlend[level - 1];
    blend->m_Step = target * g_MoveWork.kaitenCameraRate;
    blend->m_Target = target;
}

/** The swing starts at the charge's level. */
static void StartSwing(Player* player, s32 level) {
    static_cast<HammerKaitenSwing*>(player->m_StateManager->m_States[STATE_KAITEN_HAMMER_SWING].get())->m_Level =
        level;
    player->m_StateManager->change(STATE_KAITEN_HAMMER_SWING);
}

/** Starts to charge the spin hammer. */
void HammerKaiten::enter(Player* player) {
    player->setDirFromCamera(true);
    player->applyDir(true, false);
    player->changeAnime("睨む", 0, 0.0f, false, false);
    m_Se = player->playSE("V_MAR_HammarR", 1.0f, 0.0f);
    player->m_StatusFlags = (player->m_StatusFlags & ~(chr::STATUS_AIR_MASK | chr::STATUS_AIRBORNE)) |
                            chr::STATUS_GROUND;
    player->m_Flags->action |= ACTION_HAMMER;
    m_Step = HAMMER_KAITEN_STEP_READY;
    m_Spin.turned = 0.0f;
    m_Spin.active = false;
    m_Spin.done = false;
    m_Spin.frames = 0.0f;
}

/** Charges by the turns of the stick; letting go of the button starts the spin, or ends it with too few turns. */
void HammerKaiten::update(Player* player) {
    if (player->m_StopWait->request) {
        player->m_StateManager->change(STATE_STAY);
        return;
    }
    f32 turns = m_Spin.update(player->m_Key.keys.stickX, player->m_Key.keys.stickY);
    f32 charge = turns - 0.5f;
    f32 maxSpin = m_MaxSpin;
    charge = std::fmin(std::fmax(charge, 0.0f), maxSpin);
    if (m_Step == HAMMER_KAITEN_STEP_READY) {
        if (!(hid::g_Manager->m_PadHold & hid::PAD_B)) {
            player->m_StateManager->change(STATE_STAY);
            return;
        }
        if (turns >= 0.5f) {
            m_Step = HAMMER_KAITEN_STEP_CHARGE_1;
            player->changeAnime(s_KaitenStartAnime[GetHammerLevel() - 1].name, 0, 0.0f, false, false);
            SetCameraBlend(1);
        }
    }
    if (m_Step == HAMMER_KAITEN_STEP_CHARGE_1) {
        if (player->getAnimeFrame(0) >= player->getAnimeEndFrame(0)) {
            player->changeAnime(s_KaitenLv1Anime[GetHammerLevel() - 1].name, 0, 0.0f, false, false);
        }
        if (charge >= m_MaxSpin * 0.5f) {
            player->changeAnime(s_KaitenLv1ChargeAnime[GetHammerLevel() - 1].name, 0, 0.0f, false, false);
            SetCameraBlend(2);
            m_Step++;
        }
        if (!(hid::g_Manager->m_PadHold & hid::PAD_B)) {
            StartSwing(player, 1);
        }
    }
    if (m_Step == HAMMER_KAITEN_STEP_CHARGE_2) {
        if (player->getAnimeFrame(0) >= player->getAnimeEndFrame(0)) {
            player->changeAnime(s_KaitenLv2Anime[GetHammerLevel() - 1].name, 0, 0.0f, false, false);
        }
        if (charge >= m_MaxSpin) {
            player->changeAnime(s_KaitenLv2ChargeAnime[GetHammerLevel() - 1].name, 0, 0.0f, false, false);
            SetCameraBlend(3);
            m_Step++;
        }
        if (!(hid::g_Manager->m_PadHold & hid::PAD_B)) {
            StartSwing(player, 2);
        }
    }
    if (m_Step != HAMMER_KAITEN_STEP_CHARGE_3) {
        return;
    }
    if (player->getAnimeFrame(0) >= player->getAnimeEndFrame(0)) {
        player->changeAnime(s_KaitenLv3Anime[GetHammerLevel() - 1].name, 0, 0.0f, false, false);
    }
    if (!(hid::g_Manager->m_PadHold & hid::PAD_B)) {
        StartSwing(player, 3);
        player->m_SucceededKaitenHammer = true;
    }
}

/** Mario falls where there is no ground. */
void HammerKaiten::postCollision(Player* player) {
    player->getStateManager()->checkGroundChange();
    if (!player->isOnGround() && (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO) == 0) {
        player->m_StateManager->change(STATE_FALL);
    }
}

/** Ends the charge: its sound and the camera. */
void HammerKaiten::exit(Player* player) {
    if (!player->m_InDamageEvent && !Player::isRunning(player->m_DamageEvent) &&
        !Player::isRunning(player->m_SystemCtrlEvent)) {
        player->changeAnime("静止", 0, 0.0f, false, false);
    }
    player->m_Flags->action &= ~ACTION_HAMMER;
    cam::CharacterBlend* blend = g_Wld->m_CamManager->m_CharacterBlend;
    blend->m_Target = 0.0f;
    blend->m_Step = -g_MoveWork.kaitenCameraEndStep;
    snd::se::Stop(m_Se, snd::Fade(0.0f));
}

HammerKaiten::HammerKaiten(const char* name, s32 id) : PlayerState(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
