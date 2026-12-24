// The script namespace `btl::acrobat`: natives for the audience acrobatics (stylish moves). The
// unit also holds the battle's break slot (GameCube TTYD's battle_break_slot.c: the work, its
// sequence and its UI, wld::btl::ui::UIBreakSlot).

#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "fake.h"
#include "gfx/camera.h"
#include "gfx/models/scissor_obj.h"
#include "gfx/scene_obj.h"
#include "math/random.h"
#include "math/vector.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "wld/btl/ac.h"
#include "wld/btl/acrobat/constants.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/break_slot.h"
#include "wld/btl/camera.h"
#include "wld/btl/camera/constants.h"
#include "wld/btl/command.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/event.h"
#include "wld/btl/stage.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/constants.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/res/res.h"
#include "wld/res/res_script.h"

namespace wld {
namespace btl {

namespace {

// BreakSlotWork::m_Phase: the steps of BattleBreakSlot_Main. Names invented.
const s32 BREAKSLOT_PHASE_FILL = 0;          // the reels are filled one by one
const s32 BREAKSLOT_PHASE_REACH = 1;         // two reels show the same item: waits for the third
const s32 BREAKSLOT_PHASE_RESET = 2;         // two reels differ: they empty again
const s32 BREAKSLOT_PHASE_START = 3;         // all three are filled: they come into the big slot
const s32 BREAKSLOT_PHASE_SPIN = 4;          // the player stops the third reel
const s32 BREAKSLOT_PHASE_RESULT = 5;        // the slot shows a BINGO or a miss
const s32 BREAKSLOT_PHASE_BINGO = 6;         // the icons of a BINGO grow and fade
const s32 BREAKSLOT_PHASE_BINGO_EFFECT = 7;  // the BINGO's effect, and the audience comes in or leaves
const s32 BREAKSLOT_PHASE_MISS = 8;          // the icons of a miss scroll away
const s32 BREAKSLOT_PHASE_END = 9;

// BreakSlotReel::m_State. Names invented.
const s32 BREAKSLOT_REEL_STATE_EMPTY = 0;
const s32 BREAKSLOT_REEL_STATE_FILL = 1;        // the item drops into the mini slot
const s32 BREAKSLOT_REEL_STATE_SHOW = 2;        // the mini slot shows it
const s32 BREAKSLOT_REEL_STATE_DROP = 3;        // it drops out, and the reel is empty again
const s32 BREAKSLOT_REEL_STATE_MOVE = 4;        // it drops out, to come into the big slot
const s32 BREAKSLOT_REEL_STATE_ENTER = 5;       // it comes into the big slot
const s32 BREAKSLOT_REEL_STATE_WAIT = 6;        // the third reel waits for the others
const s32 BREAKSLOT_REEL_STATE_ICON_IN = 7;     // until the icons' "Slot_Icon_In" has played
const s32 BREAKSLOT_REEL_STATE_READY = 8;       // ready to spin
const s32 BREAKSLOT_REEL_STATE_SPEED_UP = 9;
const s32 BREAKSLOT_REEL_STATE_SPIN = 10;
const s32 BREAKSLOT_REEL_STATE_SLOW_DOWN = 11;  // the key was pressed
const s32 BREAKSLOT_REEL_STATE_STOPPED = 12;
const s32 BREAKSLOT_REEL_STATE_BINGO = 13;      // the icon grows and fades
const s32 BREAKSLOT_REEL_STATE_MISS = 14;       // the icon scrolls away
const s32 BREAKSLOT_REEL_STATE_END = 15;

// UIBreakSlot::m_State. Names invented.
const s32 BREAKSLOT_UI_NONE = 0;  // not set up yet
const s32 BREAKSLOT_UI_MINI = 1;  // the mini slots by the audience's number
const s32 BREAKSLOT_UI_BIG = 2;   // the big slot

// BreakSlotWork::m_Flags, next to BATTLE_BREAKSLOT_FLAG_*: the second reel's chances are those of the battle with
// the Shadow Queen (BINGO_SLOT_SHADOW_QUEEN_2ND_INIT_VAL). Name invented: the scripts have none for it.
const s32 BREAKSLOT_FLAG_SHADOW_QUEEN = 1 << 3;

/** The value of the battle parameter `name` (the entries of "wld::btl::data::s_Data"). */
inline f32 FindParamValue(const char* name) {
    const data::ParamData* param = static_cast<const data::ParamData*>(
        data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum");
    while (param->m_Name == nullptr || std::strcmp(param->m_Name, name) != 0) {
        param++;
    }
    return param->m_Value;
}

/** A random number below |`n`| (0 for 0). */
inline s32 RandBelow(s32 n) {
    if (n == 0) {
        return 0;
    }
    std::uniform_int_distribution<s32> dist(0, (n < 0 ? -n : n) - 1);
    return dist(math::g_RandomEngine);
}

/** A random percentage (0 to 99). */
inline s32 RandPercent() {
    std::uniform_int_distribution<s32> dist(0, 99);
    return dist(math::g_RandomEngine);
}

/**
 * Makes the reel stop on `item` next: its index goes to just before the item's card (item_appear_force in the
 * GameCube game).
 */
// FAKE: always_inline: the game has it inlined in every caller.
__attribute__((always_inline)) inline void ItemAppearForce(BreakSlotReel* reel, s32 item) {
    for (s32 i = 0; i < reel->m_CardNum; i++) {
        if (reel->m_Cards[i] == item) {
            reel->m_Index = i - 1;
        }
        if (reel->m_Index == -1) {
            reel->m_Index = reel->m_CardNum - 1;
        }
    }
}

/** How many reels are in state `state`. */
inline s32 CountReels(s32 state) {
    s32 count = 0;
    for (s32 i = 0; i < BREAKSLOT_REEL_NUM; i++) {
        if (g_BreakSlotWork.m_Reels[i].m_State == state) {
            count++;
        }
    }
    return count;
}

/** A copy of the event `handle`. */
inline as::ContextHandle CopyEvent(const as::ContextHandle& handle) {
    as::ContextHandle copy;
    copy = handle;
    return copy;
}

/** Whether the event `handle` still runs. */
inline bool IsEventRunning(as::ContextHandle handle) {
    return unit::IsRunningEvent(handle);
}

/** Goes to the step `phase` of the slot's sequence, its timer from the start. */
inline void StartPhase(s32 phase) {
    g_BreakSlotWork.m_Phase = phase;
    g_BreakSlotWork.m_PhaseTimer = 0.0f;
}

/** Puts `reel` in the state `state`, its frame count from the start. */
inline void StartReelState(BreakSlotReel* reel, s32 state) {
    reel->m_State = state;
    reel->m_Count = 0.0f;
}

/** How many neighbouring reels show the same item (2: a BINGO). */
inline s32 CountMatches() {
    BreakSlotReel* reels = g_BreakSlotWork.m_Reels;
    return (reels[0].m_Item == reels[1].m_Item) + (reels[1].m_Item == reels[2].m_Item);
}

/** The slot's window opens for the spin. */
inline void StartSpinUI(wld::btl::ui::UIBreakSlot* slotUI) {
    if (slotUI->m_State == BREAKSLOT_UI_BIG) {
        return;
    }
    slotUI->m_Slot->m_Position = math::Vec3(0.0f, 0.0f, -60.0f);
    slotUI->m_Slot->changeAnime("Slot_Layout_BINGO_Out", 1, 0, 0.0f);
    slotUI->m_Slot->setAnimeFrame(999.0f, 1);
    slotUI->m_Slot->changeAnime("Slot_Layout_Base_In", 3, 0, 0.0f);
    slotUI->m_Slot->changeAnime("Slot_Layout_Start_In", 6, 0, 0.0f);
    slotUI->m_Slot->show();
    for (s32 i = 0; i < wld::btl::ui::UIBreakSlot::ICON_NUM; i++) {
        slotUI->m_Icons[i].m_Layer->hide();
    }
    slotUI->m_Key->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
    slotUI->m_Key->setAnimeFrame(0.0f, 0);
    slotUI->m_Key->setAnimeSpeed(0.0f, 0);
    slotUI->m_Key->changeAnime("AC_Parts_Key_Glow_Off", 5, 0, 0.0f);
    slotUI->m_Key->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
    slotUI->m_Key->changeAnime("AC_Parts_Key_Dark", 2, 0, 0.0f);
    slotUI->m_Key->show();
    slotUI->m_KeyBase->show();
    slotUI->m_KeyBase->setFollow("Lct_Key", slotUI->m_Key, false);
    slotUI->m_Slot->setFollow("Lct_Key", slotUI->m_KeyBase, false);
    snd::se::Play("", "SE_BTL_CMN_Slot_Reach_Spin_Start", snd::Fade(0.0f), 0.0f, 1.0f);
    slotUI->m_State = BREAKSLOT_UI_BIG;
}

/** The camera back to its default mode. */
// FAKE: BattleCamera::setMode(0, 0) written out and always inlined, as CameraSetMode0Inline in
// seq_phase.cpp.
__attribute__((always_inline)) inline void ResetCamera(BattleCamera* camera) {
    if (camera->m_PriLimit > 0) {
        return;
    }
    camera->m_Mode = camera::BTL_CAMERA_MODE_DEFAULT;
    camera->m_Zoom = 0.0f;
    camera->m_MoveSpeedLv = 1;
    camera->m_ModeCount = 0;
    camera->m_ZoomSpeedLv = 1;
    camera->m_ModeReset = true;
    camera->m_Limit = false;
    camera->m_PosOffset = math::Vec3(0.0f, 0.0f, 0.0f);
    camera->m_Flags &= ~(CAMERA_FLAG_NO_MOVE_X | CAMERA_FLAG_NO_MOVE_Y | CAMERA_FLAG_NO_MOVE_Z | CAMERA_FLAG_POS_OFFSET);
    camera->m_ModeStep = 0;
}

// The key of the pad that stops a reel (the A button).
const u32 BREAKSLOT_STOP_KEY = 0x100;

// The audience the BINGO brings in or sends away (`updown` in the GameCube game).
f32 s_UpDown;

}  // namespace

/** The key is pressed to stop a reel. */
// FAKE: not static, so that it is inlined only at the link and its Fade does not affect the code of the calls
// before.
void PushKeyUI(wld::btl::ui::UIBreakSlot* slotUI, BreakSlotReel* reel) {
    slotUI->m_Key->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
    slotUI->m_Key->changeAnime("AC_Parts_Key_Glow", 5, 0, 0.0f);
    slotUI->m_Slot->changeAnime("Slot_Layout_Start_Out", 6, 0, 0.0f);
    snd::se::Play("", "SE_BTL_CMN_Slot_PushA", snd::Fade(0.0f), 0.0f, 1.0f);
    reel->m_State = BREAKSLOT_REEL_STATE_SLOW_DOWN;
    reel->m_SpinAccel = -1.0f;
}

/** Clears the reels of `work`. */
static void ResetReels(BreakSlotWork* work) {
// Kept (possibly original): the loop is unrolled as in the game.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < BREAKSLOT_REEL_NUM; i++) {
        BreakSlotReel* reel = &work->m_Reels[i];
        reel->m_Kind = 0;
        reel->m_Flags = 0;
        reel->m_State = BREAKSLOT_REEL_STATE_EMPTY;
        reel->m_Count = 0.0f;
        reel->m_Item = 0;
        reel->m_Cards = nullptr;
        reel->m_CardNum = 0;
        reel->m_Index = 0;
        reel->m_Pos = math::Vec3::Zero();
        reel->m_Scroll = math::Vec3::Zero();
        reel->m_Rot = math::Vec3::Zero();
        reel->m_Scale = math::Vec3::Zero();
        reel->m_Pivot = math::Vec3::Zero();
        reel->m_SpinSpeed = 0.0f;
        reel->m_SpinAccel = 0.0f;
        reel->m_Alpha = 0;
    }
}

/** Clears the bingo slot. */
void BattleBreakSlot_Init(BreakSlotWork* work) {
    work->m_Flags = 0;
    work->m_Phase = BREAKSLOT_PHASE_FILL;
    work->m_PhaseTimer = 0.0f;
    work->m_ReelNo = 0;
    work->m_BreakTurn = 0;
    work->m_BreakRate = 0.0f;
    ResetReels(work);
    work->m_SpinSe.Invalidate();
    work->m_MsgEvent.reset();
    work->m_EffectEvent.reset();
    work->m_BingoIn = 0;
}

/** One frame of the bingo slot: the reels, a bingo or a miss. */
void BattleBreakSlot_Main() {
    BreakSlotWork& work = g_BreakSlotWork;
    BreakSlotReel* reels = work.m_Reels;
    BattleWork* battle = g_BattleWork;
    switch (work.m_Phase) {
    case BREAKSLOT_PHASE_FILL:
        // Two reels are filled: with the same item only the third is missing, otherwise they empty again.
        if (CountReels(BREAKSLOT_REEL_STATE_SHOW) == 2) {
            if (reels[0].m_Item == reels[1].m_Item) {
                if (!battle->m_Command->checkConcluded(false)) {
                    snd::se::Play("", "SE_BTL_CMN_Slot_Reach", snd::Fade(0.0f), 0.0f, 1.0f);
                }
                StartPhase(BREAKSLOT_PHASE_REACH);
            } else {
                StartPhase(BREAKSLOT_PHASE_RESET);
            }
        }
        break;
    case BREAKSLOT_PHASE_RESET: {
        f32 timer = work.m_PhaseTimer + GetFieldTimeStep();
        if (work.m_PhaseTimer < 60.0f && timer >= 60.0f) {
            StartReelState(&reels[0], BREAKSLOT_REEL_STATE_DROP);
            StartReelState(&reels[1], BREAKSLOT_REEL_STATE_DROP);
        }
        if (CountReels(BREAKSLOT_REEL_STATE_EMPTY) == 3) {
            work.m_ReelNo = 0;
            work.m_Phase = BREAKSLOT_PHASE_END;
        }
        work.m_PhaseTimer = timer;
        break;
    }
    case BREAKSLOT_PHASE_START: {
        // Every reel has come in: the camera turns back and the slot spins.
        s32 count = 0;
        for (s32 i = 0; i < BREAKSLOT_REEL_NUM; i++) {
            s32 state = reels[i].m_State;
            if (state == BREAKSLOT_REEL_STATE_WAIT || state == BREAKSLOT_REEL_STATE_READY ||
                state == BREAKSLOT_REEL_STATE_STOPPED) {
                count++;
            }
        }
        if (count != 3) {
            break;
        }
        ResetCamera(battle->m_Camera);
        StartSpinUI(g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIBreakSlot>());
        // The third reel's icon comes in; once it is there, the reel starts to spin.
        for (s32 i = 0; i < BREAKSLOT_REEL_NUM; i++) {
            if (reels[i].m_State == BREAKSLOT_REEL_STATE_WAIT) {
                reels[i].m_State = BREAKSLOT_REEL_STATE_ICON_IN;
            } else if (reels[i].m_State == BREAKSLOT_REEL_STATE_READY) {
                work.m_Phase = BREAKSLOT_PHASE_SPIN;
                work.m_PhaseTimer = 0.0f;
                reels[i].m_State = BREAKSLOT_REEL_STATE_SPEED_UP;
                work.m_SpinSe = snd::se::Play("", "SE_BTL_CMN_Slot_Reach_Spin_lp", snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }
        break;
    }
    case BREAKSLOT_PHASE_SPIN: {
        if (CountReels(BREAKSLOT_REEL_STATE_STOPPED) == 3) {
            StartPhase(BREAKSLOT_PHASE_RESULT);
            if (work.m_SpinSe.isValid()) {
                work.m_SpinSe.Get<snd::Voice>()->Stop(snd::Fade(0.0f), false);
            }
            return;
        }
        if ((g_BtlPads[0].m_Trigger[0] & BREAKSLOT_STOP_KEY) && work.m_PhaseTimer >= 15.0f) {
            // A press stops the first reel still spinning.
            BreakSlotReel* reel = nullptr;
            if (reels[0].m_State == BREAKSLOT_REEL_STATE_SPIN) {
                reel = &reels[0];
            } else if (reels[1].m_State == BREAKSLOT_REEL_STATE_SPIN) {
                reel = &reels[1];
            } else if (reels[2].m_State == BREAKSLOT_REEL_STATE_SPIN) {
                reel = &reels[2];
            }
            if (reel != nullptr) {
                PushKeyUI(battle->m_UIManager->getUI<wld::btl::ui::UIBreakSlot>(), reel);
            }
        }
        work.m_PhaseTimer += GetFieldTimeStep();
        if (reels[2].m_State == BREAKSLOT_REEL_STATE_SPIN) {
            wld::btl::ui::UIBreakSlot* slotUI = g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIBreakSlot>();
            slotUI->m_Key->changeAnime("AC_Parts_Key_Repeat", 1, 0, 0.0f);
            slotUI->m_Key->changeAnime("AC_Parts_Key_Light", 2, 0, 0.0f);
        }
        break;
    }
    case BREAKSLOT_PHASE_RESULT:
        if (work.m_PhaseTimer >= 20.0f) {
            wld::btl::ui::UIBreakSlot* slotUI = battle->m_UIManager->getUI<wld::btl::ui::UIBreakSlot>();
            slotUI->m_Key->hide();
            slotUI->m_KeyBase->hide();
            if (CountMatches() >= 2) {
                work.m_Phase = BREAKSLOT_PHASE_BINGO;
                for (s32 i = 0; i < BREAKSLOT_REEL_NUM; i++) {
                    StartReelState(&reels[i], BREAKSLOT_REEL_STATE_BINGO);
                }
            } else {
                work.m_Phase = BREAKSLOT_PHASE_MISS;
                for (s32 i = 0; i < BREAKSLOT_REEL_NUM; i++) {
                    StartReelState(&reels[i], BREAKSLOT_REEL_STATE_MISS);
                }
            }
        } else if (work.m_PhaseTimer == 0.0f) {
            if (CountMatches() >= 2) {
                switch (reels[2].m_Item) {
                case wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO:
                    snd::se::Play("", "SE_BTL_CMN_Slot_Poison_Stop", snd::Fade(0.0f), 0.0f, 1.0f);
                    snd::se::Play("", "SE_BTL_CMN_Slot_Poison_Bingo", snd::Fade(0.0f), 0.0f, 1.0f);
                    break;
                case wld::btl::ui::BREAKSLOT_ITEM_KIND_STAR:
                    snd::se::Play("", "SE_BTL_CMN_Slot_Star_Stop", snd::Fade(0.0f), 0.0f, 1.0f);
                    break;
                case wld::btl::ui::BREAKSLOT_ITEM_KIND_SHINE:
                    snd::se::Play("", "SE_BTL_CMN_Slot_Star_Stop", snd::Fade(0.0f), 0.0f, 1.0f);
                    break;
                default:
                    snd::se::Play("", "SE_BTL_CMN_Slot_Success_Stop", snd::Fade(0.0f), 0.0f, 1.0f);
                    break;
                }
                g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIBreakSlot>()->startBingo();
            } else {
                if (reels[0].m_Item == wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO) {
                    snd::se::Play("", "SE_BTL_CMN_Slot_Miss_Stop_Poison", snd::Fade(0.0f), 0.0f, 1.0f);
                } else {
                    snd::se::Play("", "SE_BTL_CMN_Slot_Miss_Stop", snd::Fade(0.0f), 0.0f, 1.0f);
                }
                g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIBreakSlot>()->startMiss();
            }
        }
        work.m_PhaseTimer += GetFieldTimeStep();
        break;
    case BREAKSLOT_PHASE_BINGO:
        if (CountReels(BREAKSLOT_REEL_STATE_EMPTY) == 3) {
            work.m_Flags |= wld::btl::ui::BATTLE_BREAKSLOT_FLAG_IN_EFFECT;
            StartPhase(BREAKSLOT_PHASE_BINGO_EFFECT);
        }
        break;
    case BREAKSLOT_PHASE_BINGO_EFFECT: {
        // The BINGO plays out.
        AudienceWork* audience = battle->m_Audience;
        f32 now = work.m_PhaseTimer;
        f32 timer = now + GetFieldTimeStep();
        if (IsEventRunning(battle->m_StageWork->m_NozzleTurnEvent[2])) {
            return;
        }
        if (now < 20.0f && timer >= 20.0f && reels[0].m_Item == wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO) {
            // The poisonous mushroom goes straight on to the audience leaving.
            work.m_PhaseTimer = 40.0f;
            return;
        }
        if (now < 70.0f && timer >= 70.0f) {
            switch (reels[0].m_Item) {
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_KINOKO:
                work.m_EffectEvent = unit::RunEvent(g_BreakSlotScript.getAs<res::ResScript>(), "breakslot", 0,
                                                    "breakslot_kinoko_effect", 0);
                work.m_BreakTurn = static_cast<s32>(data::GetParamData("BINGO_SLOT_BREAK_TURN_KINOKO", 0)->m_Value);
                work.m_BreakRate = data::GetParamData("BINGO_SLOT_BREAK_AP_RATE_KINOKO", 0)->m_Value;
                break;
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_FLOWER:
                work.m_EffectEvent = unit::RunEvent(g_BreakSlotScript.getAs<res::ResScript>(), "breakslot", 0,
                                                    "breakslot_flower_effect", 0);
                work.m_BreakTurn = static_cast<s32>(data::GetParamData("BINGO_SLOT_BREAK_TURN_FLOWER", 0)->m_Value);
                work.m_BreakRate = data::GetParamData("BINGO_SLOT_BREAK_AP_RATE_FLOWER", 0)->m_Value;
                break;
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_STAR:
                work.m_EffectEvent = unit::RunEvent(g_BreakSlotScript.getAs<res::ResScript>(), "breakslot", 0,
                                                    "breakslot_star_effect", 0);
                work.m_BreakTurn = static_cast<s32>(data::GetParamData("BINGO_SLOT_BREAK_TURN_STAR", 0)->m_Value);
                work.m_BreakRate = data::GetParamData("BINGO_SLOT_BREAK_AP_RATE_STAR", 0)->m_Value;
                break;
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_SHINE:
                work.m_EffectEvent = unit::RunEvent(g_BreakSlotScript.getAs<res::ResScript>(), "breakslot", 0,
                                                    "breakslot_shine_effect", 0);
                work.m_BreakTurn = static_cast<s32>(data::GetParamData("BINGO_SLOT_BREAK_TURN_SHINE", 0)->m_Value);
                work.m_BreakRate = data::GetParamData("BINGO_SLOT_BREAK_AP_RATE_SHINE", 0)->m_Value;
                break;
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO:
                work.m_EffectEvent = unit::RunEvent(g_BreakSlotScript.getAs<res::ResScript>(), "breakslot", 0,
                                                    "breakslot_doku_kinoko_effect", 0);
                break;
            }
        }
        if (now < 10.0f && timer >= 10.0f) {
            // The audience comes in: half the stage, the whole stage, or leaves for the poison.
            switch (reels[0].m_Item) {
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_KINOKO:
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_FLOWER:
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_STAR:
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_SHINE:
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO:
                g_BattleWork->m_Camera->setMode(0, camera::BTL_CAMERA_MODE_AUDIENCE);
                BattleCamera* camera = g_BattleWork->m_Camera;
                if (camera->m_PriLimit <= 0) {
                    camera->m_MoveSpeedLv = camera::CAMERA_SPEEDLV_FAST;
                    camera->m_ZoomSpeedLv = camera::CAMERA_SPEEDLV_FAST;
                }
                break;
            }
            if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) {
                g_BattleWork->m_Camera->setMode(0, camera::BTL_CAMERA_MODE_DEFAULT);
            }
            s_UpDown = 0.0f;
            switch (reels[0].m_Item) {
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_KINOKO:
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_FLOWER:
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_STAR:
                s_UpDown = static_cast<f32>(audience->addNum(audience->m_Max / 2));
                break;
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_SHINE:
                s_UpDown = static_cast<f32>(audience->addNum(audience->m_Max));
                break;
            case wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO:
                s_UpDown = static_cast<f32>(audience->addNum(-audience->m_Max));
                break;
            }
            if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) {
                s_UpDown = 0.0f;
            }
            audience->addTargetNum(0.0f, s_UpDown);
            if (s_UpDown > 0.0f) {
                audience->soundBingoIn(s_UpDown);
                work.m_BingoIn = 1;
            } else if (s_UpDown < 0.0f) {
                audience->soundBingoOut(-s_UpDown, false);
                work.m_BingoIn = 1;
            }
            if (s_UpDown >= 0.0f) {
                audience->soundFever(false);
            }
        }
        // The voice of the audience coming in ends once most of it has sat down.
        u32 off = !(timer > 10.0f && work.m_BingoIn);
        if (!off) {
            if (audience->countStatus(audience::AUDIENCE_STATUS_ENTER, audience::AUDIENCE_STATUS_DAMAGE_ESCAPE) == 0) {
                audience->soundBingoStop();
                work.m_BingoIn = 0;
            } else {
                // FAKE: keeps the same condition tested again here.
                FAKE_VALUE(off);
                if (!(off & 1)) {
                    s32 seated = 0;
                    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
                        if ((audience->m_Members[i].m_Flags & AUDIENCE_FLAG_SEATED_MASK) == 1) {
                            seated++;
                        }
                    }
                    f32 entering = static_cast<f32>(
                        audience->countStatus(audience::AUDIENCE_STATUS_ENTER, audience::AUDIENCE_STATUS_DAMAGE_ESCAPE));
                    if (static_cast<f32>(seated) * 0.4f < entering) {
                        // The timer waits while the audience comes in.
                        work.m_PhaseTimer += GetFieldTimeStep() * -0.5f;
                    }
                }
            }
        }
        if (timer >= 160.0f &&
            audience->countStatus(audience::AUDIENCE_STATUS_ENTER, audience::AUDIENCE_STATUS_DAMAGE_ESCAPE) == 0) {
            g_BattleWork->m_Camera->setMode(0, camera::BTL_CAMERA_MODE_DEFAULT);
            BattleCamera* camera = g_BattleWork->m_Camera;
            if (camera->m_PriLimit < 1) {
                camera->m_Flags &= ~(CAMERA_FLAG_SHAKE_W | CAMERA_FLAG_SHAKE_H);
            }
        }
        if (timer >= 210.0f) {
            if (!IsEventRunning(CopyEvent(work.m_EffectEvent))) {
                // The effect is over: the result is announced.
                if (work.m_BingoIn) {
                    audience->soundBingoStop();
                    work.m_BingoIn = 0;
                }
                work.m_Phase = BREAKSLOT_PHASE_END;
                if (work.m_Flags & wld::btl::ui::BATTLE_BREAKSLOT_FLAG_BLACK_PEACH2) {
                    // The Shine once given, the Shadow Queen's chances come next.
                    work.m_Flags = (work.m_Flags & ~(wld::btl::ui::BATTLE_BREAKSLOT_FLAG_BLACK_PEACH2 |
                                                     BREAKSLOT_FLAG_SHADOW_QUEEN |
                                                     wld::btl::ui::BATTLE_BREAKSLOT_FLAG_IN_EFFECT)) |
                                   BREAKSLOT_FLAG_SHADOW_QUEEN;
                }
                work.m_Flags &= ~wld::btl::ui::BATTLE_BREAKSLOT_FLAG_IN_EFFECT;
                switch (reels[0].m_Item) {
                case wld::btl::ui::BREAKSLOT_ITEM_KIND_KINOKO:
                    work.m_MsgEvent = unit::RunEvent(g_BreakSlotScript.getAs<res::ResScript>(), "breakslot_msg", 0,
                                                     "breakslot_msg_hp_max", 0);
                    break;
                case wld::btl::ui::BREAKSLOT_ITEM_KIND_FLOWER:
                    work.m_MsgEvent = unit::RunEvent(g_BreakSlotScript.getAs<res::ResScript>(), "breakslot_msg", 0,
                                                     "breakslot_msg_fp_max", 0);
                    break;
                case wld::btl::ui::BREAKSLOT_ITEM_KIND_STAR:
                    work.m_MsgEvent = unit::RunEvent(g_BreakSlotScript.getAs<res::ResScript>(), "breakslot_msg", 0,
                                                     "breakslot_msg_star_max", 0);
                    break;
                case wld::btl::ui::BREAKSLOT_ITEM_KIND_SHINE:
                    work.m_MsgEvent = unit::RunEvent(g_BreakSlotScript.getAs<res::ResScript>(), "breakslot_msg", 0,
                                                     "breakslot_msg_super_max", 0);
                    break;
                case wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO:
                    work.m_MsgEvent = unit::RunEvent(g_BreakSlotScript.getAs<res::ResScript>(), "breakslot_msg", 0,
                                                     "breakslot_msg_fault", 0);
                    break;
                }
            }
        }
        work.m_PhaseTimer += GetFieldTimeStep();
        break;
    }
    case BREAKSLOT_PHASE_MISS:
        if (CountReels(BREAKSLOT_REEL_STATE_EMPTY) == 3) {
            work.m_Phase = BREAKSLOT_PHASE_END;
        }
        break;
    case BREAKSLOT_PHASE_END:
        work.m_Phase = BREAKSLOT_PHASE_FILL;
        break;
    }
}

/** Shows the bingo. */
void wld::btl::ui::UIBreakSlot::startBingo() {
    m_Slot->changeAnime("Slot_Layout_BINGO_In", 1, 0, 0.0f);
    m_Slot->changeAnime("Slot_Layout_Base_Glow", 4, 0, 0.0f);
    if (g_BreakSlotWork.m_Reels[0].m_Item == wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO) {
        unit::RunEvent(g_BreakSlotScript.getAs<res::ResScript>(), "breakslot_bingo_effect", 0,
                       "breakslot_bingo_effect_poison", 0);
        return;
    }
    as::ContextHandle handle = unit::RunEvent(g_BreakSlotScript.getAs<res::ResScript>(), "breakslot_bingo_effect", 0,
                                              "breakslot_bingo_effect", 0);
    // The effect is told the reels' item in its first local work variable.
    if (handle.get() != nullptr) {
        handle.getLW_Var(0) = g_BreakSlotWork.m_Reels[0].m_Item;
    }
}

/** Shows that the reels missed. */
void wld::btl::ui::UIBreakSlot::startMiss() {
    m_Slot->changeAnime("Slot_Layout_Base_Out", 3, 0, 0.0f);
    m_Slot->changeAnime("Slot_Layout_Start_Out", 6, 0, 0.0f);
    m_Key->hide();
    m_KeyBase->hide();
}

/** Frees the bingo slot and its script. */
void BattleBreakSlot_End() {
    for (s32 i = 0; i < BREAKSLOT_REEL_NUM; i++) {
        if (g_BreakSlotWork.m_Reels[i].m_Cards != nullptr) {
            g_BattleAllocator.Free(g_BreakSlotWork.m_Reels[i].m_Cards);
        }
    }
    res::ResScript* script = g_BreakSlotScript.getAs<res::ResScript>();
    as::g_Manager->stopScript(script->getScript(), true);
}

/**
 * Fills the next reel of the bingo slot with an item, once Mario has a Crystal Star: the first reel by the weights
 * in the battle parameters.
 */
void BattleBreakSlot_PointInc() {
    BattleWork* battle = g_BattleWork;
    unit::BTLUNIT* mario = battle->getMario();
    // Nothing before the first crystal star, or in a lecture's battle.
    if (pouch::g_PouchData->starStones == 0) {
        return;
    }
    if (battle->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
        return;
    }
    BreakSlotWork& work = g_BreakSlotWork;
    s32 no = work.m_ReelNo;
    BreakSlotReel* reel = &work.m_Reels[no];
    reel->m_State = BREAKSLOT_REEL_STATE_FILL;
    reel->m_Count = 0.0f;
    work.m_ReelNo = no + 1;
    if (no >= BREAKSLOT_REEL_NUM) {
        work.m_ReelNo = BREAKSLOT_REEL_NUM;
        return;
    }

    switch (reel->m_Kind) {
    case 0: {
        // The first reel shows the slot and draws its item by the weights of
        // BINGO_SLOT_1ST_INIT_VAL and _ADD_VAL (more for the HP and FP Mario has lost).
        wld::btl::ui::UIBreakSlot* slotUI = battle->m_UIManager->getUI<wld::btl::ui::UIBreakSlot>();
        slotUI->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        slotUI->m_Layout->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        slotUI->m_Layout->hideLocator("Num_Audience");
        slotUI->m_Layout->show();
        for (s32 i = 0; i < wld::btl::ui::UIBreakSlot::MINISLOT_NUM; i++) {
            slotUI->m_MiniSlots[i].m_Layer->hide();
        }
        slotUI->m_ShowMinislot = true;
        slotUI->m_State = BREAKSLOT_UI_MINI;
        reel->m_Index = 0;
        f32 init[5];
        f32 add[5];
        f32 dokuInit[5];
        f32 dokuAdd[5];
        init[0] = FindParamValue("BINGO_SLOT_1ST_INIT_VAL");
        add[0] = FindParamValue("BINGO_SLOT_1ST_ADD_VAL");
        dokuInit[0] = FindParamValue("BINGO_SLOT_DOKU_1ST_INIT_VAL");
        dokuAdd[0] = FindParamValue("BINGO_SLOT_DOKU_1ST_ADD_VAL");
        init[1] = data::GetParamData("BINGO_SLOT_1ST_INIT_VAL", 1)->m_Value;
        add[1] = data::GetParamData("BINGO_SLOT_1ST_ADD_VAL", 1)->m_Value;
        dokuInit[1] = data::GetParamData("BINGO_SLOT_DOKU_1ST_INIT_VAL", 1)->m_Value;
        dokuAdd[1] = data::GetParamData("BINGO_SLOT_DOKU_1ST_ADD_VAL", 1)->m_Value;
        init[2] = data::GetParamData("BINGO_SLOT_1ST_INIT_VAL", 2)->m_Value;
        add[2] = data::GetParamData("BINGO_SLOT_1ST_ADD_VAL", 2)->m_Value;
        dokuInit[2] = data::GetParamData("BINGO_SLOT_DOKU_1ST_INIT_VAL", 2)->m_Value;
        dokuAdd[2] = data::GetParamData("BINGO_SLOT_DOKU_1ST_ADD_VAL", 2)->m_Value;
        init[3] = data::GetParamData("BINGO_SLOT_1ST_INIT_VAL", 3)->m_Value;
        add[3] = data::GetParamData("BINGO_SLOT_1ST_ADD_VAL", 3)->m_Value;
        dokuInit[3] = data::GetParamData("BINGO_SLOT_DOKU_1ST_INIT_VAL", 3)->m_Value;
        dokuAdd[3] = data::GetParamData("BINGO_SLOT_DOKU_1ST_ADD_VAL", 3)->m_Value;
        init[4] = data::GetParamData("BINGO_SLOT_1ST_INIT_VAL", 4)->m_Value;
        add[4] = data::GetParamData("BINGO_SLOT_1ST_ADD_VAL", 4)->m_Value;
        dokuInit[4] = data::GetParamData("BINGO_SLOT_DOKU_1ST_INIT_VAL", 4)->m_Value;
        dokuAdd[4] = data::GetParamData("BINGO_SLOT_DOKU_1ST_ADD_VAL", 4)->m_Value;
        // With the poisonous mushroom in the slot the DOKU weights apply.
        bool poison = pouch::g_Switch->getGswf("GSWF_BTL_BINGO_SLOT_POISON_KINOKO");
        s32 weights[5];
        s32 lostHp = mario->m_MaxHp - mario->m_Hp;
        weights[0] = static_cast<s32>((poison ? dokuInit[0] : init[0]) +
                                      static_cast<f32>(lostHp) * (poison ? dokuAdd[0] : add[0]));
        s32 lostFp = mario->m_MaxFp - mario->m_Fp;
        weights[1] = static_cast<s32>((poison ? dokuInit[1] : init[1]) +
                                      static_cast<f32>(lostFp) * (poison ? dokuAdd[1] : add[1]));
        weights[2] = static_cast<s32>((poison ? dokuInit[2] : init[2]) + 0.0f * (poison ? dokuAdd[2] : add[2]));
        weights[3] = static_cast<s32>(poison ? dokuInit[3] : init[3]);
        weights[4] = static_cast<s32>(poison ? dokuInit[4] : init[4]);
        s32 total = weights[0] + weights[1] + weights[2] + weights[3] + weights[4];
        s32 roll = RandBelow(total);
        s32 item = -1;
        for (s32 i = 0; i < 5; i++) {
            if (roll < weights[i]) {
                item = i;
                break;
            }
            roll -= weights[i];
        }
        if (item >= 0) {
            ItemAppearForce(reel, item);
        }
        if (work.m_Flags & wld::btl::ui::BATTLE_BREAKSLOT_FLAG_SAC_LECTURE) {
            ItemAppearForce(reel, wld::btl::ui::BREAKSLOT_ITEM_KIND_SHINE);
        }
        if (work.m_Flags & wld::btl::ui::BATTLE_BREAKSLOT_FLAG_BLACK_PEACH2) {
            ItemAppearForce(reel, wld::btl::ui::BREAKSLOT_ITEM_KIND_SHINE);
        }
        reel->m_Item = reel->m_Cards[reel->m_Index];
        break;
    }
    case 1: {
        // The second reel gives the first reel's item again by the chance of
        // BINGO_SLOT_2ND_INIT_VAL, or draws another by the same weights.
        reel->m_Index = 0;
        f32 chance[5];
        f32 dokuChance[5];
        chance[0] = FindParamValue("BINGO_SLOT_2ND_INIT_VAL");
        dokuChance[0] = FindParamValue("BINGO_SLOT_DOKU_2ND_INIT_VAL");
        chance[1] = data::GetParamData("BINGO_SLOT_2ND_INIT_VAL", 1)->m_Value;
        dokuChance[1] = data::GetParamData("BINGO_SLOT_DOKU_2ND_INIT_VAL", 1)->m_Value;
        chance[2] = data::GetParamData("BINGO_SLOT_2ND_INIT_VAL", 2)->m_Value;
        dokuChance[2] = data::GetParamData("BINGO_SLOT_DOKU_2ND_INIT_VAL", 2)->m_Value;
        chance[3] = data::GetParamData("BINGO_SLOT_2ND_INIT_VAL", 3)->m_Value;
        dokuChance[3] = data::GetParamData("BINGO_SLOT_DOKU_2ND_INIT_VAL", 3)->m_Value;
        chance[4] = data::GetParamData("BINGO_SLOT_2ND_INIT_VAL", 4)->m_Value;
        dokuChance[4] = data::GetParamData("BINGO_SLOT_DOKU_2ND_INIT_VAL", 4)->m_Value;
        bool poison = pouch::g_Switch->getGswf("GSWF_BTL_BINGO_SLOT_POISON_KINOKO");
        f32* used = poison ? dokuChance : chance;
        if (work.m_Flags & BREAKSLOT_FLAG_SHADOW_QUEEN) {
            used[0] = data::GetParamData("BINGO_SLOT_SHADOW_QUEEN_2ND_INIT_VAL", 0)->m_Value;
            used[1] = data::GetParamData("BINGO_SLOT_SHADOW_QUEEN_2ND_INIT_VAL", 0)->m_Value;
            used[2] = data::GetParamData("BINGO_SLOT_SHADOW_QUEEN_2ND_INIT_VAL", 0)->m_Value;
            used[3] = data::GetParamData("BINGO_SLOT_SHADOW_QUEEN_2ND_INIT_VAL", 0)->m_Value;
        }
        s32 weights[5];
        weights[0] = static_cast<s32>(used[0]);
        weights[1] = static_cast<s32>(used[1]);
        weights[2] = static_cast<s32>(used[2]);
        weights[3] = static_cast<s32>(used[3]);
        weights[4] = static_cast<s32>(used[4]);
        if (RandPercent() < weights[work.m_Reels[0].m_Item]) {
            ItemAppearForce(reel, work.m_Reels[0].m_Item);
        } else {
            bool found = false;
            while (!found) {
                s32 total = 0;
                for (s32 i = 0; i < 5; i++) {
                    total += weights[i];
                }
                s32 roll = RandBelow(total);
                for (s32 i = 0; i < 5; i++) {
                    if (roll < weights[i]) {
                        if (work.m_Reels[0].m_Item != i) {
                            ItemAppearForce(reel, i);
                            found = true;
                        }
                        break;
                    }
                    roll -= weights[i];
                }
            }
        }
        if (work.m_Flags & wld::btl::ui::BATTLE_BREAKSLOT_FLAG_SAC_LECTURE) {
            ItemAppearForce(reel, wld::btl::ui::BREAKSLOT_ITEM_KIND_SHINE);
        }
        if (work.m_Flags & wld::btl::ui::BATTLE_BREAKSLOT_FLAG_BLACK_PEACH2) {
            ItemAppearForce(reel, wld::btl::ui::BREAKSLOT_ITEM_KIND_SHINE);
        }
        reel->m_Item = reel->m_Cards[reel->m_Index];
        // In the lecture the reel stays there.
        if (pouch::g_Switch->getGswf("GSWF_BTL_LECTURE_BREAK_SLOT")) {
            return;
        }
        // Otherwise it goes on at random, but not to the card the first reel is at.
        while (true) {
            reel->m_Index = RandBelow(reel->m_CardNum);
            const s32& first = work.m_Reels[0].m_Cards[work.m_Reels[0].m_Index];
            const s32& next = reel->m_Cards[reel->m_Index + 1 < reel->m_CardNum ? reel->m_Index + 1 : 0];
            if (first != next) {
                break;
            }
        }
        break;
    }
    case 2:
        // The third reel only differs from the second (the real result comes from the spin).
        do {
            reel->m_Index = RandBelow(reel->m_CardNum);
            reel->m_Item = reel->m_Cards[reel->m_Index];
        } while (reel->m_Item == work.m_Reels[1].m_Item);
        break;
    }
}

/** Starts the slot once all its reels are filled; whether the bingo slot is at work. */
bool BattleBreakSlot_CheckReaction() {
    BreakSlotWork& work = g_BreakSlotWork;
    AudienceSound* sound = g_BattleWork->m_Audience->m_Sound;
    // A filled slot starts.
    if (work.m_ReelNo > 2) {
        work.m_ReelNo = 0;
        work.m_Phase = BREAKSLOT_PHASE_START;
        for (s32 i = 0; i < BREAKSLOT_REEL_NUM; i++) {
            work.m_Reels[i].m_State = BREAKSLOT_REEL_STATE_MOVE;
            work.m_Reels[i].m_Count = 0.0f;
        }
    }
    // The fever loop quiets down after two seconds.
    if (sound->m_FeverVoice.isValid() && sound->m_FeverFullVolume) {
        if (sound->m_FeverVoice.Get<snd::Voice>()->GetPlayTime(0) >= 2000.0f) {
            snd::slot::SetVolume("SE_Voice_Audience_Fever", 0.3f, 2000.0f);
            sound->m_FeverFullVolume = false;
        }
    }
    if (static_cast<u32>(work.m_Phase - BREAKSLOT_PHASE_RESET) < BREAKSLOT_PHASE_END - BREAKSLOT_PHASE_RESET + 1 ||
        unit::IsEventRunning(work.m_MsgEvent)) {
        return true;
    }
    g_BattleWork->m_Camera->setMode(0, camera::BTL_CAMERA_MODE_DEFAULT);
    BattleCamera* camera = g_BattleWork->m_Camera;
    if (camera->m_PriLimit < 1) {
        camera->m_MoveSpeedLv = camera::CAMERA_SPEEDLV_FAST;
        camera->m_ZoomSpeedLv = camera::CAMERA_SPEEDLV_FAST;
    }
    AudienceWork* audience = g_BattleWork->m_Audience;
    if (!(audience->m_BaseFlags & (audience::BATTLE_AUDIENCEBASE_FLAG_SAC_LECTURE |
                                   audience::BATTLE_AUDIENCEBASE_FLAG_AUDIENCE_LECTURE))) {
        // Seat or send away members towards the target count, the ones leaving not counted (as
        // AudienceWork's own).
        s32 target = std::max(static_cast<s32>(audience->m_TargetNum + audience->m_TargetExtraNum), 0);
        s32 max = target > audience->m_Max ? audience->m_Max : target;
        s32 num = 0;
        s64 no = 0;
        const AudienceMember* member = audience->m_Members;
        while (no < AUDIENCE_MAX) {
            if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == 1 &&
                static_cast<u32>(member->m_Status - audience::AUDIENCE_STATUS_ESCAPE) >
                    audience::AUDIENCE_STATUS_DAMAGE_ESCAPE - audience::AUDIENCE_STATUS_ESCAPE) {
                num++;
            }
            no++;
            member++;
        }
        audience->addNum(max - num);
    }
    work.m_MsgEvent.reset();
    return false;
}

/** One turn less of the bingo's effect; at the end the audience calms down. */
void BattleBreakSlot_DecBreakTurn() {
    BreakSlotWork& work = g_BreakSlotWork;
    AudienceWork* audience = g_BattleWork->m_Audience;
    if (work.m_BreakTurn-- <= 0) {
        work.m_BreakTurn = 0;
        // The boost is over: the fever loop stops.
        audience->soundFeverStop();
        audience->soundNoize();
    }
}

namespace ui {

UIBreakSlot::UIBreakSlot(Manager* manager)
    : UIBase(manager), m_Layout(nullptr), m_Slot(nullptr) {
    // FAKE: part 0's scale is set once more before the loop. Without the store the compiler joins the
    // clearing of part 0's m_Pos with its default constructor's.
    m_MiniSlots[0].m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    for (s32 i = 0; i < MINISLOT_NUM; i++) {
        m_MiniSlots[i].m_Layer = nullptr;
        m_MiniSlots[i].m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
        m_MiniSlots[i].m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    }
    for (s32 i = 0; i < ICON_NUM; i++) {
        m_Icons[i].m_Layer = nullptr;
        m_Icons[i].m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
        m_Icons[i].m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    }
    m_Key = nullptr;
    m_KeyBase = nullptr;
    m_ShowMinislot = false;
    m_State = BREAKSLOT_UI_NONE;
}

UIBreakSlot::~UIBreakSlot() {}

/** Loads the layouts of the bingo slots: the frame, the small slot, the icons and the button. */
void UIBreakSlot::entry() {
    m_State = BREAKSLOT_UI_NONE;
    BattleBreakSlot_Init(&g_BreakSlotWork);
    m_Layout = new UILayer(m_Manager);
    addChild(m_Layout);
    m_Layout->load("Command_Layout", "ui/battle", "Command_Layout");
    m_Slot = new UILayer(m_Manager);
    addChild(m_Slot);
    m_Slot->load("base_slot", "ui/battle", "Slot_Layout");
    // Kept (possibly original): the loop is unrolled as in the game.
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < MINISLOT_NUM; i++) {
        m_MiniSlots[i].m_Layer = new UILayer(m_Manager);
        addChild(m_MiniSlots[i].m_Layer);
        m_MiniSlots[i].m_Layer->load("minislot", "ui/battle", "MiniSlot");
    }
    // Kept (possibly original): the loop is unrolled as in the game.
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < UIBreakSlot::ICON_NUM; i++) {
        m_Icons[i].m_Layer = new UILayer(m_Manager);
        addChild(m_Icons[i].m_Layer);
        m_Icons[i].m_Layer->load("slot", "ui/battle", "Slot_Icon");
    }
    m_KeyBase = new UILayer(m_Manager);
    addChild(m_KeyBase);
    m_KeyBase->load("buttonBase", "ui/battle", "AC_Key_Base");
    m_Key = new UILayer(m_Manager);
    addChild(m_Key);
    m_Key->load("button", "ui/battle", "AC_Parts_Key");
    m_Layout->createScissor();
    m_Slot->createScissor();
    UIBase::entry();
}

/** Frees the layouts of the bingo slots. */
void UIBreakSlot::release() {
    UIBase::release();
    for (s32 i = 0; i < MINISLOT_NUM; i++) {
        m_MiniSlots[i].m_Layer = nullptr;
    }
    for (s32 i = 0; i < ICON_NUM; i++) {
        m_Icons[i].m_Layer = nullptr;
    }
    m_KeyBase = nullptr;
    m_Key = nullptr;
    m_Layout = nullptr;
    m_Slot = nullptr;
}

/** Moves the reels and the button of the bingo slots for this frame. */
void UIBreakSlot::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == BREAKSLOT_UI_MINI || m_State == BREAKSLOT_UI_BIG) {
        auto* audience = g_BattleWork->m_Audience;
        // The reels' icons move from the mini slots' locators.
        const math::Vec3& lct1 = m_Layout->getLocatorWorldPos("Lct_Minislot_1");
        const math::Vec3& lct2 = m_Layout->getLocatorWorldPos("Lct_Minislot_2");
        math::Vec3 slot1 = lct1;
        math::Vec3 slot2 = lct2;
        f32 slotY = slot1.get_y();
        // FAKE: read here; otherwise the compiler moves the read below the search for the parameter.
        FAKE_USE_FP_VOLATILE(slotY);
        f32 rate = data::GetParamData("BINGO_SLOT_3RD_REAL_SPEED", 0)->m_Value / 100.0f;
        f32 top = slotY + 96.0f;
        f32 low = slotY - 96.0f;
        f32 spacing = slot2.get_x() - slot1.get_x();
        BreakSlotReel* reel = g_BreakSlotWork.m_Reels;
        for (s32 i = 0; i < BREAKSLOT_REEL_NUM; i++, reel++) {
            switch (reel->m_State) {
            case BREAKSLOT_REEL_STATE_EMPTY:
                reel->m_Flags &= ~BREAKSLOT_REEL_FLAG_DISP;
                reel->m_Alpha = 0xff;
                break;
            case BREAKSLOT_REEL_STATE_FILL: {
                // The item drops in from above the mini slot, then settles.
                if (i != 2) {
                    reel->m_Flags |= BREAKSLOT_REEL_FLAG_DISP;
                }
                reel->m_Count += GetFieldTimeStep();
                s32 frame = static_cast<s32>(reel->m_Count);
                s32 type = 0;
                // FAKE: keeps `type` a value of its own, which sets the order of the first call's arguments.
                FAKE_VALUE(type);
                f32 y;
                if (reel->m_Count <= 5.0f) {
                    y = IntplValue(top, slotY, type, frame, 5, false);
                } else {
                    y = IntplValue(slotY, low, 4, frame - 5, 20, false);
                }
                reel->m_Alpha = 0xff;
                reel->m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
                math::Vec3 pos(0.0f, 0.0f, 0.0f);
                pos.set_x(slot1.get_x() + spacing * static_cast<f32>(i));
                pos.set_y(y);
                reel->m_Pos = pos;
                reel->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
                reel->m_Pivot = math::Vec3(0.0f, 0.0f, 0.0f);
                if (reel->m_Count >= 25.0f) {
                    reel->m_State = BREAKSLOT_REEL_STATE_SHOW;
                    reel->m_Index++;
                    if (reel->m_Index >= reel->m_CardNum) {
                        reel->m_Index -= reel->m_CardNum;
                    }
                    reel->m_Item = reel->m_Cards[reel->m_Index];
                    reel->m_Pos = math::Vec3(slot1.get_x() + spacing * static_cast<f32>(i), slotY, 0.0f);
                }
                break;
            }
            case BREAKSLOT_REEL_STATE_SHOW:
                reel->m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
                reel->m_Pos = math::Vec3(slot1.get_x() + spacing * static_cast<f32>(i), slotY, 0.0f);
                reel->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
                if (reel->m_Flags & BREAKSLOT_REEL_FLAG_HIDE) {
                    reel->m_Flags &= ~BREAKSLOT_REEL_FLAG_HIDE;
                    reel->m_State = BREAKSLOT_REEL_STATE_DROP;
                    reel->m_Count = 0.0f;
                }
                break;
            case BREAKSLOT_REEL_STATE_DROP: {
                // The item drops out of the mini slot and the reel empties.
                f32 y = IntplValue(slotY, low, 0, static_cast<s32>(reel->m_Count), 20, false);
                reel->m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
                reel->m_Pos = math::Vec3(slot1.get_x() + spacing * static_cast<f32>(i), y, 0.0f);
                reel->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
                reel->m_Count += GetFieldTimeStep();
                if (reel->m_Count > 20.0f) {
                    reel->m_State = BREAKSLOT_REEL_STATE_EMPTY;
                    reel->m_Count = 0.0f;
                    reel->m_Flags &= ~BREAKSLOT_REEL_FLAG_DISP;
                }
                break;
            }
            case BREAKSLOT_REEL_STATE_MOVE: {
                // The item drops out of the mini slot, then comes into the big slot.
                f32 y = IntplValue(slotY, low, 0, static_cast<s32>(reel->m_Count), 20, false);
                reel->m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
                reel->m_Pos = math::Vec3(slot1.get_x() + spacing * static_cast<f32>(i), y, 0.0f);
                reel->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
                reel->m_Count += GetFieldTimeStep();
                if (reel->m_Count > 20.0f) {
                    reel->m_State = BREAKSLOT_REEL_STATE_ENTER;
                    reel->m_Count = 0.0f;
                    reel->m_Scroll = math::Vec3(0.0f, -400.0f, 0.0f);
                }
                break;
            }
            case BREAKSLOT_REEL_STATE_ENTER: {
                reel->m_Flags |= BREAKSLOT_REEL_FLAG_DISP;
                f32 y = IntplValue(-400.0f, 0.0f, 0, static_cast<s32>(reel->m_Count), 40, false);
                reel->m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
                reel->m_Scroll = math::Vec3(0.0f, y, 0.0f);
                reel->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
                reel->m_Count += GetFieldTimeStep();
                if (reel->m_Count > 40.0f) {
                    if (reel->m_Kind == BREAKSLOT_REEL_NUM - 1) {
                        reel->m_State = BREAKSLOT_REEL_STATE_WAIT;
                        reel->m_Count = 0.0f;
                    } else {
                        reel->m_State = BREAKSLOT_REEL_STATE_STOPPED;
                        reel->m_Count = 0.0f;
                    }
                }
                break;
            }
            case BREAKSLOT_REEL_STATE_ICON_IN: {
                // Spins once every icon's "Slot_Icon_In" has played.
                bool any = false;
                bool playing = false;
                for (s32 p = 0; p < UIBreakSlot::ICON_NUM; p++) {
                    if (std::strcmp(m_Icons[p].m_Layer->getAnimeName(1), "Slot_Icon_In") == 0) {
                        any = true;
                        if (m_Icons[p].m_Layer->getAnimeFrame(1) < m_Icons[p].m_Layer->getAnimeEndFrame(1)) {
                            playing = true;
                            break;
                        }
                    }
                }
                if (any && !playing) {
                    reel->m_State = BREAKSLOT_REEL_STATE_READY;
                }
                break;
            }
            case BREAKSLOT_REEL_STATE_SPEED_UP: {
                // The reel speeds up.
                f32 speed = IntplValue(0.0f, 101.25f, 0, static_cast<s32>(reel->m_Count),
                                       static_cast<s32>(120.0f / rate), false);
                reel->m_SpinSpeed = speed;
                f32 y = speed + reel->m_Scroll.get_y();
                reel->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
                reel->m_Pivot = math::Vec3(0.0f, 0.0f, 0.0f);
                reel->m_Scroll = math::Vec3(0.0f, y, 0.0f);
                reel->m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
                if (y >= 400.0f) {
                    reel->m_Scroll.set_y(y - 400.0f);
                    s32 index = reel->m_Index + 1 < reel->m_CardNum ? reel->m_Index + 1 : 0;
                    reel->m_Index = index;
                    reel->m_Item = reel->m_Cards[index];
                }
                reel->m_Count += GetFieldTimeStep();
                if (reel->m_Count > static_cast<f32>(static_cast<s32>(120.0f / rate))) {
                    reel->m_State = BREAKSLOT_REEL_STATE_SPIN;
                    reel->m_Count = 0.0f;
                }
                break;
            }
            case BREAKSLOT_REEL_STATE_SPIN: {
                // The reel spins at its full speed.
                f32 speed = rate * 50.625f * GetFieldTimeStep();
                reel->m_SpinSpeed = speed;
                f32 y = speed + reel->m_Scroll.get_y();
                reel->m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
                reel->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
                reel->m_Scroll = math::Vec3(0.0f, y, 0.0f);
                if (y >= 400.0f) {
                    reel->m_Scroll.set_y(y - 400.0f);
                    s32 index = reel->m_Index + 1 < reel->m_CardNum ? reel->m_Index + 1 : 0;
                    reel->m_Index = index;
                    reel->m_Item = reel->m_Cards[index];
                }
                break;
            }
            case BREAKSLOT_REEL_STATE_SLOW_DOWN: {
                // The reel slows down and stops on an item the slot allows.
                f32 accel = rate * reel->m_SpinAccel;
                f32 speed = reel->m_SpinSpeed + accel * GetFieldTimeStep();
                if (speed <= 45.0f) {
                    speed = 45.0f;
                }
                f32 y = reel->m_Scroll.get_y() + speed;
                reel->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
                reel->m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
                reel->m_SpinSpeed = speed;
                reel->m_Scroll = math::Vec3(0.0f, y, 0.0f);
                if (speed >= 0.0f && y >= 400.0f) {
                    reel->m_Scroll.set_y(y - 400.0f);
                    s32 index = reel->m_Index + 1 != reel->m_CardNum ? reel->m_Index + 1 : 0;
                    reel->m_Index = index;
                    s32 item = reel->m_Cards[index];
                    reel->m_Item = item;
                    BreakSlotWork& work = g_BreakSlotWork;
                    s32 first = work.m_Reels[0].m_Item;
                    s32 second = work.m_Reels[1].m_Item;
                    // The reel spins on past a third poison mushroom (unless the audience or the queen
                    // allows it) and, in the lecture or the black peach's second battle, past
                    // anything but a Shine.
                    if ((audience->m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_NO_BAD_EVENT) &&
                        first == wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO &&
                        second == wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO &&
                        item == wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO) {
                        break;
                    }
                    if ((work.m_Flags & wld::btl::ui::BATTLE_BREAKSLOT_FLAG_BLACK_PEACH) &&
                        first == wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO &&
                        second == wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO &&
                        item == wld::btl::ui::BREAKSLOT_ITEM_KIND_DOKU_KINOKO) {
                        break;
                    }
                    if (work.m_Flags & wld::btl::ui::BATTLE_BREAKSLOT_FLAG_SAC_LECTURE) {
                        if (item != wld::btl::ui::BREAKSLOT_ITEM_KIND_SHINE) {
                            break;
                        }
                    } else if (work.m_Flags & wld::btl::ui::BATTLE_BREAKSLOT_FLAG_BLACK_PEACH2) {
                        if (item != wld::btl::ui::BREAKSLOT_ITEM_KIND_SHINE) {
                            break;
                        }
                    }
                    reel->m_State = BREAKSLOT_REEL_STATE_STOPPED;
                    reel->m_Count = 0.0f;
                    reel->m_SpinAccel = speed;
                    reel->m_Scroll.set_y(0.0f);
                }
                break;
            }
            case BREAKSLOT_REEL_STATE_STOPPED:
                // The last reel bounces as it stops.
                if (i == 2) {
                    reel->m_Count += GetFieldTimeStep();
                    f32 speed = IntplValue(reel->m_SpinSpeed, 0.0f, 0, static_cast<s32>(reel->m_Count), 20, false);
                    reel->m_SpinSpeed = speed;
                    reel->m_Scroll.set_y(speed * nn::util::SinEst(reel->m_Count * 2.0f * 3.141592f * 0.125f));
                    return;
                }
                break;
            case BREAKSLOT_REEL_STATE_BINGO: {
                // BINGO: the icon grows and fades.
                reel->m_SpinSpeed = 0.0f;
                reel->m_Scroll.set_y(0.0f);
                f32 scale = IntplValue(1.0f, 2.0f, 0, static_cast<s32>(reel->m_Count), 60, false);
                reel->m_Scale = math::Vec3(scale, scale, 1.0f);
                reel->m_Alpha = static_cast<u8>(
                    static_cast<s32>(IntplValue(255.0f, 0.0f, 0, static_cast<s32>(reel->m_Count), 60, false)));
                reel->m_Count += GetFieldTimeStep();
                if (reel->m_Count > 60.0f) {
                    reel->m_State = BREAKSLOT_REEL_STATE_END;
                    reel->m_Count = 0.0f;
                    reel->m_Flags &= ~BREAKSLOT_REEL_FLAG_DISP;
                }
                break;
            }
            case BREAKSLOT_REEL_STATE_MISS: {
                // A miss: the icon scrolls away.
                reel->m_SpinSpeed = 0.0f;
                reel->m_Scroll.set_y(0.0f);
                f32 y = IntplValue(0.0f, 400.0f, 0, static_cast<s32>(reel->m_Count), 40, false);
                reel->m_Rot = math::Vec3(0.0f, 0.0f, 0.0f);
                reel->m_Scroll = math::Vec3(0.0f, y, 0.0f);
                reel->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
                reel->m_Count += GetFieldTimeStep();
                if (reel->m_Count > 40.0f) {
                    reel->m_State = BREAKSLOT_REEL_STATE_END;
                    reel->m_Count = 0.0f;
                    reel->m_Flags &= ~BREAKSLOT_REEL_FLAG_DISP;
                }
                break;
            }
            case BREAKSLOT_REEL_STATE_END:
                reel->m_State = BREAKSLOT_REEL_STATE_EMPTY;
                break;
            }
        }
    }
}

/** The depth in the picture of a point `z` of a scissor area. */
static inline f32 CalcBreakSlotScissorDepth(gfx::models::ScissorObj* scissor, f32 z) {
    const gfx::Camera* camera = scissor->m_Scene->m_Camera;
    math::Mtx44 viewProj = camera->m_ViewMtx * camera->m_ProjMtx;
    const float32x4x4_t& m = viewProj._m;
    f32 depth = 0.0f * m.val[0][2] + 0.0f * m.val[1][2] + z * m.val[2][2];
    return m.val[3][2] + depth;
}

/**
 * Clips `layer` to the rectangle (x, y, w, h) around the screen's middle, from depth z (as
 * btl::ui::SetScissorOnAreaUI).
 */
static inline void SetScissorOnArea(UILayer* layer, f32 x, f32 y, f32 w, f32 h, f32 z) {
    if (layer->m_Scissor != nullptr) {
        s32& left = layer->m_Scissor->m_Scissor[0];
        left = static_cast<s32>(x + 960.0f);
        s32& top = layer->m_Scissor->m_Scissor[1];
        top = static_cast<s32>(y + 540.0f - h);
        s32& width = layer->m_Scissor->m_Scissor[2];
        width = static_cast<s32>(w);
        s32& height = layer->m_Scissor->m_Scissor[3];
        height = static_cast<s32>(h);
        f32& depth = layer->m_Scissor->m_ElementDepth;
        depth = CalcBreakSlotScissorDepth(layer->m_Scissor, z);
    }
}

/** Ends the clipping of `layer` at depth z. */
static inline void SetScissorOffArea(UILayer* layer, f32 z) {
    if (layer->m_ScissorOff != nullptr) {
        layer->m_ScissorOff->m_ElementDepth = CalcBreakSlotScissorDepth(layer->m_ScissorOff, z);
    }
}

/** Turns the clipping of `layer` on or off. */
static inline void SetScissorVisible(UILayer* layer, bool visible) {
    if (layer->m_Scissor != nullptr) {
        layer->m_Scissor->setHiddenByScript(!visible);
    }
    if (layer->m_ScissorOff != nullptr) {
        layer->m_ScissorOff->setHiddenByScript(!visible);
    }
}

static const f32 s_BreakSlotIconFrames[] = {1.0f, 0.0f, 3.0f, 4.0f, 2.0f};

/** Shows a part of the slot at a position with one frame of its icon animation. */
static inline void SetPart(UIBreakSlot::Part& part, const char* anime, f32 x, f32 y, f32 z, f32 frame) {
    part.m_Layer->m_Position._v = nn::util::neon::VectorSetLanes(x, y, z);
    part.m_Layer->changeAnime(anime, 0, 0, 0.0f);
    part.m_Layer->setAnimeFrame(frame, 0);
    part.m_Layer->setAnimeSpeed(0.0f, 0);
    part.m_Layer->show();
}

/** The big slot while its reels spin. */
static void DrawReels(UIBreakSlot* ui) {
    math::Vec3 slotPos[BREAKSLOT_REEL_NUM];
    slotPos[0] = ui->m_Slot->getLocatorWorldPos("Lct_Slot1");
    slotPos[1] = ui->m_Slot->getLocatorWorldPos("Lct_Slot2");
    slotPos[2] = ui->m_Slot->getLocatorWorldPos("Lct_Slot3");
    SetScissorOnArea(ui->m_Slot, slotPos[0].get_x() - 200.0f, slotPos[0].get_y() + 200.0f,
                     slotPos[2].get_x() + 400.0f - slotPos[0].get_x(), 400.0f, -41.0f);
    SetScissorOffArea(ui->m_Slot, -38.0f);
    SetScissorVisible(ui->m_Slot, true);
    BreakSlotReel* reel = g_BreakSlotWork.m_Reels;
    s32 part = 0;
    for (s32 i = 0; i < BREAKSLOT_REEL_NUM; i++, reel++, part += 2) {
        if (!(reel->m_Flags & BREAKSLOT_REEL_FLAG_DISP)) {
            for (s32 p = 0; p < UIBreakSlot::ICON_NUM; p++) {
                ui->m_Icons[p].m_Layer->setAnimeFrame(0.0f, 1);
                ui->m_Icons[p].m_Layer->setAnimeSpeed(0.0f, 1);
                ui->m_Icons[p].m_Layer->hide();
            }
            break;
        }
        math::Vec3 pos = slotPos[i];
        math::Vec3 scroll = reel->m_Scroll;
        if (!ui->m_Icons[part].m_Layer->isShow()) {
            ui->m_Icons[part].m_Layer->changeAnime("Slot_Icon_In", 1, 0, 0.0f);
            ui->m_Icons[part].m_Layer->setAnimeSpeed(1.0f, 1);
        }
        s32 item = reel->m_Item;
        if (reel->m_State == BREAKSLOT_REEL_STATE_BINGO) {
            SetScissorVisible(ui->m_Slot, false);
            ui->m_Icons[part].m_Layer->changeAnime("Slot_Icon_BINGO_Out", 1, 0, 0.0f);
        }
        math::Vec3 iconPos = pos + scroll;
        f32 iconFrame = s_BreakSlotIconFrames[item];
        math::Vec3 drawPos(0.0f, 0.0f, -40.0f);
        drawPos.set_x(iconPos.get_x());
        // FAKE: the vector is read between the two components, or they are written as one.
        FAKE_VALUE_FP(drawPos._v);
        drawPos.set_y(iconPos.get_y());
        ui->m_Icons[part].m_Layer->m_Position._v = drawPos._v;
        ui->m_Icons[part].m_Layer->changeAnime("Slot_Icon_Type", 0, 0, 0.0f);
        ui->m_Icons[part].m_Layer->setAnimeFrame(iconFrame, 0);
        ui->m_Icons[part].m_Layer->setAnimeSpeed(0.0f, 0);
        ui->m_Icons[part].m_Layer->show();

        s32 next = part + 1;
        if (reel->m_State < BREAKSLOT_REEL_STATE_BINGO &&
            static_cast<u32>(reel->m_State - BREAKSLOT_REEL_STATE_DROP) >
                BREAKSLOT_REEL_STATE_MOVE - BREAKSLOT_REEL_STATE_DROP) {
            s32 nextIdx = (reel->m_Index + 1 < reel->m_CardNum) ? (reel->m_Index + 1) : 0;
            s32 nextItem = reel->m_Cards[nextIdx];
            math::Vec3 nextPos = pos + reel->m_Scroll;
            f32 nextY = nextPos.get_y() - 400.0f;
            f32 nextFrame = s_BreakSlotIconFrames[nextItem];
            SetPart(ui->m_Icons[next], "Slot_Icon_Type", nextPos.get_x(), nextY, -40.0f, nextFrame);
        } else {
            ui->m_Icons[next].m_Layer->hide();
        }
    }
    ui->m_Slot->setText("Battle_Slot_Bingo", "Txt_Bingo", 4, 1.0f);
    ui->m_Slot->setText("Battle_Slot_Start", "Txt_Slot_Start", 4, 1.0f);
    ui->m_Slot->setText("Battle_Slot_Start", "Txt_Slot_Start_Thick", 4, 1.0f);
    if (std::strcmp(ui->m_Slot->getAnimeName(4), "Slot_Layout_Base_Glow") == 0 && ui->m_Slot->isAnimeLooped(4)) {
        ui->m_Slot->changeAnime("Slot_Layout_Base_Out", 3, 0, 0.0f);
        ui->m_Slot->deleteAnime(4);
    }
    if (std::strcmp(ui->m_Slot->getAnimeName(6), "Slot_Layout_Start_In") == 0 && ui->m_Slot->isAnimeLooped(6)) {
        ui->m_Slot->changeAnime("Slot_Layout_Start_Wait", 6, 0, 0.0f);
    }
}

/** Draws the reels, the icons and the button as the slots' state asks. */
void UIBreakSlot::draw() {
    switch (m_State) {
    case BREAKSLOT_UI_MINI:
        for (s32 i = 0; i < MINISLOT_NUM; i++) {
            m_MiniSlots[i].m_Layer->hide();
        }
        if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) == 0) {
            if (m_ShowMinislot) {
                m_Layout->showLocator("Minislot");
                math::Vec3 mini1 = m_Layout->getLocatorWorldPos("Lct_Minislot_1");
                math::Vec3 mini2 = m_Layout->getLocatorWorldPos("Lct_Minislot_2");
                if (mini1.get_x() != 0.0f || mini1.get_y() != 0.0f) {
                    SetScissorOnArea(m_Layout, mini1.get_x() - 48.0f, mini1.get_y() + 48.0f,
                                     mini2.get_x() + 96.0f - mini1.get_x(), 96.0f, -21.0f);
                    SetScissorOffArea(m_Layout, -18.0f);
                    SetScissorVisible(m_Layout, true);
                    BreakSlotReel* reel = g_BreakSlotWork.m_Reels;
                    s32 part = 0;
                    for (s32 i = 0; i < BREAKSLOT_REEL_NUM; i++, reel++) {
                        if (reel->m_State < BREAKSLOT_REEL_STATE_ENTER && (reel->m_Flags & BREAKSLOT_REEL_FLAG_DISP)) {
                            s32 cur = part++;
                            s32 next = part++;
                            SetPart(m_MiniSlots[cur], "MiniSlot_Pattern", reel->m_Pos.get_x(), reel->m_Pos.get_y(), -20.0f,
                                    s_BreakSlotIconFrames[reel->m_Item]);
                            if (reel->m_State < BREAKSLOT_REEL_STATE_BINGO &&
                                static_cast<u32>(reel->m_State - BREAKSLOT_REEL_STATE_DROP) >
                                    BREAKSLOT_REEL_STATE_MOVE - BREAKSLOT_REEL_STATE_DROP) {
                                math::Vec3 nextPos = reel->m_Pos;
                                s32 nextIdx = (reel->m_Index + 1 < reel->m_CardNum) ? (reel->m_Index + 1) : 0;
                                s32 nextItem = reel->m_Cards[nextIdx];
                                SetPart(m_MiniSlots[next], "MiniSlot_Pattern", nextPos.get_x(), nextPos.get_y() + 96.0f, -20.0f,
                                        s_BreakSlotIconFrames[nextItem]);
                            } else {
                                m_Icons[next].m_Layer->hide();
                            }
                        }
                    }
                    BreakSlotReel* r0 = &g_BreakSlotWork.m_Reels[0];
                    BreakSlotReel* r1 = &g_BreakSlotWork.m_Reels[1];
                    if (r0->m_Item == r1->m_Item && (r0->m_Flags & BREAKSLOT_REEL_FLAG_DISP) &&
                        (r1->m_Flags & BREAKSLOT_REEL_FLAG_DISP)) {
                        if (r0->m_State == BREAKSLOT_REEL_STATE_SHOW && r1->m_State == BREAKSLOT_REEL_STATE_SHOW) {
                            if (std::strcmp(m_MiniSlots[0].m_Layer->getAnimeName(2), "MiniSlot_State_Reach") != 0 &&
                                std::strcmp(m_MiniSlots[2].m_Layer->getAnimeName(2), "MiniSlot_State_Reach") != 0) {
                                m_MiniSlots[0].m_Layer->changeAnime("MiniSlot_State_ReachAction", 2, 0, 0.0f);
                                m_MiniSlots[2].m_Layer->changeAnime("MiniSlot_State_ReachAction", 2, 0, 0.0f);
                            }
                            if (std::strcmp(m_MiniSlots[0].m_Layer->getAnimeName(2), "MiniSlot_State_ReachAction") ==
                                    0 &&
                                m_MiniSlots[0].m_Layer->getAnimeEndFrame(2) <=
                                    m_MiniSlots[0].m_Layer->getAnimeFrame(2)) {
                                m_MiniSlots[0].m_Layer->changeAnime("MiniSlot_State_Reach", 2, 0, 0.0f);
                            }
                            if (std::strcmp(m_MiniSlots[2].m_Layer->getAnimeName(2), "MiniSlot_State_ReachAction") ==
                                    0 &&
                                m_MiniSlots[2].m_Layer->getAnimeEndFrame(2) <=
                                    m_MiniSlots[2].m_Layer->getAnimeFrame(2)) {
                                m_MiniSlots[2].m_Layer->changeAnime("MiniSlot_State_Reach", 2, 0, 0.0f);
                            }
                            m_MiniSlots[1].m_Layer->hide();
                            m_MiniSlots[3].m_Layer->hide();
                            SetScissorVisible(m_Layout, false);
                        } else {
                            SetScissorVisible(m_Layout, true);
                        }
                    } else {
                        m_MiniSlots[0].m_Layer->changeAnime("MiniSlot_State_Default", 2, 0, 0.0f);
                        m_MiniSlots[2].m_Layer->changeAnime("MiniSlot_State_Default", 2, 0, 0.0f);
                    }
                }
            } else {
                m_Layout->hideLocator("Minislot");
            }
        } else {
            m_Layout->hideLocator("Minislot");
        }
        break;
    case BREAKSLOT_UI_BIG: {
        DrawReels(this);
        break;
    }
    }
    UIBase::draw();
}

/** Shows the bingo slots. */
void UIBreakSlot::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->show();
}

/** Hides the bingo slots and moves them out of view. */
void UIBreakSlot::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
    for (s32 i = 0; i < MINISLOT_NUM; i++) {
        m_MiniSlots[i].m_Layer->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
        m_MiniSlots[i].m_Layer->hide();
    }
    m_Key->hide();
    m_KeyBase->hide();
}

/** Sets the slot's parts up once all their layouts are loaded. */
void UIBreakSlot::setup() {
    if (!m_Layout->isReady() || !m_Slot->isReady()) {
        return;
    }
    for (s32 i = 0; i < MINISLOT_NUM; i++) {
        if (!m_MiniSlots[i].m_Layer->isReady()) {
            return;
        }
    }
    for (s32 i = 0; i < ICON_NUM; i++) {
        if (!m_Icons[i].m_Layer->isReady()) {
            return;
        }
    }
    if (!m_Key->isReady() || !m_KeyBase->isReady()) {
        return;
    }
    m_Layout->createLocator("Lct_Minislot_1");
    m_Layout->createLocator("Lct_Minislot_2");
    m_Layout->createLocator("Num_Audience");
    m_Layout->createLocator("Minislot");
    m_Layout->hide();
    m_Slot->createLocator("Lct_Slot1");
    m_Slot->createLocator("Lct_Slot2");
    m_Slot->createLocator("Lct_Slot3");
    m_Slot->createLocator("Lct_Key");
    m_Slot->hide();
    for (s32 i = 0; i < MINISLOT_NUM; i++) {
        m_MiniSlots[i].m_Layer->hide();
    }
    for (s32 i = 0; i < ICON_NUM; i++) {
        m_Icons[i].m_Layer->hide();
    }
    m_Key->hide();
    m_KeyBase->hide();
    m_KeyBase->createLocator("Lct_Key");
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->hideLocator("Num_Audience");
    m_Layout->show();
    for (s32 i = 0; i < MINISLOT_NUM; i++) {
        m_MiniSlots[i].m_Layer->hide();
    }
    m_ShowMinislot = true;
    m_State = BREAKSLOT_UI_MINI;
    m_Ready = true;
}

/** The class of this part of the interface. */
const UIType* UIBreakSlot::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld

using namespace wld::btl;

/**
 * Watches for the button press of a stylish move and waits until it is decided. It counts from `start` to
 * `end`, within `frame` frames; a press before that and up to `ngframe` fails.
 */
static void Start(s32 id, f32 start, f32 end, f32 frame, f32 ngframe) {
    if (as::Context::running()->isFirstCall()) {
        s32 unit = BattleTransID(as::Context::current(), id);
        s32 startI = static_cast<s32>(start);
        s32 endI = static_cast<s32>(end);
        s32 frameI = static_cast<s32>(frame);
        ACWork* ac = g_BattleWork->m_AC;
        ac->m_AcrobatFrame = 0.0f;
        ac->m_AcrobatStart = startI;
        ac->m_AcrobatEnd = endI;
        ac->m_AcrobatFrameMax = frameI;
        ac->m_AcrobatUnit = unit;
        ac->m_AcrobatResult = 0;
        ac->m_AcrobatNgFrame = static_cast<s32>(ngframe);
        ac->m_AcrobatActive = true;
    }
    s32 result = BattleAcrobatMain();
    if (result == 2) {
        as::Context::current()->done();
    } else if (result == 1) {
        as::Context::current()->end(as::NATIVE_SUSPEND);
    } else {
        as::Context::running()->wait();
    }
}

/** The result of the stylish move, once it is known. `progress` gets the frame at which it was decided. */
static s32 GetResult(s32& progress) {
    ACWork* ac = g_BattleWork->m_AC;
    if (ac->m_AcrobatActive) {
        as::Context::running()->wait();
        return 0;
    }
    s32 result = ac->m_AcrobatResult;
    progress = static_cast<s32>(ac->m_AcrobatFrame);
    as::Context::current()->done();
    return result;
}

/** Whether the stylish move succeeded, as the audience counts it. */
static bool IsResultAcrobatSuccess() {
    ACWork* ac = g_BattleWork->m_AC;
    as::Context::current()->done();
    return ac->m_AcrobatResultAcrobat == acrobat::ACROBAT_SUCCESS;
}

/** The stylish move's result as the audience counts it (ACROBAT_*). */
static s32 GetResultAcrobat() {
    ACWork* ac = g_BattleWork->m_AC;
    as::Context::current()->done();
    return ac->m_AcrobatResultAcrobat;
}

/** Forgets the stylish move's result. */
static void ResetResultAcrobat() {
    g_BattleWork->m_AC->m_AcrobatResultAcrobat = 0;
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("btl::acrobat");
static as::RegisterGlobalProperty s_ACROBAT_SUCCESS("btl::acrobat", "const as_s32 ACROBAT_SUCCESS", &wld::btl::acrobat::ACROBAT_SUCCESS);
static as::RegisterGlobalProperty s_ACROBAT_NOTRY("btl::acrobat", "const as_s32 ACROBAT_NOTRY", &wld::btl::acrobat::ACROBAT_NOTRY);
static as::RegisterGlobalProperty s_ACROBAT_PROGRESS("btl::acrobat", "const as_s32 ACROBAT_PROGRESS", &wld::btl::acrobat::ACROBAT_PROGRESS);
static as::RegisterGlobalProperty s_ACROBAT_FAILED("btl::acrobat", "const as_s32 ACROBAT_FAILED", &wld::btl::acrobat::ACROBAT_FAILED);
static as::RegisterGlobalProperty s_ACROBAT_FAILED_PREMATURE("btl::acrobat", "const as_s32 ACROBAT_FAILED_PREMATURE", &wld::btl::acrobat::ACROBAT_FAILED_PREMATURE);
static as::RegisterGlobalProperty s_ACROBAT_FAILED_LATER("btl::acrobat", "const as_s32 ACROBAT_FAILED_LATER", &wld::btl::acrobat::ACROBAT_FAILED_LATER);
static as::RegisterGlobalFunction s_Start("btl::acrobat", asFUNCTION(Start), "void Start(int id, float start, float end, float frame, float ngframe=0)");
static as::RegisterGlobalFunction s_GetResult("btl::acrobat", asFUNCTION(GetResult), "as_s32 GetResult(as_s32& progress)");
static as::RegisterGlobalFunction s_IsResultAcrobatSuccess("btl::acrobat", asFUNCTION(IsResultAcrobatSuccess), "bool IsResultAcrobatSuccess()");
static as::RegisterGlobalFunction s_GetResultAcrobat("btl::acrobat", asFUNCTION(GetResultAcrobat), "as_s32 GetResultAcrobat()");
static as::RegisterGlobalFunction s_ResetResultAcrobat("btl::acrobat", asFUNCTION(ResetResultAcrobat), "void ResetResultAcrobat()");
