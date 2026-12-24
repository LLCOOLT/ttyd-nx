// The battle's work objects: the command menu (wld::btl::CommandWork), the audience (AudienceWork) and the
// stage (StageData, StageWork).

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

#include "as/manager.h"
#include "fake.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/data/data.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "snd/voice.h"
#include "wld/btl/ac.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/audience/target_num.h"
#include "wld/btl/battle.h"
#include "wld/btl/break_slot.h"
#include "wld/btl/camera/constants.h"
#include "wld/btl/command.h"
#include "wld/btl/constants.h"
#include "wld/btl/event.h"
#include "wld/btl/seq/constants.h"
#include "wld/btl/seq_command.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/weapon/power.h"
#include "wld/system.h"
#include "gfx/cam/viewproj.h"
#include "gfx/manager.h"
#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "math/interp.h"
#include "nn/os/os_Tick.h"
#include "wld/base/model.h"
#include "wld/btl/battle_set_data.h"
#include "wld/btl/item/item.h"
#include "wld/btl/item/manager.h"
#include "wld/btl/unit/state.h"
#include "wld/btl/mobj/manager.h"
#include "wld/btl/mobj/mobj.h"
#include "wld/btl/stage/constants.h"
#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/stage.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/btl/work.h"
#include "wld/fld/data/item_data.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res_script.h"
#include "wld/fld/find_function.h"
#include "wld/gfx_obj.h"
#include "wld/res/res_model.h"

// Instantiated in src/wld/fld/mobj/mobj.cpp.
// Kept (possibly original): instantiated in another file, as in the original.
extern template class gfx::Handle<wld::base::Model>;

namespace wld {
namespace chr {
/** The model's render object shown now (its getCurrentObj, out of line in src/wld/chr/chr.cpp). */
gfx::models::DefaultObj* ForEachModelGetObj(base::Model* model);
}  // namespace chr
}  // namespace wld

namespace wld {
namespace btl {

using namespace audience;

// ----------------------------------------------------------------------
// The menus of the command input (CommandWork); the rest of them is in seq_command.cpp
// ----------------------------------------------------------------------

/** Hides the list's cursor and scroll arrows and slides its buttons out. */
static inline void PlayCommandListOut(ui::UICommandList* list) {
    ui::UICommandListEntries* entries = list->m_Entries;
    list->m_Cursor->hide();
    list->m_ScrollArrow->hide();
    for (s64 i = 0; i < entries->m_Num && i < ui::COMMAND_LIST_BUTTON_MAX; i++) {
        list->m_Buttons[i].m_Layout->changeAnime("Btn_Sub_Out", 2, 0, 0.0f);
    }
    list->m_State = ui::COMMAND_LIST_STATE_OUT;
}

/** Plays the key assignment window's closing if it is shown. */
static inline void EndKeyAssign(ui::UIKeyAssign* keyAssign) {
    if (keyAssign->m_State == ui::KEY_ASSIGN_STATE_SHOWN) {
        keyAssign->m_Layout->changeAnime("Command_Layout_KeyAssign_Off", 1, 0, 0.0f);
        keyAssign->m_Layout->changeAnime("Command_Layout_KeyAssign_L", 0, 0, 0.0f);
        keyAssign->m_State = ui::KEY_ASSIGN_STATE_END;
    }
}

// UIAudienceAttack::m_State besides the values of ui.h: hidden because the ring closed.
const s32 AUDIENCE_ATTACK_STATE_RING_CLOSED = 2;

/**
 * Hides the audience attack button while it is up and gives it the state `state`: AUDIENCE_ATTACK_STATE_NONE
 * for good, AUDIENCE_ATTACK_STATE_RING_CLOSED until the ring opens again (openRing).
 */
static inline void HideAudienceAttack(ui::UIAudienceAttack* attack, s32 state) {
    if (attack->m_State != ui::AUDIENCE_ATTACK_STATE_NONE && attack->m_State != ui::AUDIENCE_ATTACK_STATE_END) {
        attack->m_Button->hide();
        attack->m_Button->deleteAnime(0);
        attack->m_State = state;
    }
}

void CommandWork::endRingKeepAttack() {
    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
    HideAudienceAttack(g_BattleWork->m_UIManager->getUI<ui::UIAudienceAttack>(), 2);
    EndKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>());
    m_Flags &= ~COMMAND_FLAG_RING;
}

void CommandWork::closeRing() {
    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->close();
    m_Flags &= ~COMMAND_FLAG_RING;
}

/** Closes the command ring with the audience's attack prompt and the button help. */
void CommandWork::endRing() {
    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
    HideAudienceAttack(g_BattleWork->m_UIManager->getUI<ui::UIAudienceAttack>(), 0);
    EndKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>());
    m_Flags &= ~COMMAND_FLAG_RING;
}

/** Closes the partner change's list. */
// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) void CommandWork::closeChangePartyList() {
    g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(0);
    m_Flags &= ~COMMAND_FLAG_OPERATION_LIST;
}

/** Closes the tactics list and the ring. */
void CommandWork::closeOperationListAndRing() {
    g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(0);
    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
    m_Flags &= ~COMMAND_FLAG_OPERATION_LIST;
}

void CommandWork::endChangePartyList() {
    g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(0);
    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
    EndKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>());
    m_Flags &= ~COMMAND_FLAG_CHANGE_PARTY_LIST;
}

// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) void CommandWork::cancelChangePartyList() {
    PlayCommandListOut(g_BattleWork->m_UIManager->getUI<ui::UICommandList>());
    m_Flags &= ~COMMAND_FLAG_OPERATION_LIST;
}

/** Slides the multi-item list out and closes the ring. */
void CommandWork::cancelMultiItemList() {
    PlayCommandListOut(g_BattleWork->m_UIManager->getUI<ui::UICommandList>());
    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
    m_Flags &= ~COMMAND_FLAG_MULTI_ITEM_LIST;
}

/** Closes the weapon or item list. */
// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) void CommandWork::closeWeaponList() {
    g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(0);
    m_Flags &= ~COMMAND_FLAG_WEAPON_LIST;
}

/** Slides the weapon or item list out. */
void CommandWork::cancelWeaponList() {
    PlayCommandListOut(g_BattleWork->m_UIManager->getUI<ui::UICommandList>());
    m_Flags &= ~COMMAND_FLAG_WEAPON_LIST;
}

/** Closes the weapon or item list and the ring. */
// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) void CommandWork::closeWeaponListAndRing() {
    g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(0);
    g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
    m_Flags &= ~COMMAND_FLAG_WEAPON_LIST;
}

/** The keys of the battle's pad 0 pressed this frame. */
// FAKE: the pressed keys through a function of another file (sub.cpp), so that the compiler reads them again
// here.
static inline u32 PadTrigger() {
    return BtlPadGetTrigger(0);
}
/** The keys pressed or repeated this frame. */
static inline u32 PadRepeat() {
    return g_BtlPads[0].m_Repeat[0];
}
const u32 PAD_KEY_UP = BTLPAD_STICK_UP | BTLPAD_PAD_UP;
const u32 PAD_KEY_DOWN = BTLPAD_STICK_DOWN | BTLPAD_PAD_DOWN;
const u32 PAD_KEY_LEFT = BTLPAD_STICK_LEFT | BTLPAD_PAD_LEFT;
const u32 PAD_KEY_RIGHT = BTLPAD_STICK_RIGHT | BTLPAD_PAD_RIGHT;

/** A sound of the menus. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) static inline void PlayMenuSe(const char* name) {
    snd::se::Play("", name, snd::Fade(0.0f), 0.0f, 1.0f);
}

/** The disabled button under the cursor of an open list plays its push. */
static inline void PushDisabledButtons(ui::UICommandList* list) {
    switch (list->m_State) {
    case ui::COMMAND_LIST_STATE_NONE:
    case ui::COMMAND_LIST_STATE_OUT:
    case ui::COMMAND_LIST_STATE_END:
        return;
    }
    ui::UICommandListEntries* entries = list->m_Entries;
    for (s64 i = 0; i < entries->m_Num && i < ui::COMMAND_LIST_BUTTON_MAX; i++) {
        if (std::strcmp(list->m_Buttons[i].m_Layout->getAnimeName(1), "Btn_Sub_DisableSelect") == 0) {
            list->m_Buttons[i].m_Layout->changeAnime("Btn_Sub_DisablePush", 2, 1, 0.0f);
        }
    }
}

/** Whether the menus take input now: the menu's event started, or the ring stands still. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) static inline bool IsCommandInputReady() {
    CommandWork* command = g_BattleWork->m_Command;
    return command->m_EventStarted != 0 || command->m_InputReady;
}

// The battle pad key that opens the tattle list from the ring (bit 0 of the battle pad's keys).
const u32 BTLPAD_KEY_MONOSIRI = 1;
// The ring's automatic turn after B with the badge switch: -1 or 1 a step at a time, 0 when off (name
// invented).
static s32 s_RingAutoTurn;

void CommandWork::openRing(s32 mode) {
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
        makeACMasterActClassTable();
    } else {
        makeActClassTable();
    }
    BattleWork* wp = g_BattleWork;
    s32 kind = wp->m_Units[static_cast<u32>(wp->m_AttackUnitId)]->m_KindId;
    CommandCursor* cursor = &m_PartyActClass;
    if (kind == UNITKIND_MARIO) {
        cursor = &m_MarioActClass;
    }
    wp->m_UIManager->getUI<ui::UIRingCommand>()->open(cursor, m_Ring, mode);
    ui::UIAudienceAttack* attack = g_BattleWork->m_UIManager->getUI<ui::UIAudienceAttack>();
    if (attack->m_State == AUDIENCE_ATTACK_STATE_RING_CLOSED) {
        attack->m_Position = {0.0f, 0.0f, 0.0f};
        attack->m_State = ui::AUDIENCE_ATTACK_STATE_SHOWN;
    }
    m_RingFlag = false;
    m_RingWork = 0.0f;
    m_Flags |= COMMAND_FLAG_OPENED | COMMAND_FLAG_RING;
    if (mode == 0 && m_EventStarted == 0) {
        // A new act starts the menus' cursors from the top.
        if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH)) {
            m_JumpCursor.m_Index = 0;
            m_JumpCursor.m_Top = 0;
            m_PartyTechCursor.m_Index = 0;
            m_PartyTechCursor.m_Top = 0;
            m_HammerCursor.m_Index = 0;
            m_HammerCursor.m_Top = 0;
            m_SuperActionCursor.m_Index = 0;
            m_SuperActionCursor.m_Top = 0;
        }
        m_MarioOperation.m_Index = 0;
        m_MarioOperation.m_Top = 0;
        m_PartyOperation.m_Index = 0;
        m_PartyOperation.m_Top = 0;
        m_ItemCursor.m_Index = 0;
        m_ItemCursor.m_Top = 0;
    }
    s_RingAutoTurn = 0;
}

/** Whether a button of the ring is coming back or growing back. */
static inline bool IsRingButtonBack(ui::UIRingCommand* ring) {
    s32 i;
    for (i = 0; i < ring->m_Cursor->m_Num; i++) {
        s32 state = ring->m_ButtonState[i];
        if (state == ui::RING_BUTTON_STATE_BACK || state == ui::RING_BUTTON_STATE_GROW) {
            break;
        }
    }
    return i < ring->m_Cursor->m_Num;
}

bool CommandWork::mainRing() {
    unit::BTLUNIT* act = g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId);
    // Nothing happens while a button of the ring is coming back or growing back.
    ui::UIRingCommand* ringUi = g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>();
    if (IsRingButtonBack(ringUi)) {
        return false;
    }
    CommandCursor* cursor =
        g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId)->m_KindId != UNITKIND_MARIO ? &m_PartyActClass
                                                                                        : &m_MarioActClass;
    if ((PadTrigger() & BTLPAD_Y) && checkChangePositionEnable() &&
        !(g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_WALL_FALL_A1)) {
        // Mario and the partner change places.
        snd::se::Play("", "SE_BTL_SYS_Location_Change", snd::Fade(0.0f), 0.0f, 1.0f);
        g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
        HideAudienceAttack(g_BattleWork->m_UIManager->getUI<ui::UIAudienceAttack>(), 2);
        EndKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>());
        m_Flags &= ~COMMAND_FLAG_RING;
        m_ActKind = seq::ACTCLASS_CHANGE_POSITION;
        m_State = COMMAND_STATE_DECIDED;
        // The ring plays out the frame it was cut off in.
        ui::UIRingCommand* ring = g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>();
        if (ring->m_State == ui::RING_COMMAND_STATE_OPEN) {
            ring->updateOpen();
        } else if (ring->m_State == ui::RING_COMMAND_STATE_CLOSE) {
            ring->updateClose();
        }
        return true;
    }
    // FAKE: the test through a function of another file, so that the compiler does not merge it with the code
    // around it.
    if (!BtlIsCommandInputReady()) {
        return false;
    }
    // A shortcut to the first jump or hammer turns its class off when that has no target.
    for (s32 i = 0; i < cursor->m_Num; i++) {
        CommandRingItem& item = m_Ring[i];
        s32 kind = item.m_Kind;
        if (kind != seq::ACTCLASS_JUMP && kind != seq::ACTCLASS_HAMMER) {
            continue;
        }
        u32 battleFlags = g_BattleWork->m_BattleFlags;
        if (kind == seq::ACTCLASS_JUMP) {
            if (!(battleFlags & BATTLEFLAG_COMMAND_SHORTCUT_JUMP)) {
                continue;
            }
        } else if (!(battleFlags & BATTLEFLAG_COMMAND_SHORTCUT_HAMMER)) {
            continue;
        }
        makeSelectWeaponTable(kind);
        if (checkWeaponTargetNum(act, m_Weapons[0].m_Weapon) < 1) {
            item.m_Enable = false;
            if (item.m_Disable == 0) {
                item.m_Disable =
                    kind == seq::ACTCLASS_JUMP ? COMMAND_DISABLE_NO_JUMP_TARGET : COMMAND_DISABLE_NO_HAMMER_TARGET;
            }
        }
    }
    // The automatic turn after B (with the badge switch) goes on to the lecture's end entry.
    if (s_RingAutoTurn != 0 && (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH)) {
        if (m_Ring[cursor->m_Index].m_Kind != seq::ACTCLASS_LECTURE_END) {
            if (s_RingAutoTurn > 0) {
                if (cursor->m_Index < cursor->m_Num - 1) {
                    cursor->m_Index++;
                    snd::se::Play("", "SE_BTL_SYS_Ring_Turn", snd::Fade(0.0f), 0.0f, 1.0f);
                } else {
                    snd::se::Play("", "SE_BTL_SYS_Ring_Turn", snd::Fade(0.0f), 0.0f, 1.0f);
                    cursor->m_Index = 0;
                }
            } else {
                if (cursor->m_Index - 1 >= 0) {
                    cursor->m_Index--;
                    snd::se::Play("", "SE_BTL_SYS_Ring_Turn", snd::Fade(0.0f), 0.0f, 1.0f);
                } else {
                    snd::se::Play("", "SE_BTL_SYS_Ring_Turn", snd::Fade(0.0f), 0.0f, 1.0f);
                    cursor->m_Index = cursor->m_Num - 1;
                }
            }
            return false;
        }
        s_RingAutoTurn = 0;
    }
    // The idle timer: while no key is held it counts the field clock's steps; at 900 the camera
    // looks at the stage from afar (BTL_CAMERA_MODE_AUDIENCE) and the audience's noise swells; the next key
    // held puts both back.
    f32& idle = m_RingWork;
    if (g_BtlPads[0].m_Hold[0] != 0) {
        idle = 0.0f;
        if (m_RingFlag) {
            m_RingFlag = false;
            g_BattleWork->m_Camera->setMode(camera::BTLCAM_PRI_NORMAL, camera::BTL_CAMERA_MODE_DEFAULT);
            AudienceSound* sound = g_BattleWork->m_Audience->m_Sound;
            if (sound->m_Noize) {
                f32 volume = sound->m_NoizeVolume;
                sound->m_Noize = false;
                sound->m_NoizeTime = 0.0f;
                sound->m_NoizeCount = 60.000004f;
                sound->m_NoizeTo = 0.5f;
                sound->m_NoizeFrom = volume;
            }
        }
    } else {
        idle += pouch::g_PouchData->fieldTimeStep;
        if (idle >= 900.0f && !m_RingFlag) {
            m_RingFlag = true;
            g_BattleWork->m_Camera->setMode(camera::BTLCAM_PRI_NORMAL, camera::BTL_CAMERA_MODE_AUDIENCE);
            BattleCamera* camera = g_BattleWork->m_Camera;
            if (camera->m_PriLimit <= 0) {
                camera->m_MoveSpeedLv = camera::CAMERA_SPEEDLV_SLOWEST;
                camera->m_ZoomSpeedLv = camera::CAMERA_SPEEDLV_SLOWEST;
            }
            AudienceSound* sound = g_BattleWork->m_Audience->m_Sound;
            if (!sound->m_Noize) {
                f32 volume = sound->m_NoizeVolume;
                sound->m_NoizeTime = 0.0f;
                sound->m_NoizeCount = 360.0f;
                sound->m_NoizeTo = 1.0f;
                sound->m_Noize = true;
                sound->m_NoizeFrom = volume;
            }
        }
    }
    // The cursor kept for the menu's return is let go when its class's shortcut is on.
    const u32 MONOSIRI_STATE_MAX = COMMAND_STATE_MONOSIRI_ERROR - COMMAND_STATE_MONOSIRI_LIST;
    if (m_EventStarted != 0 && (u32)(m_RestoreCursor - COMMAND_STATE_MONOSIRI_LIST) > MONOSIRI_STATE_MAX) {
        switch (m_Ring[cursor->m_Index].m_Kind) {
        case seq::ACTCLASS_JUMP:
            if (g_BattleWork->m_BattleFlags & BATTLEFLAG_COMMAND_SHORTCUT_JUMP) {
                m_RestoreCursor = 0;
                m_EventStarted = 0;
            }
            break;
        case seq::ACTCLASS_HAMMER:
            if (g_BattleWork->m_BattleFlags & BATTLEFLAG_COMMAND_SHORTCUT_HAMMER) {
                m_RestoreCursor = 0;
                m_EventStarted = 0;
            }
            break;
        }
    }
    const char* group = g_BattleWork->m_FieldBattleInfo->m_SetData->m_Group->m_Id;
    if (std::strcmp(group, "jin_01_faker_mario") != 0 && std::strcmp(group, "gra_00_01_off_1") != 0) {
        if ((PadTrigger() & BTLPAD_KEY_MONOSIRI) ||
            (m_EventStarted != 0 && (u32)(m_RestoreCursor - COMMAND_STATE_MONOSIRI_LIST) <= MONOSIRI_STATE_MAX)) {
            // The tattle list, once Goombella is in the party, or in Kagemario mode.
            const pouch::PouchParty& christine = pouch::g_PouchData->party[1];
            if (((christine.joined && !christine.away) || pouch::g_PouchData->kagemarioMode) &&
                !(g_BattleWork->m_Audience->m_BaseFlags & AUDIENCE_BASE_FLAG_LECTURE_MASK)) {
                if (m_EventStarted == 0) {
                    snd::se::Play("", "SE_BTL_SYS_Ring_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                }
                m_ActKind = ACTKIND_SPECIAL;
                m_State = COMMAND_STATE_MONOSIRI_LIST;
                closeRing();
                return true;
            }
        }
    }
    if ((PadTrigger() & BTLPAD_A) || (m_EventStarted != 0 && m_ActKind != ACTKIND_SPECIAL)) {
        if (m_Ring[cursor->m_Index].m_Enable) {
            if (m_EventStarted == 0) {
                snd::se::Play("", "SE_BTL_SYS_Ring_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
            }
            s32 kind = m_Ring[cursor->m_Index].m_Kind;
            m_ActKind = kind;
            s32 result = 0;
            switch (kind) {
            case seq::ACTCLASS_JUMP:
            case seq::ACTCLASS_HAMMER:
            case seq::ACTCLASS_SUPER_ACTION:
            case seq::ACTCLASS_PARTY_TECH:
                m_State = COMMAND_STATE_WEAPON_OPEN;
                result = 1;
                break;
            case seq::ACTCLASS_ITEM:
                m_State = COMMAND_STATE_WEAPON_OPEN;
                if (act->m_MultiItemState == UNIT_MOVE_STATE_NORMAL) {
                    m_MultiItemKind = 1;
                    if (act->m_Badge2kaiItem != 0 || act->m_Badge3kaiItem != 0) {
                        // The Double and Triple Dip's list first.
                        m_State = COMMAND_STATE_MULTI_ITEM_OPEN;
                        result = 1;
                    }
                }
                break;
            case seq::ACTCLASS_OPERATION:
                m_State = COMMAND_STATE_OPERATION_OPEN;
                result = 1;
                break;
            case seq::ACTCLASS_CHANGE_PARTY:
                m_State = COMMAND_STATE_PARTY_OPEN;
                result = 1;
                break;
            case seq::ACTCLASS_LECTURE_END:
                m_State = COMMAND_STATE_DECIDED;
                if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
                    g_BattleWork->m_ACMasterSelectAction = 0;
                    g_BattleWork->m_ACMasterMode = 0;
                    g_BattleWork->m_BattleFlags |= BATTLEFLAG_TURN_RESET;
                }
                endRing();
                return true;
            case seq::ACTCLASS_GUARD:
            case seq::ACTCLASS_SUPER_GUARD:
                m_State = COMMAND_STATE_DECIDED;
                endRing();
                return true;
            }
            g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->close();
            m_Flags &= ~COMMAND_FLAG_RING;
            return result;
        } else {
            if (m_EventStarted == 0) {
                snd::se::Play("", "SE_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
            }
            m_EventStarted = 0;
            if (m_Ring[cursor->m_Index].m_Disable != 0) {
                g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(0, 0);
                HideAudienceAttack(g_BattleWork->m_UIManager->getUI<ui::UIAudienceAttack>(), 0);
                EndKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>());
                m_Flags &= ~COMMAND_FLAG_RING;
                m_State = COMMAND_STATE_RING_ERROR_OPEN;
                m_CmdError = m_Ring[cursor->m_Index].m_Disable;
                return true;
            }
        }
    }
    // B with the badge switch starts the automatic turn to the lecture's end entry.
    if ((PadTrigger() & BTLPAD_B) && (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH)) {
        if (m_Ring[cursor->m_Index].m_Enable) {
            if (m_Ring[cursor->m_Index].m_Kind == seq::ACTCLASS_LECTURE_END) {
                snd::se::Play("", "SE_BTL_SYS_Ring_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
                m_ActKind = m_Ring[cursor->m_Index].m_Kind;
                m_State = COMMAND_STATE_DECIDED;
                if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
                    g_BattleWork->m_ACMasterSelectAction = 0;
                    g_BattleWork->m_ACMasterMode = 0;
                    g_BattleWork->m_BattleFlags |= BATTLEFLAG_TURN_RESET;
                }
                endRing();
                return true;
            }
            s_RingAutoTurn = cursor->m_Index < cursor->m_Num / 2 ? -1 : 1;
        }
    }
    if (PadRepeat() & PAD_KEY_RIGHT) {
        if (cursor->m_Index < cursor->m_Num - 1) {
            cursor->m_Index++;
            snd::se::Play("", "SE_BTL_SYS_Ring_Turn", snd::Fade(0.0f), 0.0f, 1.0f);
        } else {
            snd::se::Play("", "SE_BTL_SYS_Ring_Turn", snd::Fade(0.0f), 0.0f, 1.0f);
            cursor->m_Index = 0;
        }
    } else if (PadRepeat() & PAD_KEY_LEFT) {
        if (cursor->m_Index - 1 >= 0) {
            cursor->m_Index--;
            snd::se::Play("", "SE_BTL_SYS_Ring_Turn", snd::Fade(0.0f), 0.0f, 1.0f);
        } else {
            snd::se::Play("", "SE_BTL_SYS_Ring_Turn", snd::Fade(0.0f), 0.0f, 1.0f);
            cursor->m_Index = cursor->m_Num - 1;
        }
    } else if (!startAudienceAttack() && (PadTrigger() & BTLPAD_Y) &&
               !(g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_WALL_FALL_A1) && checkChangePositionEnable()) {
        snd::se::Play("", "SE_BTL_SYS_Location_Change", snd::Fade(0.0f), 0.0f, 1.0f);
        endRingKeepAttack();
        m_ActKind = seq::ACTCLASS_CHANGE_POSITION;
        m_State = COMMAND_STATE_DECIDED;
        return true;
    }
    return false;
}

/**
 * One frame of the partner list: moves the cursor and takes A (change to the partner) or B (back). True once
 * the choice is made.
 */
bool CommandWork::mainChangePartyList() {
    if (!IsCommandInputReady()) {
        return false;
    }
    CommandCursor* cursor = &m_ChangePartyCursor;
    if ((PadTrigger() & BTLPAD_A) || m_EventStarted != 0) {
        if (m_ChangeParty[cursor->m_Index].m_Enable) {
            snd::se::Play("", "SE_BTL_SYS_Command_Decide2", snd::Fade(0.0f), 0.0f, 1.0f);
            const std::string& kind = m_ChangeParty[cursor->m_Index].m_Kind;
            m_ChangePartyKind = kind;
            m_State = COMMAND_STATE_DECIDED;
            g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(1);
            g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(1, 0);
            EndKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>());
            m_Flags &= ~COMMAND_FLAG_CHANGE_PARTY_LIST;
            return true;
        }
        if (m_EventStarted == 0) {
            snd::se::Play("", "SE_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
            PushDisabledButtons(g_BattleWork->m_UIManager->getUI<ui::UICommandList>());
        }
        m_EventStarted = 0;
    }
    s32 index_ = cursor->m_Index;
    if (index_ < cursor->m_Num - 1) {
        if (PadRepeat() & PAD_KEY_DOWN) {
            cursor->m_Index = index_ + 1;
            snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            return false;
        }
    } else if (PadTrigger() & PAD_KEY_DOWN) {
        cursor->m_Index = 0;
        snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        return false;
    }
    if (index_ > 0) {
        if (PadRepeat() & PAD_KEY_UP) {
            cursor->m_Index = index_ - 1;
            snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            return false;
        }
    } else if (PadTrigger() & PAD_KEY_UP) {
        cursor->m_Index = cursor->m_Num - 1;
        snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        return false;
    }
    if (PadTrigger() & BTLPAD_B) {
        snd::se::Play("", "SE_BTL_SYS_Command_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
            closeChangePartyList();
            m_State = COMMAND_STATE_RING_REOPEN;
            return true;
        }
        cancelChangePartyList();
        m_State = COMMAND_STATE_OPERATION_REOPEN;
        return true;
    }
    if (startAudienceAttack()) {
        m_EventStarted = 1;
        endChangePartyList();
    }
    return false;
}

/** Whether `unit` can pay for `weapon` now: the FP (Mario's for the partner) and the star power. */
static inline bool CanPayWeapon(unit::BTLUNIT* unit, data::WEAPON* weapon) {
    if (unit->getFp() < (s32)unit->getWeaponCost(weapon)) {
        return false;
    }
    s32 ap = pouch::g_PouchData->ap;
    return weapon->m_SpCost * 100 <= ap;
}

/**
 * Fills the choices of item use: one item, and Double Dip and Triple Dip with their badges, off when the FP
 * is short.
 */
void CommandWork::makeMultiItemTable() {
    BattleWork* wp = g_BattleWork;
    unit::BTLUNIT* act = wp->m_Units[static_cast<u32>(wp->m_AttackUnitId)];
    // The plain item use.
    CommandMultiItem* entry = &m_MultiItems[0];
    entry->m_Enable = true;
    std::strcpy(entry->m_Name, "btl_cmd_act_item");
    entry->m_Kind = 1;
    entry->m_Cost = 0;
    entry->m_Help = nullptr;
    entry->m_Icon = "ICON_ID_BATTLE_ITEM";
    s32 num = 1;
    if (act->m_Badge2kaiItem != 0) {
        entry = &m_MultiItems[num];
        entry->m_Kind = 2;
        s32 kind = act->m_KindId;
        data::WEAPON* weapon = data::GetWeapon(g_Weapon2kaiItem);
        bool enable = CanPayWeapon(act, weapon);
        const char* badge = kind == UNITKIND_MARIO ? "ITEM_BADGE_2KAI_ITEM" : "ITEM_BADGE_2KAI_ITEM_P";
        entry->m_Enable = enable;
        std::strcpy(entry->m_Name, fld::data::GetItemData(badge)->labelName);
        entry->m_Icon = fld::data::GetItemData(badge)->icon;
        entry->m_Help = fld::data::GetItemData(badge)->contentsLabel;
        entry->m_Cost = (u8)act->getWeaponCost(data::GetWeapon(g_Weapon2kaiItem));
        entry->m_Disable = !entry->m_Enable;
        num++;
    }
    if (act->m_Badge3kaiItem != 0) {
        entry = &m_MultiItems[num];
        entry->m_Kind = 3;
        s32 kind = act->m_KindId;
        data::WEAPON* weapon = data::GetWeapon(g_Weapon3kaiItem);
        entry->m_Enable = CanPayWeapon(act, weapon);
        if (kind == UNITKIND_MARIO) {
            std::strcpy(entry->m_Name, fld::data::GetItemData("ITEM_BADGE_3KAI_ITEM")->labelName);
            entry->m_Icon = fld::data::GetItemData("ITEM_BADGE_3KAI_ITEM")->icon;
            entry->m_Help = fld::data::GetItemData("ITEM_BADGE_3KAI_ITEM")->contentsLabel;
        } else {
            // The partner's has no item of its own.
            std::strcpy(entry->m_Name, "in_3kai_item_p");
            entry->m_Icon = "ICON_ID_BADGE_3KAI_ITEM_P";
            entry->m_Help = "msg_3kai_item_p";
        }
        entry->m_Cost = (u8)act->getWeaponCost(data::GetWeapon(g_Weapon3kaiItem));
        entry->m_Disable = !entry->m_Enable;
        num++;
    }
    CommandCursor* cursor = &m_MultiItemCursor;
    cursor->m_Num = num;
    if (cursor->m_Index >= num) {
        cursor->m_Index = num - 1;
    }
}

/** One frame of the item use list (one item, Double Dip, Triple Dip). True once the choice is made. */
bool CommandWork::mainMultiItemList() {
    CommandCursor* cursor = &m_MultiItemCursor;
    // With the menu's event started, the cursor kept is taken at once when it can be (the event
    // stays started for it).
    if (m_EventStarted != 0) {
        if (!m_MultiItems[cursor->m_Index].m_Enable) {
            m_RestoreCursor = 0;
            m_EventStarted = 0;
        }
    }
    if (!IsCommandInputReady()) {
        return false;
    }
    if ((PadTrigger() & BTLPAD_A) || m_EventStarted != 0) {
        CommandMultiItem& entry = m_MultiItems[cursor->m_Index];
        if (entry.m_Enable) {
            snd::se::Play("", "SE_BTL_SYS_Command_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
            m_MultiItemKind = m_MultiItems[cursor->m_Index].m_Kind;
            m_State = COMMAND_STATE_WEAPON_OPEN;
            g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(1);
            m_Flags &= ~COMMAND_FLAG_MULTI_ITEM_LIST;
            return true;
        }
        if (m_EventStarted == 0) {
            snd::se::Play("", "SE_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        m_EventStarted = 0;
        if (m_MultiItems[cursor->m_Index].m_Disable != 0) {
            PushDisabledButtons(g_BattleWork->m_UIManager->getUI<ui::UICommandList>());
            m_State = COMMAND_STATE_MULTI_ITEM_ERROR_OPEN;
            m_CmdError = m_MultiItems[cursor->m_Index].m_Disable;
            return true;
        }
        return false;
    }
    s32 index = cursor->m_Index;
    if (index < cursor->m_Num - 1) {
        if (PadRepeat() & PAD_KEY_DOWN) {
            cursor->m_Index = index + 1;
            snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            return false;
        }
    } else if (PadTrigger() & PAD_KEY_DOWN) {
        cursor->m_Index = 0;
        snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        return false;
    }
    if (index > 0) {
        if (PadRepeat() & PAD_KEY_UP) {
            cursor->m_Index = index - 1;
            snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            return false;
        }
    } else if (PadTrigger() & PAD_KEY_UP) {
        cursor->m_Index = cursor->m_Num - 1;
        snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        return false;
    }
    if (PadTrigger() & BTLPAD_B) {
        snd::se::Play("", "SE_BTL_SYS_Ring_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
        g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(0);
        m_State = COMMAND_STATE_RING_REOPEN;
        m_Flags &= ~COMMAND_FLAG_MULTI_ITEM_LIST;
        return true;
    }
    if (startAudienceAttack()) {
        m_EventStarted = 1;
        cancelMultiItemList();
    }
    return false;
}

/**
 * One frame of the tactics list (m_Operations): an operation with an event of its own, or the change of
 * partner. True once the choice is made.
 */
bool CommandWork::mainOperationList() {
    if (m_EventStarted != 0) {
        m_RestoreCursor = 0;
        m_EventStarted = 0;
    }
    if (!IsCommandInputReady()) {
        return false;
    }
    unit::BTLUNIT* act = g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId);
    CommandCursor* cursor = &m_PartyOperation;
    if (act->m_KindId == UNITKIND_MARIO) {
        cursor = &m_MarioOperation;
    }
    if (PadTrigger() & BTLPAD_A) {
        if (m_Operations[cursor->m_Index].m_Enable) {
            m_OperationKind = m_Operations[cursor->m_Index].m_Kind;
            switch (m_OperationKind) {
            case seq::ACT_OPERATION_CHARGE:
            case seq::ACT_OPERATION_SUPER_CHARGE:
            case seq::ACT_OPERATION_ESCAPE:
            case seq::ACT_OPERATION_APPEAL:
            case seq::ACT_OPERATION_DEFEND:
            case seq::ACT_OPERATION_NO_ACT:
            case seq::ACT_OPERATION_WAKEUP:
                // An operation with an event of its own.
                snd::se::Play("", "SE_BTL_SYS_Command_Decide2", snd::Fade(0.0f), 0.0f, 1.0f);
                m_State = COMMAND_STATE_DECIDED;
                break;
            case seq::ACT_OPERATION_CHANGE:
                // The partner change: its list follows.
                snd::se::Play("", "SE_BTL_SYS_Command_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                m_State = COMMAND_STATE_PARTY_OPEN;
                break;
            }
            bool change = m_OperationKind == seq::ACT_OPERATION_CHANGE;
            g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(1);
            if (!change) {
                g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>()->end(1, 0);
                EndKeyAssign(g_BattleWork->m_UIManager->getUI<ui::UIKeyAssign>());
            }
            m_Flags &= ~COMMAND_FLAG_OPERATION_LIST;
            return true;
        }
        snd::se::Play("", "SE_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
        m_EventStarted = 0;
        if (m_Operations[cursor->m_Index].m_Disable != 0) {
            PushDisabledButtons(g_BattleWork->m_UIManager->getUI<ui::UICommandList>());
            m_State = COMMAND_STATE_OPERATION_ERROR_OPEN;
            m_CmdError = m_Operations[cursor->m_Index].m_Disable;
            return true;
        }
        return false;
    }
    s32 index = cursor->m_Index;
    if (index < cursor->m_Num - 1) {
        if (PadRepeat() & PAD_KEY_DOWN) {
            cursor->m_Index = index + 1;
            snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            return false;
        }
    } else if (PadTrigger() & PAD_KEY_DOWN) {
        cursor->m_Index = 0;
        snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        return false;
    }
    if (index > 0) {
        if (PadRepeat() & PAD_KEY_UP) {
            cursor->m_Index = index - 1;
            snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            return false;
        }
    } else if (PadTrigger() & PAD_KEY_UP) {
        cursor->m_Index = cursor->m_Num - 1;
        snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        return false;
    }
    if (PadTrigger() & BTLPAD_B) {
        snd::se::Play("", "SE_BTL_SYS_Ring_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
        g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(0);
        m_State = COMMAND_STATE_RING_REOPEN;
        m_Flags &= ~COMMAND_FLAG_OPERATION_LIST;
        return true;
    }
    if (startAudienceAttack()) {
        m_EventStarted = 1;
        closeOperationListAndRing();
    }
    return false;
}

void CommandWork::startTargetSelect() {
    unit::BTLUNIT* unit = g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId);
    // FAKE: keeps the compiler from dropping getUnit()'s range check after the call below.
    FAKE_VALUE(unit);
    m_Flags |= COMMAND_FLAG_SELECT_TARGET;
    unit::UNITPARTS* parts;
    if (unit->m_KindId == UNITKIND_MARIO) {
        parts = unit->getBodyParts();
        strcpy(parts->m_PoseName, "N_FightA1");
    } else {
        s32 turn, power;
        // FAKE: noescape tells the compiler that getStatus does not keep the pointers.
        using NoEscapeGetStatus = void (unit::BTLUNIT::*)(s32, __attribute__((noescape)) s32*, __attribute__((noescape)) s32*);
        (unit->*reinterpret_cast<NoEscapeGetStatus>(&unit::BTLUNIT::getStatus))(STATUS_BOMB_COUNTER, &turn, &power);
        s32 t = turn;
        parts = unit->findBodyParts();
        if (t == 0) {
            strcpy(parts->m_PoseName, "N_FightingA1");
        } else {
            strcpy(parts->m_PoseName, "B_FightingA1");
        }
    }
    parts->m_Unit->m_AnimeAutoBlend = false;
    parts->m_Unit->m_AnimeAutoBlendCount = 0;
    parts->m_PoseBlend = 0.0f;
    parts->m_PoseSpeedRate = 1.0f;
    parts->m_PoseFrameRate = 1.0f;
    parts->m_MotionSpeed = 1.0f;
    parts->m_MotionFrame = 0.0f;
    parts->m_AnimeFlags = (parts->m_AnimeFlags & ~unit::ANIME_FLAGS_POSE_MASK) | unit::ANIME_FLAGS_SET_POSE;
    g_BattleWork->m_UIManager->getUI<ui::UIEnemyName>()->startSelect();
}

/** Puts the acting unit in its fighting pose once its present animation has ended. */
void CommandWork::changeFightingPose2() {
    unit::BTLUNIT* unit = g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId);
    s32 kind = unit->m_KindId;
    bool ended = false;
    if (unit::Model* model = unit->findBodyParts()->m_Model.get()) {
        if (model->m_StateReady) {
            gfx::ModelAnim* anim = nullptr;
            if (auto* obj = model->m_ModelLoads.m_Model.get()) {
                anim = obj->getObj()->m_AnimSet->m_Anims[0].get();
            }
            ended = anim == nullptr || anim->m_IsLooped;
        }
    }
    // The pose is set at once, without a blend from the present one.
    unit::UNITPARTS* parts;
    if (kind == UNITKIND_MARIO) {
        if (!ended) {
            return;
        }
        parts = unit->getBodyParts();
        strcpy(parts->m_PoseName, "N_FightA2");
    } else {
        if (!ended) {
            return;
        }
        s32 turn, power;
        unit->getStatus(STATUS_BOMB_COUNTER, &turn, &power);
        s32 t = turn;
        parts = unit->findBodyParts();
        if (t == 0) {
            strcpy(parts->m_PoseName, "N_FightingA2");
        } else {
            strcpy(parts->m_PoseName, "B_FightingA2");
        }
    }
    parts->m_Unit->m_AnimeAutoBlend = false;
    parts->m_Unit->m_AnimeAutoBlendCount = 0;
    parts->m_PoseBlend = 0.0f;
    parts->m_PoseSpeedRate = 1.0f;
    parts->m_PoseFrameRate = 1.0f;
    parts->m_MotionSpeed = 1.0f;
    parts->m_MotionFrame = 0.0f;
    parts->m_AnimeFlags = (parts->m_AnimeFlags & ~unit::ANIME_FLAGS_POSE_MASK) | unit::ANIME_FLAGS_SET_POSE;
}

/** The context `handle` names if it is still registered, else null. */
static inline as::Context* GetLiveContext(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    if (context == nullptr) {
        return nullptr;
    }
    u32 index = context->m_HandleIndex;
    if (index == as::HandlePtr::INVALID_INDEX || as::g_HandleTable[index].ptr != context) {
        return nullptr;
    }
    return context;
}

bool CommandWork::waitCommandEvent() {
    if (startAudienceAttack()) {
        m_EventStarted = 1;
        as::Context* running = GetLiveContext(m_Event);
        if (running != nullptr && running->m_State == as::Context::STATE_RUNNING) {
            as::ContextHandle handle(running);
            as::g_Manager->stopContext(handle, true);
        }
        m_Flags |= COMMAND_FLAG_OPENED;
        return false;
    }
    // FAKE: the handle is copied by hand, so that its serial is read once for the test and the reset below.
    u64 serial = m_Event.m_Serial;
    if (unit::IsRunningEvent(m_Event)) {
        return false;
    }
    // The event's result: nonzero goes back to the list, zero settles the command.
    as::ContextHandle h;
    h.m_Index = m_Event.m_Index;
    h.m_Serial = serial;
    as::Context* context = GetLiveContext(h);
    as::Variable& result = context->m_LocalWork[0];
    s32 value = 0;
    if (result.m_Type == as::Variable::TYPE_STRING) {
        result.clear();
        result.m_Type = as::Variable::TYPE_INT;
    } else if (result.m_Type == as::Variable::TYPE_ANY) {
        result.m_Value.any->Release();
        result.m_Value.any = nullptr;
        result.m_Type = as::Variable::TYPE_INT;
    } else {
        result.m_Type = as::Variable::TYPE_INT;
        value = result.m_Value.i;
    }
    m_Event.reset();
    if (value != 0) {
        m_State = COMMAND_STATE_WEAPON_REOPEN;
    } else {
        m_EventEnded = true;
        m_State = COMMAND_STATE_DECIDED;
    }
    // FAKE: the state tested for the result, which is always true: it keeps the paths above from sharing one
    // store.
    return m_State != COMMAND_STATE_START;
}

void CommandWork::openWeaponList(s32 kind, s32 mode) {
    makeSelectWeaponTable(kind);
    BattleWork* wp = g_BattleWork;
    unit::BTLUNIT* unit = wp->getUnit(wp->m_AttackUnitId);
    CommandCursor* cursor = GetMenuCursor(this, kind, unit);
    wp->m_UIManager->getUI<ui::UICommandList>()->open(cursor, m_Weapons, mode);
    updateSelectWeaponTable(kind);
    m_Flags |= COMMAND_FLAG_OPENED | COMMAND_FLAG_WEAPON_LIST;
}

/**
 * One frame of the weapon or item list of class `kind` (ACTCLASS_*): the entry chosen goes on to the choice
 * of its target. True once the choice is made.
 */
bool CommandWork::mainWeaponList(s32 kind) {
    unit::BTLUNIT* act = g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId);
    if (m_EventStarted != 0) {
        m_RestoreCursor = 0;
        m_EventStarted = 0;
    }
    if (!IsCommandInputReady()) {
        return false;
    }
    CommandCursor* cursor = GetMenuCursor(this, kind, g_BattleWork->getUnit(g_BattleWork->m_AttackUnitId));
    if (PadTrigger() & BTLPAD_A) {
        if (m_Weapons[cursor->m_Index].m_Enable) {
            snd::se::Play("", "SE_BTL_SYS_Command_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
            g_BattleWork->m_UIManager->getUI<ui::UICommandList>()->end(1);
            // The ring's button of the class slides out with the ring's change button.
            ui::UIRingCommand* ring = g_BattleWork->m_UIManager->getUI<ui::UIRingCommand>();
            s32 num = ring->m_Cursor->m_Num;
            if (num > 0) {
                s32 index = ring->m_Cursor->m_Index;
                for (s32 i = 0; i < num; i++) {
                    index = index + 1 < num ? index + 1 : 0;
                }
                ring->m_Buttons[index].m_Layer->changeAnime("Btn_Main_Out2", 0, 1, 0.0f);
            }
            ring->m_ChangeButton->hide();
            ring->m_ChangeButton->deleteAnime(0);
            m_Flags &= ~COMMAND_FLAG_WEAPON_LIST;
            selectWeaponDecide(kind, cursor->m_Index);
            startTargetSelect();
            m_State = COMMAND_STATE_TARGET_OPEN;
            return true;
        }
        snd::se::Play("", "SE_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
        m_EventStarted = 0;
        if (m_Weapons[cursor->m_Index].m_Disable != 0) {
            PushDisabledButtons(g_BattleWork->m_UIManager->getUI<ui::UICommandList>());
            m_State = COMMAND_STATE_WEAPON_ERROR_OPEN;
            m_CmdError = m_Weapons[cursor->m_Index].m_Disable;
            return true;
        }
        return false;
    }
    s32 index = cursor->m_Index;
    if (index < cursor->m_Num - 1) {
        if (PadRepeat() & PAD_KEY_DOWN) {
            cursor->m_Index = index + 1;
            snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            return false;
        }
    } else if (PadTrigger() & PAD_KEY_DOWN) {
        if (index != 0) {
            cursor->m_Index = 0;
            snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        return false;
    }
    if (index > 0) {
        if (PadRepeat() & PAD_KEY_UP) {
            cursor->m_Index = index - 1;
            snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            return false;
        }
    } else if (PadTrigger() & PAD_KEY_UP) {
        if (index != cursor->m_Num - 1) {
            cursor->m_Index = cursor->m_Num - 1;
            snd::se::Play("", "SE_BTL_SYS_Command_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        return false;
    }
    if (PadTrigger() & BTLPAD_B) {
        if (kind == seq::ACTCLASS_ITEM && (act->m_Badge2kaiItem != 0 || act->m_Badge3kaiItem != 0)) {
            // The items with a Double or Triple Dip: back to the multi-item list.
            if (act->m_MultiItemState == UNIT_MOVE_STATE_NORMAL) {
                snd::se::Play("", "SE_BTL_SYS_Command_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
                cancelWeaponList();
                m_State = COMMAND_STATE_MULTI_ITEM_REOPEN;
            } else {
                cancelWeaponList();
                m_State = COMMAND_STATE_MULTI_ITEM_CANCEL_OPEN;
            }
            return true;
        }
        snd::se::Play("", "SE_BTL_SYS_Ring_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
        closeWeaponList();
        m_State = COMMAND_STATE_RING_REOPEN;
        return true;
    }
    if (startAudienceAttack()) {
        closeWeaponListAndRing();
        m_EventStarted = 1;
    }
    return false;
}

void DisableEnemyUnitDisp() {
    // Every unit but Mario, the partners and the system NPC leaves the screen: by its own
    // event, or hidden at once (the barrel stays).
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr || (unit->m_UnitFlags & unit::UNITFLAG_Broken)) {
            continue;
        }
        if (unit->m_Kind == "UNITKIND_NPC_SYSTEM" || unit->m_KindId == UNITKIND_MARIO) {
            continue;
        }
        if (unit->m_KindId == UNITKIND_PARTY && unit->m_Belong == unit::BTL_BELONG_PLAYER &&
            unit->m_Kind != "UNITKIND_PARTY_BARREL") {
            continue;
        }
        unit::UnitWork event = unit::FindUnitData(unit, BATTLEDATAINDEX_EVT_LVUP_DELETE);
        if (event.getInt() != 0) {
            as::ContextHandle context = unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName,
                                                           unit->m_Id, "lvup_delete",
                                                           event.getEventFuncName(), 0);
            context->m_BattleUnitId = unit->m_Id;
        } else if (unit->m_Kind != "UNITKIND_PARTY_BARREL") {
            unit->m_Attribute |= unit::UNITATTR_DispOff | unit::UNITATTR_NoShadow;
            unit->m_UnitFlags |= unit::UNITFLAG_Dead_ItemNoDisp;
        }
    }
    // The stage's body object goes too.
    StageWork* stage = g_BattleWork->m_StageWork;
    for (s32 i = 0; i < STAGE_OBJECT_MAX; i++) {
        StageObject* object = &stage->m_Objects[i];
        if (object->m_Id != 0 && strcmp(object->m_FixData->m_Name, "if_body") == 0) {
            stage->m_Flags |= STAGE_FLAG_IRON_FRAME_OFF;
            object->m_Flags |= STAGE_OBJECT_FLAG_HIDE;
            return;
        }
    }
}

// ----------------------------------------------------------------------
// The audience (AudienceWork); more of it is in audience_status.cpp
// ----------------------------------------------------------------------

/** The body part of unit `i`, looked up by its id. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) static inline unit::UNITPARTS* FindBodyPartsForUnit(u64 i, unit::BTLUNIT* unit) {
    s32 body = -1;
    for (unit::UNITPARTS* parts = unit->m_Parts; parts != nullptr; parts = parts->m_Next) {
        if (parts->m_Attribute & unit::PARTSATTR_Body) {
            body = parts->getId();
            break;
        }
    }
    unit::BTLUNIT* owner = g_BattleWork->getUnit(static_cast<s32>(i));
    return owner != nullptr ? owner->getParts(body) : nullptr;
}

/** Whether unit `i` is on the player's side, alive and can be chosen. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) static inline bool IsSelectablePlayer(u64 i, unit::BTLUNIT* unit) {
    if (unit == nullptr) {
        return false;
    }
    unit::UNITPARTS* parts = FindBodyPartsForUnit(i, unit);
    return unit->m_Belong == unit::BTL_BELONG_PLAYER && unit->m_Hp > 0 &&
           !(parts->m_Attribute & unit::PARTSATTR_NoSelect);
}

/**
 * A player unit for a member to target: alive and selectable, and with `canAct` also neither
 * asleep, stunned, frozen nor down; null when there is none.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) static inline unit::BTLUNIT* FindTargetPlayer(bool canAct) {
    s32 power;
    s32 ids[UNIT_MAX];
    u64 i = 0;
    s32 num = 0;
    // FAKE: the odds make the compiler put the loop for units that can act first.
    if (__builtin_expect_with_probability(canAct, 1, 0.55)) {
        for (; i < UNIT_MAX; i++) {
            unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
            if (unit == nullptr) {
                continue;
            }
            unit::UNITPARTS* body = FindBodyPartsForUnit(i, unit);
            if (unit->m_Belong != unit::BTL_BELONG_PLAYER || unit->m_Hp <= 0 ||
                (body->m_Attribute & unit::PARTSATTR_NoSelect)) {
                continue;
            }
            s32 turn;
            unit->getStatus(STATUS_SLEEP, &turn, &power);
            if (turn != 0) {
                continue;
            }
            unit->getStatus(STATUS_STAN, &turn, &power);
            if (turn != 0) {
                continue;
            }
            unit->getStatus(STATUS_FREEZE, &turn, &power);
            if (turn != 0) {
                continue;
            }
            unit->getStatus(STATUS_DEAD, &turn, &power);
            if (turn != 0) {
                continue;
            }
            ids[num++] = i;
        }
    } else {
        for (; i < UNIT_MAX; i++) {
            unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
            if (unit == nullptr) {
                continue;
            }
            unit::UNITPARTS* body = FindBodyPartsForUnit(i, unit);
            if (unit->m_Belong != unit::BTL_BELONG_PLAYER || unit->m_Hp <= 0 ||
                (body->m_Attribute & unit::PARTSATTR_NoSelect)) {
                continue;
            }
            ids[num++] = i;
        }
    }
    if (num == 0) {
        return nullptr;
    }
    s32 id = ids[Irand(num)];
    return g_BattleWork->getUnit(id);
}

// FAKE: noinline: the original calls it out of line, and clang would inline it; inline keeps the unused
// `this` in the calls.
inline __attribute__((noinline)) unit::BTLUNIT* AudienceWork::findTargetPlayer(s32 kind) {
    return FindTargetPlayer(kind & 1);
}

unit::BTLUNIT* AudienceWork::findTargetPlayerEx(s32 no) {
    return FindTargetPlayer(no & 1);
}

/** A random living enemy that can be chosen, or null. */
unit::BTLUNIT* AudienceWork::findTargetEnemy() {
    s32 ids[UNIT_MAX];
    u64 i = 0;
    s32 num = 0;
    for (; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr) {
            continue;
        }
        s32 body = -1;
        for (unit::UNITPARTS* parts = unit->m_Parts; parts != nullptr; parts = parts->m_Next) {
            if (parts->m_Attribute & unit::PARTSATTR_Body) {
                body = parts->getId();
                break;
            }
        }
        unit::BTLUNIT* owner = g_BattleWork->getUnit(static_cast<s32>(i));
        unit::UNITPARTS* parts = owner != nullptr ? owner->getParts(body) : nullptr;
        if (unit->m_Belong == unit::BTL_BELONG_MONSTER && unit->m_Hp > 0 &&
            !(parts->m_Attribute & unit::PARTSATTR_NoSelect)) {
            ids[num] = i;
            num++;
        }
    }
    if (num == 0) {
        return nullptr;
    }
    s32 id = ids[Irand(num)];
    return g_BattleWork->getUnit(id);
}

/**
 * A living enemy at random that can be selected, or null: like findTargetEnemy, but no large boss or part of
 * one.
 */
unit::BTLUNIT* AudienceWork::findTargetEnemyEx(s32 no) {
    (void)no;
    s32 ids[UNIT_MAX];
    u64 i = 0;
    s32 num = 0;
    for (; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr) {
            continue;
        }
        s32 bodyId = -1;
        for (unit::UNITPARTS* parts = unit->m_Parts; parts != nullptr; parts = parts->m_Next) {
            if (parts->m_Attribute & unit::PARTSATTR_Body) {
                bodyId = parts->getId();
                break;
            }
        }
        unit::BTLUNIT* owner = g_BattleWork->getUnit(static_cast<s32>(i));
        unit::UNITPARTS* body = owner != nullptr ? owner->getParts(bodyId) : nullptr;
        if (unit->m_Kind == "UNITKIND_ENEMY_GESSO" ||
            unit->m_Kind == "UNITKIND_ENEMY_GESSO_LEFT_ARM" ||
            unit->m_Kind == "UNITKIND_ENEMY_GESSO_RIGHT_ARM" ||
            unit->m_Kind == "UNITKIND_ENEMY_GONBABA" ||
            unit->m_Kind == "UNITKIND_ENEMY_BUNBABA" ||
            unit->m_Kind == "UNITKIND_ENEMY_ZONBABA" ||
            unit->m_Kind == "UNITKIND_ENEMY_MAGNUM_BATTENDER" ||
            unit->m_Kind == "UNITKIND_ENEMY_MAGNUM_BATTENDER_MKII" ||
            unit->m_Kind == "UNITKIND_ENEMY_ROCKET_PUNCH" ||
            unit->m_Kind == "UNITKIND_ENEMY_ROCKET_PUNCH_MKII" ||
            unit->m_Kind == "UNITKIND_ENEMY_CORTEZ" ||
            unit->m_Kind == "UNITKIND_ENEMY_HONEDUKA" ||
            unit->m_Kind == "UNITKIND_ENEMY_CORTEZ_CLAW" ||
            unit->m_Kind == "UNITKIND_ENEMY_CORTEZ_RAPIER" ||
            unit->m_Kind == "UNITKIND_ENEMY_CORTEZ_SWORD" ||
            unit->m_Kind == "UNITKIND_ENEMY_CORTEZ_SABER" ||
            unit->m_Kind == "UNITKIND_ENEMY_BLACK_PEACH" ||
            unit->m_Kind == "UNITKIND_ENEMY_SHADOW_QUEEN_MUTEKI" ||
            unit->m_Kind == "UNITKIND_ENEMY_SHADOW_HAND_BIG1_MUTEKI" ||
            unit->m_Kind == "UNITKIND_ENEMY_SHADOW_HAND_BIG2_MUTEKI" ||
            unit->m_Kind == "UNITKIND_ENEMY_SHADOW_HAND_SMALL_MUTEKI" ||
            unit->m_Kind == "UNITKIND_ENEMY_SHADOW_QUEEN" ||
            unit->m_Kind == "UNITKIND_ENEMY_SHADOW_HAND_BIG1" ||
            unit->m_Kind == "UNITKIND_ENEMY_SHADOW_HAND_BIG2" ||
            unit->m_Kind == "UNITKIND_ENEMY_SHADOW_HAND_SMALL" ||
            unit->m_Kind == "UNITKIND_ENEMY_MOAMOA" ||
            unit->m_Kind == "UNITKIND_ENEMY_MOAMOA_TENTACLE_C" ||
            unit->m_Kind == "UNITKIND_ENEMY_MOAMOA_TENTACLE_B" ||
            unit->m_Kind == "UNITKIND_ENEMY_MOAMOA_TENTACLE_A" ||
            unit->m_Kind == "UNITKIND_ENEMY_MOAMOA_MOUTH" ||
            unit->m_Belong != unit::BTL_BELONG_MONSTER || unit->m_Hp <= 0 ||
            (body->m_Attribute & unit::PARTSATTR_NoSelect)) {
            continue;
        }
        ids[num++] = i;
    }
    if (num == 0) {
        return nullptr;
    }
    s32 id = ids[Irand(num)];
    return g_BattleWork->getUnit(id);
}

void AudienceWork::main() {
    bool wasOpen = (m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_COMMAND_ON_PRE) != 0;
    u32 flags = g_BattleWork->m_BattleFlags;
    bool opened = !wasOpen && (flags & BATTLEFLAG_COMMAND);
    if (opened || (flags & BATTLE_FLAG_GUARD)) {
        if (g_BattleWork->m_FieldBattleInfo->m_FirstAttack != FIRSTATTACK_EPILOGUE) {
            g_BattleWork->m_UIManager->getUI<ui::UIAudience>()->m_WindowVisible = true;
        }
        if (g_BattleWork->m_FieldBattleInfo->m_ArenaMatch != 0) {
            // FAKE: makes the compiler test the arena match twice, as the original does.
            BattleWork* work = g_BattleWork;
            FAKE_VALUE(work);
            if (work->m_FieldBattleInfo->m_ArenaMatch != 0) {
                work->m_UIManager->getUI<ui::UIArena>()->m_Visible = true;
            }
        }
    }
    mainEvent();
    mainMember();
    mainSound();
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_COMMAND) {
        m_BaseFlags |= audience::BATTLE_AUDIENCEBASE_FLAG_COMMAND_ON_PRE;
    } else {
        m_BaseFlags &= ~audience::BATTLE_AUDIENCEBASE_FLAG_COMMAND_ON_PRE;
    }
}

// The most star power one act's cheer gives.
const s32 AUDIENCE_CHEER_PP_MAX = 800;

void AudienceWork::perAct() {
    if (m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_SAC_LECTURE) {
        return;
    }
    // The cheer: the bigger after a clean stylish move.
    s32 cheer = 2;
    if (m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_ACROBAT_GOOD) {
        cheer = m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_ACROBAT_BAD ? 2 : 3;
    }
    if (m_UpDownPP > AUDIENCE_CHEER_PP_MAX) {
        m_UpDownPP = AUDIENCE_CHEER_PP_MAX;
    }
    if (m_UpDownPP > 0) {
        if (pouch::g_PouchData->maxAp == 0) {
            m_UpDownPP = 0;
        } else {
            m_BaseFlags |= audience::BATTLE_AUDIENCEBASE_FLAG_APSRC_APPEAR_TRG;
        }
        m_CheerPP = m_UpDownPP;
        joyEnding(cheer);
        if (m_UpDownPP != 0) {
            g_BattleWork->m_StatusWindowAPRecovery = true;
            g_BattleWork->updateStatusWindow();
        }
    }
    if (m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_AUDIENCE_LECTURE) {
        return;
    }
    if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_TURN_RESET)) {
        f32 total = 0.0f;
        f32 delta = 0.0f;
        if ((m_BaseFlags &
             (audience::BATTLE_AUDIENCEBASE_FLAG_DAMAGE | audience::BATTLE_AUDIENCEBASE_FLAG_NO_DAMAGE)) ==
            audience::BATTLE_AUDIENCEBASE_FLAG_NO_DAMAGE) {
            requestEvent(PHASE_EVENT_DAISAN_BRICKS, -1);
            total = -5.0f;
        }
        // The events of a good act, or of a bad guard (with the delta the action command left).
        bool good = false;
        bool bad = false;
        if (m_BaseFlags &
            (audience::BATTLE_AUDIENCEBASE_FLAG_ATTACK_AC_GOOD | audience::BATTLE_AUDIENCEBASE_FLAG_ATTACK_AC_BAD)) {
            if (m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_ATTACK_AC_GOOD) {
                m_PleasedStreak = m_PleasedStreak < 2 ? m_PleasedStreak + 1 : 2;
                m_DispleasedStreak = 0;
                delta = (f32)m_PleasedStreak * m_LastApInfoReport.m_AcSuccessBonus;
                total += delta;
                good = true;
            } else if (!(m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_KILL_ENEMY)) {
                delta = -5.0f;
                total += -5.0f;
                m_PleasedStreak = 0;
                m_DispleasedStreak = m_DispleasedStreak < 5 ? m_DispleasedStreak + 1 : 5;
            }
        }
        if (m_BaseFlags &
            (audience::BATTLE_AUDIENCEBASE_FLAG_GUARD_AC_GOOD | audience::BATTLE_AUDIENCEBASE_FLAG_GUARD_AC_BAD)) {
            if (m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_GUARD_AC_GOOD) {
                m_PleasedStreak = m_PleasedStreak < 2 ? m_PleasedStreak + 1 : 2;
                m_DispleasedStreak = 0;
                delta = (f32)m_PleasedStreak;
                total += delta;
                good = true;
            } else {
                m_PleasedStreak = 0;
                good = false;
                bad = true;
            }
        }
        if (good) {
            if (delta >= 25.0f) {
                requestEvent(PHASE_EVENT_KINOPIO_ITEM, -1);
            }
            if (delta >= 40.0f) {
                requestEvent(PHASE_EVENT_PUNI_ENTER, -1);
            }
            if (delta >= 20.0f) {
                requestEvent(PHASE_EVENT_HEIHO_ITEM, -1);
            }
        }
        if (bad && delta <= -15.0f) {
            requestEvent(PHASE_EVENT_NOKONOKO_SHELL, -1);
        }
        if (bad && delta <= -20.0f) {
            requestEvent(PHASE_EVENT_HONENOKO_BONE, -1);
            requestEvent(PHASE_EVENT_DAISAN_BRICKS, -1);
        }
        if (bad && delta <= -15.0f && (g_BattleWork->m_StageWork->m_Flags & STAGE_FLAG_IRON_FRAME_OFF)) {
            requestEvent(PHASE_EVENT_HEIHO_INTRUDE, -1);
        }
        if (bad && delta <= -20.0f) {
            requestEvent(PHASE_EVENT_BOMB_IGNITE, -1);
        }
        if ((good && delta >= 15.0f) || (bad && delta <= -10.0f)) {
            requestEvent(PHASE_EVENT_LUIGI_ITEM, -1);
        }
        if (m_BaseFlags &
            (audience::BATTLE_AUDIENCEBASE_FLAG_ACROBAT_GOOD | audience::BATTLE_AUDIENCEBASE_FLAG_ACROBAT_BAD)) {
            if (m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_ACROBAT_GOOD) {
                delta = (f32)m_ActReactionNum * 2.0f * m_LastApInfoReport.m_AcrobatBonus;
                if (delta >= 30.0f) {
                    requestEvent(PHASE_EVENT_KINOPIO_ITEM, -1);
                }
                if (delta >= 40.0f) {
                    requestEvent(PHASE_EVENT_PUNI_ENTER, -1);
                }
                if (delta >= 25.0f) {
                    requestEvent(PHASE_EVENT_HEIHO_ITEM, -1);
                }
                if (delta >= 20.0f) {
                    requestEvent(PHASE_EVENT_LUIGI_ITEM, -1);
                }
                // Ten Punies come in, once a crystal star is in hand.
                entryPuni(10);
                total += delta;
            }
            if (m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_ACROBAT_BAD) {
                total += -5.0f;
            }
        }
        if (m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_PUNI_ALL_ESCAPE_TRG) {
            m_Event = unit::RunEvent("msg_puni_all_escape", "btlaud_msg_puni_all_escape", 0);
            m_BaseFlags &= ~audience::BATTLE_AUDIENCEBASE_FLAG_PUNI_ALL_ESCAPE_TRG;
        }
        AddTargetNum(*this, total * 0.01f * m_BaseNum, 0.0f);
    }
    // The act's record is cleared.
    m_ActReactionNum = 0;
    m_BaseFlags &= ~AUDIENCE_BASE_FLAG_ACT_MASK;
}

// The steps of checkReactionPerPhase (GameCube TTYD's checkPhaseReactionState).
const s32 PHASE_REACTION_START = 0;
const s32 PHASE_REACTION_BOMB_COUNT = 5;
const s32 PHASE_REACTION_BOMB_FIRE = 6;
const s32 PHASE_REACTION_BOMB_NONE = 7;
const s32 PHASE_REACTION_BOMB_MSG = 8;
const s32 PHASE_REACTION_BOMB_MSG_WAIT = 9;
const s32 PHASE_REACTION_PUNI_ESCAPE = 10;
const s32 PHASE_REACTION_PUNI_ESCAPE_WAIT = 11;
const s32 PHASE_REACTION_RUN = 12;
const s32 PHASE_REACTION_PICK = 13;
const s32 PHASE_REACTION_END = 15;
const s32 PHASE_REACTION_DONE = 20;  // (name invented) the end without the turn's countdowns

/** Whether member `member` is a free member of kind `kind` in status `status`. */
static inline bool IsFreeMemberIn(const AudienceMember& member, s32 kind, s32 status) {
    return (member.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE && member.m_Kind == kind &&
           member.m_Status == status;
}

const s32 PHASE_EVENT_SEATS = 60;  // the seats the events pick their members from

/** Whether the member is in a status an event can interrupt and may throw items. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
static inline __attribute__((always_inline)) bool IsReactiveMember(const AudienceMember& member) {
    return !(member.m_Status >= AUDIENCE_STATUS_ENTER && member.m_Status <= AUDIENCE_STATUS_SLEEP) &&
           member.m_Status != AUDIENCE_STATUS_NO_GRAVITY && member.m_Status != AUDIENCE_STATUS_AUDBALL &&
           (member.m_Flags & BATTLE_AUDIENCE_FLAG_ITEMTHROW);
}

/** Lists the seats of the reactive free members of kind `kind` and returns how many. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
static inline __attribute__((always_inline)) s32 CollectReactiveMembers(const AudienceMember* members, s32 kind, s32* seats) {
    s32 num = 0;
    for (s32 m = 0; m < PHASE_EVENT_SEATS; m++) {
        if ((members[m].m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE && members[m].m_Kind == kind && IsReactiveMember(members[m])) {
            seats[num++] = m;
        }
    }
    return num;
}

/** Whether a guest's seat holds a reactive free member of kind `kind`. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
static inline __attribute__((always_inline)) bool IsGuestReady(const AudienceMember& member, s32 kind) {
    return (member.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE && member.m_Kind == kind && IsReactiveMember(member);
}

/** detectPakkunEatTarget for PHASE_REACTION_PICK (audience_status.cpp). */
s32 DetectPakkunEatTargetInline(AudienceWork* self, s32 no);

/** Whether the event `src` names runs. */
// FAKE: always_inline, and the callers pass an empty handle by value only so that each call has a copy of its
// own.
static inline __attribute__((always_inline)) bool IsRunningEventCopy(as::ContextHandle ev, const as::ContextHandle& src) {
    ev = src;
    return unit::IsRunningEvent(ev);
}

/**
 * The audience's reaction to a phase: picks an event for it by the members present (an item thrown to help,
 * an attack, a member eaten, ...) and runs it step by step. True while it runs.
 */
bool AudienceWork::checkReactionPerPhase() {
    s32 kinds[AUDIENCE_EVENT_MAX];
    s32 params[AUDIENCE_EVENT_MAX];
    s32 candidates[AUDIENCE_MAX];
    bool ret = false;
    if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_TURN_RESET) ||
        !(m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_PHASE_TRG)) {
        return ret;
    }
    if (m_BaseFlags & AUDIENCE_BASE_FLAG_TURN_RESET) {
        m_BaseFlags &= ~AUDIENCE_BASE_FLAG_TURN_RESET;
        return ret;
    }
    ret = true;
    switch (m_PhaseReactionState) {
    case PHASE_REACTION_START:
        if (m_BaseFlags & BATTLE_AUDIENCEBASE_FLAG_SAC_LECTURE) {
            m_PhaseReactionState = PHASE_REACTION_END;
            break;
        }
        if (m_BaseFlags & BATTLE_AUDIENCEBASE_FLAG_AUDIENCE_LECTURE) {
            m_PhaseReactionState = PHASE_REACTION_END;
            break;
        }
        m_PhaseReactionState = PHASE_REACTION_BOMB_COUNT;
        // falls through
    case PHASE_REACTION_BOMB_COUNT: {
        // The lit Bulky Bob-ombs count down and go off.
        s32 fired = 0;
        for (s32 i = 0; i < AUDIENCE_MAX; i++) {
            AudienceMember& member = m_Members[i];
            if (IsFreeMemberIn(member, AUDIENCE_KIND_HEAVY_BOMB, AUDIENCE_STATUS_IGNITE) && --member.m_StatusTimer <= 0) {
                changeStatus(i, AUDIENCE_STATUS_FIRE);
                fired++;
            }
        }
        if (fired > 0) {
            g_BattleWork->m_BattleFlags2 &= ~BATTLE_FLAG2_STATUS_EFFECT;
            m_PhaseReactionState = PHASE_REACTION_BOMB_FIRE;
        } else {
            m_PhaseReactionState = PHASE_REACTION_BOMB_NONE;
        }
    }
        // falls through
    case PHASE_REACTION_BOMB_FIRE:
    case PHASE_REACTION_BOMB_NONE:
        // Waits until no Bulky Bob-omb is still going off.
        for (s32 i = 0; i < AUDIENCE_MAX; i++) {
            if (IsFreeMemberIn(m_Members[i], AUDIENCE_KIND_HEAVY_BOMB, AUDIENCE_STATUS_FIRE)) {
                return true;
            }
        }
        if (m_PhaseReactionState == PHASE_REACTION_BOMB_FIRE) {
            m_PhaseReactionState = PHASE_REACTION_BOMB_MSG;
        } else {
            m_PhaseReactionState = PHASE_REACTION_PICK;
        }
        break;
    case PHASE_REACTION_BOMB_MSG:
        m_Event = unit::RunEvent("msg_heavy_bomb_fire", "btlaud_msg_heavy_bomb_fire", 0);
        m_PhaseReactionState = PHASE_REACTION_BOMB_MSG_WAIT;
        break;
    case PHASE_REACTION_BOMB_MSG_WAIT:
        if (!IsRunningEventCopy(as::ContextHandle(), m_Event)) {
            m_Event.reset();
            m_PhaseReactionState = PHASE_REACTION_PUNI_ESCAPE;
        }
        break;
    case PHASE_REACTION_PUNI_ESCAPE:
        if (m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_PUNI_ALL_ESCAPE_TRG) {
            m_Event = unit::RunEvent("msg_puni_all_escape", "btlaud_msg_puni_all_escape", 0);
            m_BaseFlags &= ~audience::BATTLE_AUDIENCEBASE_FLAG_PUNI_ALL_ESCAPE_TRG;
            g_BattleWork->m_BattleFlags2 &= ~BATTLE_FLAG2_STATUS_EFFECT;
            m_PhaseReactionState = PHASE_REACTION_PUNI_ESCAPE_WAIT;
        } else {
            m_PhaseReactionState = PHASE_REACTION_END;
        }
        break;
    case PHASE_REACTION_PUNI_ESCAPE_WAIT:
        if (!IsRunningEventCopy(as::ContextHandle(), m_Event)) {
            m_Event.reset();
            m_PhaseReactionState = PHASE_REACTION_END;
        }
        break;
    case PHASE_REACTION_PICK: {
        s32 num = m_EventNum;
        memcpy(kinds, m_EventKinds, static_cast<size_t>(num) * sizeof(s32));
        memcpy(params, m_EventParams, static_cast<size_t>(num) * sizeof(s32));
        m_EventNum = 0;
        for (s32 i = 0; i < num; i++) {
            s32 addKind;
            switch (kinds[i]) {
            case PHASE_EVENT_KINOPIO_ITEM: {
                s32 m;
                for (m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = *getMember(m);
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE) {
                        if (mem.m_Kind == AUDIENCE_KIND_KINOPIO) {
                            if (IsReactiveMember(mem)) {
                                break;
                            }
                        } else if (mem.m_Kind == AUDIENCE_KIND_KINOPIO_M) {
                            if (IsReactiveMember(mem)) {
                                break;
                            }
                        } else if (mem.m_Kind == AUDIENCE_KIND_KINOPIO_L) {
                            if (IsReactiveMember(mem)) {
                                break;
                            }
                        }
                    }
                }
                if (m >= PHASE_EVENT_SEATS) {
                    continue;
                }
                addKind = PHASE_EVENT_KINOPIO_ITEM;
                break;
            }
            case PHASE_EVENT_NOKONOKO_SHELL: {
                s32 m;
                for (m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = *getMember(m);
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        mem.m_Kind == AUDIENCE_KIND_NOKONOKO && IsReactiveMember(mem)) {
                        // FAKE: makes the compiler read m_Status again.
                        FAKE_CLOBBER();
                        if (mem.m_Status != AUDIENCE_STATUS_SHELL) {
                            break;
                        }
                    }
                }
                if (m >= PHASE_EVENT_SEATS) {
                    continue;
                }
                addKind = PHASE_EVENT_NOKONOKO_SHELL;
                break;
            }
            case PHASE_EVENT_HONENOKO_BONE: {
                s32 m;
                for (m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = *getMember(m);
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        mem.m_Kind == AUDIENCE_KIND_HONENOKO && IsReactiveMember(mem)) {
                        break;
                    }
                }
                if (m >= PHASE_EVENT_SEATS) {
                    continue;
                }
                addKind = PHASE_EVENT_HONENOKO_BONE;
                break;
            }
            case PHASE_EVENT_PUNI_ENTER: {
                if (m_PuniNum == 0 || m_Max <= 0) {
                    continue;
                }
                s32 seat = 0;
                while (true) {
                    if ((m_Members[seat].m_Flags & AUDIENCE_FLAG_SEATED_MASK) != BATTLE_AUDIENCE_FLAG_ENABLE) {
                        break;
                    }
                    seat += (m_Members[seat].m_Flags & BATTLE_AUDIENCE_FLAG_L_SIZE) ? 2 : 1;
                    if (seat >= m_Max) {
                        goto next_pick;
                    }
                }
                addKind = PHASE_EVENT_PUNI_ENTER;
                break;
            }
            case PHASE_EVENT_TERESA_TRANSFORM: {
                s32 m;
                for (m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = *getMember(m);
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        mem.m_Kind == AUDIENCE_KIND_TERESA && IsReactiveMember(mem)) {
                        break;
                    }
                }
                if (m >= PHASE_EVENT_SEATS) {
                    continue;
                }
                addKind = PHASE_EVENT_TERESA_TRANSFORM;
                break;
            }
            case PHASE_EVENT_DAISAN_BRICKS: {
                s32 m;
                for (m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = *getMember(m);
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        mem.m_Kind == AUDIENCE_KIND_DAISAN && IsReactiveMember(mem)) {
                        break;
                    }
                }
                if (m >= PHASE_EVENT_SEATS) {
                    continue;
                }
                addKind = PHASE_EVENT_DAISAN_BRICKS;
                break;
            }
            case PHASE_EVENT_DAISAN_ITEM: {
                s32 m;
                for (m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = *getMember(m);
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        mem.m_Kind == AUDIENCE_KIND_DAISAN && IsReactiveMember(mem)) {
                        break;
                    }
                }
                if (m >= PHASE_EVENT_SEATS) {
                    continue;
                }
                addKind = PHASE_EVENT_DAISAN_ITEM;
                break;
            }
            case PHASE_EVENT_HAMMER_BROS_HAMMER: {
                s32 m;
                for (m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = *getMember(m);
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        mem.m_Kind == AUDIENCE_KIND_HAMMER_BROS && IsReactiveMember(mem)) {
                        break;
                    }
                }
                if (m >= PHASE_EVENT_SEATS) {
                    continue;
                }
                addKind = PHASE_EVENT_HAMMER_BROS_HAMMER;
                break;
            }
            case PHASE_EVENT_HEIHO_ITEM: {
                s32 m;
                for (m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = *getMember(m);
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        mem.m_Kind == AUDIENCE_KIND_HEIHO && IsReactiveMember(mem)) {
                        break;
                    }
                }
                if (m >= PHASE_EVENT_SEATS) {
                    continue;
                }
                addKind = PHASE_EVENT_HEIHO_ITEM;
                break;
            }
            case PHASE_EVENT_HEIHO_INTRUDE: {
                if (m_BaseFlags & BATTLE_AUDIENCEBASE_FLAG_NO_BAD_EVENT) {
                    continue;
                }
                s32 m;
                for (m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = *getMember(m);
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        mem.m_Kind == AUDIENCE_KIND_HEIHO && IsReactiveMember(mem)) {
                        break;
                    }
                }
                if (m >= PHASE_EVENT_SEATS) {
                    continue;
                }
                addKind = PHASE_EVENT_HEIHO_INTRUDE;
                break;
            }
            case PHASE_EVENT_PANSY_SING: {
                s32 m;
                for (m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = *getMember(m);
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        mem.m_Kind == AUDIENCE_KIND_PANSY && IsReactiveMember(mem)) {
                        break;
                    }
                }
                if (m >= PHASE_EVENT_SEATS) {
                    continue;
                }
                addKind = PHASE_EVENT_PANSY_SING;
                break;
            }
            case PHASE_EVENT_BOMB_IGNITE: {
                if (m_BaseFlags & BATTLE_AUDIENCEBASE_FLAG_NO_BAD_EVENT) {
                    continue;
                }
                s32 m;
                for (m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = *getMember(m);
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        mem.m_Kind == AUDIENCE_KIND_HEAVY_BOMB && IsReactiveMember(mem)) {
                        // FAKE: makes the compiler read m_Status again.
                        FAKE_CLOBBER();
                        if (mem.m_Status != AUDIENCE_STATUS_IGNITE) {
                            break;
                        }
                    }
                }
                if (m >= PHASE_EVENT_SEATS) {
                    continue;
                }
                addKind = PHASE_EVENT_BOMB_IGNITE;
                break;
            }
            case PHASE_EVENT_PAKKUN_EAT: {
                if (m_BaseFlags & BATTLE_AUDIENCEBASE_FLAG_NO_BAD_EVENT) {
                    continue;
                }
                s32 m;
                for (m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = *getMember(m);
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        mem.m_Kind == AUDIENCE_KIND_PAKKUN && IsReactiveMember(mem) &&
                        DetectPakkunEatTargetInline(this, m) != -1) {
                        break;
                    }
                }
                if (m >= PHASE_EVENT_SEATS) {
                    continue;
                }
                addKind = PHASE_EVENT_PAKKUN_EAT;
                break;
            }
            case PHASE_EVENT_LUIGI_ITEM: {
                s32 m;
                for (m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = *getMember(m);
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        mem.m_Kind == AUDIENCE_KIND_LUIGI && IsReactiveMember(mem)) {
                        break;
                    }
                }
                if (m >= PHASE_EVENT_SEATS) {
                    continue;
                }
                addKind = PHASE_EVENT_LUIGI_ITEM;
                break;
            }
            case PHASE_EVENT_GUEST_PLAYER:
                if (!(g_BattleWork->m_StageWork->m_NozzleDir[0] != stage::NOZZLE_DIR_TOP &&
                      IsGuestReady(m_Members[AUDIENCE_MAX], AUDIENCE_KIND_BLACK_HEIHO_PLAYER2) &&
                      IsGuestReady(m_Members[AUDIENCE_MAX + 1], AUDIENCE_KIND_BLACK_HEIHO_PLAYER))) {
                    continue;
                }
                addKind = PHASE_EVENT_GUEST_PLAYER;
                break;
            case PHASE_EVENT_GUEST_ENEMY:
                if (!(g_BattleWork->m_StageWork->m_NozzleDir[1] != stage::NOZZLE_DIR_TOP &&
                      IsGuestReady(m_Members[AUDIENCE_MAX + 2], AUDIENCE_KIND_BLACK_HEIHO_ENEMY2) &&
                      IsGuestReady(m_Members[AUDIENCE_MAX + 3], AUDIENCE_KIND_BLACK_HEIHO_ENEMY))) {
                    continue;
                }
                addKind = PHASE_EVENT_GUEST_ENEMY;
                break;
            case PHASE_EVENT_GUEST_ALL:
                if (!((g_BattleWork->m_StageWork->m_NozzleDir[0] != stage::NOZZLE_DIR_TOP ||
                       g_BattleWork->m_StageWork->m_NozzleDir[1] != stage::NOZZLE_DIR_TOP) &&
                      IsGuestReady(m_Members[AUDIENCE_MAX], AUDIENCE_KIND_BLACK_HEIHO_PLAYER2) &&
                      IsGuestReady(m_Members[AUDIENCE_MAX + 1], AUDIENCE_KIND_BLACK_HEIHO_PLAYER) &&
                      IsGuestReady(m_Members[AUDIENCE_MAX + 2], AUDIENCE_KIND_BLACK_HEIHO_ENEMY2) &&
                      IsGuestReady(m_Members[AUDIENCE_MAX + 3], AUDIENCE_KIND_BLACK_HEIHO_ENEMY))) {
                    continue;
                }
                addKind = PHASE_EVENT_GUEST_ALL;
                break;
            default:
                continue;
            }
            // A kind already listed keeps its place; a forced (negative) value replaces its value.
            {
                s32 param = params[i];
                s32 j;
                for (j = 0; j < m_EventNum; j++) {
                    if (m_EventKinds[j] == addKind) {
                        if (param < 0) {
                            m_EventParams[j] = param;
                        }
                        goto next_pick;
                    }
                }
                m_EventKinds[m_EventNum] = addKind;
                m_EventParams[m_EventNum] = param;
                m_EventNum++;
            }
        next_pick:
            continue;
        }
        s32 picked = -1;
        if (m_EventNum <= 0) {
            goto no_picked;
        }
        for (s32 s = 0; s < 1000; s++) {
            s32 a = Irand(m_EventNum);
            s32 b = Irand(m_EventNum);
            std::swap(m_EventKinds[a], m_EventKinds[b]);
            std::swap(m_EventParams[a], m_EventParams[b]);
        }
        // A forced event (negative value) is taken first; the others by their chance.
        for (s32 i = 0; i < m_EventNum; i++) {
            if (m_EventParams[i] < 0) {
                picked = i;
                goto check_picked;
            }
        }
        for (s32 i = 0; i < m_EventNum; i++) {
            if (m_EventParams[i] >= 0 && Irand(100) < m_EventParams[i]) {
                picked = i;
                // The chance of the event drawn, and of its siblings, starts over.
                m_TurnEventRates[m_EventKinds[i]] = 0;
                switch (m_EventKinds[i]) {
                case PHASE_EVENT_KINOPIO_ITEM:
                case PHASE_EVENT_TERESA_TRANSFORM:
                case PHASE_EVENT_LUIGI_ITEM:
                    m_TurnEventRates[PHASE_EVENT_KINOPIO_ITEM] = 0;
                    m_TurnEventRates[PHASE_EVENT_TERESA_TRANSFORM] = 0;
                    m_TurnEventRates[PHASE_EVENT_LUIGI_ITEM] = 0;
                    break;
                default:
                    m_TurnEventRates[PHASE_EVENT_NOKONOKO_SHELL] = 0;
                    m_TurnEventRates[PHASE_EVENT_HONENOKO_BONE] = 0;
                    m_TurnEventRates[PHASE_EVENT_DAISAN_BRICKS] = 0;
                    m_TurnEventRates[PHASE_EVENT_DAISAN_ITEM] = 0;
                    m_TurnEventRates[PHASE_EVENT_HAMMER_BROS_HAMMER] = 0;
                    m_TurnEventRates[PHASE_EVENT_HEIHO_ITEM] = 0;
                    m_TurnEventRates[PHASE_EVENT_PUNI_ENTER] = 0;
                    m_TurnEventRates[PHASE_EVENT_HEIHO_INTRUDE] = 0;
                    m_TurnEventRates[PHASE_EVENT_PANSY_SING] = 0;
                    m_TurnEventRates[PHASE_EVENT_BOMB_IGNITE] = 0;
                    m_TurnEventRates[PHASE_EVENT_PAKKUN_EAT] = 0;
                    break;
                }
                goto check_picked;
            }
        }
        goto no_picked;
    check_picked:
        // FAKE: keeps the compiler from working out from the loops above that the pick is not negative.
        FAKE_VALUE(picked);
        if (picked >= 0) {
            m_EventKinds[0] = m_EventKinds[picked];
            m_EventNum = 1;
            g_BattleWork->m_BattleFlags2 &= ~BATTLE_FLAG2_STATUS_EFFECT;
        } else {
        no_picked:
            m_EventNum = 0;
        }
        m_PhaseReactionState = PHASE_REACTION_RUN;
        m_PhaseReactionStep = PHASE_EVENT_STEP_START;
    }
        // falls through
    case PHASE_REACTION_RUN:
        if (m_EventNum > 0) {
            switch (m_EventKinds[0]) {
            case PHASE_EVENT_KINOPIO_ITEM: {
                s32 num = 0;
                for (s32 m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = m_Members[m];
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE) {
                        if (mem.m_Kind == AUDIENCE_KIND_KINOPIO) {
                            if (IsReactiveMember(mem)) {
                                candidates[num] = m;
                                num++;
                            }
                        } else if (mem.m_Kind == AUDIENCE_KIND_KINOPIO_M) {
                            if (IsReactiveMember(mem)) {
                                candidates[num] = m;
                                num++;
                            }
                        } else if (mem.m_Kind == AUDIENCE_KIND_KINOPIO_L) {
                            if (IsReactiveMember(mem)) {
                                candidates[num] = m;
                                num++;
                            }
                        }
                    }
                }
                itemOn(candidates[Irand(num)], "ITEM_NULL", 1, false);
                m_EventNum = 0;
                return true;
            }
            case PHASE_EVENT_NOKONOKO_SHELL:
                for (s32 m = 0; m < AUDIENCE_MAX; m++) {
                    AudienceMember& mem = m_Members[m];
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE && mem.m_Kind == AUDIENCE_KIND_NOKONOKO && IsReactiveMember(mem)) {
                        // FAKE: makes the compiler read m_Status again.
                        FAKE_CLOBBER();
                        if (mem.m_Status != AUDIENCE_STATUS_SHELL) {
                            changeStatus(m, AUDIENCE_STATUS_SHELL);
                            mem.m_ShellTurn = 5;
                        }
                    }
                }
                break;
            case PHASE_EVENT_HONENOKO_BONE:
                for (s32 m = 0; m < PHASE_EVENT_SEATS; m++) {
                    AudienceMember& mem = m_Members[m];
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        mem.m_Kind == AUDIENCE_KIND_HONENOKO && IsReactiveMember(mem)) {
                        itemOn(m, "ITEM_TRASH_BONE", 100, false);
                    }
                }
                break;
            case PHASE_EVENT_PUNI_ENTER:
                switch (m_PhaseReactionStep) {
                case PHASE_EVENT_STEP_START:
                    entryPuni(AUDIENCE_MAX);
                    m_PhaseReactionStep = PHASE_EVENT_STEP_ACT;
                    return true;
                case PHASE_EVENT_STEP_ACT:
                    for (s32 m = 0; m < AUDIENCE_MAX; m++) {
                        if ((m_Members[m].m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                            (m_Members[m].m_Status & ~1) == AUDIENCE_STATUS_ENTER) {
                            return true;
                        }
                    }
                    m_PhaseReactionStep = PHASE_EVENT_STEP_MESSAGE;
                    return true;
                case PHASE_EVENT_STEP_MESSAGE:
                    // BUG: the step never goes on to PHASE_EVENT_STEP_MESSAGE_WAIT, so the message starts
                    // again every frame and the event does not end.
                    m_Event = unit::RunEvent("msg_puni_all_enter", "btlaud_msg_puni_all_enter", 0);
                    return true;
                case PHASE_EVENT_STEP_MESSAGE_WAIT:
                    if (IsRunningEventCopy(as::ContextHandle(), m_Event)) {
                        return true;
                    }
                    m_Event.reset();
                    m_EventNum = 0;
                    return true;
                default:
                    return true;
                }
                break;
            case PHASE_EVENT_TERESA_TRANSFORM:
                if (m_PhaseReactionStep != PHASE_EVENT_STEP_ACT) {
                    if (m_PhaseReactionStep != PHASE_EVENT_STEP_START) {
                        return true;
                    }
                    s32 num = CollectReactiveMembers(m_Members, AUDIENCE_KIND_TERESA, candidates);
                    changeStatus(candidates[Irand(num)], AUDIENCE_STATUS_TRANS_EVT);
                    m_PhaseReactionStep = PHASE_EVENT_STEP_ACT;
                }
                for (s32 m = 0; m < PHASE_EVENT_SEATS; m++) {
                    if ((m_Members[m].m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        m_Members[m].m_Status == AUDIENCE_STATUS_TRANS_EVT) {
                        return true;
                    }
                }
                break;
            case PHASE_EVENT_DAISAN_BRICKS:
                for (s32 m = 0; m < PHASE_EVENT_SEATS; m++) {
                    if ((m_Members[m].m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE && m_Members[m].m_Kind == AUDIENCE_KIND_DAISAN && IsReactiveMember(m_Members[m])) {
                        itemOn(m, "ITEM_TRASH_BRICK", 100, true);
                    }
                }
                break;
            case PHASE_EVENT_DAISAN_ITEM: {
                s32 num = CollectReactiveMembers(m_Members, AUDIENCE_KIND_DAISAN, candidates);
                itemOn(candidates[Irand(num)], "ITEM_NULL", 1, false);
                m_EventNum = 0;
                return true;
            }
            case PHASE_EVENT_HAMMER_BROS_HAMMER: {
                s32 num = CollectReactiveMembers(m_Members, AUDIENCE_KIND_HAMMER_BROS, candidates);
                itemOn(candidates[Irand(num)], "ITEM_TRASH_HAMMER", 1, false);
                m_EventNum = 0;
                return true;
            }
            case PHASE_EVENT_HEIHO_ITEM: {
                s32 num = CollectReactiveMembers(m_Members, AUDIENCE_KIND_HEIHO, candidates);
                itemOn(candidates[Irand(num)], "ITEM_NULL", 1, false);
                m_EventNum = 0;
                return true;
            }
            case PHASE_EVENT_HEIHO_INTRUDE:
                if (m_PhaseReactionStep != PHASE_EVENT_STEP_ACT) {
                    if (m_PhaseReactionStep != PHASE_EVENT_STEP_START) {
                        return true;
                    }
                    s32 num = CollectReactiveMembers(m_Members, AUDIENCE_KIND_HEIHO, candidates);
                    changeStatus(candidates[Irand(num)], AUDIENCE_STATUS_INTRUDE);
                    m_PhaseReactionStep = PHASE_EVENT_STEP_ACT;
                }
                for (s32 m = 0; m < PHASE_EVENT_SEATS; m++) {
                    if ((m_Members[m].m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        m_Members[m].m_Status == AUDIENCE_STATUS_INTRUDE) {
                        return true;
                    }
                }
                break;
            case PHASE_EVENT_PANSY_SING:
                switch (m_PhaseReactionStep) {
                case PHASE_EVENT_STEP_START: {
                    s32 num = 0;
                    for (s32 m = 0; m < PHASE_EVENT_SEATS; m++) {
                        const AudienceMember& mem = m_Members[m];
                        if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                            mem.m_Kind == AUDIENCE_KIND_PANSY && IsReactiveMember(mem)) {
                            candidates[num] = m;
                            num++;
                        }
                    }
                    changeStatus(candidates[Irand(num)], AUDIENCE_STATUS_SING);
                    m_PhaseReactionStep = PHASE_EVENT_STEP_ACT;
                }
                    // falls through
                case PHASE_EVENT_STEP_ACT:
                    for (s32 m = 0; m < PHASE_EVENT_SEATS; m++) {
                        if ((m_Members[m].m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                            m_Members[m].m_Status == AUDIENCE_STATUS_SING) {
                            return true;
                        }
                    }
                    m_PhaseReactionStep = PHASE_EVENT_STEP_MESSAGE;
                    return true;
                case PHASE_EVENT_STEP_MESSAGE: {
                    m_PhaseReactionStep = PHASE_EVENT_STEP_MESSAGE_WAIT;
                    bool feverOn = m_Sound->m_FeverVoice.isValid();
                    soundNoize();
                    if (feverOn) {
                        soundFever(true);
                    }
                    m_Event = unit::RunEvent("msg_pansy_sing", "btlaud_msg_pansy_sing", 0);
                    return true;
                }
                case PHASE_EVENT_STEP_MESSAGE_WAIT:
                    if (IsRunningEventCopy(as::ContextHandle(), m_Event)) {
                        return true;
                    }
                    m_Event.reset();
                    m_EventNum = 0;
                    return true;
                default:
                    return true;
                }
                break;
            case PHASE_EVENT_BOMB_IGNITE: {
                s32 num = 0;
                for (s32 m = 0; m < PHASE_EVENT_SEATS; m++) {
                    const AudienceMember& mem = m_Members[m];
                    if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE && mem.m_Kind == AUDIENCE_KIND_HEAVY_BOMB && IsReactiveMember(mem)) {
                        // FAKE: makes the compiler read m_Status again.
                        FAKE_CLOBBER();
                        if (mem.m_Status != AUDIENCE_STATUS_IGNITE) {
                            candidates[num++] = m;
                        }
                    }
                }
                s32 pick = candidates[Irand(num)];
                changeStatus(pick, AUDIENCE_STATUS_IGNITE);
                m_Members[pick].m_StatusTimer = 5;
                break;
            }
            case PHASE_EVENT_PAKKUN_EAT:
                if (m_PhaseReactionStep != PHASE_EVENT_STEP_ACT) {
                    if (m_PhaseReactionStep != PHASE_EVENT_STEP_START) {
                        return true;
                    }
                    s32 num = 0;
                    for (s32 m = 0; m < PHASE_EVENT_SEATS; m++) {
                        if ((m_Members[m].m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE && m_Members[m].m_Kind == AUDIENCE_KIND_PAKKUN && IsReactiveMember(m_Members[m]) &&
                            detectPakkunEatTarget(m) != -1) {
                            candidates[num++] = m;
                        }
                    }
                    changeStatus(candidates[Irand(num)], AUDIENCE_STATUS_EAT);
                    m_PhaseReactionStep = PHASE_EVENT_STEP_ACT;
                }
                for (s32 m = 0; m < PHASE_EVENT_SEATS; m++) {
                    if ((m_Members[m].m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                        m_Members[m].m_Status == AUDIENCE_STATUS_EAT) {
                        return true;
                    }
                }
                break;
            case PHASE_EVENT_LUIGI_ITEM:
                for (s32 m = 0; m < PHASE_EVENT_SEATS; m++) {
                    if ((m_Members[m].m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE && m_Members[m].m_Kind == AUDIENCE_KIND_LUIGI && IsReactiveMember(m_Members[m])) {
                        itemOn(m, "ITEM_NULL", 1, false);
                        break;
                    }
                }
                break;
            case PHASE_EVENT_GUEST_PLAYER:
                if (m_PhaseReactionStep != PHASE_EVENT_STEP_ACT) {
                    if (m_PhaseReactionStep != PHASE_EVENT_STEP_START) {
                        return true;
                    }
                    changeStatus(AUDIENCE_MAX, AUDIENCE_STATUS_NOZZLE_RETURN);
                    changeStatus(AUDIENCE_MAX + 1, AUDIENCE_STATUS_NOZZLE_RETURN);
                    m_PhaseReactionStep = PHASE_EVENT_STEP_ACT;
                }
                if (m_Members[AUDIENCE_MAX].m_Status == AUDIENCE_STATUS_NOZZLE_RETURN ||
                    m_Members[AUDIENCE_MAX + 1].m_Status == AUDIENCE_STATUS_NOZZLE_RETURN) {
                    return true;
                }
                break;
            case PHASE_EVENT_GUEST_ENEMY:
                if (m_PhaseReactionStep != PHASE_EVENT_STEP_ACT) {
                    if (m_PhaseReactionStep != PHASE_EVENT_STEP_START) {
                        return true;
                    }
                    changeStatus(AUDIENCE_MAX + 2, AUDIENCE_STATUS_NOZZLE_RETURN);
                    changeStatus(AUDIENCE_MAX + 3, AUDIENCE_STATUS_NOZZLE_RETURN);
                    m_PhaseReactionStep = PHASE_EVENT_STEP_ACT;
                }
                if (m_Members[AUDIENCE_MAX + 2].m_Status == AUDIENCE_STATUS_NOZZLE_RETURN ||
                    m_Members[AUDIENCE_MAX + 3].m_Status == AUDIENCE_STATUS_NOZZLE_RETURN) {
                    return true;
                }
                break;
            case PHASE_EVENT_GUEST_ALL:
                if (m_PhaseReactionStep != PHASE_EVENT_STEP_ACT) {
                    if (m_PhaseReactionStep != PHASE_EVENT_STEP_START) {
                        return true;
                    }
                    changeStatus(AUDIENCE_MAX, AUDIENCE_STATUS_NOZZLE_RETURN);
                    changeStatus(AUDIENCE_MAX + 1, AUDIENCE_STATUS_NOZZLE_RETURN);
                    changeStatus(AUDIENCE_MAX + 2, AUDIENCE_STATUS_NOZZLE_RETURN);
                    changeStatus(AUDIENCE_MAX + 3, AUDIENCE_STATUS_NOZZLE_RETURN);
                    m_PhaseReactionStep = PHASE_EVENT_STEP_ACT;
                }
                if (m_Members[AUDIENCE_MAX].m_Status == AUDIENCE_STATUS_NOZZLE_RETURN ||
                    m_Members[AUDIENCE_MAX + 1].m_Status == AUDIENCE_STATUS_NOZZLE_RETURN ||
                    m_Members[AUDIENCE_MAX + 2].m_Status == AUDIENCE_STATUS_NOZZLE_RETURN ||
                    m_Members[AUDIENCE_MAX + 3].m_Status == AUDIENCE_STATUS_NOZZLE_RETURN) {
                    return true;
                }
                break;
            default:
                return true;
            }
            m_EventNum = 0;
        } else {
            m_PhaseReactionState = PHASE_REACTION_END;
        }
        break;
    case PHASE_REACTION_END:
        for (s32 i = 0; i < AUDIENCE_MAX; i++) {
            AudienceMember& mem = m_Members[i];
            if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE && mem.m_Status == AUDIENCE_STATUS_SLEEP) {
                if (--mem.m_SleepTurn <= 0) {
                    changeStatus(i, AUDIENCE_STATUS_WAIT_JUMP);
                    mem.m_SleepTurn = 0;
                }
            }
        }
        // The Koopas in their shells count down the turns. At the last one the member's m_Seq goes to 4, for
        // which its event in the audience script waits before it comes out.
        for (s32 i = 0; i < AUDIENCE_MAX; i++) {
            AudienceMember& mem = m_Members[i];
            if ((mem.m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE && mem.m_Kind == AUDIENCE_KIND_NOKONOKO &&
                mem.m_Status == audience::AUDIENCE_STATUS_SHELL && --mem.m_ShellTurn <= 0) {
                mem.m_Seq = 4;
            }
        }
        BattleBreakSlot_DecBreakTurn();
        [[fallthrough]];
    case PHASE_REACTION_DONE:
        m_BaseFlags &= ~audience::BATTLE_AUDIENCEBASE_FLAG_PHASE_TRG;
        ret = false;
        m_EventNum = 0;
        break;
    default:
        break;
    }
    return ret;
}

void AudienceWork::changePhase(s32 phase) {
    switch (phase) {
    case seq::BTLSEQ_PHASE_PLAYER:
        if (m_BaseFlags & (BATTLE_AUDIENCEBASE_FLAG_SAC_LECTURE | BATTLE_AUDIENCEBASE_FLAG_AUDIENCE_LECTURE)) {
            break;
        }
        for (s32 i = 0; i < AUDIENCE_MAX; i++) {
            AudienceMember* member = &m_Members[i];
            if ((member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_YAKUTATAZU |
                                    BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                member->m_Status == AUDIENCE_STATUS_ITEMON) {
                if (member->m_ItemOnIndex != -1) {
                    m_Items[member->m_ItemOnIndex].m_Flags = 0;
                }
                member->m_ItemOnIndex = -1;
                changeStatus(i, AUDIENCE_STATUS_WAIT);
            }
        }
        for (s32 i = 0; i < AUDIENCE_ITEM_MAX; i++) {
            if (m_Items[i].m_Seq < AUDIENCE_ITEM_SEQ_FLY) {
                m_Items[i].m_Flags = 0;
            }
        }
        break;
    case seq::BTLSEQ_PHASE_MONSTER:
        decideThrowItem();
        m_BaseFlags |= BATTLE_AUDIENCEBASE_FLAG_PHASE_TRG;
        m_MonsterPhaseCount = 0;
        break;
    }
}

void AudienceWork::changeStatus(s32 no, s32 status) {
    AudienceMember* member = &m_Members[no];
    while (member->m_Flags & BATTLE_AUDIENCE_FLAG_ENABLE) {
        if (!(member->m_Flags & BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) {
            member->m_Rotate = math::Vec3(0.0f, 0.0f, 0.0f);
            member->m_Skew = math::Vec3(0.0f, 0.0f, 0.0f);
            member->m_Stretch = math::Vec3(1.0f, 1.0f, 1.0f);
            member->m_AddColor.r = 0;
            member->m_AddColor.g = 0;
            member->m_AddColor.b = 0;
            member->m_AddColor.a = 255;
            member->m_StatusChanged = true;
            member->m_OutOfScreen = false;
            member->m_OutOfScreenCtrl = false;
            member->m_PolyAnimCount = 0.0f;
            member->m_Move = math::Vec3(0.0f, 0.0f, 0.0f);
            member->m_Seq = 0;
            member->m_Count = 0.0f;
            member->m_Params[0] = 0.0f;
            member->m_Params[1] = 0.0f;
            member->m_Params[2] = 0.0f;
            member->m_Status = status;
            if (member->m_Event.get() != nullptr) {
                as::g_Manager->stopContext(member->m_Event, true);
                member->m_Event.reset();
            }
            return;
        }
        no--;
        if (no < 0) {
            return;
        }
        member = &m_Members[no];
    }
}

/**
 * The seats of each row of the audience for each stage set (PouchData::batStageSet), centred in
 * the row's AUDIENCE_COLUMNS.
 */
static const s32 s_RowSeats[4][AUDIENCE_ROW_NUM] = {
    {18, 16, 16, 0, 0, 0, 0, 0, 0, 0},
    {18, 18, 18, 16, 16, 14, 0, 0, 0, 0},
    {20, 20, 20, 20, 18, 18, 18, 16, 0, 0},
    {20, 20, 20, 20, 20, 20, 20, 20, 20, 20},
};
/**
 * How much an empty seat of each row and of each column weighs when a newcomer picks one: the
 * front rows and the middle columns first.
 */
static const s32 s_RowWeight[AUDIENCE_ROW_NUM] = {10000, 1000, 100, 10, 5, 2, 1, 1, 1, 1};
/** How likely a newcomer takes a seat in each column: the middle first. */
static const s32 s_ColumnWeight[AUDIENCE_COLUMNS] = {1, 1, 2, 2, 4, 4, 8, 8, 16, 16, 16, 16, 8, 8, 4, 4, 2, 2, 1, 1};

/**
 * Seats a member of kind `kind` at `no` in `status`; false when the seat is taken. A large member takes two
 * seats.
 */
bool AudienceWork::entry(s32 no, s32 kind, s32 status) {
    AudienceMember* member = &m_Members[no];
    if (!g_AudienceKindParams[static_cast<u32>(kind)].m_Large) {
        if (member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) {
            return false;
        }
        resetMember(no);
        member->clear();
        member->m_Flags = BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_DRAW;
        f32 x = (no % AUDIENCE_COLUMNS) * 25.0f + -235.0f;
        bool narrow = kind == AUDIENCE_KIND_PAKKUN;
        s32 half = narrow ? 1 : 4;
        s32 shift = Irand(narrow ? 3 : 9) - half;
        x += shift;
        m_Members[no].m_Position.set_x(x);
        m_Members[no].m_HomePosition.set_x(x);
        setupMember(no, kind, status);
        return true;
    }
    if (no % 2 == 1) {
        return false;
    }
    if (member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) {
        return false;
    }
    resetMember(no);
    member->clear();
    member->m_Flags = BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_DRAW | BATTLE_AUDIENCE_FLAG_L_SIZE;
    f32 x = (no % AUDIENCE_COLUMNS) * 25.0f + -235.0f + 12.5f;
    bool narrow = kind == AUDIENCE_KIND_HEAVY_BOMB;
    s32 half = narrow ? 1 : 4;
    s32 shift = Irand(narrow ? 3 : 9) - half;
    x += shift;
    m_Members[no].m_Position.set_x(x);
    m_Members[no].m_HomePosition.set_x(x);
    setupMember(no, kind, status);
    AudienceMember* second = member + 1;
    resetMember(no + 1);
    second->clear();
    second->m_Flags = BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED;
    return true;
}

s32 AudienceWork::pickEmptySeat() {
    s32 seats[AUDIENCE_MAX];
    s32 weights[AUDIENCE_MAX];
    s32 num = 0;
    s32 total = 0;
    s16 stageSet = pouch::g_PouchData->batStageSet;
    for (s32 row = 0; row < AUDIENCE_ROW_NUM; row++) {
        s32 count = s_RowSeats[stageSet][row];
        if (count < 1) {
            continue;
        }
        s32 start = (AUDIENCE_COLUMNS - count) / 2;
        for (s32 i = 0, column = start; i < count; i++, column++) {
            s32 no = row * AUDIENCE_COLUMNS + column;
            if (!(m_Members[no].m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED))) {
                s32 weight = s_RowWeight[row] * s_ColumnWeight[column] + 1;
                seats[num] = no;
                weights[num] = num == 0 ? weight : weights[num - 1] + weight;
                num++;
                total += weight;
            }
        }
    }
    f32 rate = Irand(0x8000);
    s32 pick = static_cast<s32>(total * rate / 32767.0f);
    for (s32 i = 0; i < num; i++) {
        if (weights[i] > pick) {
            return seats[i];
        }
    }
    return -1;
}

// The statuses a member is not sent away in (addNum): escaping, asleep, in an event and the like.
static const u32 AUDIENCE_NO_LEAVE_STATUS_MASK = 0x326fc000;
// The kinds of audience entry weights (AudienceWork::m_EntryKindRates).
static const s32 AUDIENCE_ENTRY_KIND_NUM = 14;

void AudienceWork::resetMember(s32 no) {
    AudienceMember* member = &m_Members[no];
    base::Model* model = member->m_Model.get();
    if (model != nullptr) {
        model->destroy();
        member->m_Model.reset();
    }
    if (member->m_ModelRes.get() != nullptr) {
        res::ReleaseHandle(g_Wld->m_ResManager, res::ResHandle(member->m_ModelRes.get()));
        member->m_ModelRes.reset();
    }
    if (member->m_SubRes.get() != nullptr) {
        res::ReleaseHandle(g_Wld->m_ResManager, res::ResHandle(member->m_SubRes.get()));
        member->m_SubRes.reset();
    }
    as::Context* event = member->m_Event.get();
    if (event != nullptr && event->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(member->m_Event, true);
        member->m_Event.reset();
    }
    if (member->m_SoundHandle.isValid()) {
        snd::ReleaseActor(member->m_SoundHandle);
        member->m_SoundHandle = snd::Handle();
    }
}

s32 AudienceWork::addNum(s32 num) {
    s32 count = 0;
    if (pouch::g_PouchData->starStones == 0 || num == 0 ||
        (g_BattleWork->m_BattleFlags & (BATTLEFLAG_BADGE_SWITCH | BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA))) {
        return 0;
    }
    if (num > 0) {
        s32 total = 0;
        for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
            total += m_EntryKindRates[i];
        }
        if (total == 0) {
            return 0;
        }
        for (; num != 0; num--) {
            s32 roll = Irand(total);
            s32 kind = 0;
            s32 sum = 0;
            for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
                sum += m_EntryKindRates[i];
                if (roll < sum) {
                    kind = i;
                    break;
                }
            }
            s32 no = pickEmptySeat();
            if (no == -1) {
                return count;
            }
            if (entry(no, kind, AUDIENCE_STATUS_ENTER_SIDE)) {
                count++;
                m_Members[no].m_Count = count;
            }
        }
        return count;
    }
    for (s32 i = 0; i > num; i--) {
        if (m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_NO_BAD_EVENT) {
            continue;
        }
        s32 seats[AUDIENCE_MAX];
        s32 seatNum = 0;
        s32 no = 0;
        while (no < AUDIENCE_MAX) {
            const AudienceMember* member = &m_Members[no];
            if ((member->m_Flags & (AUDIENCE_FLAG_FREE_MASK | BATTLE_AUDIENCE_FLAG_NO_ESCAPE)) ==
                BATTLE_AUDIENCE_FLAG_ENABLE) {
                switch (member->m_Status) {
                case AUDIENCE_STATUS_ESCAPE:
                case AUDIENCE_STATUS_ESCAPE_SIDE:
                case AUDIENCE_STATUS_DAMAGE_ESCAPE:
                case AUDIENCE_STATUS_SLEEP:
                case AUDIENCE_STATUS_TRANS_EVT:
                case AUDIENCE_STATUS_INTRUDE:
                case AUDIENCE_STATUS_SHELL:
                case AUDIENCE_STATUS_IGNITE:
                case AUDIENCE_STATUS_OUT_STAGE:
                case AUDIENCE_STATUS_NO_GRAVITY:
                case AUDIENCE_STATUS_AUDBALL:
                    break;
                default:
                    seats[seatNum] = no;
                    seatNum++;
                    break;
                }
            }
            no++;
        }
        if (seatNum < 1) {
            continue;
        }
        no = seats[Irand(seatNum)];
        changeStatus(no, AUDIENCE_STATUS_ESCAPE_SIDE);
        m_Members[no].m_Count = 1 - count;
        count--;
    }
    return count;
}

// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) s32 AudienceWork::pickEmptyCenterSeat() {
    s32 seats[AUDIENCE_MAX];
    s32 num = 0;
    s16 stageSet = pouch::g_PouchData->batStageSet;
    // The rows the stage set has: three, then six, eight and all ten.
    auto addRow = [&](s32 row) {
        s32 count = s_RowSeats[stageSet][row];
        s32 start = (AUDIENCE_COLUMNS - count) / 2;
        AudienceMember* line = &m_Members[row * AUDIENCE_COLUMNS];
        AudienceMember* member = line + start;
        s32 no = row * AUDIENCE_COLUMNS + start;
        for (s32 i = 0; i < count; i++, no++, member++) {
            if (!(member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED))) {
                seats[num++] = no;
            }
        }
    };
    addRow(0);
    addRow(1);
    addRow(2);
    if (stageSet != 0) {
        addRow(3);
        addRow(4);
        addRow(5);
    }
    if ((stageSet & ~1) == 2) {
        addRow(6);
        addRow(7);
    }
    if (stageSet == 3) {
        addRow(8);
        addRow(9);
    }
    // FAKE: the way out stands before the pick, with one return for both, so that the compiler tests `num >
    // 0` as the original does.
    s32 result = -1;
    if (num > 0) {
        goto pick;
    }
done:
    return result;
pick:
    result = seats[Irand(num)];
    goto done;
}

bool AudienceWork::itemOn(s32 no, const char* item, s32 max, bool force) {
    AudienceMember* member = &m_Members[no];
    if ((m_BaseFlags & AUDIENCE_BASE_FLAG_LECTURE_MASK) ||
        !pouch::g_Switch->getGswf("GSWF_BTL_LECTURE_AUDIENCE_THROW")) {
        return false;
    }
    if (g_AudienceKindParams[static_cast<u32>(member->m_Kind)].m_Items->m_Item == nullptr) {
        return false;
    }
    // Usable items, hearts and the like are not thrown before Mario got his first item.
    if (item != nullptr) {
        s32 kind = fld::data::GetItemData(item)->kind;
        if ((static_cast<u32>(kind - fld::item::ITEM_KIND_USE_NORMAL) < 7 || kind == fld::item::ITEM_KIND_IMMEDIATELY) &&
            !pouch::g_Switch->getGswf("GSWF_EVT_FIRST_ITEMGET")) {
            return false;
        }
    }
    // Only the free members of the middle columns throw.
    if (static_cast<u32>(no % AUDIENCE_COLUMNS - 4) >= 12 ||
        (member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_YAKUTATAZU |
                            BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) != BATTLE_AUDIENCE_FLAG_ENABLE) {
        return false;
    }
    // A member that is busy, away, asleep or in its shell throws nothing.
    switch (member->m_Status) {
    case AUDIENCE_STATUS_ITEMON:
    case AUDIENCE_STATUS_ITEMTHROW:
    case AUDIENCE_STATUS_DAMAGE:
    case AUDIENCE_STATUS_ENTER:
    case AUDIENCE_STATUS_ENTER_SIDE:
    case AUDIENCE_STATUS_ESCAPE:
    case AUDIENCE_STATUS_ESCAPE_SIDE:
    case AUDIENCE_STATUS_DAMAGE_ESCAPE:
    case AUDIENCE_STATUS_SLEEP:
    case AUDIENCE_STATUS_SHELL:
    case AUDIENCE_STATUS_IGNITE:
    case AUDIENCE_STATUS_OUT_STAGE:
    case AUDIENCE_STATUS_NOZZLE_RETURN:
    case AUDIENCE_STATUS_EVENT:
    case AUDIENCE_STATUS_NO_GRAVITY:
        return false;
    }
    if (!(member->m_Flags & BATTLE_AUDIENCE_FLAG_ITEMTHROW)) {
        return false;
    }

    // While Mario is low on HP, Toads and Luigi may throw a heart instead (ADJUST_HP*_THROW_HEART percent),
    // and the others may keep their item (ADJUST_HP*_THROW_CANCEL percent).
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    s32 hp1 = data::GetParamData("ADJUST_PLAYER_HP1", 0)->m_Value;
    s32 hp2 = data::GetParamData("ADJUST_PLAYER_HP2", 0)->m_Value;
    const char* thrown = item;
    u32 kind = member->m_Kind;
    switch (kind) {
    case AUDIENCE_KIND_KINOPIO:
    case AUDIENCE_KIND_KINOPIO_M:
    case AUDIENCE_KIND_KINOPIO_L:
    case AUDIENCE_KIND_LUIGI: {
        f32 heart1 = data::GetParamData("ADJUST_HP1_THROW_HEART", 0)->m_Value;
        f32 heart2 = data::GetParamData("ADJUST_HP2_THROW_HEART", 0)->m_Value;
        s32 roll = math::Randi(99);
        s32 rate = mario->m_Hp * 100 / mario->m_MaxHp;
        if (rate > hp2) {
            if (rate <= hp1 && roll < static_cast<s32>(heart1)) {
                thrown = "ITEM_USE_HEART";
            }
        } else if (roll < static_cast<s32>(heart2)) {
            thrown = "ITEM_USE_HEART";
        }
        break;
    }
    default: {
        f32 cancel1 = data::GetParamData("ADJUST_HP1_THROW_CANCEL", 0)->m_Value;
        f32 cancel2 = data::GetParamData("ADJUST_HP2_THROW_CANCEL", 0)->m_Value;
        s32 roll = math::Randi(99);
        s32 rate = mario->m_Hp * 100 / mario->m_MaxHp;
        if (rate > hp2) {
            if (rate <= hp1 && roll < static_cast<s32>(cancel1)) {
                return false;
            }
        } else if (roll < static_cast<s32>(cancel2)) {
            return false;
        }
        break;
    }
    }

    AudienceItem* slot = m_Items;
    s32 i;
    for (i = 0; i < max; i++, slot++) {
        if (!(slot->m_Flags & BATTLE_AUDIENCEITEM_FLAG_ENABLE)) {
            break;
        }
    }
    if (i < max) {
        slot->clear();
        slot->m_MemberNo = no;
        slot->m_ItemNo = thrown;
        slot->m_Force = force;
        slot->m_Flags |= BATTLE_AUDIENCEITEM_FLAG_ENABLE;
        slot->m_Seq = AUDIENCE_ITEM_SEQ_START;
        changeStatus(no, AUDIENCE_STATUS_ITEMON);
        m_Members[no].m_ItemOnIndex = i;
        return true;
    }
    return false;
}

// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) void AudienceItem::clear() {
    m_Flags = 0;
    m_Seq = 0;
    m_Count = 0.0f;
    m_MemberNo = 0;
    m_ItemNo = nullptr;
    m_Position = math::Vec3::Zero();
    m_Scale = 0.0f;
    m_RotateZ = 0.0f;
    m_Velocity = math::Vec3::Zero();
    m_Target = math::Vec3::Zero();
    m_TargetUnit = -1;
    m_TargetPart = 0;
    m_Item.reset();
    m_Mobj.reset();
    m_UnitModel.reset();
    m_Force = false;
    m_Sound = snd::Handle();
}

/** Whether member `m` is free and waiting, as joy needs it. */
static inline bool IsJoyMember(const AudienceMember* m) {
    return (m->m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE && m->m_ItemOnIndex == -1 &&
           static_cast<u32>(m->m_Status) <= AUDIENCE_STATUS_WAIT_JUMP;
}

void AudienceWork::declareACBad(data::WEAPON* weapon) {
    s32 num = 0;
    s64 i = 0;
    AudienceMember* member = m_Members;
    while (i < AUDIENCE_MAX) {
        num += IsJoyMember(member);
        i++;
        member++;
    }
    if (num != 0) {
        joy(100, 0, 0, 0);
        if (data::GetDamageFunction(weapon->m_DamageFunction) == weapon::weaponGetPowerFromMarioHammerLv) {
            requestEvent(PHASE_EVENT_HAMMER_BROS_HAMMER, -1);
        }
    }
    m_BaseFlags |= BATTLE_AUDIENCEBASE_FLAG_ATTACK_AC_BAD;
}

// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) void AudienceWork::leaveBooing() {
    addTargetNum(m_BaseNum * -0.25f, 0.0f);
    soundBooing();
}

// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) void AudienceWork::leaveWithEvent() {
    addTargetNum(m_BaseNum * -0.099999994f, 0.0f);
    requestEvent(PHASE_EVENT_DAISAN_BRICKS, -1);
}

// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) void AudienceWork::enterFew() {
    addTargetNum(m_BaseNum * 0.02f, 0.0f);
}

s32 AudienceWork::detectPakkunEatTarget(s32 no) {
    s32 side = Irand(2);
    s32 column = no % AUDIENCE_COLUMNS;
    s32 left;
    s32 right;
    if (side != 0) {
        right = (static_cast<u32>(column + 1) >= AUDIENCE_COLUMNS || static_cast<u32>(no + 1) >= AUDIENCE_MAX)
                    ? -1
                    : getFreeMember(no + 1);
        left = (static_cast<u32>(column - 1) >= AUDIENCE_COLUMNS || static_cast<u32>(no - 1) >= AUDIENCE_MAX)
                   ? -1
                   : getFreeMember(no - 1);
        return right != -1 ? right : left;
    } else {
        left = (static_cast<u32>(column - 1) >= AUDIENCE_COLUMNS || static_cast<u32>(no - 1) >= AUDIENCE_MAX)
                   ? -1
                   : getFreeMember(no - 1);
        right = (static_cast<u32>(column + 1) >= AUDIENCE_COLUMNS || static_cast<u32>(no + 1) >= AUDIENCE_MAX)
                    ? -1
                    : getFreeMember(no + 1);
        return left != -1 ? left : right;
    }
}

void AudienceWork::joyEnding(s32 kind) {
    switch (kind) {
    case 0:
        joy(100, 0, 0, 0);
        break;
    case 1:
        joy(0, 100, 0, 1);
        break;
    case 2:
        joy(70, 30, 0, 2);
        break;
    case 3:
        switch (m_JoyEndingCount) {
        case 0:
            joy(50, 40, 10, 3);
            break;
        default:
            joy(50, 40, 10, 3);
            break;
        case 1:
            joy(40, 40, 20, 3);
            break;
        case 2:
            joy(30, 40, 30, 3);
            break;
        case 3:
            joy(20, 40, 40, 3);
            break;
        case 4:
            joy(10, 40, 50, 3);
            break;
        }
        m_JoyEndingCount = m_JoyEndingCount < 4 ? m_JoyEndingCount + 1 : 4;
        break;
    }
}

inline void AudienceWork::joyMember(s32 no, s32 raiseRate, s32 jumpRate, s32 jump2Rate, f32 time) {
    AudienceMember* member = &m_Members[no];
    if ((member->m_Flags & AUDIENCE_FLAG_FREE_MASK) != BATTLE_AUDIENCE_FLAG_ENABLE ||
        member->m_ItemOnIndex != -1 ||
        static_cast<u32>(member->m_Status) > AUDIENCE_STATUS_WAIT_JUMP) {
        return;
    }
    s32 rate;
    if (member->m_Kind == AUDIENCE_KIND_PAKKUN ||
        (rate = Irand(raiseRate + jumpRate + jump2Rate)) < raiseRate) {
        changeStatus(no, AUDIENCE_STATUS_JOY_RAISE_ARM);
        member->m_Params[0] = time;
        return;
    }
    if (rate < raiseRate + jumpRate) {
        changeStatus(no, AUDIENCE_STATUS_JOY_JUMP);
    } else if (rate < raiseRate + jumpRate + jump2Rate) {
        changeStatus(no, AUDIENCE_STATUS_JOY_JUMP2);
    }
}

void AudienceWork::joy(s32 raiseRate, s32 jumpRate, s32 jump2Rate, s32 kind) {
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        if (kind == 3) {
            joyMember(i, raiseRate, jumpRate, jump2Rate, 3.0f);
        } else {
            joyMember(i, raiseRate, jumpRate, jump2Rate, 2.0f);
        }
    }
}

/** The suffix of the audience's voices for each stage set (PouchData::batStageSet). */
// FAKE: `used` keeps the compiler from changing the table's form.
__attribute__((used)) static const char* const s_StageVoiceSuffix[] = {
    "_Gymnasium",
    "_SmallTheater",
    "_LargeTheater",
    "_OperaHouse",
};

/**
 * The name of one of the audience's voices: `name` with the suffix of the stage set, and
 * "_NoVoice" when 70% of the audience or more are Piranha Plants.
 */
static std::string MakeAudienceVoiceName(const char* name) {
    s64 stageSet = pouch::g_PouchData->batStageSet;
    std::string result(name);
    result += s_StageVoiceSuffix[stageSet];
    s32 num = 0;
    s32 pakkun = 0;
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        if (IsAudienceSeated(i)) {
            num++;
            if (GetAudienceMember(i)->m_Kind == AUDIENCE_KIND_PAKKUN) {
                pakkun++;
            }
        }
    }
    if (num > 0 && pakkun * 100 / num >= 70) {
        result += "_NoVoice";
    }
    return result;
}

/** The name of one of the audience's voices, made by MakeAudienceVoiceName. */
class AudienceVoiceName {
public:
    explicit AudienceVoiceName(const char* name);

    const char* c_str() const { return m_Name.c_str(); }

    std::string m_Name;
};

AudienceVoiceName::AudienceVoiceName(const char* name) : m_Name(MakeAudienceVoiceName(name)) {}

/** Plays the sound of the audience coming in, by how many members are seated. */
void AudienceWork::soundEnter() {
    AudienceSound* sound = m_Sound;
    s32 num = 0;
    s64 i = 0;
    AudienceMember* member = m_Members;
    while (i < AUDIENCE_MAX) {
        if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
            !(member->m_Status >= AUDIENCE_STATUS_ESCAPE && member->m_Status <= AUDIENCE_STATUS_DAMAGE_ESCAPE)) {
            num++;
        }
        i++;
        member++;
    }
    const char* name;
    if (num == 0) {
        return;
    } else if (num == 1) {
        name = "V_BTL_Audience_BattleStart_In1";
    } else if (num < 6) {
        name = "V_BTL_Audience_BattleStart_In2";
    } else if (num < 16) {
        name = "V_BTL_Audience_BattleStart_In3";
    } else if (num < 31) {
        name = "V_BTL_Audience_BattleStart_In4";
    } else if (num < 51) {
        name = "V_BTL_Audience_BattleStart_In5";
    } else if (num < 76) {
        name = "V_BTL_Audience_BattleStart_In6";
    } else if (num < 101) {
        name = "V_BTL_Audience_BattleStart_In7";
    } else if (num < 151) {
        name = "V_BTL_Audience_BattleStart_In8";
    } else if (num <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_BattleStart_In9";
    } else {
        return;
    }
    sound->m_Enter =
        snd::se::Play("audience_enter", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
}

/**
 * Whether `member` is in the audience and awake: a sleeping member counts from its second turn
 * of sleep.
 */
static inline bool IsAwakeMember(const AudienceMember* member) {
    return (member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
           (member->m_Status != AUDIENCE_STATUS_SLEEP || member->m_Seq >= 2);
}

/** The number of members in the audience that are awake. */
static inline s32 GetAwakeNum() {
    s32 num = 0;
    s64 i = 0;
    AudienceMember* member = g_BattleWork->m_Audience->m_Members;
    while (i < AUDIENCE_MAX) {
        if (IsAwakeMember(member)) {
            num++;
        }
        i++;
        member++;
    }
    return num;
}

/**
 * The step of the audience's voices for `num` members: 1 for one, up to 9 for 151 to 200, 0 for
 * none or more.
 */
static inline s32 GetVoiceStep(s32 num) {
    if (num == 0) {
        return 0;
    }
    if (num < 2) {
        return 1;
    }
    if (num < 6) {
        return 2;
    }
    if (num < 16) {
        return 3;
    }
    if (num < 31) {
        return 4;
    }
    if (num < 51) {
        return 5;
    }
    if (num < 76) {
        return 6;
    }
    if (num < 101) {
        return 7;
    }
    if (num < 151) {
        return 8;
    }
    if (num <= AUDIENCE_MAX) {
        return 9;
    }
    return 0;
}

/**
 * The number of the voices of each kind (AUDIENCE_KIND_*) out of a number, shared by the number of awake
 * members of each kind that are not entering. Luigi gets one voice at most.
 */
class AudienceVoiceNum {
public:
    explicit AudienceVoiceNum(s32 num);

    std::vector<s32> m_Num;
};

/** Whether `member` is in the audience, has finished entering and is awake. */
static inline bool IsVoiceMember(const AudienceMember* member) {
    return (member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
           member->m_Status != AUDIENCE_STATUS_ENTER && member->m_Status != AUDIENCE_STATUS_ENTER_SIDE &&
           (member->m_Status != AUDIENCE_STATUS_SLEEP || member->m_Seq >= 2);
}

/** The body of AudienceVoiceNum's constructor. */
static inline std::vector<s32> CalcVoiceNum(s32 num) {
    std::vector<s32> kindNum(AUDIENCE_KIND_NUM);
    std::vector<s32> voiceNum(AUDIENCE_KIND_NUM);
    for (s32 kind = 0; kind < AUDIENCE_KIND_NUM; kind++) {
        kindNum[kind] = 0;
        voiceNum[kind] = 0;
    }
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        AudienceMember* member = GetAudienceMember(i);
        if (IsVoiceMember(member)) {
            kindNum[static_cast<u32>(member->m_Kind)]++;
        }
    }
    s32 total = 0;
    for (s32 kind = 0; kind <= AUDIENCE_KIND_LUIGI; kind++) {
        total += kindNum[kind];
    }
    s32 rest = num;
    for (s32 kind = AUDIENCE_KIND_LUIGI; kind >= 0; kind--) {
        f32 rate = static_cast<f32>(kindNum[kind]) / total;
        s32 n = static_cast<s32>(rate * num);
        if (kind == AUDIENCE_KIND_LUIGI && rate > 0.0f) {
            n = 1;
        }
        voiceNum[kind] = n;
        rest -= n;
        if (rest <= 0) {
            return voiceNum;
        }
    }
    for (s32 i = 0; i < 1000; i++) {
        s32 kind = math::Randi(AUDIENCE_KIND_LUIGI);
        if (static_cast<f32>(kindNum[kind]) / total > 0.0f) {
            voiceNum[kind]++;
            rest--;
            if (rest <= 0) {
                break;
            }
        }
    }
    return voiceNum;
}

AudienceVoiceNum::AudienceVoiceNum(s32 num) : m_Num(CalcVoiceNum(num)) {}

/** Swaps two members of `seats` picked at random. */
static inline void SwapRandomSeats(std::vector<AudienceMember*>& seats) {
    s32 size = seats.size();
    if (size != 0) {
        s32 a = Irand(size);
        s32 b = Irand(size);
        AudienceMember* member = seats[a];
        seats[a] = seats[b];
        seats[b] = member;
    }
}

/**
 * Sorts the members in the front rows into `groups` by where they sit, `num` (AudienceVoiceNum) of each kind;
 * Luigi goes first in his group. With `noEscaping` the members that are escaping are not counted for the
 * middle seats.
 */
void SortVoiceMembers(std::vector<s32> num, std::vector<std::vector<AudienceMember*>>* groups, bool noEscaping) {
    s32 count = 0;
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        AudienceMember* member = GetAudienceMember(i);
        if (IsAwakeMember(member)) {
            if (!noEscaping) {
                count++;
            } else if (!(member->m_Status >= AUDIENCE_STATUS_ESCAPE &&
                         member->m_Status <= AUDIENCE_STATUS_DAMAGE_ESCAPE)) {
                count++;
            }
        }
    }
    std::vector<AudienceMember*> seats[AUDIENCE_VOICE_GROUP_NUM];
    s32 stageSet = pouch::g_PouchData->batStageSet;
    for (s32 no = 0; no < AUDIENCE_VOICE_ROW_NUM * AUDIENCE_COLUMNS; no++) {
        if (!IsAudienceSeated(no)) {
            continue;
        }
        AudienceMember* member = GetAudienceMember(no);
        if (member->m_Status == AUDIENCE_STATUS_ENTER || member->m_Status == AUDIENCE_STATUS_ENTER_SIDE) {
            continue;
        }
        if (member->m_Status == AUDIENCE_STATUS_SLEEP && member->m_Seq < 2) {
            continue;
        }
        f32 x = member->m_Position.get_x() * ui::g_DispScale;
        if (x < -20.0f) {
            if (stageSet >= 3) {
                seats[3].push_back(member);
            }
        } else if (x < -16.25f) {
            if (stageSet >= 2) {
                seats[7].push_back(member);
            }
        } else if (x < -10.5f) {
            if (stageSet >= 1) {
                seats[5].push_back(member);
            }
        } else if (x < -3.75f) {
            seats[1].push_back(member);
        } else if (x < 3.75f) {
            if (count < 15 || member->m_Kind == AUDIENCE_KIND_LUIGI) {
                seats[9].push_back(member);
            }
        } else if (x < 10.5f) {
            seats[2].push_back(member);
        } else if (x < 16.25f) {
            if (stageSet >= 1) {
                seats[6].push_back(member);
            }
        } else if (x < 20.0f) {
            if (stageSet >= 2) {
                seats[8].push_back(member);
            }
        } else {
            if (stageSet >= 3) {
                seats[4].push_back(member);
            }
        }
    }
    for (s32 g = 1; g < AUDIENCE_VOICE_GROUP_NUM; g++) {
        SwapRandomSeats(seats[g]);
    }
    for (s32 kind = 0; kind < AUDIENCE_KIND_LUIGI; kind++) {
        s32 rest = num[kind];
        while (rest > 0) {
            s32 prev = rest;
            for (s32 g = 1; g < AUDIENCE_VOICE_GROUP_NUM; g++) {
                s32 size = seats[g].size();
                if (size == 0) {
                    continue;
                }
                if ((*groups)[g].size() == 0) {
                    for (s32 j = 0; j < size; j++) {
                        AudienceMember* member = seats[g][j];
                        if (member->m_Kind == kind) {
                            (*groups)[g].push_back(member);
                            rest--;
                            break;
                        }
                    }
                }
                if (prev != rest) {
                    break;
                }
            }
            if (prev == rest) {
                for (s32 g = 1; g < AUDIENCE_VOICE_GROUP_NUM; g++) {
                    s32 size = seats[g].size();
                    if (size == 0) {
                        continue;
                    }
                    for (s32 j = 0; j < size; j++) {
                        AudienceMember* member = seats[g][j];
                        if (member->m_Kind == kind) {
                            (*groups)[g].push_back(member);
                            rest--;
                            break;
                        }
                    }
                    if (prev != rest) {
                        break;
                    }
                }
                if (prev == rest) {
                    rest--;
                }
            }
        }
    }
    if (num[AUDIENCE_KIND_LUIGI] != 0) {
        for (s32 g = 1; g < AUDIENCE_VOICE_GROUP_NUM; g++) {
            s32 size = seats[g].size();
            for (s32 j = 0; j < size; j++) {
                AudienceMember* luigi = seats[g][j];
                if (luigi->m_Kind == AUDIENCE_KIND_LUIGI) {
                    std::vector<AudienceMember*>& group = (*groups)[g];
                    if (group.size() == 0) {
                        group.push_back(luigi);
                    } else {
                        AudienceMember* first = group[0];
                        group[0] = luigi;
                        (*groups)[g].push_back(first);
                    }
                    return;
                }
            }
        }
    }
}

/** Stops `voice` if it is still playing. */
static inline void StopVoice(snd::VoiceHandle& voice, f32 fade) {
    if (voice.isValid()) {
        snd::se::Stop(voice, snd::Fade(fade));
    }
}

void StopCrisisVoices() {
    AudienceSound* sound = g_BattleWork->m_Audience->m_Sound;
    if (sound->m_Crisis) {
        for (s64 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
            std::vector<AudienceMember*>& group = sound->m_CrisisGroups[i];
            s32 num = group.size();
            for (s32 j = 0; j < num; j++) {
                AudienceMember* member = group[j];
                if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                    member->m_CrisisVoice.isValid()) {
                    StopVoice(member->m_CrisisVoice, 0.0f);
                }
            }
        }
    }
    snd::se::Stop(sound->m_ReactionVoice, snd::Fade(500.0f));
    snd::se::Stop(sound->m_SubVoice, snd::Fade(500.0f));
    snd::se::Stop(sound->m_Enter, snd::Fade(500.0f));
    sound->m_Crisis = false;
}

void StopEnterVoice() {
    snd::se::Stop(g_BattleWork->m_Audience->m_Sound->m_Enter, snd::Fade(500.0f));
}

void AudienceWork::soundBingoStop() {
    snd::se::Stop(g_BattleWork->m_Audience->m_Sound->m_BingoVoice, snd::Fade(500.0f));
    StopCrisisVoices();
}

/** How many seated members have a status from `low` to `high` (AUDIENCE_STATUS_*). */
s32 AudienceWork::countStatus(s32 low, s32 high) {
    s32 count = 0;
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        AudienceMember* member = &m_Members[i];
        if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
            static_cast<u32>(member->m_Status - low) <= static_cast<u32>(high - low)) {
            count++;
        }
    }
    return count;
}

/** `voice` with the suffix of the stage set. */
// FAKE: a function of its own, so that the stage set is read before the string is made.
static inline std::string StageVoice(const char* voice) {
    s64 stageSet = pouch::g_PouchData->batStageSet;
    std::string name(voice);
    name += s_StageVoiceSuffix[stageSet];
    return name;
}

/** Plays `voice` (one of the voices of `member`'s kind) for the stage set at the member. */
static inline snd::VoiceHandle PlayMemberVoice(const AudienceMember* member, const char* voice, f32 wait, f32 vol) {
    std::string name = StageVoice(voice);
    return snd::se::Play("", name.c_str(), member->m_SoundHandle, snd::Fade(0.0f), wait, vol);
}

// FAKE: a std::string that is freed without a test (a short one frees a null pointer): soundCrisis and
// soundGreatCheersEx need the simpler loop this gives; the other users of PlayMemberVoice need the library's
// own string.
struct StageVoiceName {
    union {
        std::string m_Name;
    };

    explicit StageVoiceName(const char* voice) : m_Name(voice) {}
    ~StageVoiceName() {
        u8* rep = reinterpret_cast<u8*>(&m_Name);
        char* pointer = *reinterpret_cast<char**>(rep + 0x10);
        ::operator delete((*rep & 1) != 0 ? pointer : nullptr);
    }
};

/** PlayMemberVoice through StageVoiceName (see there). */
static inline snd::VoiceHandle PlayMemberVoiceKept(const AudienceMember* member, const char* voice, f32 wait,
                                                   f32 vol) {
    s64 stageSet = pouch::g_PouchData->batStageSet;
    StageVoiceName name(voice);
    name.m_Name += s_StageVoiceSuffix[stageSet];
    return snd::se::Play("", name.m_Name.c_str(), member->m_SoundHandle, snd::Fade(0.0f), wait, vol);
}

snd::VoiceHandle AudienceWork::playVoice(AudienceMember* member, s32 type, f32 wait) {
    const char* voice = member->m_KindData->m_Voices[type];
    std::string name = StageVoice(voice);
    return snd::se::Play("", name.c_str(), member->m_SoundHandle, snd::Fade(0.0f), wait, 1.0f);
}

snd::VoiceHandle AudienceWork::playVoice(AudienceMember* member, const char* name, f32 wait) {
    std::string voice = StageVoice(name);
    return snd::se::Play("", voice.c_str(), member->m_SoundHandle, snd::Fade(0.0f), wait, 1.0f);
}

snd::VoiceHandle AudienceWork::playMemberVoice(s32 no, s32 type, f32 wait) {
    return playVoice(&m_Members[no], type, wait);
}

snd::VoiceHandle AudienceWork::playMemberVoice(s32 no, const char* name, f32 wait) {
    return playVoice(&m_Members[no], name, wait);
}

/** Plays the cheer for the number of members awake. */
void AudienceWork::soundCheer() {
    AudienceSound* sound = m_Sound;
    s32 num = GetAwakeNum();
    const char* name = nullptr;
    if (num == 1) {
        name = "V_BTL_Audience_Cheers1";
    } else if (num == 0) {
    } else if (num < 6) {
        name = "V_BTL_Audience_Cheers2";
    } else if (num < 16) {
        name = "V_BTL_Audience_Cheers3";
    } else if (num < 31) {
        name = "V_BTL_Audience_Cheers4";
    } else if (num < 51) {
        name = "V_BTL_Audience_Cheers5";
    } else if (num < 76) {
        name = "V_BTL_Audience_Cheers6";
    } else if (num < 101) {
        name = "V_BTL_Audience_Cheers7";
    } else if (num < 151) {
        name = "V_BTL_Audience_Cheers8";
    } else if (num <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Cheers9";
    }
    if (name != nullptr) {
        sound->m_ReactionVoice =
            snd::se::Play("audience_cheers", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 step - 1, false);
            no++;
            PlayMemberVoice(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_Cheers], wait, vol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

/** The number of members in the audience that have finished entering and are awake. */
static inline s32 GetVoiceMemberNum() {
    s32 num = 0;
    s64 i = 0;
    AudienceMember* member = g_BattleWork->m_Audience->m_Members;
    while (i < AUDIENCE_MAX) {
        if (IsVoiceMember(member)) {
            num++;
        }
        i++;
        member++;
    }
    return num;
}

/** The number of members whose own great cheers are still playing. */
static inline s32 GetGreatCheersNum() {
    s32 num = 0;
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        AudienceMember* member = GetAudienceMember(i);
        if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE) {
            if (member->m_GreatCheers.isValid()) {
                num++;
            }
        }
    }
    return num;
}

/** CalcVoiceNum for soundGreatCheers: no voices when `num` is not positive. */
std::vector<s32> CalcGreatCheersVoiceNum(s32 num) {
    std::vector<s32> kindNum(AUDIENCE_KIND_NUM);
    std::vector<s32> voiceNum(AUDIENCE_KIND_NUM);
    for (s32 kind = 0; kind < AUDIENCE_KIND_NUM; kind++) {
        kindNum[kind] = 0;
        voiceNum[kind] = 0;
    }
    if (!(num > 0)) {
        return kindNum;
    }
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        AudienceMember* member = GetAudienceMember(i);
        if (IsVoiceMember(member)) {
            kindNum[static_cast<u32>(member->m_Kind)]++;
        }
    }
    s32 total = 0;
    for (s32 kind = 0; kind <= AUDIENCE_KIND_LUIGI; kind++) {
        total += kindNum[kind];
    }
    s32 rest = num;
    for (s32 kind = AUDIENCE_KIND_LUIGI; kind >= 0; kind--) {
        f32 rate = static_cast<f32>(kindNum[kind]) / total;
        s32 n = static_cast<s32>(rate * num);
        if (kind == AUDIENCE_KIND_LUIGI && rate > 0.0f) {
            n = 1;
        }
        voiceNum[kind] = n;
        rest -= n;
        if (rest <= 0) {
            return voiceNum;
        }
    }
    for (s32 i = 0; i < 1000; i++) {
        s32 kind = math::Randi(AUDIENCE_KIND_LUIGI);
        if (static_cast<f32>(kindNum[kind]) / total > 0.0f) {
            voiceNum[kind]++;
            rest--;
            if (rest <= 0) {
                break;
            }
        }
    }
    return voiceNum;
}

/**
 * SortVoiceMembers for soundGreatCheers: empties `groups` first and counts every awake member
 * for the middle seats.
 */
static void SortGreatCheersMembers(std::vector<s32> num, std::vector<std::vector<AudienceMember*>>* groups) {
    // FAKE: makes the compiler read the groups again before it clears them. GetAwakeNum is written out so
    // that this comes after its read of g_BattleWork.
    BattleWork* work = g_BattleWork;
    FAKE_CLOBBER();
    s32 count = 0;
    s64 i = 0;
    AudienceMember* awake = work->m_Audience->m_Members;
    while (i < AUDIENCE_MAX) {
        if (IsAwakeMember(awake)) {
            count++;
        }
        i++;
        awake++;
    }
    for (s32 g = 0; g < AUDIENCE_VOICE_GROUP_NUM; g++) {
        (*groups)[g].clear();
    }
    std::vector<AudienceMember*> seats[AUDIENCE_VOICE_GROUP_NUM];
    s32 stageSet = pouch::g_PouchData->batStageSet;
    for (s32 no = 0; no < AUDIENCE_VOICE_ROW_NUM * AUDIENCE_COLUMNS; no++) {
        if (!IsAudienceSeated(no)) {
            continue;
        }
        AudienceMember* member = GetAudienceMember(no);
        if (member->m_Status == AUDIENCE_STATUS_ENTER || member->m_Status == AUDIENCE_STATUS_ENTER_SIDE) {
            continue;
        }
        if (member->m_Status == AUDIENCE_STATUS_SLEEP && member->m_Seq < 2) {
            continue;
        }
        f32 x = member->m_Position.get_x() * ui::g_DispScale;
        if (x < -20.0f) {
            if (stageSet >= 3) {
                seats[3].push_back(member);
            }
        } else if (x < -16.25f) {
            if (stageSet >= 2) {
                seats[7].push_back(member);
            }
        } else if (x < -10.5f) {
            if (stageSet >= 1) {
                seats[5].push_back(member);
            }
        } else if (x < -3.75f) {
            seats[1].push_back(member);
        } else if (x < 3.75f) {
            if (count < 15 || member->m_Kind == AUDIENCE_KIND_LUIGI) {
                seats[9].push_back(member);
            }
        } else if (x < 10.5f) {
            seats[2].push_back(member);
        } else if (x < 16.25f) {
            if (stageSet >= 1) {
                seats[6].push_back(member);
            }
        } else if (x < 20.0f) {
            if (stageSet >= 2) {
                seats[8].push_back(member);
            }
        } else {
            if (stageSet >= 3) {
                seats[4].push_back(member);
            }
        }
    }
    for (s32 g = 1; g < AUDIENCE_VOICE_GROUP_NUM; g++) {
        SwapRandomSeats(seats[g]);
    }
    for (s32 kind = 0; kind < AUDIENCE_KIND_LUIGI; kind++) {
        s32 rest = num[kind];
        while (rest > 0) {
            s32 prev = rest;
            for (s32 g = 1; g < AUDIENCE_VOICE_GROUP_NUM; g++) {
                s32 size = seats[g].size();
                if (size == 0) {
                    continue;
                }
                if ((*groups)[g].size() == 0) {
                    for (s32 j = 0; j < size; j++) {
                        AudienceMember* member = seats[g][j];
                        if (member->m_Kind == kind) {
                            (*groups)[g].push_back(member);
                            rest--;
                            break;
                        }
                    }
                }
                if (prev != rest) {
                    break;
                }
            }
            if (prev == rest) {
                for (s32 g = 1; g < AUDIENCE_VOICE_GROUP_NUM; g++) {
                    s32 size = seats[g].size();
                    if (size == 0) {
                        continue;
                    }
                    for (s32 j = 0; j < size; j++) {
                        AudienceMember* member = seats[g][j];
                        if (member->m_Kind == kind) {
                            (*groups)[g].push_back(member);
                            rest--;
                            break;
                        }
                    }
                    if (prev != rest) {
                        break;
                    }
                }
                if (prev == rest) {
                    rest--;
                }
            }
        }
    }
    if (num[AUDIENCE_KIND_LUIGI] != 0) {
        for (s32 g = 1; g < AUDIENCE_VOICE_GROUP_NUM; g++) {
            s32 size = seats[g].size();
            for (s32 j = 0; j < size; j++) {
                AudienceMember* luigi = seats[g][j];
                if (luigi->m_Kind == AUDIENCE_KIND_LUIGI) {
                    std::vector<AudienceMember*>& group = (*groups)[g];
                    if (group.size() == 0) {
                        group.push_back(luigi);
                    } else {
                        AudienceMember* first = group[0];
                        group[0] = luigi;
                        (*groups)[g].push_back(first);
                    }
                    return;
                }
            }
        }
    }
}

/**
 * Great cheers that add to the ones still playing: only as many members start cheering as the audience's
 * voice step leaves free.
 */
void AudienceWork::soundGreatCheers() {
    AudienceSound* sound = m_Sound;
    if (!sound->m_BurstVoice.isValid()) {
        s32 num = GetAwakeNum();
        const char* name = nullptr;
        if (num == 0) {
        } else if (num == 1) {
            name = "V_BTL_Audience_GreatCheers1";
        } else if (num < 6) {
            name = "V_BTL_Audience_GreatCheers2";
        } else if (num < 16) {
            name = "V_BTL_Audience_GreatCheers3";
        } else if (num < 31) {
            name = "V_BTL_Audience_GreatCheers4";
        } else if (num < 51) {
            name = "V_BTL_Audience_GreatCheers5";
        } else if (num < 76) {
            name = "V_BTL_Audience_GreatCheers6";
        } else if (num < 101) {
            name = "V_BTL_Audience_GreatCheers7";
        } else if (num < 151) {
            name = "V_BTL_Audience_GreatCheers8";
        } else if (num <= AUDIENCE_MAX) {
            name = "V_BTL_Audience_GreatCheers9";
        }
        if (name != nullptr) {
            sound->m_BurstVoice =
                snd::se::Play("audience_cheers", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
    }
    s32 playing = GetGreatCheersNum();
    s32 num = std::max(GetVoiceStep(GetVoiceMemberNum()) - playing, 0);
    std::vector<s32> voiceNum = CalcGreatCheersVoiceNum(num);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortGreatCheersMembers(voiceNum, &groups);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 num - 1, false);
            no++;
            snd::VoiceHandle voice =
                PlayMemberVoice(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_GreatCheers], wait, vol);
            member->m_GreatCheersStop = false;
            member->m_GreatCheers = voice;
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

/** Plays the great cheers anew, stopping the ones that play. */
void AudienceWork::soundGreatCheersEx() {
    AudienceSound* sound = m_Sound;
    if (sound->m_BurstVoice.isValid()) {
        snd::se::Stop(sound->m_BurstVoice, snd::Fade(0.0f));
        sound->m_BurstVoice.clear();
    }
    if (!sound->m_BurstVoice.isValid()) {
        s32 num = GetAwakeNum();
        const char* name = nullptr;
        if (num == 0) {
        } else if (num == 1) {
            name = "V_BTL_Audience_GreatCheers1";
        } else if (num < 6) {
            name = "V_BTL_Audience_GreatCheers2";
        } else if (num < 16) {
            name = "V_BTL_Audience_GreatCheers3";
        } else if (num < 31) {
            name = "V_BTL_Audience_GreatCheers4";
        } else if (num < 51) {
            name = "V_BTL_Audience_GreatCheers5";
        } else if (num < 76) {
            name = "V_BTL_Audience_GreatCheers6";
        } else if (num < 101) {
            name = "V_BTL_Audience_GreatCheers7";
        } else if (num < 151) {
            name = "V_BTL_Audience_GreatCheers8";
        } else if (num <= AUDIENCE_MAX) {
            name = "V_BTL_Audience_GreatCheers9";
        }
        if (name != nullptr) {
            sound->m_BurstVoice =
                snd::se::Play("audience_cheers", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 step - 1, false);
            no++;
            member->m_GreatCheers = PlayMemberVoiceKept(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_GreatCheers], wait, vol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

/** Plays the surprise, unless a burst of voices already plays. */
void AudienceWork::soundSurprise() {
    AudienceSound* sound = m_Sound;
    if (!sound->m_BurstVoice.isValid()) {
        s32 num = GetAwakeNum();
        const char* name = nullptr;
        if (num == 0) {
        } else if (num == 1) {
            name = "V_BTL_Audience_Surprise1";
        } else if (num < 6) {
            name = "V_BTL_Audience_Surprise2";
        } else if (num < 16) {
            name = "V_BTL_Audience_Surprise3";
        } else if (num < 31) {
            name = "V_BTL_Audience_Surprise4";
        } else if (num < 51) {
            name = "V_BTL_Audience_Surprise5";
        } else if (num < 76) {
            name = "V_BTL_Audience_Surprise6";
        } else if (num < 101) {
            name = "V_BTL_Audience_Surprise7";
        } else if (num < 151) {
            name = "V_BTL_Audience_Surprise8";
        } else if (num <= AUDIENCE_MAX) {
            name = "V_BTL_Audience_Surprise9";
        }
        if (name != nullptr) {
            sound->m_BurstVoice =
                snd::se::Play("audience_cheers", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 step - 1, false);
            no++;
            PlayMemberVoice(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_Surprise], wait, vol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

/** Starts the surprised voices of the audience in a crisis, a group of members at a time. */
void AudienceWork::soundCrisis() {
    AudienceSound* sound = m_Sound;
    sound->m_Crisis = true;
    sound->m_CrisisType = AUDIENCE_SOUND_TYPE_Surprise;
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 step - 1, false);
            no++;
            member->m_CrisisVoice = PlayMemberVoiceKept(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_Surprise], wait, vol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

/** Plays the booing for the number of members awake. */
void AudienceWork::soundBooing() {
    AudienceSound* sound = m_Sound;
    s32 num = GetAwakeNum();
    const char* name = nullptr;
    if (num == 1) {
        name = "V_BTL_Audience_Booing1";
    } else if (num == 0) {
    } else if (num < 6) {
        name = "V_BTL_Audience_Booing2";
    } else if (num < 16) {
        name = "V_BTL_Audience_Booing3";
    } else if (num < 31) {
        name = "V_BTL_Audience_Booing4";
    } else if (num < 51) {
        name = "V_BTL_Audience_Booing5";
    } else if (num < 76) {
        name = "V_BTL_Audience_Booing6";
    } else if (num < 101) {
        name = "V_BTL_Audience_Booing7";
    } else if (num < 151) {
        name = "V_BTL_Audience_Booing8";
    } else if (num <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Booing9";
    }
    if (name != nullptr) {
        sound->m_ReactionVoice =
            snd::se::Play("audience_booing", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 step - 1, false);
            no++;
            PlayMemberVoice(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_Booing], wait, vol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

/** Plays the screams of a fleeing audience. */
void AudienceWork::soundEscape() {
    AudienceSound* sound = m_Sound;
    s32 num = GetAwakeNum();
    const char* name = nullptr;
    if (num == 1) {
        name = "V_BTL_Audience_Escape1";
    } else if (num == 0) {
    } else if (num < 6) {
        name = "V_BTL_Audience_Escape2";
    } else if (num < 16) {
        name = "V_BTL_Audience_Escape3";
    } else if (num < 31) {
        name = "V_BTL_Audience_Escape4";
    } else if (num < 51) {
        name = "V_BTL_Audience_Escape5";
    } else if (num < 76) {
        name = "V_BTL_Audience_Escape6";
    } else if (num < 101) {
        name = "V_BTL_Audience_Escape7";
    } else if (num < 151) {
        name = "V_BTL_Audience_Escape8";
    } else if (num <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Escape9";
    }
    if (name != nullptr) {
        sound->m_ReactionVoice =
            snd::se::Play("audience_escape", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 step - 1, false);
            no++;
            PlayMemberVoice(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_Booing], wait, vol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

/** Plays the audience's special cheer for the number of members awake. */
void AudienceWork::soundSpecial() {
    AudienceSound* sound = m_Sound;
    s32 num = GetAwakeNum();
    const char* name = nullptr;
    if (num == 1) {
        name = "V_BTL_Audience_Special1";
    } else if (num == 0) {
    } else if (num < 6) {
        name = "V_BTL_Audience_Special2";
    } else if (num < 16) {
        name = "V_BTL_Audience_Special3";
    } else if (num < 31) {
        name = "V_BTL_Audience_Special4";
    } else if (num < 51) {
        name = "V_BTL_Audience_Special5";
    } else if (num < 76) {
        name = "V_BTL_Audience_Special6";
    } else if (num < 101) {
        name = "V_BTL_Audience_Special7";
    } else if (num < 151) {
        name = "V_BTL_Audience_Special8";
    } else if (num <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Special9";
    }
    if (name != nullptr) {
        sound->m_ReactionVoice =
            snd::se::Play("audience_cheers", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 vol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0, no,
                                 step - 1, false);
            no++;
            PlayMemberVoice(member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_Special], wait, vol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
}

/** Stops the crisis voices and the voices of the audience's reactions. */
static inline void StopReactionVoices(f32 fade) {
    AudienceSound* sound = g_BattleWork->m_Audience->m_Sound;
    if (sound->m_Crisis) {
        for (s64 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
            std::vector<AudienceMember*>& group = sound->m_CrisisGroups[i];
            s32 num = group.size();
            for (s32 j = 0; j < num; j++) {
                AudienceMember* member = group[j];
                if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                    member->m_CrisisVoice.isValid()) {
                    StopVoice(member->m_CrisisVoice, fade);
                }
            }
        }
    }
    snd::se::Stop(sound->m_ReactionVoice, snd::Fade(fade));
    snd::se::Stop(sound->m_SubVoice, snd::Fade(500.0f));
    snd::se::Stop(sound->m_Enter, snd::Fade(fade));
    sound->m_Crisis = false;
}

/** Stops the noise loop and the reaction voices with a fade of `fade`. */
void AudienceWork::soundNoizeStop(f32 fade) {
    AudienceSound* sound = m_Sound;
    sound->m_Noize = false;
    sound->m_NoizeCount = 0;
    if (sound->m_NoizeVoice.isValid()) {
        snd::se::Stop(sound->m_NoizeVoice, snd::Fade(fade));
    }
    StopReactionVoices(fade);
}

void AudienceWork::soundBingoIn(f32 num) {
    AudienceSound* sound = m_Sound;
    if (sound->m_BingoVoice.isValid()) {
        snd::se::Stop(sound->m_BingoVoice, snd::Fade(500.0f));
    }
    s32 n = static_cast<s32>(num);
    s32 stageSet = pouch::g_PouchData->batStageSet;
    if (stageSet == 0) {
        if (n > 50) {
            n = 50;
        }
    } else if (stageSet == 1) {
        if (n > 100) {
            n = 100;
        }
    } else if (stageSet == 2) {
        if (n > 150) {
            n = 150;
        }
    } else if (stageSet == 3) {
        if (n > AUDIENCE_MAX) {
            n = AUDIENCE_MAX;
        }
    }
    const char* name;
    if (n == 0) {
        return;
    } else if (n == 1) {
        name = "V_BTL_Audience_Bingo_In1";
    } else if (n < 6) {
        name = "V_BTL_Audience_Bingo_In2";
    } else if (n < 16) {
        name = "V_BTL_Audience_Bingo_In3";
    } else if (n < 31) {
        name = "V_BTL_Audience_Bingo_In4";
    } else if (n < 51) {
        name = "V_BTL_Audience_Bingo_In5";
    } else if (n < 76) {
        name = "V_BTL_Audience_Bingo_In6";
    } else if (n < 101) {
        name = "V_BTL_Audience_Bingo_In7";
    } else if (n < 151) {
        name = "V_BTL_Audience_Bingo_In8";
    } else if (n <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Bingo_In9";
    } else {
        return;
    }
    sound->m_BingoVoice =
        snd::se::Play("audience_bingo_in", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
}

void AudienceWork::soundBingoOut(f32 num, bool onlyPuni) {
    AudienceSound* sound = m_Sound;
    if (sound->m_Crisis) {
        StopCrisisVoices();
    }
    s32 n = static_cast<s32>(num);
    const char* name;
    if (n == 0) {
        goto members;
    } else if (n == 1) {
        name = "V_BTL_Audience_Bingo_Out1";
    } else if (n < 6) {
        name = "V_BTL_Audience_Bingo_Out2";
    } else if (n < 16) {
        name = "V_BTL_Audience_Bingo_Out3";
    } else if (n < 31) {
        name = "V_BTL_Audience_Bingo_Out4";
    } else if (n < 51) {
        name = "V_BTL_Audience_Bingo_Out5";
    } else if (n < 76) {
        name = "V_BTL_Audience_Bingo_Out6";
    } else if (n < 101) {
        name = "V_BTL_Audience_Bingo_Out7";
    } else if (n < 151) {
        name = "V_BTL_Audience_Bingo_Out8";
    } else if (n <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Bingo_Out9";
    } else {
        goto members;
    }
    sound->m_SubVoice =
        snd::se::Play("audience_bingo_out", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
members:
    if (GetAwakeNum() < 1) {
        if (sound->m_NoizeVoice.isValid()) {
            sound->m_NoizeVoice.Get<snd::Voice>()->Stop(snd::Fade(500), false);
            sound->m_NoizeName = nullptr;
        }
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        sound->m_CrisisGroups[i] = groups[i];
    }
    sound->m_Crisis = true;
    sound->m_CrisisType = AUDIENCE_SOUND_TYPE_Bingo_Out;
    f32 wait = 0.0f;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = sound->m_CrisisGroups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = sound->m_CrisisGroups[i][j];
            if (!onlyPuni || member->m_Kind == AUDIENCE_KIND_PUNI) {
                member->m_CrisisVoice = playVoice(member, sound->m_CrisisType, wait);
                wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE_LONG")->value.f;
            }
        }
    }
}

void AudienceWork::soundFeverStop() {
    AudienceSound* sound = g_BattleWork->m_Audience->m_Sound;
    snd::se::Stop(sound->m_FeverVoice, snd::Fade(500.0f));
    // FAKE: Invalidate and not clear(), which writes the handle's fields in another order.
    sound->m_FeverVoice.Invalidate();
    snd::slot::SetVolume("SE_Voice_Audience_Fever", 1.0f, 500.0f);
}

void AudienceWork::soundFever(bool keepVolume) {
    AudienceSound* sound = m_Sound;
    f32 vol;
    if (!keepVolume) {
        vol = 1.0f;
    } else {
        vol = snd::slot::GetVolume("SE_Voice_Audience_Fever");
    }
    if (sound->m_FeverVoice.isValid()) {
        soundFeverStop();
    }
    if (sound->m_ReactionVoice.isValid()) {
        if (strcmp(sound->m_ReactionVoice.Get<snd::Voice>()->GetName(), "audience_bingo") != 0) {
            AudienceSound* noize = m_Sound;
            noize->m_Noize = false;
            noize->m_NoizeCount = 0;
            if (noize->m_NoizeVoice.isValid()) {
                snd::se::SetVolumeEx(noize->m_NoizeVoice, 0.0f, snd::SND_FADE_NORMAL);
            }
            StopCrisisVoices();
        }
    }
    if (!sound->m_FeverVoice.isValid()) {
        s32 num = GetAwakeNum();
        const char* name = nullptr;
        if (num == 0) {
        } else if (num == 1) {
            name = "V_BTL_Audience_Fever1";
        } else if (num < 6) {
            name = "V_BTL_Audience_Fever2";
        } else if (num < 16) {
            name = "V_BTL_Audience_Fever3";
        } else if (num < 31) {
            name = "V_BTL_Audience_Fever4";
        } else if (num < 51) {
            name = "V_BTL_Audience_Fever5";
        } else if (num < 76) {
            name = "V_BTL_Audience_Fever6";
        } else if (num < 101) {
            name = "V_BTL_Audience_Fever7";
        } else if (num < 151) {
            name = "V_BTL_Audience_Fever8";
        } else if (num <= AUDIENCE_MAX) {
            name = "V_BTL_Audience_Fever9";
        }
        if (name != nullptr) {
            if (vol == 1.0f) {
                sound->m_FeverVoice =
                    snd::se::Play("audience_fever", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
            } else {
                sound->m_FeverVoice =
                    snd::se::Play("audience_fever", AudienceVoiceName(name).c_str(), snd::Fade(5000.0f), 0.0f, 1.0f);
            }
            sound->m_FeverName = name;
        }
    }
    s32 step = GetVoiceStep(GetAwakeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, false);
    f32 wait = 0.0f;
    s32 no = 0;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        s32 memberNum = groups[i].size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = groups[i][j];
            f32 voiceVol = IntplValue(1.0f, snd::data::GetDefineData("SND_AUDIENCE_VOICE_COMP_VOL")->value.f, 0,
                                      no, step - 1, false);
            no++;
            member->m_GreatCheers = PlayMemberVoice(
                member, member->m_KindData->m_Voices[AUDIENCE_SOUND_TYPE_GreatCheers], wait, voiceVol);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_AUDIENCE_VOICE")->value.f;
        }
    }
    if (vol == 1.0f) {
        snd::slot::SetVolume("SE_Voice_Audience_Fever", 1.0f, 100.0f);
        sound->m_FeverFullVolume = true;
    } else {
        snd::slot::SetVolume("SE_Voice_Audience_Fever", 0.3f, std::max((vol - 0.3f) * 2000.0f, 0.0f));
        sound->m_FeverFullVolume = false;
    }
}

/** Restarts the fever loop with the voice that matches the number of awake members. */
static inline void RefreshFeverVoice(AudienceSound* fever) {
    if (!fever->m_FeverVoice.isValid()) {
        return;
    }
    s32 num = GetAwakeNum();
    const char* name;
    if (num == 0) {
        return;
    } else if (num == 1) {
        name = "V_BTL_Audience_Fever1";
    } else if (num < 6) {
        name = "V_BTL_Audience_Fever2";
    } else if (num < 16) {
        name = "V_BTL_Audience_Fever3";
    } else if (num < 31) {
        name = "V_BTL_Audience_Fever4";
    } else if (num < 51) {
        name = "V_BTL_Audience_Fever5";
    } else if (num < 76) {
        name = "V_BTL_Audience_Fever6";
    } else if (num < 101) {
        name = "V_BTL_Audience_Fever7";
    } else if (num < 151) {
        name = "V_BTL_Audience_Fever8";
    } else if (num <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Fever9";
    } else {
        return;
    }
    if (fever->m_FeverName != nullptr && strcmp(fever->m_FeverName, name) == 0) {
        return;
    }
    if (fever->m_FeverVoice.isValid()) {
        fever->m_FeverVoice.Get<snd::Voice>()->Stop(snd::Fade(500), false);
    }
    fever->m_FeverVoice =
        snd::se::Play("audience_fever", AudienceVoiceName(name).c_str(), snd::Fade(500.0f), 0.0f, 1.0f);
    fever->m_FeverName = name;
}

void AudienceWork::refreshVoiceLoops() {
    AudienceSound* sound = m_Sound;
    if (sound->m_FeverVoice.isValid()) {
        RefreshFeverVoice(m_Sound);
        return;
    }
    f32 vol;
    if (sound->m_NoizeVoice.isValid()) {
        vol = sound->m_NoizeVoice.Get<snd::Voice>()->GetVolumeEx();
    } else {
        vol = 1.0f;
    }
    s32 num = GetAwakeNum();
    const char* name = nullptr;
    if (num == 0) {
    } else if (num == 1) {
        name = "V_BTL_Audience_Noisy1_lp";
    } else if (num < 6) {
        name = "V_BTL_Audience_Noisy2_lp";
    } else if (num < 16) {
        name = "V_BTL_Audience_Noisy3_lp";
    } else if (num < 31) {
        name = "V_BTL_Audience_Noisy4_lp";
    } else if (num < 51) {
        name = "V_BTL_Audience_Noisy5_lp";
    } else if (num < 76) {
        name = "V_BTL_Audience_Noisy6_lp";
    } else if (num < 101) {
        name = "V_BTL_Audience_Noisy7_lp";
    } else if (num < 151) {
        name = "V_BTL_Audience_Noisy8_lp";
    } else if (num <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Noisy9_lp";
    }
    if (name != nullptr) {
        if (sound->m_NoizeName == nullptr || strcmp(sound->m_NoizeName, name) != 0) {
            if (sound->m_NoizeVoice.isValid()) {
                sound->m_NoizeVoice.Get<snd::Voice>()->Stop(snd::Fade(500), false);
            }
            sound->m_NoizeVoice =
                snd::se::Play("audience_booing", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
            sound->m_NoizeName = name;
        }
    } else if (sound->m_NoizeVoice.isValid()) {
        sound->m_NoizeVoice.Get<snd::Voice>()->Stop(snd::Fade(500), false);
        sound->m_NoizeName = nullptr;
    }
    sound->m_Noize = false;
    sound->m_NoizeVolume = 0.5f;
    if (sound->m_NoizeVoice.isValid()) {
        snd::se::SetVolume(sound->m_NoizeVoice, sound->m_NoizeVolume, snd::Fade(0.0f));
        snd::se::SetVolumeEx(sound->m_NoizeVoice, vol, 500.0f);
    }
}

// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) void AudienceWork::stepTargetNum(f32 num) {
    if (num == 0.0f) {
        return;
    }
    f32 step = 0.0f;
    do {
        if (num > 0.0f) {
            step = std::fmin(num, 1.0f);
            num -= step;
            if (num < 0.0f) {
                num = 0.0f;
            }
        }
        if (num < 0.0f) {
            step = std::fmax(num, -1.0f);
            num -= step;
            if (num > 0.0f) {
                num = 0.0f;
            }
        }
        if (step > 0.0f && getOverRate() > 0) {
            m_TargetNum += step / (getOverRate() + 1.0f);
        } else if (step < 0.0f && getOverRate() < 0) {
            m_TargetNum -= step / (getOverRate() - 1.0f);
        } else {
            m_TargetNum += step;
        }
    } while (num != 0.0f);
}

/** Whether `member` is in the audience and takes part: neither leaving, asleep nor in its shell. */
static inline bool IsPPMember(const AudienceMember* member) {
    return (member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
           !(member->m_Status >= AUDIENCE_STATUS_ESCAPE && member->m_Status <= AUDIENCE_STATUS_SLEEP) &&
           member->m_Status != AUDIENCE_STATUS_SHELL;
}

/** The rate GetParamData keeps under `name`. */
static inline f32 GetParamRate(const char* name) {
    return data::GetParamData(name, 0)->m_Value;
}

void AudienceWork::inviteApInfoReport(AudienceApInfoReport* report) {
    m_LastApInfoReport = *report;
    BattleWork* wp = g_BattleWork;
    unit::BTLUNIT* mario = wp->getMario();
    unit::BTLUNIT* party = wp->getParty();
    // The weight of the audience: the root of each kind's star power weight times its members.
    f32 weight = 0.0f;
    for (s32 kind = 0; kind < AUDIENCE_KIND_NUM; kind++) {
        s32 num = 0;
        const AudienceMember* member = m_Members;
        // Kept (possibly original): the loop stays rolled, as in the original.
#pragma clang loop unroll(disable)
        for (s64 no = 0; no < AUDIENCE_MAX; no++, member++) {
            if (IsPPMember(member) && member->m_Kind == kind) {
                num++;
            }
        }
        weight += num * g_AudienceKindParams[kind].m_SpWeight;
    }
    f32 root = std::sqrt(weight);
    f32 ac = report->m_AcSuccessRate;
    f32 acrobat = report->m_AcrobatRate;
    f32 rate = 0.0f;
    if (ac > 0.0f && acrobat > 0.0f) {
        rate += GetParamRate("AP_RATE_AC_ACROBAT_SUCCESS");
    } else {
        if (ac > 0.0f) {
            rate += GetParamRate("AP_RATE_AC_SUCCESS");
        }
        if (acrobat > 0.0f) {
            rate += GetParamRate("AP_RATE_ACROBAT_SUCCESS");
        }
    }
    const char* marioName = "AP_RATE_MARIO_NORMAL";
    if (mario->m_StatusFlags & unit::STATUSFLAG_PINCH) {
        marioName = "AP_RATE_MARIO_PINCH";
    }
    if (mario->m_StatusFlags & unit::STATUSFLAG_DANGER) {
        marioName = "AP_RATE_MARIO_DANGER";
    }
    f32 marioRate = GetParamRate(marioName);
    f32 partyRate = 1.0f;
    if (party != nullptr) {
        const char* partyName = "AP_RATE_PARTY_NORMAL";
        if (party->m_StatusFlags & unit::STATUSFLAG_PINCH) {
            partyName = "AP_RATE_PARTY_PINCH";
        }
        if (party->m_StatusFlags & unit::STATUSFLAG_DANGER) {
            partyName = "AP_RATE_PARTY_DANGER";
        }
        partyRate = GetParamRate(partyName);
    }
    f32 pp = root * (ac + acrobat) * rate * marioRate * partyRate;
    if (g_BreakSlotWork.m_BreakTurn >= 1) {
        pp *= g_BreakSlotWork.m_BreakRate;
    }
    m_UpDownPP += static_cast<s32>(pp);
    if (math::Randi(99) < report->m_BingoRate) {
        BattleBreakSlot_PointInc();
    }
}

/** Whether member `m` is in the audience and seated (not entering, leaving or hit away). */
static inline bool IsSeatedMember(const AudienceMember* m) {
    return (m->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_YAKUTATAZU |
                          BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) == BATTLE_AUDIENCE_FLAG_ENABLE &&
           static_cast<u32>(m->m_Status - AUDIENCE_STATUS_ENTER) > AUDIENCE_STATUS_DAMAGE_ESCAPE - AUDIENCE_STATUS_ENTER;
}

void AudienceWork::init() {
    ui::UIAudience* ui = g_BattleWork->m_UIManager->getUI<ui::UIAudience>();
    BattleSetData* setData = g_BattleWork->m_FieldBattleInfo->m_SetData;
    clear();
    initSound();
    SetupAudienceKindParams(strcmp(setData->m_Group->m_Id, "jon_100_02_off_1") == 0);
    settingAudience();
    decideThrowItem();
    for (s32 i = 0; i < AUDIENCE_TURN_EVENT_NUM; i++) {
        m_TurnEventRates[i] = 0;
    }
    m_RightNum = 0;
    m_LeftNum = 0;
    m_Num = 0;
    // The members seated in the right half of each row, then the left.
    for (s32 row = 0; row < AUDIENCE_ROW_NUM; row++) {
        for (s32 column = AUDIENCE_COLUMNS / 2; column < AUDIENCE_COLUMNS; column++) {
            if (IsSeatedMember(&m_Members[row * AUDIENCE_COLUMNS + column])) {
                m_RightNum++;
            }
        }
    }
    for (s32 row = 0; row < AUDIENCE_ROW_NUM; row++) {
        for (s32 column = 0; column < AUDIENCE_COLUMNS / 2; column++) {
            if (IsSeatedMember(&m_Members[row * AUDIENCE_COLUMNS + column])) {
                m_LeftNum++;
            }
        }
    }
    m_Num = m_RightNum + m_LeftNum;
    ui->m_ShownNum = m_Num;
    m_LevelUpFever = false;
    if (m_BaseFlags & AUDIENCE_BASE_FLAG_LECTURE_MASK) {
        return;
    }
    // Seat or send away members towards the target count, the ones leaving not counted.
    // As a MIN(MAX(n, 0), m_Max) macro expands: the lower clamp is written in both arms.
    s32 target = std::max(static_cast<s32>(m_TargetNum + m_TargetExtraNum), 0) > m_Max
                     ? m_Max
                     : std::max(static_cast<s32>(m_TargetNum + m_TargetExtraNum), 0);
    s32 num = 0;
    s64 no = 0;
    const AudienceMember* member = m_Members;
    while (no < AUDIENCE_MAX) {
        if ((member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_YAKUTATAZU |
                                BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) == BATTLE_AUDIENCE_FLAG_ENABLE &&
            static_cast<u32>(member->m_Status - AUDIENCE_STATUS_ESCAPE) > AUDIENCE_STATUS_DAMAGE_ESCAPE - AUDIENCE_STATUS_ESCAPE) {
            num++;
        }
        no++;
        member++;
    }
    addNum(target - num);
}

AudienceSound::~AudienceSound() = default;

void AudienceWork::end() {
    for (s32 no = 0; no < AUDIENCE_MAX + AUDIENCE_GUEST_MAX; no++) {
        resetMember(no);
    }
    as::g_Manager->stopScript(g_AudienceScript.getAs<res::ResScript>()->getScript(), true);
    if (m_Sound != nullptr) {
        delete m_Sound;
        m_Sound = nullptr;
    }
    if (m_FuseSound.isValid()) {
        snd::se::Stop(m_FuseSound, snd::Fade(0.0f));
    }
    // The audience the battle ends with stays for the next one.
    pouch::PouchData* pouch = pouch::g_PouchData;
    if (pouch->starStones != 0) {
        if (m_TargetNum < 0.0f) {
            m_TargetNum = 0.0f;
        }
        if (m_TargetNum > m_Max) {
            m_TargetNum = m_Max;
        }
        pouch->audienceCount = m_TargetNum;
    }
}

as::ContextHandle AudienceWork::runMemberEvent(s32 no, bool back, const char* name, const char* func) {
    AudienceMember* member = &m_Members[no];
    if (member->m_Event.get() != nullptr) {
        as::g_Manager->stopContext(member->m_Event, true);
        member->m_Event.reset();
    }
    res::ResScript* script = g_AudienceScript.getAs<res::ResScript>();
    as::ScriptHandle module = script->getScript();
    auto format = [](const char* fmt, auto... args) -> std::string {
        char text[0x100];
        sprintf(text, fmt, args...);
        return std::string(text);
    };
    if (as::g_Manager->findFunction(module, format("void %s(int no, int front)", func).c_str()) != nullptr) {
        member->m_Event = as::g_Manager->createNamedContext(format("aud_%d_%s", no, name).c_str(), script->getScript(),
                                                            format("void %s(int no, int front)", func).c_str(), 0,
                                                            0x80, as::CONTEXT_MAIN_THREAD);  // 0x80: AS_RUNCTRL_BATTLE
        if (member->m_Event.get() != nullptr) {
            member->m_Event.get()->m_ScriptContext->SetArgDWord(0, no);
            as::Context* context = member->m_Event.get();
            s32 front = back;
            context->m_ScriptContext->SetArgDWord(1, front);
        }
    }
    return as::ContextHandle(member->m_Event.get());
}

void AudienceWork::requestTurnEvents() {
    // Mario's unit.
    unit::BTLUNIT* mario = nullptr;
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && unit->m_KindId == UNITKIND_MARIO && unit->m_Belong == 0) {
            mario = unit;
            break;
        }
    }
    if (m_BaseFlags & (BATTLE_AUDIENCEBASE_FLAG_SAC_LECTURE | BATTLE_AUDIENCEBASE_FLAG_AUDIENCE_LECTURE)) {
        return;
    }
    const BattleSetGroup* group = g_BattleWork->m_FieldBattleInfo->m_SetData->m_Group;
    const BattleSetUnit* units = group->m_Units;
    if (!pouch::g_Switch->getGswf("GSWF_BTL_LECTURE_AUDIENCE_THROW")) {
        return;
    }
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_TURN_RESET) {
        m_BaseFlags |= AUDIENCE_BASE_FLAG_TURN_RESET;
        return;
    }
    // Each kind's event grows likelier every turn.
    m_TurnEventRates[PHASE_EVENT_KINOPIO_ITEM] += static_cast<s32>(sac::GetParam("TURN_EVENT_ADD_RATE"));
    m_TurnEventRates[PHASE_EVENT_NOKONOKO_SHELL] += static_cast<s32>(sac::GetParam("TURN_EVENT_ADD_RATE_NOKONOKO"));
    m_TurnEventRates[PHASE_EVENT_HONENOKO_BONE] += static_cast<s32>(sac::GetParam("TURN_EVENT_ADD_RATE"));
    m_TurnEventRates[PHASE_EVENT_PUNI_ENTER] += static_cast<s32>(sac::GetParam("TURN_EVENT_ADD_RATE"));
    m_TurnEventRates[PHASE_EVENT_TERESA_TRANSFORM] += static_cast<s32>(sac::GetParam("TURN_EVENT_ADD_RATE_TERESA"));
    m_TurnEventRates[PHASE_EVENT_DAISAN_BRICKS] += static_cast<s32>(sac::GetParam("TURN_EVENT_ADD_RATE"));
    m_TurnEventRates[PHASE_EVENT_DAISAN_ITEM] += static_cast<s32>(sac::GetParam("TURN_EVENT_ADD_RATE"));
    m_TurnEventRates[PHASE_EVENT_HAMMER_BROS_HAMMER] += static_cast<s32>(sac::GetParam("TURN_EVENT_ADD_RATE"));
    m_TurnEventRates[PHASE_EVENT_HEIHO_ITEM] += static_cast<s32>(sac::GetParam("TURN_EVENT_ADD_RATE"));
    if (g_BattleWork->m_StageWork->m_Flags & STAGE_FLAG_IRON_FRAME_OFF) {
        m_TurnEventRates[PHASE_EVENT_HEIHO_INTRUDE] += static_cast<s32>(sac::GetParam("TURN_EVENT_ADD_RATE_HEIHO"));
    }
    m_TurnEventRates[PHASE_EVENT_PANSY_SING] += static_cast<s32>(sac::GetParam("TURN_EVENT_ADD_RATE_PANSY"));
    m_TurnEventRates[PHASE_EVENT_BOMB_IGNITE] += static_cast<s32>(sac::GetParam("TURN_EVENT_ADD_RATE_BOM"));
    m_TurnEventRates[PHASE_EVENT_PAKKUN_EAT] += static_cast<s32>(sac::GetParam("TURN_EVENT_ADD_RATE_PACKUN"));
    m_TurnEventRates[PHASE_EVENT_LUIGI_ITEM] += static_cast<s32>(sac::GetParam("TURN_EVENT_ADD_RATE_LUIGI"));
    for (s32 i = 0; i < AUDIENCE_TURN_EVENT_NUM; i++) {
        if (m_TurnEventRates[i] > 100) {
            m_TurnEventRates[i] = 100;
        }
    }
    // The enemies' levels, doubled, over Mario's level give the turn the audience starts to
    // leave on, MIN_LIMIT_TURN at the soonest.
    s32 levels = 0;
    const BattleSetUnit* unit = units;
    s32 sum = 0;
    for (s32 i = 0; i < group->m_UnitNum; i++, unit++) {
        const data::UNITFIXDATA* fix = data::g_UnitFixDataTable.Get(unit->m_Kind);
        sum += data::g_UnitDataTable.Get(fix->m_BasicParam)->m_Level;
        levels = sum * 2;
    }
    u32 rank = mario->m_Rank;
    s32 minTurn = static_cast<s32>(sac::GetParam("MIN_LIMIT_TURN"));
    s32 limit = static_cast<u32>(levels) / rank;
    if (limit < minTurn) {
        limit = minTurn;
    }
    if (g_BattleWork->m_Turn >= limit) {
        addTargetNum(m_BaseNum * -0.049999997f, 0.0f);
    }
    if (g_BattleWork->m_Turn == limit) {
        requestEvent(PHASE_EVENT_DAISAN_ITEM, -1);
        // FAKE: makes the compiler read the turn again after the request.
        FAKE_BARRIER();
    }
    if (g_BattleWork->m_Turn >= limit) {
        requestEvent(PHASE_EVENT_NOKONOKO_SHELL, m_TurnEventRates[PHASE_EVENT_NOKONOKO_SHELL]);
    }
    requestEvent(PHASE_EVENT_TERESA_TRANSFORM, m_TurnEventRates[PHASE_EVENT_TERESA_TRANSFORM]);
    if (g_BattleWork->m_StageWork->m_Flags & STAGE_FLAG_IRON_FRAME_OFF) {
        requestEvent(PHASE_EVENT_HEIHO_INTRUDE, m_TurnEventRates[PHASE_EVENT_HEIHO_INTRUDE]);
    }
    requestEvent(PHASE_EVENT_PANSY_SING, m_TurnEventRates[PHASE_EVENT_PANSY_SING]);
    requestEvent(PHASE_EVENT_BOMB_IGNITE, m_TurnEventRates[PHASE_EVENT_BOMB_IGNITE]);
    requestEvent(PHASE_EVENT_PAKKUN_EAT, m_TurnEventRates[PHASE_EVENT_PAKKUN_EAT]);
    requestEvent(PHASE_EVENT_LUIGI_ITEM, m_TurnEventRates[PHASE_EVENT_LUIGI_ITEM]);
    if (m_BaseFlags & (BATTLE_AUDIENCEBASE_FLAG_SAC_LECTURE | BATTLE_AUDIENCEBASE_FLAG_AUDIENCE_LECTURE)) {
        return;
    }
    // The members come and go towards the target count.
    s32 target = std::max(static_cast<s32>(m_TargetNum + m_TargetExtraNum), 0);
    if (target > m_Max) {
        target = m_Max;
    }
    s32 num = 0;
    s64 i = 0;
    const AudienceMember* member = m_Members;
    while (i < AUDIENCE_MAX) {
        if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
            !(member->m_Status >= AUDIENCE_STATUS_ESCAPE && member->m_Status <= AUDIENCE_STATUS_DAMAGE_ESCAPE)) {
            num++;
        }
        i++;
        member++;
    }
    addNum(target - num);
}

void AudienceWork::caseAppeal(unit::BTLUNIT* unit) {
    if (getPPAudienceNumHalf(10) + getPPAudienceNumHalf(0) > 0) {
        s32 changeFlag = static_cast<s32>(sac::GetParam("AP_POINT_CALCULATE_APPEAL_CHANGE_FLAG"));
        f32 point = sac::GetParam("AP_POINT_CALCULATE_APPEAL_POINT");
        f32 first;
        f32 second;
        if (changeFlag >= 1) {
            // By the weight of their kinds.
            f32 weight = 0.0f;
            s64 i = 0;
            const AudienceMember* member = m_Members;
            while (i < AUDIENCE_MAX) {
                if (IsPPMember(member)) {
                    weight += g_AudienceKindParams[member->m_Kind].m_SpWeight;
                }
                i++;
                member++;
            }
            first = sac::GetParam("AP_BASE_POINT_APPEAL");
            second = weight / point;
        } else {
            // By the number of members taking part.
            second = sac::GetParam("AP_BASE_POINT_APPEAL");
            first = (getPPAudienceNumHalf(10) + getPPAudienceNumHalf(0)) / point;
        }
        s32 pp = static_cast<s32>(first) + static_cast<s32>(second);
        m_UpDownPP += pp + unit->m_BadgeSuperAppeal * 25;
        joy(100, 0, 0, 0);
        soundCheer();
    }
    addTargetNum(m_BaseNum * 0.049999997f, 0.0f);
}

void AudienceWork::initSound() {
    AudienceSound* sound = m_Sound;
    if (sound == nullptr) {
        sound = new AudienceSound();
        m_Sound = sound;
    }
    sound->m_WorkState = 0;
    sound->m_Work[0] = 0;
    sound->m_ReactionVoice.clear();
    sound->m_BurstVoice.clear();
    sound->m_FeverVoice.clear();
    sound->m_BingoVoice.clear();
    sound->m_SubVoice.clear();
    sound->m_Enter.clear();
    sound->m_Crisis = false;
    sound->m_CrisisType = 0;
    sound->m_NoizeVoice.clear();
    sound->m_NoizeName = "";
    for (s32 i = 0; i < 7; i++) {
        sound->m_CrisisGroups[i].clear();
    }
    sound->m_Noize = false;
    sound->m_FeverFullVolume = false;
    sound->m_Work[3] = 0;
    sound->m_Work[4] = 0;
    sound->m_CrisisGroups[7].clear();
    sound->m_CrisisGroups[8].clear();
    // FAKE: keep the compiler from merging the stores of m_Work, and the ones below in their place.
    FAKE_VALUE(sound);
    FAKE_VALUE(sound);
    FAKE_VALUE(sound);
    sound->m_CrisisGroups[9].clear();
    sound->m_Work[1] = 0;
    sound->m_Work[2] = 0;
    sound->m_NoizeTime = 0.0f;
    sound->m_NoizeCount = 0.0f;
    sound->m_NoizeFrom = 0.0f;
    sound->m_NoizeTo = 0.0f;
    sound->m_FeverName = "";
    sound->m_NoizeVolume = 1.0f;
    sound->m_EffectLevel = 1.0f;
}

s32 AudienceWork::getPPAudienceNumHalf(s32 offset) {
    s32 num = 0;
    for (u32 row = 0; row < AUDIENCE_ROW_NUM; row++) {
        for (u32 column = 0; column < AUDIENCE_COLUMNS / 2; column++) {
            s32 no = offset + row * AUDIENCE_COLUMNS + column;
            if (IsPPMember(&m_Members[no])) {
                num++;
            }
        }
    }
    return num;
}

void AudienceWork::decideThrowItem() {
    s32 rate0 = sac::GetParam("THROW_ITEM_0_THROW_RATE");
    s32 rate1 = sac::GetParam("THROW_ITEM_1_THROW_RATE");
    s32 rate2 = sac::GetParam("THROW_ITEM_2_THROW_RATE");
    s32 rate3 = sac::GetParam("THROW_ITEM_3_THROW_RATE");
    std::uniform_int_distribution<s32> dist(0, 99);
    s32 roll = dist(math::g_RandomEngine);
    if (roll < rate0) {
        m_ItemThrowMax = 0;
    } else if (roll < rate0 + rate1) {
        m_ItemThrowMax = 1;
    } else if (roll < rate0 + rate1 + rate2) {
        m_ItemThrowMax = 2;
    } else if (roll < rate0 + rate1 + rate2 + rate3) {
        m_ItemThrowMax = 3;
    }
    m_ItemThrowCount = 0;
    m_PresentHitCount = 0;
}

/** Whether member `no` of `work` is in the audience and not the second seat of a large member. */
static inline bool IsSetupMemberSeated(const AudienceWork* work, s32 no) {
    return (work->m_Members[no].m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) ==
           BATTLE_AUDIENCE_FLAG_ENABLE;
}

void AudienceWork::setupMember(s32 no, s32 kind, s32 status) {
    AudienceMember* member = &m_Members[no];
    StageData* stage = g_BattleWork->m_StageData;
    const AudienceKindParam* param = &g_AudienceKindParams[kind];
    member->m_ItemOnIndex = -1;
    member->m_Seq = 0;
    member->m_Count = 0.0f;
    member->m_Status = status;
    member->m_Kind = kind;
    member->m_ModelName = param->m_Model;
    member->m_Anims = param->m_Anims;
    member->m_KindData = param->m_KindData;
    member->m_AnimeWork[3] = 0.0f;
    member->m_PolyAnimCount = 0.0f;
    member->m_AddColor = {0, 0, 0, 255};
    // The seat: the rows step back by 30, the seats of a row by a tenth, odd seats by 5.
    f32 y = stage->m_AudienceAreaHeight;
    f32 z = 110.0f + (no / AUDIENCE_COLUMNS) * 30.0f + (no % AUDIENCE_COLUMNS) * 0.1f + (no % 2) * 5.0f;
    member->m_Position.set_y(y);
    member->m_Position.set_z(z);
    member->m_HomePosition.set_y(y);
    member->m_HomePosition.set_z(z);
    if (kind == AUDIENCE_KIND_PAKKUN) {
        member->m_HomePosition.set_z(z + 0.2f);
        member->m_Position.set_z(z + 0.2f);
    }
    if (status == AUDIENCE_STATUS_ENTER || status == AUDIENCE_STATUS_ENTER_SIDE) {
        member->m_Position.set_y(-2000.0f);
    }
    member->m_Move = math::Vec3(0.0f, 0.0f, 0.0f);
    member->m_Rotate = math::Vec3(0.0f, 0.0f, 0.0f);
    member->m_RotateOffset = math::Vec3(0.0f, 0.0f, 0.0f);
    member->m_SubMove = math::Vec3(0.0f, 0.0f, 0.0f);
    member->m_Front = math::Vec3(0.0f, 0.0f, -1.0f);
    member->m_Skew = math::Vec3(0.0f, 0.0f, 0.0f);
    member->m_Dir = 270.0f;
    member->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    member->m_Stretch = math::Vec3(1.0f, 1.0f, 1.0f);
    // The front rows' middle seats can throw items, and so can the black Shy Guys.
    if ((no >= 4 && no < 16) || (no >= 24 && no < 36) || (no >= 44 && no < 56)) {
        member->m_Flags |= BATTLE_AUDIENCE_FLAG_ITEMTHROW;
    }
    if (kind >= AUDIENCE_KIND_BLACK_HEIHO_PLAYER && kind <= AUDIENCE_KIND_BLACK_HEIHO_ENEMY2) {
        member->m_Flags |= BATTLE_AUDIENCE_FLAG_ITEMTHROW;
    }
    // The kind's model, loaded once.
    if (member->m_ModelName != nullptr && member->m_Model.get() == nullptr) {
        member->m_SceneIndex = 5;
        res::PushCategory(res::RES_CATEGORY_BATTLE);
        char path[0x80];
        sprintf(path, "contents:/%s.bfres", member->m_ModelName);
        member->m_ModelRes = res::g_ResManager->load<res::ResModel>(path);
        res::g_ResManager->popCategory();
        member->m_Scene = *reinterpret_cast<gfx::SceneObj* const*>(
            reinterpret_cast<const u8*>(g_Wld->m_GfxObj) + 0x20 +
            static_cast<u64>(static_cast<u32>(member->m_SceneIndex)) * 0x20);
    }
    member->m_SoundHandle = snd::GetActorHandle(nullptr, -1);
    if (snd::Actor* actor = member->m_SoundHandle.Get<snd::Actor>()) {
        actor->SetPos(member->m_Position.get_x() * ui::g_DispScale, member->m_Position.get_y() * ui::g_DispScale,
                      member->m_Position.get_z() * ui::g_DispScale);
    }
    if (IsSetupMemberSeated(this, no)) {
        const char* anim = member->m_Anims[AUDIENCE_POSE_WAIT_BACK];
        if (anim != nullptr) {
            if (base::Model* model = member->m_Model.get()) {
                s32& anime = member->m_Anime;
                model->changeAnime(anim, 0, 0);
                anime = AUDIENCE_POSE_WAIT_BACK;
            }
        }
        member->m_AnimeWork[3] = 0.0f;
        member->m_Timer = 0.0f;
        // A loop, not three stores: three stores merge with the one above into a 16-byte clear.
        for (s32 i = 0; i < 3; i++) {
            member->m_AnimeWork[i] = 0.0f;
        }
    }
}

/** Whether `member` is in the audience, awake and not leaving. */
static inline bool IsNoizeMember(const AudienceMember* member) {
    return IsAwakeMember(member) &&
           !(member->m_Status >= AUDIENCE_STATUS_ESCAPE && member->m_Status <= AUDIENCE_STATUS_DAMAGE_ESCAPE);
}

/** The number of members in the audience that are awake and not leaving. */
static inline s32 GetNoizeNum() {
    s32 num = 0;
    AudienceMember* member = g_BattleWork->m_Audience->m_Members;
    for (s64 i = 0; i < AUDIENCE_MAX; i++, member++) {
        if (IsAwakeMember(member)) {
            num += !(member->m_Status >= AUDIENCE_STATUS_ESCAPE && member->m_Status <= AUDIENCE_STATUS_DAMAGE_ESCAPE);
        }
    }
    return num;
}

void AudienceWork::soundNoize() {
    AudienceSound* sound = m_Sound;
    if (sound->m_FeverVoice.isValid()) {
        return;
    }
    // The noise loop for the number of members.
    s32 num = GetNoizeNum();
    const char* name = nullptr;
    if (num == 0) {
    } else if (num == 1) {
        name = "V_BTL_Audience_Noisy1_lp";
    } else if (num < 6) {
        name = "V_BTL_Audience_Noisy2_lp";
    } else if (num < 16) {
        name = "V_BTL_Audience_Noisy3_lp";
    } else if (num < 31) {
        name = "V_BTL_Audience_Noisy4_lp";
    } else if (num < 51) {
        name = "V_BTL_Audience_Noisy5_lp";
    } else if (num < 76) {
        name = "V_BTL_Audience_Noisy6_lp";
    } else if (num < 101) {
        name = "V_BTL_Audience_Noisy7_lp";
    } else if (num < 151) {
        name = "V_BTL_Audience_Noisy8_lp";
    } else if (num <= AUDIENCE_MAX) {
        name = "V_BTL_Audience_Noisy9_lp";
    }
    if (name != nullptr) {
        if (sound->m_NoizeName == nullptr || strcmp(sound->m_NoizeName, name) != 0) {
            if (sound->m_NoizeVoice.isValid()) {
                sound->m_NoizeVoice.Get<snd::Voice>()->Stop(snd::Fade(500), false);
            }
            sound->m_NoizeVoice =
                snd::se::Play("audience_booing", AudienceVoiceName(name).c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
            sound->m_NoizeName = name;
        }
    } else if (sound->m_NoizeVoice.isValid()) {
        sound->m_NoizeVoice.Get<snd::Voice>()->Stop(snd::Fade(500), false);
        sound->m_NoizeName = nullptr;
    }
    // The members' own noise, front rows first.
    s32 step = GetVoiceStep(GetNoizeNum());
    AudienceVoiceNum voiceNum(step);
    std::vector<std::vector<AudienceMember*>> groups(AUDIENCE_VOICE_GROUP_NUM);
    SortVoiceMembers(voiceNum.m_Num, &groups, true);
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        sound->m_CrisisGroups[i] = groups[i];
    }
    sound->m_Crisis = true;
    sound->m_CrisisType = AUDIENCE_SOUND_TYPE_Noisy;
    f32 wait = 0.0f;
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        std::vector<AudienceMember*>& group = sound->m_CrisisGroups[i];
        s32 memberNum = group.size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = group[j];
            member->m_CrisisVoice = playVoice(member, sound->m_CrisisType, wait);
            wait += snd::data::GetDefineData("SND_WAIT_BATTLE_NOISY")->value.f;
        }
    }
    sound->m_Noize = false;
    sound->m_NoizeVolume = 0.5f;
    if (sound->m_NoizeVoice.isValid()) {
        snd::se::SetVolume(sound->m_NoizeVoice, sound->m_NoizeVolume, snd::Fade(0.0f));
        snd::se::SetVolumeEx(sound->m_NoizeVoice, 1.0f, 500.0f);
    }
    for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
        std::vector<AudienceMember*>& group = sound->m_CrisisGroups[i];
        s32 memberNum = group.size();
        for (s32 j = 0; j < memberNum; j++) {
            AudienceMember* member = group[j];
            if (member->m_CrisisVoice.isValid()) {
                snd::se::SetVolume(member->m_CrisisVoice, sound->m_NoizeVolume, snd::Fade(0.0f));
            }
        }
    }
}

/**
 * The audience's sound each frame: fades the noise loop, changes it with the number of members, and keeps the
 * crisis voices going.
 */
void AudienceWork::mainSound() {
    AudienceSound* sound = m_Sound;
    s32 num = GetNoizeNum();
    // The noise loop's volume fades over m_NoizeCount.
    if (sound->m_NoizeCount > 0.0f) {
        sound->m_NoizeTime += pouch::g_PouchData->fieldTimeStep;
        sound->m_NoizeVolume =
            intplGetValue(0, sound->m_NoizeFrom, sound->m_NoizeTo, sound->m_NoizeTime, sound->m_NoizeCount);
        if (sound->m_NoizeTime >= sound->m_NoizeCount) {
            sound->m_NoizeCount = 0.0f;
        }
    }
    // The members' crisis voices stop once nobody is left and start again for those who came.
    if (sound->m_Crisis) {
        if (num == 0) {
            for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
                std::vector<AudienceMember*>& group = sound->m_CrisisGroups[i];
                s32 memberNum = group.size();
                for (s32 j = 0; j < memberNum; j++) {
                    AudienceMember* member = group[j];
                    if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE) {
                        // FAKE: StopVoice written out, so that the fade is a variable of its own.
                        if (member->m_CrisisVoice.isValid()) {
                            snd::se::Stop(member->m_CrisisVoice, snd::Fade(0.0f));
                        }
                    }
                }
            }
        } else {
            for (s32 i = 1; i < AUDIENCE_VOICE_GROUP_NUM; i++) {
                std::vector<AudienceMember*>& group = sound->m_CrisisGroups[i];
                s32 memberNum = group.size();
                for (s32 j = 0; j < memberNum; j++) {
                    AudienceMember* member = group[j];
                    if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) != BATTLE_AUDIENCE_FLAG_ENABLE) {
                        continue;
                    }
                    if (!member->m_CrisisVoice.isValid()) {
                        member->m_CrisisVoice = playVoice(member, sound->m_CrisisType, 0.0f);
                    }
                    if (member->m_CrisisVoice.isValid()) {
                        snd::se::SetVolume(member->m_CrisisVoice, sound->m_NoizeVolume, snd::Fade(0.0f));
                    }
                }
            }
        }
    }
    if (sound->m_NoizeVoice.isValid()) {
        snd::se::SetVolume(sound->m_NoizeVoice, sound->m_NoizeVolume, snd::Fade(0.0f));
        if (num != 0) {
            sound->m_NoizeVoice.Get<snd::Voice>()->SetVolumeExEx(1.0f, 500.0f);
        } else {
            sound->m_NoizeVoice.Get<snd::Voice>()->SetVolumeExEx(0.0f, 500.0f);
        }
    }
    // The entering voice stops once no member is on the screen.

    if (sound->m_SubVoice.isValid()) {
        s32 onScreen = 0;
        s64 no = 0;
        AudienceMember* member = m_Members;
        while (no < AUDIENCE_MAX) {
            if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE) {
                math::Vec3 screen;
                math::Vec3 world = m_Members[no].m_Position * ui::g_DispScale;
                screen = math::Vec3(0.0f, 0.0f, 0.0f);
                math::Vec3 pos(0.0f, 0.0f, 0.0f);
                if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
                    pos._v = nn::util::neon::VectorSetLanes(screen.get_x() * 1920.0f * 0.5f,
                                                            screen.get_y() * 1080.0f * 0.5f, 0.0f);
                }
                onScreen += -960.0f < pos.get_x() && pos.get_x() < 960.0f;
            }
            no++;
            member++;
        }
        if (onScreen == 0) {
            sound->m_SubVoice.Get<snd::Voice>()->Stop(snd::Fade(500), false);
            sound->m_SubVoice.clear();
        }
    }
    // The effect level follows how full the stage is.
    s32 audienceNum = m_Num;
    f32 rate;
    switch (static_cast<u16>(pouch::g_PouchData->batStageSet)) {
    case STAGE_SET_GYMNASIUM:
        rate = audienceNum / 50.0f;
        break;
    case STAGE_SET_SMALL_THEATER:
        rate = audienceNum / 100.0f;
        break;
    case STAGE_SET_LARGE_THEATER:
        rate = audienceNum / 150.0f;
        break;
    case STAGE_SET_OPERA_HOUSE:
        rate = audienceNum / 200.0f;
        break;
    default:
        rate = 0.0f;
        break;
    }
    rate = intplGetValue(0, 1.0f, 0.0f, rate, 1.0f);
    if (sound->m_EffectLevel != rate) {
        sound->m_EffectLevel = rate;
        snd::effect::SetParam(0, 0, rate, 0.0f);
    }
}

/**
 * The seats around the one a falling object of kind BTLFALLOBJECT_KIND_METEORITE hits, as (column, row)
 * steps: a diamond that reaches three seats each way.
 */
static const s32 s_FallObjectDiamond[24][2] = {
    {0, 3},
    {-1, 2},
    {0, 2},
    {1, 2},
    {-2, 1},
    {-1, 1},
    {0, 1},
    {1, 1},
    {2, 1},
    {-3, 0},
    {-2, 0},
    {-1, 0},
    {1, 0},
    {2, 0},
    {3, 0},
    {-2, -1},
    {-1, -1},
    {0, -1},
    {1, -1},
    {2, -1},
    {-1, -2},
    {0, -2},
    {1, -2},
    {0, -3},
};

/**
 * Whether the member at seat `no` can run away from a falling object: the audience allows bad
 * events and the member is seated, free and in a status it can leave.
 */
static inline bool CanEscapeFall(const AudienceWork* audience, s32 no) {
    if (static_cast<u32>(no) >= AUDIENCE_MAX) {
        return false;
    }
    const AudienceMember* member = &audience->m_Members[no];
    if (audience->m_BaseFlags & BATTLE_AUDIENCEBASE_FLAG_NO_BAD_EVENT) {
        return false;
    }
    if ((member->m_Flags & (AUDIENCE_FLAG_FREE_MASK | BATTLE_AUDIENCE_FLAG_NO_ESCAPE)) != BATTLE_AUDIENCE_FLAG_ENABLE) {
        return false;
    }
    switch (member->m_Status) {
    case AUDIENCE_STATUS_ESCAPE:
    case AUDIENCE_STATUS_ESCAPE_SIDE:
    case AUDIENCE_STATUS_DAMAGE_ESCAPE:
    case AUDIENCE_STATUS_SLEEP:
    case AUDIENCE_STATUS_TRANS_EVT:
    case AUDIENCE_STATUS_INTRUDE:
    case AUDIENCE_STATUS_SHELL:
    case AUDIENCE_STATUS_IGNITE:
    case AUDIENCE_STATUS_OUT_STAGE:
    case AUDIENCE_STATUS_NO_GRAVITY:
    case AUDIENCE_STATUS_AUDBALL:
        return false;
    default:
        return true;
    }
}

/** The member at seat `no` is hit by the falling object, unless it is busy or intruding. */
static inline void HitByFall(AudienceWork* audience, s32 no) {
    const AudienceMember* member = &audience->m_Members[no];
    if ((member->m_Flags & AUDIENCE_FLAG_FREE_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
        member->m_Status != AUDIENCE_STATUS_INTRUDE) {
        audience->changeStatus(no, AUDIENCE_STATUS_DAMAGE);
    }
}

void AudienceWork::fallObject(s32 no, s32 type) {
    s32 escaped = 0;
    switch (type) {
    case stage::BTLFALLOBJECT_KIND_TARAI:
    case stage::BTLFALLOBJECT_KIND_BUCKET:
    case stage::BTLFALLOBJECT_KIND_BIG_CATERPILLAR:
    case stage::BTLFALLOBJECT_KIND_FORK:
    case stage::BTLFALLOBJECT_KIND_WATER:
    case stage::BTLFALLOBJECT_KIND_SPOTLIGHT: {
        // The eight seats around the one hit run away.
        HitByFall(this, no);
        s32 column = no % AUDIENCE_COLUMNS;
        static const s32 AROUND[8][2] = {
            {-1, -1},
            {0, -1},
            {1, -1},
            {-1, 0},
            {1, 0},
            {-1, 1},
            {0, 1},
            {1, 1},
        };
        for (s32 i = 0; i < 8; i++) {
            s32 step = AROUND[i][0];
            s32 row = AROUND[i][1];
            if (static_cast<u32>(column + step) >= AUDIENCE_COLUMNS) {
                continue;
            }
            s32 seat = no + row * AUDIENCE_COLUMNS + step;
            if (CanEscapeFall(this, seat)) {
                changeStatus(seat, AUDIENCE_STATUS_ESCAPE_SIDE);
                escaped++;
                m_TargetNum -= 1.0f;
            }
        }
        break;
    }
    case stage::BTLFALLOBJECT_KIND_METEORITE:
        // A diamond around the seat runs away.
        HitByFall(this, no);
        for (s32 i = 0; i < 24; i++) {
            if (static_cast<u32>(s_FallObjectDiamond[i][0] + no % AUDIENCE_COLUMNS) >= AUDIENCE_COLUMNS) {
                continue;
            }
            s32 seat = no + s_FallObjectDiamond[i][0] - s_FallObjectDiamond[i][1] * AUDIENCE_COLUMNS;
            if (CanEscapeFall(this, seat)) {
                changeStatus(seat, AUDIENCE_STATUS_ESCAPE_SIDE);
                escaped++;
                m_TargetNum -= 1.0f;
            }
        }
        break;
    case stage::BTLFALLOBJECT_KIND_STATUE:
        // Everybody runs away.
        HitByFall(this, no);
        for (s32 i = 0; i < AUDIENCE_MAX; i++) {
            if (CanEscapeFall(this, i)) {
                changeStatus(i, AUDIENCE_STATUS_ESCAPE_SIDE);
                escaped++;
                m_TargetNum -= 1.0f;
            }
        }
        // The one hit is tested again and counts as well.
        [[fallthrough]];
    default:
        // A small caterpillar or a coin: only the member hit.
        HitByFall(this, no);
        escaped++;
        m_TargetNum -= 1.0f;
        break;
    }
    // The Punies run away from any falling object.
    s32 punies = 0;
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        if (CanEscapeFall(this, i) && m_Members[i].m_Kind == AUDIENCE_KIND_PUNI) {
            changeStatus(i, AUDIENCE_STATUS_ESCAPE_SIDE);
            punies++;
            m_TargetExtraNum -= 1.0f;
        }
    }
    if (punies > 0) {
        m_BaseFlags |= BATTLE_AUDIENCEBASE_FLAG_PUNI_ALL_ESCAPE_TRG;
    }
    soundBingoOut(-(punies > escaped ? punies : escaped), punies > escaped);
}

/**
 * The base audience count for each of Mario's levels (after GameCube TTYD's BattleAudienceSettingAudience).
 */
static const f32 s_LevelBaseNum[65] = {
    8.0f,
    11.0f,
    14.0f,
    17.0f,
    20.0f,
    23.0f,
    26.0f,
    29.0f,
    32.0f,
    35.0f,
    38.0f,
    41.0f,
    44.0f,
    47.0f,
    50.0f,
    53.0f,
    56.0f,
    59.0f,
    62.0f,
    65.0f,
    68.0f,
    71.0f,
    74.0f,
    77.0f,
    80.0f,
    83.0f,
    86.0f,
    89.0f,
    92.0f,
    95.0f,
    98.0f,
    101.0f,
    104.0f,
    107.0f,
    110.0f,
    113.0f,
    116.0f,
    119.0f,
    122.0f,
    125.0f,
    128.0f,
    131.0f,
    134.0f,
    137.0f,
    140.0f,
    143.0f,
    146.0f,
    149.0f,
    152.0f,
    155.0f,
    158.0f,
    161.0f,
    164.0f,
    167.0f,
    170.0f,
    173.0f,
    176.0f,
    179.0f,
    182.0f,
    185.0f,
    188.0f,
    191.0f,
    194.0f,
    197.0f,
    200.0f,
};

/** Looks up the first ParamData entry named `name` directly from g_ParamDataRes. */
static inline f32 FindBattleParamValue(const char* name) {
    const data::ParamData* param = static_cast<const data::ParamData*>(
        data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum");
    while (param->m_Name == nullptr || std::strcmp(param->m_Name, name) != 0) {
        param++;
    }
    return param->m_Value;
}

/** Seats a non-large guest member at bench slot `no` around `baseX`. */
static inline void SetupGuestBenchMember(AudienceWork* work, s32 no, AudienceMember* member, s32 kind, f32 baseX) {
    if (!g_AudienceKindParams[kind].m_Large &&
        !(member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED))) {
        work->resetMember(no);
        member->clear();
        member->m_Flags = BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_DRAW;
        f32 x = baseX + (Irand(9) - 4);
        member->m_Position.set_x(x);
        member->m_HomePosition.set_x(x);
        work->setupMember(no, kind, AUDIENCE_STATUS_OUT_STAGE);
    }
}

void AudienceWork::settingAudience() {
    s32 order[AUDIENCE_ENTRY_KIND_NUM] = {};
    s32 kindRates[AUDIENCE_ENTRY_KIND_NUM] = {};
    s32 kindCounts[AUDIENCE_KIND_NUM] = {};
    FieldBattleInfo* battleInfo = g_BattleWork->m_FieldBattleInfo;
    BattleSetData* setData = battleInfo->m_SetData;
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 seats[AUDIENCE_MAX] = {};
    s32 stageSet = pouch->batStageSet;
    s32 firstAttack = battleInfo->m_FirstAttack;
    // FAKE: a volatile read, so that the set data is read again here.
    BattleSetData* set = *reinterpret_cast<BattleSetData* volatile*>(&battleInfo->m_SetData);
    // The stage holds 50 more members for each stage set, none before the first crystal star.
    switch (stageSet) {
    case STAGE_SET_GYMNASIUM:
        m_Max = 50;
        break;
    case STAGE_SET_SMALL_THEATER:
        m_Max = 100;
        break;
    case STAGE_SET_LARGE_THEATER:
        m_Max = 150;
        break;
    case STAGE_SET_OPERA_HOUSE:
        m_Max = 200;
        break;
    }
    if (pouch->starStones == 0) {
        m_Max = 0;
    }
    s32 level = pouch->level < 0x42 ? pouch->level - 1 : 0x40;
    m_BaseNum = s_LevelBaseNum[level];
    // The pouch's count, moved towards the level's base count by up to 13% of the way, or away from it by up
    // to 5%.
    f32 num = pouch->audienceCount;
    f32 diff = num - m_BaseNum;
    s32 roll1 = Irand(10);
    s32 roll2 = Irand(10);
    m_TargetNum = num + diff * (roll1 + roll2 - 13) * 0.01f;
    switch (setData->m_AudienceMode) {
    case data::AUDIENCE_SETTING_NORMAL:
    case 1:  // not a mode the game names
        m_TargetExtraNum = 0.0f;
        break;
    case 4:  // not a mode the game names
        m_TargetExtraNum = m_TargetNum * 0.5f;
        break;
    case data::AUDIENCE_SETTING_STAGE2_BOSS:
    case data::AUDIENCE_SETTING_FULL:
    case data::AUDIENCE_SETTING_BOSS:
    case data::AUDIENCE_SETTING_VARIETY_FULL:
    case data::AUDIENCE_SETTING_VARIETY_FULL_NO_HEAVY_BOMB:
    case data::AUDIENCE_SETTING_VARIETY_FULL_NO_HEAVY_BOMB_TERESA_PANSY:
        m_TargetExtraNum = m_Max - m_TargetNum;
        break;
    }

    bool allowLuigi = false;
    switch (setData->m_AudienceMode) {
    case data::AUDIENCE_SETTING_STAGE2_BOSS:
        for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
            kindRates[i] = (i == AUDIENCE_KIND_DAISAN || i == AUDIENCE_KIND_PUNI) ? 1 : 0;
        }
        break;
    case data::AUDIENCE_SETTING_BOSS:
        for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
            kindRates[i] = (i == AUDIENCE_KIND_DAISAN) ? 1 : 0;
        }
        break;
    case data::AUDIENCE_SETTING_VARIETY_FULL:
        for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
            kindRates[i] = (g_AudienceKindParams[i].m_Flags & AUDIENCE_KIND_FLAG_LARGE) ? 2 : 1;
        }
        allowLuigi = true;
        break;
    case data::AUDIENCE_SETTING_VARIETY_FULL_NO_HEAVY_BOMB:
        for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
            kindRates[i] = 1;
        }
        kindRates[AUDIENCE_KIND_HEAVY_BOMB] = 0;
        allowLuigi = true;
        break;
    case data::AUDIENCE_SETTING_VARIETY_FULL_NO_HEAVY_BOMB_TERESA_PANSY:
        for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
            bool excluded = i == AUDIENCE_KIND_TERESA;
            excluded |= i == AUDIENCE_KIND_PANSY;
            excluded |= i == AUDIENCE_KIND_HEAVY_BOMB;
            kindRates[i] = excluded ? 0 : 1;
        }
        allowLuigi = true;
        break;
    default: {
        if (std::strcmp(set->m_Group->m_Id, "jon_100_02_off_1") == 0) {
            for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
                kindRates[i] = setData->m_AudienceKindNum[i];
            }
        } else {
            s32 sum = static_cast<s32>(FindBattleParamValue("AUDIENCE_KIND_NUM_SELECT_RATE1"));
            f32 r1 = data::GetParamData("AUDIENCE_KIND_NUM_SELECT_RATE1", 1)->m_Value;
            f32 r2 = data::GetParamData("AUDIENCE_KIND_NUM_SELECT_RATE1", 2)->m_Value;
            f32 r3 = data::GetParamData("AUDIENCE_KIND_NUM_SELECT_RATE1", 3)->m_Value;
            f32 r4 = data::GetParamData("AUDIENCE_KIND_NUM_SELECT_RATE1", 4)->m_Value;
            f32 r5 = data::GetParamData("AUDIENCE_KIND_NUM_SELECT_RATE1", 5)->m_Value;
            f32 r6 = data::GetParamData("AUDIENCE_KIND_NUM_SELECT_RATE1", 6)->m_Value;
            f32 r7 = data::GetParamData("AUDIENCE_KIND_NUM_SELECT_RATE1", 7)->m_Value;
            f32 r8 = data::GetParamData("AUDIENCE_KIND_NUM_SELECT_RATE1", 8)->m_Value;
            f32 r9 = data::GetParamData("AUDIENCE_KIND_NUM_SELECT_RATE1", 9)->m_Value;
            f32 r10 = data::GetParamData("AUDIENCE_KIND_NUM_SELECT_RATE1", 10)->m_Value;
            // How many different kinds come, by the chances above.
            s32 roll = Irand(100);
            s32 kindNum = 1;
            if (roll >= sum) {
                sum += static_cast<s32>(r1);
                if (roll < sum) {
                    kindNum = 2;
                } else if (roll < (sum += static_cast<s32>(r2))) {
                    kindNum = 3;
                } else if (roll < (sum += static_cast<s32>(r3))) {
                    kindNum = 4;
                } else if (roll < (sum += static_cast<s32>(r4))) {
                    kindNum = 5;
                } else if (roll < (sum += static_cast<s32>(r5))) {
                    kindNum = 6;
                } else if (roll < (sum += static_cast<s32>(r6))) {
                    kindNum = 7;
                } else if (roll < (sum += static_cast<s32>(r7))) {
                    kindNum = 8;
                } else if (roll < (sum += static_cast<s32>(r8))) {
                    kindNum = 9;
                } else if (roll < (sum += static_cast<s32>(r9))) {
                    kindNum = 10;
                } else if (roll < (sum += static_cast<s32>(r10))) {
                    kindNum = 11;
                } else {
                    kindNum = 12;
                }
            }

            // That many of the kinds the battle set names, picked in a random order.
            for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
                order[i] = i;
            }
            for (s32 i = 0; i < 240; i++) {
                s32 a = Irand(AUDIENCE_ENTRY_KIND_NUM);
                s32 b = Irand(AUDIENCE_ENTRY_KIND_NUM);
                std::swap(order[a], order[b]);
            }

            s32 selected = 0;
// Kept (possibly original): the loop stays rolled, as in the original.
#pragma clang loop unroll(disable)
            for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
                s32 k = order[i];
                if (selected < kindNum && setData->m_AudienceKindNum[k] != 0) {
                    s32 count = setData->m_AudienceKindNum[k];
                    kindRates[k] = count;
                    if (g_AudienceKindParams[k].m_Large) {
                        kindRates[k] = count * 2;
                    }
                    selected++;
                } else {
                    kindRates[k] = 0;
                }
            }
        }
        allowLuigi = true;
        break;
    }
    }

    bool canGuest = !(set->m_Flags & BATTLESET_FLAG_NO_LUIGI);
    bool canLuigi = allowLuigi && canGuest;
    std::memset(kindCounts, 0, sizeof(kindCounts));
    // FAKE: the total below is summed over a copy taken here, before the target count is worked out.
    s32 rates[AUDIENCE_ENTRY_KIND_NUM];
    std::memcpy(rates, kindRates, sizeof(rates));
    s32 targetCount = static_cast<s32>(m_TargetNum + m_TargetExtraNum);
    if (targetCount < 0) {
        targetCount = 0;
    }
    if (targetCount > m_Max) {
        targetCount = m_Max;
    }

    s32 totalRate = 0;
    for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
        totalRate += rates[i];
    }
    // The four guests on the benches wait off the stage.
    entry(AUDIENCE_MAX, AUDIENCE_KIND_BLACK_HEIHO_PLAYER2, AUDIENCE_STATUS_OUT_STAGE);
    SetupGuestBenchMember(this, AUDIENCE_MAX + 1, &m_Members[AUDIENCE_MAX + 1], AUDIENCE_KIND_BLACK_HEIHO_PLAYER, -210.0f);
    entry(AUDIENCE_MAX + 2, AUDIENCE_KIND_BLACK_HEIHO_ENEMY2, AUDIENCE_STATUS_OUT_STAGE);
    SetupGuestBenchMember(this, AUDIENCE_MAX + 3, &m_Members[AUDIENCE_MAX + 3], AUDIENCE_KIND_BLACK_HEIHO_ENEMY, -160.0f);

    if (totalRate == 0) {
        return;
    }

    s32 currentTotal = 0;
    const AudienceKindParam* param = g_AudienceKindParams;
// Kept (possibly original): the loop stays rolled, as in the original.
#pragma clang loop unroll(disable)
    for (s32 k = 0; k < AUDIENCE_ENTRY_KIND_NUM; param++, k++) {
        s32 cnt = (kindRates[k] * targetCount) / totalRate;
        kindCounts[k] = cnt;
        if (param->m_Large) {
            kindCounts[k] = cnt / 2;
            currentTotal += (cnt / 2) * 2;
        } else {
            currentTotal += cnt;
        }
    }

    // What rounding left over goes to the kinds in turn.
    for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
        order[i] = i;
    }
// Kept (possibly original): the loop stays rolled, as in the original.
#pragma clang loop unroll(disable)
    for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM - 1; i++) {
#pragma clang loop unroll(disable)
        for (s32 j = i + 1; j < AUDIENCE_ENTRY_KIND_NUM; j++) {
            if (kindRates[i] == kindRates[j]) {
                if (math::Randi(1) == 0) {
                    std::swap(order[i], order[j]);
                }
            } else if (kindRates[i] < kindRates[j]) {
                std::swap(order[i], order[j]);
            }
        }
    }

    if (currentTotal < targetCount) {
        s32 idx = 0;
        s32 fail = 0;
        while (currentTotal < targetCount) {
            s32 kind = order[idx];
            if (kindRates[kind] >= 1) {
                s32 add = 1;
                if (g_AudienceKindParams[kind].m_Large) {
                    if (currentTotal > targetCount - 2) {
                        if (fail > 12) {
                            break;
                        }
                        fail++;
                        goto next;
                    }
                    fail = 0;
                    add = 2;
                }
                kindCounts[kind]++;
                currentTotal += add;
            }
        next:
            idx = (idx + 1) % AUDIENCE_ENTRY_KIND_NUM;
        }
    }

    // One time in twenty Luigi takes the place of a member.
    if (canLuigi && currentTotal != 0 && Irand(20) == 0) {
        for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
            order[i] = i;
        }
// Kept (possibly original): the loop is unrolled, as in the original.
#pragma clang loop unroll(full)
        for (s32 i = 0; i < 24; i++) {
            s32 a = Irand(AUDIENCE_ENTRY_KIND_NUM);
            s32 b = Irand(AUDIENCE_ENTRY_KIND_NUM);
            std::swap(order[a], order[b]);
        }
        for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
            s32 kind = order[i];
            if (kindCounts[kind] > 0) {
                kindCounts[kind]--;
                kindCounts[AUDIENCE_KIND_LUIGI]++;
                break;
            }
        }
    }

    // The members take their seats: they walk in, or sit there already after a first attack.
    s32 status = firstAttack == FIRSTATTACK_NOTHING ? AUDIENCE_STATUS_ENTER_SIDE : AUDIENCE_STATUS_WAIT;
    if (setData->m_AudienceMode == data::AUDIENCE_SETTING_STAGE2_BOSS) {
        while (true) {
            s32 no = pickEmptyCenterSeat();
            if (no == -1) {
                break;
            }
            s32 kind = (no % AUDIENCE_COLUMNS) > 9 ? AUDIENCE_KIND_DAISAN : AUDIENCE_KIND_PUNI;
            entry(no, kind, status);
        }
    } else {
        s32 seatTotal = 0;
        for (s32 k = 0; k < AUDIENCE_KIND_NUM; k++) {
            for (s32 i = 0; i < kindCounts[k]; i++) {
                seats[seatTotal] = k;
                seatTotal++;
            }
        }
        for (s32 i = 0; i < 150; i++) {
            s32 a = Irand(seatTotal);
            s32 b = Irand(seatTotal);
            std::swap(seats[a], seats[b]);
        }
        for (s32 i = 0; i < seatTotal; i++) {
            s32 no = pickEmptySeat();
            if (no == -1) {
                break;
            }
            entry(no, static_cast<u8>(seats[i]), status);
        }
    }

    // This battle picks the kinds of its newcomers anew from its placement data.
    if (std::strcmp(set->m_Group->m_Id, "jon_100_02_off_1") == 0) {
        struct BattleSetupData {
            const char* name;
            const char* audienceSetting;
            s32 ranges[AUDIENCE_ENTRY_KIND_NUM][2];
        };
        fs::ElfFile* disposFile =
            data::g_DisposRes.get() != nullptr ? data::g_DisposRes.getAs<res::ResElf>()->m_File : nullptr;
        const BattleSetupData* setup =
            static_cast<const BattleSetupData*>(disposFile->getSymbol("wld::btl::data::btlsetup_tbl"));
        while (std::strcmp(setup->name, "BTLNO_JON_100_KOBURON_ADD") != 0) {
            setup++;
        }
// Kept (possibly original): the loop is unrolled, as in the original.
#pragma clang loop unroll(full)
        for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
            s32 minVal = setup->ranges[i][0];
            s32 maxVal = setup->ranges[i][1];
            s32 range = (maxVal - minVal) + 1;
            setData->m_AudienceKindNum[i] = static_cast<s8>(Irand(range) + minVal);
        }
        for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
            kindRates[i] = setData->m_AudienceKindNum[i];
        }
    }

    for (s32 i = 0; i < AUDIENCE_ENTRY_KIND_NUM; i++) {
        m_EntryKindRates[i] = kindRates[i];
    }
}

/** The member's model, or null once it is gone, with its first animation in `anime`. */
// FAKE: the look-up of the model's handle written out, so that the animation's name is read before its serial
// is tested.
inline base::Model* ModelWithAnime(const AudienceMember* member, const char*& anime) {
    u32 slotIndex = member->m_Model.m_Index;
    ::util::HandleSlot* slots = ::util::g_HandleSlots[member->m_Model.m_Type];
    ::util::HandleSlot& slot = slots[slotIndex];
    base::Model* object = static_cast<base::Model*>(slot.object);
    u64 serial = slot.serial;
    u64 expected = member->m_Model.m_Serial;
    anime = member->m_Anims[0];
    return serial == expected ? object : nullptr;
}

/** While an audience item may be thrown, one member in a random order throws one now and then. */
static inline void ThrowAudienceItem(AudienceWork* audience) {
    if ((g_BattleWork->m_BattleFlags & BATTLEFLAG_COMMAND) && audience->m_ItemThrowCount < audience->m_ItemThrowMax) {
        s32 seats[AUDIENCE_MAX];
        s32 chance = audience->m_ItemThrowCount == 2 ? 30000 : (audience->m_ItemThrowCount == 1 ? 6000 : 1800);
        for (f32 count = pouch::g_PouchData->fieldTimeStep; count > 0.0f; count -= 1.0f) {
            if (Irand(chance) != 0) {
                continue;
            }
            for (s32 i = 0; i < AUDIENCE_MAX; i++) {
                seats[i] = i;
            }
            for (s32 i = 0; i < 1000; i++) {
                s32 a = Irand(AUDIENCE_MAX);
                s32 b = Irand(AUDIENCE_MAX);
                std::swap(seats[a], seats[b]);
            }
            for (s32 i = 0; i < AUDIENCE_MAX; i++) {
                if (audience->itemOn(seats[i], "ITEM_NULL", true, false)) {
                    audience->m_ItemThrowCount++;
                    return;
                }
            }
        }
    }
}

void AudienceWork::mainEvent() {
    // The members on the right (columns 10-19) and on the left who are in the audience.
    m_LeftNum = 0;
    m_RightNum = 0;
    m_Num = 0;
    for (s32 row = 0; row < AUDIENCE_ROW_NUM; row++) {
        for (s32 column = AUDIENCE_COLUMNS / 2; column < AUDIENCE_COLUMNS; column++) {
            const AudienceMember* member = getMember(row * AUDIENCE_COLUMNS + column);
            if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                !(member->m_Status >= AUDIENCE_STATUS_ENTER && member->m_Status <= AUDIENCE_STATUS_DAMAGE_ESCAPE)) {
                m_RightNum++;
            }
        }
    }
    for (s32 row = 0; row < AUDIENCE_ROW_NUM; row++) {
        for (s32 column = 0; column < AUDIENCE_COLUMNS / 2; column++) {
            const AudienceMember* member = getMember(row * AUDIENCE_COLUMNS + column);
            if ((member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE &&
                !(member->m_Status >= AUDIENCE_STATUS_ENTER && member->m_Status <= AUDIENCE_STATUS_DAMAGE_ESCAPE)) {
                m_LeftNum++;
            }
        }
    }
    m_Num = m_RightNum + m_LeftNum;
    m_FuseBombPosition = math::Vec3::Zero();
    s32 fuseBombNum = m_FuseBombNum;
    m_FuseBombNum = 0;
    m_FrameCount++;
    AudienceMember* member = m_Members;
    s32 i = 0;
    for (; i < AUDIENCE_MAX + AUDIENCE_GUEST_MAX; i++, member++) {
        base::Model* model = member->m_Model.get();
        if (model == nullptr) {
            // The model is made once its file is loaded, as long as the frame has time left.
            res::ResHandle& resHandle = member->m_ModelRes;
            if (resHandle.get() == nullptr || !resHandle.get()->isLoaded()) {
                continue;
            }
            BattleWork* battle = g_BattleWork;
            if (battle->m_ModelSetupCount >= 100) {
                continue;
            }
            nn::os::Tick elapsed = {nn::os::GetSystemTick().m_Value - unit::g_FrameStartTick.m_Value};
            if (nn::os::ConvertToTimeSpan(elapsed).m_NanoSeconds >= 10000000) {
                continue;
            }
            battle->m_ModelSetupCount++;
            gfx::SceneObj* scene = member->m_Scene;
            base::Model* newModel = new base::Model(scene);
            scene->addUpdateObj(newModel);
            {
                // FAKE: `m_Model = gfx::Handle<base::Model>(newModel)` written out: the serial, index and
                // type are copied in one piece.
                gfx::Handle<base::Model> handle(newModel);
                std::memcpy(&member->m_Model.m_Serial, &handle.m_Serial,
                            offsetof(util::HandleBase, m_Object) - offsetof(util::HandleBase, m_Serial));
                member->m_Model.m_Object = handle.m_Object;
            }
            // addObj's option as a local stored before the model is looked up.
            s32 option = 2;
            base::Model* created = member->m_Model.get();
            created->addObj("aud", resHandle.getAs<res::ResModel>(), 1, option);
            member->m_Model->enableSoundSignal(true, true);
            member->m_Model->m_CurrentObj = 0;
            gfx::SrtOrderRotateVec3* rotate = member->m_Model->getSrt().m_Rotate1;
            if (rotate->m_AxisOrder != 3) {
                rotate->m_AxisOrder = 3;  // chr::ROTATE_ZXY
                *rotate->m_OwnerDirty = true;
            }
            member->m_Model->getSrt().m_Pos->set(math::Vec3(0.0f, -1000.0f, 0.0f));
            member->m_Model->getSrt().update();
            member->m_Model->getObj()->enablePeraShadow(true);
            if (gfx::PeraShadowComponent* shadow =
                    gfx::FindComponent<gfx::PeraShadowComponent>(member->m_Model->getObj())) {
                shadow->m_CastShadow = false;
            }
            // FAKE: the target through a function of another file, which keeps the test for a model without
            // objects.
            member->m_Model->getCurrentObj()->addComponent<gfx::ModelFadeComponent>()->attach(
                chr::ForEachModelGetObj(member->m_Model.operator->()));
            member->m_Model->m_Visible = false;
            const char* anime;
            base::Model* animeModel = ModelWithAnime(member, anime);
            animeModel->changeAnime(anime, 0, 0);
            model = member->m_Model.get();
            if (model == nullptr) {
                continue;
            }
        }
        if (!(member->m_Flags & BATTLE_AUDIENCE_FLAG_EVTCTRL)) {
            if ((m_Members[i].m_Flags & AUDIENCE_FLAG_SEATED_MASK) == BATTLE_AUDIENCE_FLAG_ENABLE) {
                if (as::Context* context = member->m_Event.get()) {
                    if (context->m_State == as::Context::STATE_RUNNING) {
                        context->m_Flags &= ~as::Context::FLAG_SUSPENDED;
                    }
                }
                // Every kind runs the same status event.
                switch (member->m_Kind) {
                case AUDIENCE_KIND_KINOPIO:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_KINOPIO_M:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_KINOPIO_L:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_DAISAN:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_TERESA:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_HAMMER_BROS:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_HONENOKO:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_HEIHO:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_PANSY:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_PUNI:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_NOKONOKO:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_HEAVY_BOMB:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_KURIBOO:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_PAKKUN:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_LUIGI:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_BLACK_HEIHO_PLAYER:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_BLACK_HEIHO_PLAYER2:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_BLACK_HEIHO_ENEMY:
                    mainMemberStatus(i);
                    break;
                case AUDIENCE_KIND_BLACK_HEIHO_ENEMY2:
                    mainMemberStatus(i);
                    break;
                }
            }
        } else {
            if (as::Context* context = member->m_Event.get()) {
                if (context->m_State == as::Context::STATE_RUNNING) {
                    context->m_Flags |= as::Context::FLAG_SUSPENDED;
                }
            }
            f32 y = (member->m_OffsetPosition + member->m_SubOffsetPosition).get_y();
            math::Vec3 fall(0.0f, member->m_Gravity, 0.0f);
            f32 speed = (member->m_SubOffsetPosition + fall).get_y();
            member->m_OffsetPosition.set_y(y);
            member->m_SubOffsetPosition.set_y(speed);
            if (member->m_OffsetPosition.get_y() <= 0.0f) {
                member->m_OffsetPosition.set_y(0.0f);
                member->m_Gravity = 0.0f;
                member->m_SubOffsetPosition.set_y(0.0f);
            }
            if (snd::Actor* actor = member->m_SoundHandle.Get<snd::Actor>()) {
                actor->SetPos(member->m_Position.get_x() * ui::g_DispScale,
                              member->m_Position.get_y() * ui::g_DispScale,
                              ui::g_DispScale * member->m_Position.get_z());
            }
            if (snd::SoundSignal* signal = snd::Handle(model->m_SoundSignal).Get<snd::SoundSignal>()) {
                if (signal->m_LastFrame == 1) {
                    if (member->m_SoundSignal) {
                        static const char* const s_AudienceLandSuffixLow[] = {
                            "_AudienceGymnasium",
                            "_AudienceSmallTheater",
                            "_AudienceLargeTheater",
                            "_AudienceOperaHouse",
                        };
                        static const char* const s_AudienceLandSuffixHigh[] = {
                            "_Gymnasium",
                            "_SmallTheater",
                            "_LargeTheater",
                            "_OperaHouse",
                        };
                        const char* suffix = member->m_Position.get_y() < -25.0f
                                                 ? s_AudienceLandSuffixLow[pouch::g_PouchData->batStageSet]
                                                 : s_AudienceLandSuffixHigh[pouch::g_PouchData->batStageSet];
                        char name[0x100];
                        std::strcpy(name, signal->m_LastLabel);
                        std::strcat(name, suffix);
                        if (snd::g_Manager->FindData(name) == -1) {
                            std::strcpy(name, signal->m_LastLabel);
                            std::strcat(name, "_Plain");
                        }
                        playSound(member, name, 0.0f);
                    }
                    signal->m_LastFrame = 0;
                    signal->m_LastLabel[0] = '\0';
                    signal->m_LastName[0] = '\0';
                }
            }
        }
    }
    if (g_BattleWork->m_SeqEnd >= BTLSEQ_END_JUDGE_RESULT) {
        if (m_FuseSound.isValid()) {
            snd::se::Stop(m_FuseSound, snd::Fade(0.0f));
            m_FuseSound.Invalidate();
        }
    } else if (fuseBombNum != m_FuseBombNum) {
        if (m_FuseBombNum == 0) {
            if (m_FuseSound.isValid()) {
                snd::se::Stop(m_FuseSound, snd::Fade(0.0f));
                m_FuseSound.Invalidate();
            }
        } else {
            m_FuseSound = snd::se::PlayPos(
                "fuse", "SE_BTL_Audience_BOMHY_Fuse_lp",
                m_FuseBombPosition.get_x(), m_FuseBombPosition.get_y(), m_FuseBombPosition.get_z(),
                snd::Fade(0.0f), 0.0f, 1.0f);
        }
    }
    ThrowAudienceItem(this);
}

/** The weapons of the rubbish the audience throws: a can, a brick, a bone and a hammer. */
static const char* const s_TrashAttackWeapons[] = {
    "OTHER_WEAPON_AUDIENCE_AKIKAN_ATTACK",
    "OTHER_WEAPON_AUDIENCE_BRICK_ATTACK",
    "OTHER_WEAPON_AUDIENCE_BONE_ATTACK",
    "OTHER_WEAPON_AUDIENCE_HAMMER_ATTACK",
};

/** The item kinds the party can use. */
static inline bool IsUseItemKind(s32 kind) {
    return kind >= fld::item::ITEM_KIND_USE_NORMAL && kind <= fld::item::ITEM_KIND_USE_COOK;
}

/** Whether the item is one the party can use. */
static inline bool IsUseItem(const char* name) {
    const fld::item::ItemData* data = fld::item::GetData(name);
    return data != nullptr && data->kind >= fld::item::ITEM_KIND_USE_NORMAL && data->kind <= fld::item::ITEM_KIND_USE_COOK;
}

/** Plays a sound on a member's sound handle. */
static inline snd::VoiceHandle PlayMemberSe(const char* name, snd::Handle& handle) {
    return snd::se::Play("", name, handle, snd::Fade(0.0f), 0.0f, 1.0f);
}

/** BTLUNIT::isShadowGuard, written out for mainMember only. */
// FAKE: the odds of the name test, and of `transTurn <= 0` where it is called, settle the order of the code.
static inline bool IsShadowGuardOdds(const unit::BTLUNIT* unit) {
    if (unit->m_Attribute & unit::UNITATTR_Hide) {
        return true;
    }
    if (__builtin_expect_with_probability(unit->m_Kind == "UNITKIND_PARTY_VIVIAN", 1, 0.2) &&
        unit->m_UnitWork[4].getInt() > 0) {
        return true;
    }
    return false;
}

/**
 * The members' frame: their items' throws, their status events, their jumps, falls and moves, and what is
 * thrown at them.
 */
void AudienceWork::mainMember() {
    AudienceItem* item = m_Items;
    for (s64 i = 0; i < AUDIENCE_ITEM_MAX; i++, item++) {
        if (!(item->m_Flags & BATTLE_AUDIENCEITEM_FLAG_ENABLE)) {
            continue;
        }
        s32 memberNo = item->m_MemberNo;
        AudienceMember* member = &m_Members[memberNo];
        s32 status = member->m_Status;
        const AudienceKindParam* param = &g_AudienceKindParams[static_cast<u32>(member->m_Kind)];
        if (status == AUDIENCE_STATUS_ESCAPE || status == AUDIENCE_STATUS_ESCAPE_SIDE ||
            status == AUDIENCE_STATUS_DAMAGE_ESCAPE || status == AUDIENCE_STATUS_SLEEP ||
            status == AUDIENCE_STATUS_FIRE || status == AUDIENCE_STATUS_NUM ||
            (member->m_Flags & AUDIENCE_FLAG_SEATED_MASK) != BATTLE_AUDIENCE_FLAG_ENABLE) {
            goto clear;
        }

        switch (item->m_Seq) {
        case AUDIENCE_ITEM_SEQ_START: {
            if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_COMMAND) &&
                !(g_BattleWork->m_Audience->m_BaseFlags & BATTLE_AUDIENCEBASE_FLAG_AUDIENCE_LECTURE)) {
                break;
            }
            // BUG: this waits for the model of the item in slot 0, not for this item's.
            if (chr::Chr* item0Chr = m_Items[0].m_Mobj.get()) {
                if (!item0Chr->m_StateReady) {
                    break;
                }
            } else if (chr::Chr* item0Chr = m_Items[0].m_UnitModel.get()) {
                if (!item0Chr->m_StateReady) {
                    break;
                }
            } else if (chr::Chr* item0Chr = m_Items[0].m_Item.get()) {
                if (!item0Chr->m_StateReady) {
                    break;
                }
            }
            if (item->m_ItemNo == nullptr || std::strcmp(item->m_ItemNo, "ITEM_NULL") == 0) {
                const AudienceItemKind* table = param->m_Items;
                s32 total = 0;
                s32 num = 0;
                while (table[num].m_Item != nullptr) {
                    total += table[num].m_Chance;
                    num++;
                }
                if (num == 0) {
                    goto clear_wait;
                }
                s32 roll = Irand(total);
                s32 sum = 0;
                s32 idx = 0;
                while (!(roll >= sum && roll < sum + table[idx].m_Chance)) {
                    sum += table[idx].m_Chance;
                    idx++;
                }
                item->m_ItemNo = table[idx].m_Item;
            }
            if (std::strcmp(item->m_ItemNo, "ITEM_USE_KINKYUU_KINOKO") == 0) {
                pouch::PouchData* pouch = pouch::g_PouchData;
                bool anyDead = false;
                for (s32 k = 1; k < pouch::PARTY_COUNT; k++) {
                    if (pouch->party[k].hp < 1) {
                        anyDead = true;
                    }
                }
                unit::BTLUNIT* party = GetParty();
                if ((party != nullptr && party->m_Hp < 1) || anyDead) {
                    goto cancel_null;
                }
            }
            if (IsUseItem(item->m_ItemNo)) {
                const char* no = item->m_ItemNo;
                // FAKE: the odds, just off even, settle the order of the code.
                if (__builtin_expect_with_probability(
                        (*fld::data::g_ItemFind.SearchHash(no, snd::fnd::CalcCrc32(no, 0)))->m_Data->kind !=
                            fld::item::ITEM_KIND_USE_NORMAL,
                        1, 0.51) &&
                    pouch::g_PouchData->getEmptyHaveItemCount() < 1) {
                    goto cancel_null;
                }
            }
            if (IsUseItem(item->m_ItemNo) &&
                fld::data::GetItemData(item->m_ItemNo)->kind != fld::item::ITEM_KIND_USE_NORMAL) {
                bool stolenConflict = false;
                for (s32 u = 0; u < UNIT_MAX; u++) {
                    unit::BTLUNIT* unit = g_BattleWork->m_Units[u];
                    if (unit == nullptr) {
                        continue;
                    }
                    s32 deadTurn, deadPower;
                    unit->getStatus(STATUS_DEAD, &deadTurn, &deadPower);
                    if (deadTurn != 0 || !(unit->m_UnitFlags & unit::UNITFLAG_ItemStolen)) {
                        continue;
                    }
                    if (unit->m_StolenItem == "ITEM_NULL") {
                        continue;
                    }
                    if (IsUseItem(unit->m_StolenItem.c_str()) &&
                        fld::data::GetItemData(unit->m_StolenItem.c_str())->kind != fld::item::ITEM_KIND_USE_NORMAL) {
                        stolenConflict = true;
                        break;
                    }
                }
                if (stolenConflict) {
                    goto cancel_null;
                }
            }
            s32 targetKind = 0;
            if (IsUseItem(item->m_ItemNo)) {
                targetKind = 1;
            }
            unit::BTLUNIT* target = findTargetPlayer(targetKind);
            if (target == nullptr) {
                goto cancel_null;
            }
            item->m_TargetUnit = target->m_Id;
            item->m_Scale = 1.0f;
            item->m_RotateZ = 0.0f;
            item->m_Count = static_cast<f32>(static_cast<s32>(i)) + 180.0f;
            item->m_Position = math::Vec3(member->m_Position.get_x() + param->m_ItemOffsetX,
                                          member->m_Position.get_y() + param->m_ItemOffsetY - 10.0f,
                                          member->m_Position.get_z() + 1.0f);
            item->m_Seq++;
            [[fallthrough]];
        }
        case AUDIENCE_ITEM_SEQ_HOLD: {
            if (item->m_Flags & AUDIENCE_ITEM_FLAG_DROP) {
                break;
            }
            if (item->m_Count <= 0.0f) {
                const fld::item::ItemData* itemData = fld::item::GetData(item->m_ItemNo);
                s32 targetKind = 0;
                if (itemData != nullptr && itemData->kind >= fld::item::ITEM_KIND_USE_NORMAL &&
                    itemData->kind <= fld::item::ITEM_KIND_USE_COOK) {
                    targetKind = 1;
                }
                unit::BTLUNIT* target = findTargetPlayer(targetKind);
                if (target == nullptr) {
                    goto cancel_null;
                }
                item->m_TargetUnit = target->m_Id;
                s32 partResult = 1;
                for (s64 k = 0; k < AUDIENCE_ITEM_MAX; k++) {
                    if (k != i && (m_Items[k].m_Flags & BATTLE_AUDIENCEITEM_FLAG_ENABLE) && m_Items[k].m_Seq == AUDIENCE_ITEM_SEQ_HOLD) {
                        partResult = 2;
                        break;
                    }
                }
                item->m_TargetPart = partResult;
                math::Vec3 targetPos = target->getHitPos(target->findBodyParts());
                f32 startX = item->m_Position.get_x();
                mobj::Mobj* mobj = item->m_Mobj.get();
                if (mobj != nullptr) {
                    mobj->changeAnime("投げられる", 0, 0.0f, false, false);
                }
                PlayMemberSe("SE_BTL_CMN_Audience_Throw", m_Members[item->m_MemberNo].m_SoundHandle);
                playVoice(&m_Members[item->m_MemberNo], 2, 0.0f);
                if (std::strcmp(item->m_ItemNo, "ITEM_TRASH_BONE") == 0) {
                    mobj::Mobj* m = item->m_Mobj.get();
                    item->m_Sound = snd::se::Play("itemOn", "SE_BTL_CMN_Audience_Throw_Bone_Spin",
                                                  snd::Handle(m->m_SoundActor), snd::Fade(0.0f), 0.0f, 1.0f);
                } else if (std::strcmp(item->m_ItemNo, "ITEM_TRASH_HAMMER") == 0) {
                    mobj::Mobj* m = item->m_Mobj.get();
                    item->m_Sound = snd::se::Play("itemOn", "SE_BTL_CMN_Audience_Throw_Hammer_Spin",
                                                  snd::Handle(m->m_SoundActor), snd::Fade(0.0f), 0.0f, 1.0f);
                }
                f32 time = std::fabs(targetPos.get_x() - startX) / 15.0f + 30.0f;
                f32 vx = (targetPos.get_x() - item->m_Position.get_x()) / time;
                item->m_Count = time;
                item->m_Seq++;
                f32 dy = targetPos.get_y() - item->m_Position.get_y() - time * 7.0f;
                f32 ay = (dy + dy) / (time * time);
                f32 vz = (targetPos.get_z() - item->m_Position.get_z()) / time;
                item->m_Velocity = math::Vec3(vx, 7.0f, vz);
                item->m_Target = math::Vec3(0.0f, ay, 0.0f);
                break;
            }
            s32 step = static_cast<s32>(180.0f - item->m_Count);
            if (step > 4) {
                step = 5;
            }
            f32 x = member->m_DispPosition.get_x() + param->m_ItemOffsetX;
            f32 y = member->m_DispPosition.get_y() + param->m_ItemOffsetY +
                    IntplValue(-10.0f, 0.0f, 0, step, 5, false);
            f32 z = member->m_DispPosition.get_z() + 1.0f;
            item->m_Position = math::Vec3(x, y, z);
            break;
        }
        case AUDIENCE_ITEM_SEQ_FLY: {
            f32 dt = pouch::g_PouchData->fieldTimeStep;
            if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_COMMAND)) {
                item->m_TargetPart = 0;
            }
            if (item->m_Count > 20.0f && item->m_Count - dt <= 20.0f) {
                changeStatus(memberNo, AUDIENCE_STATUS_WAIT);
            }
            if (item->m_Count == 0.0f) {
                item->m_Seq++;
            }
            if (item->m_Count > 0.0f) {
                for (f32 rem = pouch::g_PouchData->fieldTimeStep; rem > 0.0f;) {
                    f32 dt = std::fmin(rem, 1.0f);
                    math::Vec3 vel = item->m_Velocity;
                    f32 sx = vel.get_x() * dt;
                    f32 sy = vel.get_y() * dt;
                    f32 px = item->m_Position.get_x() + sx;
                    f32 py = item->m_Position.get_y() + sy;
                    f32 sz = vel.get_z() * dt;
                    f32 pz = item->m_Position.get_z() + sz;
                    item->m_Position = math::Vec3(px, py, pz);
                    f32 ax = item->m_Target.get_x() * dt;
                    f32 vx = vel.get_x() + ax;
                    f32 ay = item->m_Target.get_y() * dt;
                    f32 vy = vel.get_y() + ay;
                    f32 az = item->m_Target.get_z() * dt;
                    f32 vz = vel.get_z() + az;
                    item->m_Velocity = math::Vec3(vx, vy, vz);
                    rem -= dt;
                }
                const char* id = fld::data::GetItemData(item->m_ItemNo)->id;
                if (std::strcmp(id, "ITEM_TRASH_HAMMER") == 0 || std::strcmp(id, "ITEM_TRASH_BONE") == 0) {
                    item->m_RotateZ += pouch::g_PouchData->fieldTimeStep * 18.0f;
                }
                f32 stepTime = pouch::g_PouchData->fieldTimeStep;
                f32 count = item->m_Count - stepTime;
                if (count < 0.0f) {
                    count = 0.0f;
                }
                item->m_Count = count;
                break;
            }
            [[fallthrough]];
        }
        case AUDIENCE_ITEM_SEQ_HIT_CHECK: {
            if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_COMMAND)) {
                item->m_TargetPart = 0;
            }
            const fld::item::ItemData* itemData = fld::data::GetItemData(item->m_ItemNo);
            unit::BTLUNIT* target = g_BattleWork->getUnit(item->m_TargetUnit);
            if (target == nullptr) {
                item->m_TargetPart = 0;
                item->m_Seq = AUDIENCE_ITEM_SEQ_FALL;
            } else {
                const char* itemName = itemData->id;
                s32 transTurn, transPower;
                target->getStatus(STATUS_TRANS, &transTurn, &transPower);
                // FAKE: the odds of the test, see IsShadowGuardOdds.
                if (!(__builtin_expect_with_probability(transTurn <= 0, 1, 0.76) && !IsShadowGuardOdds(target))) {
                    item->m_TargetPart = 0;
                    target->getBodyParts()->playSe("SE_BTL_CMN_Miss", 0.0f, 1.0f, 0.0f);
                }
                if (item->m_Flags & BATTLE_AUDIENCEITEM_FLAG_MISS) {
                    item->m_TargetPart = 0;
                }
                if (IsUseItemKind(itemData->kind) && itemData->kind != fld::item::ITEM_KIND_USE_NORMAL) {
                    if (pouch::g_PouchData->getEmptyHaveItemCount() < 1) {
                        item->m_TargetPart = 0;
                    }
                }
                if (item->m_TargetPart != 0) {
                    m_PresentHitCount = m_PresentHitCount < 3 ? m_PresentHitCount + 1 : 3;
                    if (item->m_TargetPart != 2) {
                        switch (itemData->kind) {
                        case fld::item::ITEM_KIND_USE_NORMAL:
                        case fld::item::ITEM_KIND_USE_ATTACK:
                        case fld::item::ITEM_KIND_USE_DEFENCE:
                        case fld::item::ITEM_KIND_USE_SUPPORT:
                        case fld::item::ITEM_KIND_USE_RECOVERY:
                        case fld::item::ITEM_KIND_USE_OTHER:
                        case fld::item::ITEM_KIND_USE_COOK:
                        case fld::item::ITEM_KIND_IMMEDIATELY:
                            m_PresentResult = AUDIENCE_ITEMTYPE_GET;
                            break;
                        case fld::item::ITEM_KIND_TRASH:
                            m_PresentResult = AUDIENCE_ITEMTYPE_DAMAGE;
                            break;
                        }
                        m_PresentTargetId = target->m_Id;
                        const char* weapon = nullptr;
                        // BUG: each memcpy copies the table of names, and what lies behind it, as if it were
                        // a weapon. The right weapon is copied over it below, so nothing goes wrong.
                        if (std::strcmp(itemName, "ITEM_TRASH_EMPTY_CAN") == 0) {
                            std::memcpy(&m_PresentWeapon, &s_TrashAttackWeapons[0], sizeof(data::WEAPON));
                            weapon = "OTHER_WEAPON_AUDIENCE_AKIKAN_ATTACK";
                        } else if (std::strcmp(itemName, "ITEM_TRASH_BRICK") == 0) {
                            std::memcpy(&m_PresentWeapon, &s_TrashAttackWeapons[1], sizeof(data::WEAPON));
                            weapon = "OTHER_WEAPON_AUDIENCE_BRICK_ATTACK";
                        } else if (std::strcmp(itemName, "ITEM_TRASH_BONE") == 0) {
                            std::memcpy(&m_PresentWeapon, &s_TrashAttackWeapons[2], sizeof(data::WEAPON));
                            weapon = "OTHER_WEAPON_AUDIENCE_BONE_ATTACK";
                        } else if (std::strcmp(itemName, "ITEM_TRASH_HAMMER") == 0) {
                            std::memcpy(&m_PresentWeapon, &s_TrashAttackWeapons[3], sizeof(data::WEAPON));
                            weapon = "OTHER_WEAPON_AUDIENCE_HAMMER_ATTACK";
                        }
                        if (weapon != nullptr) {
                            u32 hash = snd::fnd::CalcCrc32(weapon, 0);
                            std::memcpy(&m_PresentWeapon, (*data::g_WeaponTable.SearchHash(weapon, hash))->m_Data,
                                        sizeof(data::WEAPON));
                            m_PresentWeapon.m_RawPower[0] = m_PresentWeapon.m_RawPower[0] + (m_PresentHitCount - 1);
                        }
                        snd::Handle& sound = item->m_Sound;
                        m_PresentItem = item->m_ItemNo;
                        if (sound.isValid()) {
                            snd::se::Stop(sound, snd::Fade(0.0f));
                        }
                        if (m_PresentResult == AUDIENCE_ITEMTYPE_GET) {
                            item->m_Flags &= ~BATTLE_AUDIENCEITEM_FLAG_DRAW;
                            item->m_Count = 5.0f;
                            item->m_Seq = AUDIENCE_ITEM_SEQ_TAKEN;
                        } else if (m_PresentResult == AUDIENCE_ITEMTYPE_DAMAGE) {
                            if (mobj::Mobj* mobj = item->m_Mobj.get()) {
                                if (std::strcmp(item->m_ItemNo, "ITEM_TRASH_HAMMER") == 0 ||
                                    std::strcmp(item->m_ItemNo, "ITEM_TRASH_BONE") == 0) {
                                    if (item->m_Velocity.get_x() < 0.0f) {
                                        item->m_Velocity.set_x(item->m_Velocity.get_x() * -0.2f);
                                    }
                                    item->m_Velocity = math::Vec3(item->m_Velocity.get_x(), 1.5f, 0.0f);
                                } else {
                                    mobj->changeAnime("当たる", 0, 0.0f, false, false);
                                    item->m_Target.set_x(0.0f);
                                    item->m_Velocity = math::Vec3(0.0f, 1.5f, 0.0f);
                                }
                            }
                            if (item->m_Velocity.get_x() < 0.0f) {
                                item->m_Velocity.set_x(item->m_Velocity.get_x() * -0.2f);
                            }
                            item->m_Velocity = math::Vec3(item->m_Velocity.get_x(), 1.5f, 0.0f);
                            item->m_Seq = AUDIENCE_ITEM_SEQ_FALL;
                        }
                        m_PresentHitCount = 0;
                        if (item->m_Seq != AUDIENCE_ITEM_SEQ_FALL) {
                            break;
                        }
                    } else {
                        item->m_Seq = AUDIENCE_ITEM_SEQ_FALL;
                    }
                } else {
                    item->m_Seq = AUDIENCE_ITEM_SEQ_FALL;
                }
            }
            [[fallthrough]];
        }
        case AUDIENCE_ITEM_SEQ_FALL: {
            for (f32 rem = pouch::g_PouchData->fieldTimeStep; rem > 0.0f;) {
                f32 dt = std::fmin(rem, 1.0f);
                math::Vec3 vel = item->m_Velocity;
                f32 sx = vel.get_x() * dt;
                f32 sy = vel.get_y() * dt;
                f32 px = item->m_Position.get_x() + sx;
                f32 py = item->m_Position.get_y() + sy;
                f32 sz = vel.get_z() * dt;
                f32 pz = item->m_Position.get_z() + sz;
                item->m_Position = math::Vec3(px, py, pz);
                f32 ax = item->m_Target.get_x() * dt;
                f32 vx = vel.get_x() + ax;
                f32 ay = item->m_Target.get_y() * dt;
                f32 vy = vel.get_y() + ay;
                f32 az = item->m_Target.get_z() * dt;
                f32 vz = vel.get_z() + az;
                item->m_Velocity = math::Vec3(vx, vy, vz);
                rem -= dt;
            }
            if (item->m_Position.get_y() <= 0.0f) {
                item->m_Seq = AUDIENCE_ITEM_SEQ_BOUNCE;
                item->m_Position.set_y(0.1f);
                item->m_Velocity = math::Vec3(item->m_Velocity.get_x(), 1.0f, 0.0f);
                if (item->m_Sound.isValid()) {
                    snd::se::Stop(item->m_Sound, snd::Fade(0.0f));
                }
                const char* name = item->m_ItemNo;
                if (item->m_TargetPart != 0) {
                    if (std::strcmp(name, "ITEM_TRASH_BONE") == 0) {
                        mobj::Mobj* m = item->m_Mobj.get();
                        snd::se::Play("itemOn", "SE_BTL_CMN_Audience_Throw_Bone_Landing1",
                                      snd::Handle(m->m_SoundActor), snd::Fade(0.0f), 0.0f, 1.0f);
                    } else if (std::strcmp(name, "ITEM_TRASH_HAMMER") == 0) {
                        mobj::Mobj* m = item->m_Mobj.get();
                        snd::se::Play("itemOn", "SE_BTL_CMN_Audience_Throw_Hammer_Landing1",
                                      snd::Handle(m->m_SoundActor), snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                } else {
                    if (std::strcmp(name, "ITEM_TRASH_BONE") == 0) {
                        math::Vec3 pos = item->m_Position;
                        f32 s = ui::g_DispScale;
                        snd::se::PlayPos("itemOn", "SE_BTL_CMN_Audience_Throw_Bone_Landing_Miss",
                                         pos.get_x() * s, pos.get_y() * s, s * pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                    } else if (std::strcmp(name, "ITEM_TRASH_HAMMER") == 0) {
                        math::Vec3 pos = item->m_Position;
                        f32 s = ui::g_DispScale;
                        snd::se::PlayPos("itemOn", "SE_BTL_CMN_Audience_Throw_Hammer_Landing_Miss",
                                         pos.get_x() * s, pos.get_y() * s, s * pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                    } else if (std::strcmp(name, "ITEM_TRASH_BRICK") == 0) {
                        math::Vec3 pos = item->m_Position;
                        f32 s = ui::g_DispScale;
                        snd::se::PlayPos("itemOn", "SE_BTL_CMN_Audience_Throw_Stone_Landing_Miss",
                                         pos.get_x() * s, pos.get_y() * s, s * pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                    } else if (std::strcmp(name, "ITEM_USE_COIN") == 0) {
                        math::Vec3 pos = item->m_Position;
                        f32 s = ui::g_DispScale;
                        snd::se::PlayPos("itemOn", "SE_BTL_CMN_Audience_Throw_Coin_Landing_Miss",
                                         pos.get_x() * s, pos.get_y() * s, s * pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                    } else if (std::strcmp(name, "ITEM_TRASH_EMPTY_CAN") == 0) {
                        math::Vec3 pos = item->m_Position;
                        f32 s = ui::g_DispScale;
                        snd::se::PlayPos("itemOn", "SE_BTL_CMN_Audience_Throw_Can_Landing_Miss",
                                         pos.get_x() * s, pos.get_y() * s, s * pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                    } else {
                        math::Vec3 pos = item->m_Position;
                        f32 s = ui::g_DispScale;
                        // FAKE: the unused `voice` keeps the compiler from merging this call with the ones
                        // above.
                        snd::VoiceHandle voice = snd::se::PlayPos(
                            "itemOn", "SE_BTL_CMN_Audience_Throw_Item_Landing_Miss", pos.get_x() * s,
                            pos.get_y() * s, s * pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                const char* id = fld::data::GetItemData(item->m_ItemNo)->id;
                if (std::strcmp(id, "ITEM_TRASH_BRICK") == 0) {
                    if (item->m_Force) {
                        s32 count = 0;
                        for (s32 k = 0; k < AUDIENCE_ITEM_MAX; k++) {
                            if ((m_Items[k].m_Flags & BATTLE_AUDIENCEITEM_FLAG_ENABLE) && m_Items[k].m_Force) {
                                count++;
                                m_Items[k].m_Force = false;
                            }
                        }
                        if (count > 1) {
                            math::Vec3 sePos = item->m_Position * ui::g_DispScale;
                            snd::se::PlayPos("stone_trash_brick", "SE_BTL_CMN_Audience_Throw_ManyStones_Landing",
                                             sePos.get_x(), sePos.get_y(), sePos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                    }
                    s32 flyingCount = 0;
                    AudienceItem* other = m_Items;
                    for (s64 k = 0; k < AUDIENCE_ITEM_MAX; k++, other++) {
                        const s32& seq = other->m_Seq;
                        if (other->m_Flags & BATTLE_AUDIENCEITEM_FLAG_ENABLE) {
                            const char* itemId = fld::data::GetItemData(other->m_ItemNo)->id;
                            if (std::strcmp(itemId, "ITEM_TRASH_BRICK") == 0 && seq < AUDIENCE_ITEM_SEQ_BOUNCE) {
                                flyingCount++;
                            }
                        }
                    }
                    if (flyingCount == 1) {
                        snd::se::Stop("stone_trash_brick", snd::Fade(0.0f));
                    }
                }
            }
            break;
        }
        case AUDIENCE_ITEM_SEQ_BOUNCE: {
            for (f32 rem = pouch::g_PouchData->fieldTimeStep; rem > 0.0f;) {
                f32 dt = std::fmin(rem, 1.0f);
                math::Vec3 vel = item->m_Velocity;
                f32 sx = vel.get_x() * dt;
                f32 sy = vel.get_y() * dt;
                f32 px = item->m_Position.get_x() + sx;
                f32 py = item->m_Position.get_y() + sy;
                f32 sz = vel.get_z() * dt;
                f32 pz = item->m_Position.get_z() + sz;
                item->m_Position = math::Vec3(px, py, pz);
                f32 ax = item->m_Target.get_x() * dt;
                f32 vx = vel.get_x() + ax;
                f32 ay = item->m_Target.get_y() * dt;
                f32 vy = vel.get_y() + ay;
                f32 az = item->m_Target.get_z() * dt;
                f32 vz = vel.get_z() + az;
                item->m_Velocity = math::Vec3(vx, vy, vz);
                rem -= dt;
            }
            mobj::MobjHandle& mobjHandle = item->m_Mobj;
            unit::ModelHandle& unitModelHandle = item->m_UnitModel;
            if (mobj::Mobj* mobj = mobjHandle.get()) {
                if (item->m_Position.get_y() <= 0.0f) {
                    const char* name = item->m_ItemNo;
                    bool isHammer = std::strcmp(name, "ITEM_TRASH_HAMMER") == 0;
                    if ((isHammer || std::strcmp(name, "ITEM_TRASH_BONE") == 0) && item->m_TargetPart != 0) {
                        if (std::strcmp(name, "ITEM_TRASH_BONE") == 0) {
                            snd::se::Play("itemOn", "SE_BTL_CMN_Audience_Throw_Bone_Landing2",
                                          snd::Handle(mobj->m_SoundActor), snd::Fade(0.0f), 0.0f, 1.0f);
                        } else if (isHammer) {
                            snd::se::Play("itemOn", "SE_BTL_CMN_Audience_Throw_Hammer_Landing2",
                                          snd::Handle(mobj->m_SoundActor), snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                    }
                }
                if (item->m_TargetPart == 0 || item->m_TargetPart == 2) {
                    if (item->m_Position.get_y() <= 0.0f) {
                        mobjHandle->setModelFadeModeToOriginalOpacity();
                        mobjHandle->changeAnime("その場で消える", 0, 0.0f, false, false);
                        item->m_Position.set_y(0.0f);
                        item->m_Seq = AUDIENCE_ITEM_SEQ_LIE;
                        item->m_Count = 60.0f;
                    }
                } else {
                    if (item->m_Position.get_y() <= 0.0f) {
                        item->m_Position.set_y(0.0f);
                    }
                    if (mobjHandle->isAnimeEnd(0)) {
                        mobjHandle->setModelFadeModeToOriginalOpacity();
                        mobjHandle->changeAnime("消える", 0, 0.0f, false, false);
                        item->m_Position.set_y(0.0f);
                        item->m_Seq = AUDIENCE_ITEM_SEQ_LIE;
                        item->m_Count = 60.0f;
                    }
                }
            } else {
                if (unitModelHandle.get() != nullptr) {
                    if (item->m_Position.get_y() <= 0.0f) {
                        item->m_Position.set_y(0.0f);
                        item->m_Seq = AUDIENCE_ITEM_SEQ_LIE;
                        item->m_Count = 60.0f;
                    }
                } else {
                    if (item->m_Position.get_y() <= 0.0f) {
                        item->m_Position.set_y(0.0f);
                        item->m_Seq = AUDIENCE_ITEM_SEQ_LIE;
                        item->m_Count = 60.0f;
                    }
                }
            }
            break;
        }
        case AUDIENCE_ITEM_SEQ_LIE: {
            f32 count = item->m_Count;
            if (count <= 0.0f) {
                goto clear_wait;
            }
            mobj::MobjHandle& mobjHandle = item->m_Mobj;
            unit::ModelHandle& unitModelHandle = item->m_UnitModel;
            if (mobjHandle.get() != nullptr) {
                if (std::strcmp(item->m_ItemNo, "ITEM_TRASH_HAMMER") == 0) {
                    if (count < 30.0f) {
                        if (static_cast<s32>(count) & 2) {
                            item->m_Flags &= ~BATTLE_AUDIENCEITEM_FLAG_DRAW;
                        } else {
                            item->m_Flags |= BATTLE_AUDIENCEITEM_FLAG_DRAW;
                        }
                    }
                } else if (std::strcmp(item->m_ItemNo, "ITEM_TRASH_BONE") == 0) {
                    if (count < 30.0f) {
                        if (static_cast<s32>(count) & 2) {
                            item->m_Flags &= ~BATTLE_AUDIENCEITEM_FLAG_DRAW;
                        } else {
                            item->m_Flags |= BATTLE_AUDIENCEITEM_FLAG_DRAW;
                        }
                    }
                }
            } else if (unitModelHandle.get() != nullptr) {
                if (count < 30.0f) {
                    if (static_cast<s32>(count) & 2) {
                        item->m_Flags &= ~BATTLE_AUDIENCEITEM_FLAG_DRAW;
                    } else {
                        item->m_Flags |= BATTLE_AUDIENCEITEM_FLAG_DRAW;
                    }
                }
            } else {
                if (count < 30.0f) {
                    if (static_cast<s32>(count) & 2) {
                        item->m_Flags &= ~BATTLE_AUDIENCEITEM_FLAG_DRAW;
                    } else {
                        item->m_Flags |= BATTLE_AUDIENCEITEM_FLAG_DRAW;
                    }
                }
            }
            item->m_Count = count - pouch::g_PouchData->fieldTimeStep;
            break;
        }
        case AUDIENCE_ITEM_SEQ_TAKEN: {
            f32 dt = pouch::g_PouchData->fieldTimeStep;
            f32 count = item->m_Count - dt;
            item->m_Count = count;
            if (count <= 0.0f) {
                goto clear_wait;
            }
            break;
        }
        }
        continue;

    cancel_null:
        item->m_ItemNo = "ITEM_NULL";
    clear_wait:
        if (item->m_MemberNo != -1) {
            changeStatus(item->m_MemberNo, AUDIENCE_STATUS_WAIT);
        }
    clear:
        memberNo = item->m_MemberNo;
        item->m_Flags = 0;
        item->m_Seq = AUDIENCE_ITEM_SEQ_START;
        item->m_Count = 0.0f;
        if (memberNo != -1) {
            m_Members[memberNo].m_ItemOnIndex = -1;
        }
    }
}

/**
 * Whether the animation shows the member from behind (it watches the stage), so that it is never mirrored.
 */
static inline bool IsNoFlipAnime(s32 anime) {
    switch (anime) {
    case audience::AUDIENCE_POSE_WAIT_BACK:
    case audience::AUDIENCE_POSE_JUMP_BACK:
    case audience::AUDIENCE_POSE_RAISE_BACK:
    case audience::AUDIENCE_POSE_ITEMON_BACK:
    case audience::AUDIENCE_POSE_ITEMTHROW_BACK:
    case audience::AUDIENCE_POSE_SLEEP_BACK:
    case audience::AUDIENCE_POSE_CONFUSE_BACK:
    case audience::AUDIENCE_POSE_SHELL_BACK:
    case audience::AUDIENCE_POSE_IGNITE_BACK:
    case audience::AUDIENCE_POSE_WAIT_BACK_SKEW:
        return true;
    default:
        return false;
    }
}

void AudienceWork::dispAudience() {
    const f32 degToRad = 0.017453289f;
    s32 i = 0;
    AudienceMember* member = m_Members;
    for (; i < AUDIENCE_MAX + AUDIENCE_GUEST_MAX; i++, member++) {
        if ((member->m_Flags & (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_DRAW)) !=
            (BATTLE_AUDIENCE_FLAG_ENABLE | BATTLE_AUDIENCE_FLAG_DRAW)) {
            if (base::Model* model = member->m_Model.get()) {
                model->m_Visible = false;
            }
            continue;
        }
        if (member->m_OutOfScreenCtrl) {
            if (base::Model* model = member->m_Model.get()) {
                if (member->m_OutOfScreen) {
                    if (!member->m_EventShow) {
                        member->m_EventShow = true;
                        member->m_EventShowTimer = 1.0f;
                    } else if (member->m_EventShowTimer > 0.0f) {
                        member->m_EventShowTimer -= pouch::g_PouchData->fieldTimeStep;
                        if (member->m_EventShowTimer <= 0.0f) {
                            member->m_Model->m_Visible = false;
                        }
                    }
                    continue;
                }
            }
        }
        math::Vec3 offset = member->m_RotateOffset;
        math::Vec3 scale = member->m_Scale;
        // The pivot the member turns about, scaled with it.
        // FAKE: a value of its own; its components are worked out again below.
        math::Vec3 pivot(vmulq_f32(offset._v, scale._v));
        f32 side = 1.0f;
        if (member->m_Dir < 180.0f && !IsNoFlipAnime(member->m_Anime)) {
            side = -1.0f;
            if (member->m_Kind == AUDIENCE_KIND_LUIGI && member->m_Anime != audience::AUDIENCE_POSE_RUN_FRONT) {
                side = 1.0f;
            }
        }
        f32 pivotX = scale.get_x() * offset.get_x();
        f32 pivotY = scale.get_y() * offset.get_y();
        f32 pivotZ = scale.get_z() * offset.get_z();
        math::Vec3 stretch = member->m_Stretch;
        math::Vec3 s(scale._v * stretch._v);
        f32 scaleX = side * s.get_x();
        f32 scaleY = s.get_y();
        f32 scaleZ = s.get_z();
        math::Mtx43 worldMtx = math::Mtx43::Identity();
        // The scale, x mirrored for the side.
        math::Vec3 mirrored;
        mirrored._v = vsetq_lane_f32(scaleY, mirrored._v, 1);
        mirrored._v = vsetq_lane_f32(scaleZ, mirrored._v, 2);
        mirrored._v = vsetq_lane_f32(scaleX, mirrored._v, 0);
        worldMtx.SetScale(mirrored);
        f32 rx = member->m_Rotate.get_x() * degToRad;
        f32 ry = member->m_Rotate.get_y() * degToRad;
        f32 rz = member->m_Rotate.get_z() * degToRad;
        f32 sx = nn::util::SinEst(rx);
        f32 cx = nn::util::CosEst(rx);
        f32 sy = nn::util::SinEst(ry);
        f32 cy = nn::util::CosEst(ry);
        f32 sz = nn::util::SinEst(rz);
        f32 cz = nn::util::CosEst(rz);

        using nn::util::neon::VectorSetLanes;
        f32 sxcy = sx * cy;
        f32 sxsy = sx * sy;
        // The rotation, filled column by column.
        // FAKE: a zero the compiler does not know to be one: it keeps the three writes to the position below
        // apart.
        float32x4_t zero = vreinterpretq_f32_u32(vdupq_n_u32(__builtin_annotation(0u, "fake")));
        math::Vec3 rowX(vdupq_n_f32(0.0f));
        math::Vec3 rowY(vdupq_n_f32(0.0f));
        math::Vec3 rowZ(vdupq_n_f32(0.0f));
        rowX.set_x(cy * cz - sxsy * sz);
        rowY.set_x(-cy * sz - sxsy * cz);
        rowZ.set_x(-cx * sy);
        rowX.set_y(cx * sz);
        rowY.set_y(cx * cz);
        rowZ.set_y(-sx);
        rowX.set_z(sy * cz + sxcy * sz);
        rowY.set_z(sxcy * cz - sy * sz);
        rowZ.set_z(cx * cy);
        math::Mtx43 rotMtx(rowX, rowY, rowZ, math::Vec3(0.0f, 0.0f, 0.0f));
        member->m_Front = rotMtx.Transform(math::Vec3(0.0f, 0.0f, -1.0f));
        math::Vec3 pos = member->m_Position - pivot + member->m_OffsetPosition;
        f32 dispScale = ui::g_DispScale;
        // Moved to the pivot, turned, then moved to the position.
        math::Vec3 move = worldMtx.get_axis_w();
        f32 turnY = pivotY * dispScale;
        move.set_x(move.get_x() + pivotX * dispScale);
        move.set_y(move.get_y() + turnY);
        move.set_z(move.get_z() + pivotZ * dispScale);
        worldMtx.set_axis_w(move);
        worldMtx = worldMtx * rotMtx;
        move = worldMtx.get_axis_w();
        f32 posY = pos.get_y();
        if (member->m_Kind == AUDIENCE_KIND_TERESA) {
            posY += member->m_FloatOffsetY;
        }
        if (base::Model* model = member->m_Model.get()) {
            math::Vec3 world(zero);
            f32 offsetX = pos.get_x() * dispScale;
            f32 offsetZ = pos.get_z() * dispScale;
            f32 worldX = offsetX + move.get_x();
            f32 moveZ = move.get_z();
            world._v = vsetq_lane_f32(worldX, world._v, 0);
            f32 worldZ = offsetZ + moveZ;
            // FAKE: a variable of its own, which settles the order of the multiplications.
            f32 offsetY = posY * dispScale;
            f32 worldY = move.get_y() + offsetY;
            world._v = vsetq_lane_f32(worldY, world._v, 1);
            world._v = vsetq_lane_f32(worldZ, world._v, 2);
            worldMtx.set_axis_w(world);
            // FAKE: Srt::setWorldMatrix written out, with the matrix stored in one piece.
            gfx::Srt& srt = model->getSrt();
            srt.m_IsDirty = true;
            srt.m_IsMatrixSet = true;
            srt.m_WorldMatrix = worldMtx;
            float32x4_t r0 = srt.m_WorldMatrix._m.val[0];
            float32x4_t r1 = srt.m_WorldMatrix._m.val[1];
            float32x4_t r2 = srt.m_WorldMatrix._m.val[2];
            float32x4_t r3 = srt.m_WorldMatrix._m.val[3];
            // Whether the matrix is still the identity.
            f32 az = r0[2];
            f32 bz = r1[2];
            f32 cz = r2[2];
            bool same = r0[0] == 1.0f;
            bool xy = r0[1] == 0.0f;
            same = same && xy;
            bool xz = az == 0.0f;
            same = same && xz;
            bool yx = r1[0] == 0.0f;
            same = same && yx;
            bool yy = r1[1] == 1.0f;
            same = same && yy;
            bool yz = bz == 0.0f;
            same = same && yz;
            bool zx = r2[0] == 0.0f;
            same = same && zx;
            bool zy = r2[1] == 0.0f;
            same = same && zy;
            bool zz = cz == 1.0f;
            same = same && zz;
            bool wx = r3[0] == 0.0f;
            same = same && wx;
            bool wy = r3[1] == 0.0f;
            same = same && wy;
            bool wz = r3[2] == 0.0f;
            same = same && wz;
            srt.m_IsIdentity = same;
            member->m_Model->m_Visible = true;
            if (member->m_EventShow) {
                member->m_EventShow = false;
            }
        }
    }
}

/** The handle's item, or null. */
// FAKE: ItemHandle::get() written out, with the object an Item from the start.
static item::Item* GetThrownItem(const item::ItemHandle& handle) {
    if (handle.m_Index == util::HANDLE_INDEX_NONE) {
        return nullptr;
    }
    util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
    item::Item* item = static_cast<item::Item*>(slot.object);
    if (item == nullptr) {
        return nullptr;
    }
    return slot.serial == handle.m_Serial ? item : nullptr;
}

/**
 * Stops the animations of all of the item's channels (a function of its own: the lookup of its
 * argument keeps its null path in dispItem).
 */
static void DestroyItemAnimes(item::Item* item) {
    for (u64 i = 0; item->m_ModelLoads.m_AnimeNames.size() > i; i++) {
        if (!item->m_ModelLoads.m_AnimeNames[i].empty()) {
            item->m_ModelLoads.m_AnimeNames[i] = "";
            item->m_ModelLoads.m_Model.get()->destroyAnime(static_cast<s32>(i));
        }
    }
}

/**
 * Places the models of the thrown items (the rubbish is a map object, a coin or an item an item model), and
 * hides or releases those no longer drawn.
 */
void AudienceWork::dispItem() {
    f32 coinOffset = sac::GetParam("THROW_COIN_OFFSET_HEIGHT") / 10.0f;
    AudienceItem* item = m_Items;
    for (s32 i = 0; i < AUDIENCE_ITEM_MAX; i++, item++) {
        item::ItemHandle& itemHandle = item->m_Item;
        mobj::MobjHandle& mobjHandle = item->m_Mobj;
        unit::ModelHandle& unitModelHandle = item->m_UnitModel;
        u32 flags = item->m_Flags;
        if ((flags & (BATTLE_AUDIENCEITEM_FLAG_ENABLE | BATTLE_AUDIENCEITEM_FLAG_DRAW)) !=
            (BATTLE_AUDIENCEITEM_FLAG_ENABLE | BATTLE_AUDIENCEITEM_FLAG_DRAW)) {
            if (chr::Chr* mobjChr = mobjHandle.get()) {
                if (flags & BATTLE_AUDIENCEITEM_FLAG_ENABLE) {
                    mobjChr->hide();
                } else {
                    mobjChr->remove();
                    mobjHandle.reset();
                }
            } else if (chr::Chr* unitModelChr = unitModelHandle.get()) {
                if (flags & BATTLE_AUDIENCEITEM_FLAG_ENABLE) {
                    unitModelChr->hide();
                } else {
                    unitModelChr->remove();
                    unitModelHandle.reset();
                }
            } else if (chr::Chr* itemChr = itemHandle.get()) {
                if (flags & BATTLE_AUDIENCEITEM_FLAG_ENABLE) {
                    itemChr->hide();
                } else {
                    itemChr->remove();
                    itemHandle.reset();
                }
            }
            continue;
        }
        if (item->m_ItemNo == nullptr || std::strcmp(item->m_ItemNo, "ITEM_NULL") == 0) {
            continue;
        }
        // The trash is a map object of the stage's guests, anything else an item model.
        const char* mobjName = nullptr;
        if (std::strcmp(item->m_ItemNo, "ITEM_TRASH_BRICK") == 0) {
            mobjName = "Mobj_StgGuestStone_btl";
        } else if (std::strcmp(item->m_ItemNo, "ITEM_TRASH_EMPTY_CAN") == 0) {
            mobjName = "Mobj_StgGuestCan_btl";
        } else if (std::strcmp(item->m_ItemNo, "ITEM_TRASH_BONE") == 0) {
            mobjName = "Mobj_StgGuestBone_btl";
        } else if (std::strcmp(item->m_ItemNo, "ITEM_TRASH_HAMMER") == 0) {
            mobjName = "Mobj_StgGuestHammer_btl";
        }
        if (mobjName != nullptr) {
            if (!mobjHandle.isValid()) {
                mobjHandle = static_cast<mobj::Manager*>(g_BattleWork->m_MobjManager)->entry(item->m_ItemNo, mobjName);
            }
            if (item->m_Flags & AUDIENCE_ITEM_FLAG_DROP) {
                f32 step = pouch::g_PouchData->fieldTimeStep;
                item->m_Position.set_y(item->m_Position.get_y() - step);
                if (item->m_Position.get_y() < -35.0f) {
                    item->m_Flags = 0;
                }
            }
            mobj::Mobj* mobj;
            f32 x;
            f32 y;
            if (std::strcmp(item->m_ItemNo, "ITEM_TRASH_HAMMER") == 0 ||
                std::strcmp(item->m_ItemNo, "ITEM_TRASH_BONE") == 0) {
                mobj = mobjHandle.get();
                x = item->m_Position.get_x() * ui::g_DispScale;
                y = item->m_Position.get_y() * ui::g_DispScale + 1.0f;
            } else {
                mobj = mobjHandle.get();
                x = item->m_Position.get_x() * ui::g_DispScale;
                y = item->m_Position.get_y() * ui::g_DispScale;
            }
            mobj->m_Position = math::Vec3(x, y, item->m_Position.get_z() * ui::g_DispScale);
            math::Vec3& mobjScale = mobjHandle.get()->m_Scale;
            mobjScale._v = nn::util::neon::VectorSetLanes(item->m_Scale, item->m_Scale, item->m_Scale);
            mobjHandle.get()->m_Rot.Set(0.0f, 0.0f, item->m_RotateZ);
            mobjHandle.get()->show();
        } else {
            if (GetThrownItem(itemHandle) == nullptr) {
                itemHandle = static_cast<item::Manager*>(g_BattleWork->m_ItemManager)->entry(0.0f, item->m_ItemNo, item->m_ItemNo);
            }
            f32 ofs = 0.0f;
            if (std::strcmp(item->m_ItemNo, "ITEM_USE_COIN") == 0) {
                ofs += coinOffset;
            }
            math::Vec3& itemPos = itemHandle.unchecked()->m_Position;
            itemPos = math::Vec3(item->m_Position.get_x() * ui::g_DispScale,
                                 item->m_Position.get_y() * ui::g_DispScale + ofs,
                                 ui::g_DispScale * item->m_Position.get_z());
            math::Vec3& itemScale = itemHandle.get()->m_Scale;
            itemScale._v = nn::util::neon::VectorSetLanes(item->m_Scale, item->m_Scale, item->m_Scale);
            itemHandle.get()->m_Rot.Set(0.0f, 0.0f, item->m_RotateZ);
            DestroyItemAnimes(itemHandle.get());
            itemHandle.get()->show();
        }
    }
}

// ----------------------------------------------------------------------
// The stage (StageData, StageWork)
// ----------------------------------------------------------------------

void StageData::init() {
    m_Flags = 0;
    m_Size = math::Vec3Static::Zero();
    m_AudienceArea = math::Vec3Static::Zero();
    m_Flags = 0;
    m_Size = math::Vec3(290.0f, 200.0f, 90.0f);
    m_AudienceArea = math::Vec3(290.0f, -50.0f, 200.0f);
    g_BattleWork->m_StageWork->init();
}

void StageData::changeSubRenderParams(const char* id, f32 msec) {
    gfx::g_Manager->m_Renderer->changeSubRenderParams(std::string(id), msec * 0.001f, 0, 0);
    strcpy(m_PrevSubRenderParams, m_SubRenderParams);
    strcpy(m_SubRenderParams, id);
}

/** The height of the floor under `pos`. */
f32 GetFloorHeightAt(const math::Vec3& pos) {
    StageData* stage = g_BattleWork->m_StageData;
    return stage->m_Depth >= pos.get_z() ? 0.0f : stage->m_AudienceAreaHeight;
}

f32 GetHeightOnFloor(const math::Vec3& pos, f32 offset, f32 limit) {
    f32 y = pos.get_y();
    StageData* stage = g_BattleWork->m_StageData;
    f32 depth = stage->m_Depth;
    y += offset;
    f32 floor = depth >= pos.get_z() ? 0.0f : stage->m_AudienceAreaHeight;
    if (floor <= limit && y < floor) {
        y = floor;
    }
    return y;
}

s32 StageWork::findObject(const char* name) {
    for (s32 i = 0; i < STAGE_OBJECT_MAX; i++) {
        if (m_Objects[i].m_Id != 0 && std::strcmp(m_Objects[i].m_FixData->m_Name, name) == 0) {
            return i;
        }
    }
    return -1;
}

/**
 * The stage's own objects (in this order): their names, kinds, belongings and places. The nozzles, speakers
 * and floor only lend their names (StageWork::init takes their data from the stage data of the stage set);
 * the spotlight and the cover are used as they are.
 */
static StageObjectFixData s_NozzleFixData[2] = {
    {"nozzle_l", stage::BTLOBJ_TYPE_NOZZLE, stage::BTLBGSETBELONG_NOZZLE, "nozzle_l", {}, {-100.0f, 0.0f, 90.0f}},
    {"nozzle_r", stage::BTLOBJ_TYPE_NOZZLE, stage::BTLBGSETBELONG_NOZZLE, "nozzle_r", {}, {100.0f, 0.0f, 90.0f}},
};
/** The spotlights, ended by an entry without a name. */
static StageObjectFixData s_SpotlightFixData[2] = {
    {"spotlight", stage::BTLOBJ_TYPE_SPOT_LIGHT, stage::BTLBGSETBELONG_SPOT_LIGHT, "spotlight1", {}, {0.0f, 240.0f, 0.0f}},
    {nullptr, stage::BTLOBJ_TYPE_SPOT_LIGHT, stage::BTLBGSETBELONG_SPOT_LIGHT, "spotlight2"},
};
static StageObjectFixData s_CoverFixData = {
    "cover", STAGE_OBJECT_TYPE_COVER, stage::BTLBGSETBELONG_LIGHTING + 1, "cover", {}, {0.0f, -50.0f, -546.0f}};
/** The speakers of the gymnasium and the small theatre. */
static StageObjectFixData s_SpeakerFixData[2] = {
    {"speaker_l", stage::BTLOBJ_TYPE_SPEAKER, stage::BTLBGSETBELONG_SPEAKER, "speaker", {}, {-210.0f, 0.0f, 84.0f}},
    {"speaker_r", stage::BTLOBJ_TYPE_SPEAKER, stage::BTLBGSETBELONG_SPEAKER, "speaker", {}, {210.0f, 0.0f, 84.0f}},
};
/** The speakers of the large theatre. */
static StageObjectFixData s_TheaterSpeakerFixData[2] = {
    {"speaker_l", stage::BTLOBJ_TYPE_SPEAKER, stage::BTLBGSETBELONG_SPEAKER, "speaker", {}, {-140.0f, 266.0f, 84.0f}},
    {"speaker_r", stage::BTLOBJ_TYPE_SPEAKER, stage::BTLBGSETBELONG_SPEAKER, "speaker", {}, {140.0f, 266.0f, 84.0f}},
};
static StageObjectFixData s_FloorFixData = {"floor", stage::BTLOBJ_TYPE_FLOOR, stage::BTLBGSETBELONG_FLOOR, "floor"};
/** The stage data of each stage set. */
static const char* s_StageDataNames[4] = {"bti_01", "bti_02", "bti_03", "bti_04"};

}  // namespace btl
}  // namespace wld

/** Names `object` (as in src/script/btl.cpp; the class is complete here). */
inline wld::btl::mobj::MobjHandle::MobjHandle(Mobj* object) : Handle<Mobj>(object) {}

namespace wld {
namespace btl {

/** The battle map object called `name` that is live, or null. */
// FAKE: in another file (handles.cpp), so that the compiler does not see its code here.
mobj::Mobj* FindStageMobj(const char* name);

/** The first of the `num` stage objects `objects` not in use (m_Id below 1), or null. */
inline StageObject* FindFreeObject(StageObject* objects, s32 num) {
    for (s32 i = 0; i < num; i++) {
        if (objects[i].m_Id < 1) {
            return &objects[i];
        }
    }
    return nullptr;
}

namespace mobj {
/** Sets the speed of the animation on channel `index` of `mobj`'s render object (mobj.cpp). */
void SetAnimeSpeedOf(Mobj* mobj, f32 speed, s32 index);
}  // namespace mobj

namespace {

/** The object called `name` of the stage data `stage` (which has it: the search has no end). */
inline StageObjectFixData* FindStageFixData(const char* name, const char* stage) {
    StageObjectFixData* fixes = data::GetBattleStageData(stage)->m_Objects;
    s32 i = 0;
    while (std::strcmp(fixes[i].m_Name, name) != 0) {
        i++;
    }
    return &fixes[i];
}

/** The last transform of a new object, out of reach so that StageWork::main moves its map object at once. */
inline void ResetLastTransform(StageObject* object) {
    const math::Vec3 away(999.0f, 999.0f, 999.0f);
    object->m_LastPosition = away;
    object->m_LastOffsetPosition = away;
    object->m_LastRotation = away;
    object->m_LastShake = away;
}

/**
 * Puts `object` (number `id`) to use with `fix`: its belonging and position from the data, no
 * rotation.
 */
inline void SetupObject(StageObject* object, const StageObjectFixData* fix, s32 id) {
    object->m_FixData = fix;
    object->m_Belong = fix->m_Belong;
    object->m_Id = id;
    object->m_Position = fix->m_Position;
    object->m_Rotation = math::Vec3(0.0f, 0.0f, 0.0f);
    ResetLastTransform(object);
}

/**
 * Puts `object` (number `id`) to use with `fix`: its belonging, position and rotation from the
 * data.
 */
inline void SetupTurnedObject(StageObject* object, const StageObjectFixData* fix, s32 id) {
    object->m_FixData = fix;
    object->m_Belong = fix->m_Belong;
    object->m_Id = id;
    object->m_Position = fix->m_Position;
    object->m_Rotation = fix->m_Rotation;
    ResetLastTransform(object);
}

/** Holds channel 0 of `object`'s map object at `frame`. */
inline void HoldFrame(StageObject* object, f32 frame) {
    object->m_Mobj->m_ModelLoads.m_Model->setAnimeFrame(frame, 0);
    mobj::SetAnimeSpeedOf(object->m_Mobj.operator->(), 0.0f, 0);
}

/**
 * Runs the function `func` of the stage's script as the event `name` in `event` when `count`
 * objects of its area exist and the set names a function.
 */
inline void RunCtrlEvent(as::ContextHandle& event, s32 count, const char* const& funcName, const char* name) {
    if (count > 0) {
        const char* func = funcName;
        if (func != nullptr && func[0] != '\0') {
            event = unit::RunEvent(g_StageScript.getAs<res::ResScript>(), name, 0, func, 0);
        }
    }
}

}  // namespace

/** The lighting rig's entry in a stage set's stage data (null without one). */
static inline StageObjectFixData* FindLightingData(const char* stage) {
    data::BattleStageData* data = data::GetBattleStageData(stage);
    for (s32 i = 0; i < static_cast<s32>(data->m_ObjectNum); i++) {
        if (std::strcmp(data->m_Objects[i].m_Name, "lighting") == 0) {
            return &data->m_Objects[i];
        }
    }
    return nullptr;
}

/**
 * The stage's set-up for a battle: the stage objects of the battle set (the background walls with their
 * sides), the nozzles, spotlight, seats, curtains, cover, rope, speakers, floor and lighting rig of the stage
 * set, each holding its first pose, then the stage's scripts and the walls that count as down from the start.
 */
void StageWork::init() {
    const BgSetAttackData* bgSet = g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack;
    u32 partNum = bgSet->m_MobjNum;
    BgSetMobj* parts = bgSet->m_Mobjs;
    s32 set = pouch::g_PouchData->batStageSet;
    for (s32 i = 0; i < STAGE_OBJECT_MAX; i++) {
        m_Objects[i].clear();
    }

    // The attack data of the stage set (data_Nozzle) and its falling objects (data_FallObj, a
    // table ended by an entry without a frame weapon).
    u16 attackSet = pouch::g_PouchData->batStageSet;
    if (attackSet <= 3) {
        const StageAttackData* attack = static_cast<const StageAttackData*>(
            data::g_NozzleDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
        m_AttackData = &attack[attackSet];
    } else {
        m_AttackData = nullptr;
    }
    s32 fallSet = pouch::g_PouchData->batStageSet;
    fs::ElfFile* fallFile = data::g_FallObjDataRes.isValid()
                                ? data::g_FallObjDataRes.getAs<res::ResElf>()->m_File
                                : nullptr;
    const StageFallData* fall = static_cast<const StageFallData*>(fallFile->getSymbol("wld::btl::data::s_Data"));
    const StageFallData* fallData = nullptr;
    for (s32 i = 0; fall->m_FrameWeapon != nullptr; i++, fall++) {
        if (i == fallSet) {
            fallData = fall;
            break;
        }
    }
    m_FallData = fallData;
    m_FogTurnCountP = 0;
    m_FogTurnCountE = 0;
    m_NozzleType = -1;

    // The battle set's own objects. Its curtain and lighting entries only give their timing (and
    // the curtain's pattern); every other entry becomes a stage object, the walls with their side
    // after their x position (left: the player's, right: the enemies', centre: both).
    s32 id = 1;
    s32 counts[stage::BTLBGSETBELONG_C + 1] = {};
    u32 lightingDelay = 0;
    u32 curtainDelay = 60;
    // FAKE: the flag in a struct, so that the loop's own copy (below) is stored as a byte.
    struct IronFrameFlag {
        bool m_Set;
    };
    IronFrameFlag hasIronFrame = {false};
    const char* curtainPattern = "Ptn1";
    if (parts != nullptr) {
        // FAKE: the loop sets its own flag through a reference, which settles the order in which the
        // variables are cleared.
        IronFrameFlag iron = {false};
        bool& ironFrame = iron.m_Set;
        u32 left = partNum;
        for (; left != 0; left--, parts++) {
        retry:
            if (parts->m_Belong != stage::BTLBGSETBELONG_LIGHTING) {
                BgSetMobj* part = parts;
                if (part->m_Belong == stage::BTLBGSETBELONG_CURTAIN) {
                    curtainDelay = part->m_OpenDelay;
                    if (part->m_Kind == stage::BTLOBJ_TYPE_CURTAIN) {
                        const char* pattern;
                        switch (static_cast<u16>(set)) {
                        case STAGE_SET_GYMNASIUM:
                            pattern = part->m_PatternNames[0];
                            break;
                        case STAGE_SET_SMALL_THEATER:
                            pattern = part->m_PatternNames[1];
                            break;
                        case STAGE_SET_LARGE_THEATER:
                            pattern = part->m_PatternNames[2];
                            break;
                        case STAGE_SET_OPERA_HOUSE:
                            pattern = part->m_PatternNames[3];
                            break;
                        default:
                            pattern = nullptr;
                            break;
                        }
                        if (pattern != nullptr && pattern[0] != '\0') {
                            curtainPattern = pattern;
                        }
                    }
                    continue;
                }
                StageObject* object = FindFreeObject(m_Objects, STAGE_OBJECT_MAX);
                if (object == nullptr) {
                    break;
                }
                object->m_FixData = part;
                s32 belong = part->m_Belong;
                object->m_Belong = belong;
                object->m_Id = id;
                switch (belong) {
                case stage::BTLBGSETBELONG_A1:
                    // P (left), E (right) or PE (centre) after the x position, kept in the data too.
                    if (part->m_Position.get_x() == 0.0f) {
                        object->m_Belong = stage::BTLBGSETBELONG_A1PE;
                        part->m_Belong = stage::BTLBGSETBELONG_A1PE;
                        counts[stage::BTLBGSETBELONG_A1PE]++;
                    } else if (part->m_Position.get_x() < 0.0f) {
                        object->m_Belong = stage::BTLBGSETBELONG_A1P;
                        part->m_Belong = stage::BTLBGSETBELONG_A1P;
                        counts[stage::BTLBGSETBELONG_A1P]++;
                    } else {
                        object->m_Belong = stage::BTLBGSETBELONG_A1E;
                        part->m_Belong = stage::BTLBGSETBELONG_A1E;
                        counts[stage::BTLBGSETBELONG_A1E]++;
                    }
                    break;
                case stage::BTLBGSETBELONG_A2:
                    // P (left), E (right) or PE (centre) after the x position, kept in the data too.
                    if (part->m_Position.get_x() == 0.0f) {
                        object->m_Belong = stage::BTLBGSETBELONG_A2PE;
                        part->m_Belong = stage::BTLBGSETBELONG_A2PE;
                        counts[stage::BTLBGSETBELONG_A2PE]++;
                    } else if (part->m_Position.get_x() < 0.0f) {
                        object->m_Belong = stage::BTLBGSETBELONG_A2P;
                        part->m_Belong = stage::BTLBGSETBELONG_A2P;
                        counts[stage::BTLBGSETBELONG_A2P]++;
                    } else {
                        object->m_Belong = stage::BTLBGSETBELONG_A2E;
                        part->m_Belong = stage::BTLBGSETBELONG_A2E;
                        counts[stage::BTLBGSETBELONG_A2E]++;
                    }
                    break;
                case stage::BTLBGSETBELONG_A2R:
                    // P (left), E (right) or PE (centre) after the x position, kept in the data too.
                    if (part->m_Position.get_x() == 0.0f) {
                        object->m_Belong = stage::BTLBGSETBELONG_A2RPE;
                        part->m_Belong = stage::BTLBGSETBELONG_A2RPE;
                        counts[stage::BTLBGSETBELONG_A2RPE]++;
                    } else if (part->m_Position.get_x() < 0.0f) {
                        object->m_Belong = stage::BTLBGSETBELONG_A2RP;
                        part->m_Belong = stage::BTLBGSETBELONG_A2RP;
                        counts[stage::BTLBGSETBELONG_A2RP]++;
                    } else {
                        object->m_Belong = stage::BTLBGSETBELONG_A2RE;
                        part->m_Belong = stage::BTLBGSETBELONG_A2RE;
                        counts[stage::BTLBGSETBELONG_A2RE]++;
                    }
                    break;
                case stage::BTLBGSETBELONG_B:
                    // P (left), E (right) or PE (centre) after the x position, kept in the data too.
                    if (part->m_Position.get_x() == 0.0f) {
                        object->m_Belong = stage::BTLBGSETBELONG_BPE;
                        part->m_Belong = stage::BTLBGSETBELONG_BPE;
                        counts[stage::BTLBGSETBELONG_BPE]++;
                    } else if (part->m_Position.get_x() < 0.0f) {
                        object->m_Belong = stage::BTLBGSETBELONG_BP;
                        part->m_Belong = stage::BTLBGSETBELONG_BP;
                        counts[stage::BTLBGSETBELONG_BP]++;
                    } else {
                        object->m_Belong = stage::BTLBGSETBELONG_BE;
                        part->m_Belong = stage::BTLBGSETBELONG_BE;
                        counts[stage::BTLBGSETBELONG_BE]++;
                    }
                    break;
                case stage::BTLBGSETBELONG_A1P:
                    counts[stage::BTLBGSETBELONG_A1P]++;
                    break;
                case stage::BTLBGSETBELONG_A1E:
                    counts[stage::BTLBGSETBELONG_A1E]++;
                    break;
                case stage::BTLBGSETBELONG_A1PE:
                    counts[stage::BTLBGSETBELONG_A1PE]++;
                    break;
                case stage::BTLBGSETBELONG_A2P:
                    counts[stage::BTLBGSETBELONG_A2P]++;
                    break;
                case stage::BTLBGSETBELONG_A2E:
                    counts[stage::BTLBGSETBELONG_A2E]++;
                    break;
                case stage::BTLBGSETBELONG_A2PE:
                    counts[stage::BTLBGSETBELONG_A2PE]++;
                    break;
                case stage::BTLBGSETBELONG_A2RP:
                    counts[stage::BTLBGSETBELONG_A2RP]++;
                    break;
                case stage::BTLBGSETBELONG_A2RE:
                    counts[stage::BTLBGSETBELONG_A2RE]++;
                    break;
                case stage::BTLBGSETBELONG_A2RPE:
                    counts[stage::BTLBGSETBELONG_A2RPE]++;
                    break;
                case stage::BTLBGSETBELONG_BP:
                    counts[stage::BTLBGSETBELONG_BP]++;
                    break;
                case stage::BTLBGSETBELONG_BE:
                    counts[stage::BTLBGSETBELONG_BE]++;
                    break;
                case stage::BTLBGSETBELONG_BPE:
                    counts[stage::BTLBGSETBELONG_BPE]++;
                    break;
                case stage::BTLBGSETBELONG_C:
                    counts[stage::BTLBGSETBELONG_C]++;
                    break;
                case stage::BTLBGSETBELONG_IRON_FRAME:
                    // The iron frame is half as deep.
                    ironFrame = true;
                    object->m_Scale = math::Vec3(object->m_Scale.get_x(), object->m_Scale.get_y(), 0.5f);
                    break;
                }
                // Where the object stands: its data's position (the iron frame 70 higher); a nozzle and
                // the props from the curtain on stay at the origin.
                belong = object->m_Belong;
                switch (belong) {
                case stage::BTLBGSETBELONG_A1:
                case stage::BTLBGSETBELONG_A1P:
                case stage::BTLBGSETBELONG_A1E:
                case stage::BTLBGSETBELONG_A1PE:
                case stage::BTLBGSETBELONG_A2:
                case stage::BTLBGSETBELONG_A2P:
                case stage::BTLBGSETBELONG_A2E:
                case stage::BTLBGSETBELONG_A2PE:
                case stage::BTLBGSETBELONG_A2R:
                case stage::BTLBGSETBELONG_A2RP:
                case stage::BTLBGSETBELONG_A2RE:
                case stage::BTLBGSETBELONG_A2RPE:
                case stage::BTLBGSETBELONG_SPOT_LIGHT:
                    object->m_Position = part->m_Position;
                    break;
                case stage::BTLBGSETBELONG_B:
                case stage::BTLBGSETBELONG_BP:
                case stage::BTLBGSETBELONG_BE:
                case stage::BTLBGSETBELONG_BPE:
                case stage::BTLBGSETBELONG_C:
                    object->m_Position = part->m_Position;
                    break;
                case stage::BTLBGSETBELONG_IRON_FRAME:
                    object->m_Position = part->m_Position + math::Vec3(0.0f, 70.0f, 0.0f);
                    break;
                }
                ResetLastTransform(object);
                object->m_Rotation = math::Vec3(0.0f, 0.0f, 0.0f);
                object->m_Mobj = mobj::MobjHandle(FindStageMobj(part->m_Name));
                object->m_Shown = true;

                // A flipped object's decal faces the other way.
                if (object->m_FixData->m_FlipSide) {
                    gfx::models::DefaultObj* obj = object->m_Mobj->m_ModelLoads.m_Model->getCurrentObj();
                    if (obj != nullptr) {
                        if (gfx::lct::Locator* decal = obj->m_Locators->find("Evt_Decal")) {
                            decal->m_Scale->setX(-1.0f);
                            decal->m_IsEnabled = true;
                        }
                    }
                }

                // The walls start held at the start of their opening, on their stage set's animation,
                // with their pre-opening light.
                // FAKE: emits nothing; it settles which of the variables the compiler keeps at hand.
                belong = object->m_Belong;
                FAKE_NEW_BLOCK();
                if (static_cast<u32>(belong) <= stage::BTLBGSETBELONG_C) {
                    if (mobj::Mobj* mobj = object->m_Mobj.get()) {
                        mobj->changeAnime("展開", 0, 0.0f, false, false);
                        HoldFrame(object, 0.0f);
                        const StageObjectFixData* fix = object->m_FixData;
                        if (fix->m_SetAnimeChannel != 0) {
                            switch (static_cast<u16>(set)) {
                            case STAGE_SET_GYMNASIUM:
                                object->m_Mobj->changeAnime(fix->m_SetAnimeS, fix->m_SetAnimeChannel, 0.0f, false,
                                                            false);
                                break;
                            case STAGE_SET_SMALL_THEATER:
                                object->m_Mobj->changeAnime(fix->m_SetAnimeM, fix->m_SetAnimeChannel, 0.0f, false,
                                                            false);
                                break;
                            case STAGE_SET_LARGE_THEATER:
                                object->m_Mobj->changeAnime(fix->m_SetAnimeL, fix->m_SetAnimeChannel, 0.0f, false,
                                                            false);
                                break;
                            case STAGE_SET_OPERA_HOUSE:
                                object->m_Mobj->changeAnime(fix->m_SetAnimeMax, fix->m_SetAnimeChannel, 0.0f, false,
                                                            false);
                                break;
                            }
                        }
                        mobj = object->m_Mobj.operator->();
                        if (mobj->m_ModelLoads.hasAnime("展開前ライト", mobj->m_ModelLoads.m_ModelStyle, true)) {
                            mobj = object->m_Mobj.get();
                            mobj->changeLightAnime(mobj->getMotionAnimeName("展開前ライト"), 0);
                        }
                    }
                }
                id++;
            } else {
                lightingDelay = parts->m_OpenDelay;
                parts++;
                if (--left == 0) {
                    break;
                }
                goto retry;
            }
        }
        hasIronFrame = iron;
        // FAKE: emit nothing; they keep the store of the flag before the reads that follow.
        FAKE_BARRIER();
        FAKE_BARRIER();
    }

    // One variable each for all the props below: how many locals follow the battle set's loop decides the
    // order of the loop's zeroes.
    StageObject* object;
    mobj::Mobj* mobj;
    StageObjectFixData* curtain;
    // The nozzles, from stage set 1 on and without the badge switch; otherwise their
    // map objects hide.
    const StageObjectFixData* fix = nullptr;
    if (pouch::g_PouchData->batStageSet < 1 || (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH)) {
        if ((mobj = util::GetRegistered(FindStageMobj("nozzle_l"))) != nullptr) {
            mobj->hide();
        }
        if ((mobj = util::GetRegistered(FindStageMobj("nozzle_r"))) != nullptr) {
            mobj->hide();
        }
    } else {
        // The second name is that of the stage data's entry after the first one found.
        fix = s_NozzleFixData;
        for (const s32 end = id + 2; id != end; id++, fix++) {
            object = FindFreeObject(m_Objects, STAGE_OBJECT_MAX);
            if (object == nullptr) {
                break;
            }
            fix = FindStageFixData(fix->m_Name, s_StageDataNames[set]);
            SetupTurnedObject(object, fix, id);
            object->m_Mobj = mobj::MobjHandle(FindStageMobj(fix->m_Name));
            object->m_Shown = true;
        }
    }

    // The spotlights, hidden (the last object is taken when none is free).
    s32 j;
    for (j = 0; s_SpotlightFixData[j].m_Name != nullptr; j++) {
        StageObjectFixData* spot = &s_SpotlightFixData[j];
        s32 i = 0;
        while (m_Objects[i].m_Id > 0 && i < STAGE_OBJECT_MAX - 1) {
            i++;
        }
        object = &m_Objects[i];
        SetupObject(object, spot, id);
        object->m_Mobj = mobj::MobjHandle(FindStageMobj(spot->m_Name));
        object->m_Shown = false;
        object->m_Flags |= STAGE_OBJECT_FLAG_HIDE;
        id++;
    }

    // The name of the stage set's data, for all of the props that follow.
    const char* const& stageName = s_StageDataNames[set];

    // The seats: held at the start of their opening, or still with BATTLESET_FLAG_SEAT_STILL.
    if ((object = FindFreeObject(m_Objects, STAGE_OBJECT_MAX)) != nullptr) {
        SetupObject(object, FindStageFixData("seat", stageName), id);
        object->m_Mobj = mobj::MobjHandle(FindStageMobj(object->m_FixData->m_Name));
        if ((mobj = object->m_Mobj.get()) != nullptr) {
            if (!(g_BattleWork->m_FieldBattleInfo->m_SetData->m_Flags & BATTLESET_FLAG_SEAT_STILL)) {
                mobj->changeAnime("展開", 0, 0.0f, false, false);
                HoldFrame(object, 0.0f);
            } else {
                mobj->changeAnime("静止", 0, 0.0f, false, false);
            }
        }
        object->m_Shown = true;
        id++;
    }

    // The curtain: the battle set's timing and pattern (channel 2), held at the start of its
    // opening, its middle drop down (channel 1).
    const bool hasPattern = curtainPattern != nullptr;
    if ((object = FindFreeObject(m_Objects, STAGE_OBJECT_MAX)) != nullptr) {
        curtain = FindStageFixData("curtain", stageName);
        curtain->m_Kind = stage::BTLOBJ_TYPE_CURTAIN;
        curtain->m_OpenDelay = curtainDelay;
        SetupObject(object, curtain, id);
        object->m_Mobj = mobj::MobjHandle(FindStageMobj(object->m_FixData->m_Name));
        if ((mobj = object->m_Mobj.get()) != nullptr) {
            mobj->changeAnime("展開", 0, 0.0f, false, false);
            HoldFrame(object, 0.0f);
            object->m_Mobj->changeAnime("下がった状態(真ん中の緞帳)", 1, 0.0f, false, false);
            if (hasPattern) {
                object->m_Mobj->changeAnime(curtainPattern, 2, 0.0f, false, false);
            }
        }
        object->m_Shown = true;
        id++;
    }

    // The cover over the back of the stage.
    if ((object = FindFreeObject(m_Objects, STAGE_OBJECT_MAX)) != nullptr) {
        SetupObject(object, &s_CoverFixData, id);
        object->m_Mobj = mobj::MobjHandle(FindStageMobj(object->m_FixData->m_Name));
        object->m_Shown = true;
        id++;
    }

    // The back curtain, held open (frame 999) and hidden.
    if ((object = FindFreeObject(m_Objects, STAGE_OBJECT_MAX)) != nullptr) {
        curtain = FindStageFixData("curtain_b", stageName);
        curtain->m_Kind = STAGE_OBJECT_TYPE_BACK_CURTAIN;
        SetupObject(object, curtain, id);
        object->m_Mobj = mobj::MobjHandle(FindStageMobj(object->m_FixData->m_Name));
        if ((mobj = object->m_Mobj.get()) != nullptr) {
            mobj->changeAnime("開く", 0, 0.0f, false, false);
            HoldFrame(object, 999.0f);
        }
        object->m_Shown = true;
        object->m_Flags |= STAGE_OBJECT_FLAG_HIDE;
        id++;
    }

    // The rope trap, still.
    if ((object = FindFreeObject(m_Objects, STAGE_OBJECT_MAX)) != nullptr) {
        SetupObject(object, FindStageFixData("rope", stageName), id);
        object->m_Mobj = mobj::MobjHandle(FindStageMobj(object->m_FixData->m_Name));
        if ((mobj = object->m_Mobj.get()) != nullptr) {
            mobj->changeAnime("静止", 0, 0.0f, false, false);
            HoldFrame(object, 0.0f);
        }
        object->m_Shown = true;
        id++;
    }

    // The speakers, still and turned towards the stage (the opera house has none). The gymnasium also shows
    // the decal of each side and lights the cone of the left speaker only; the large theatre lights the inner
    // and outer cones of the left one only.
    f32 theaterRotY = 10.0f;
    fix = nullptr;
    if (set == STAGE_SET_GYMNASIUM) {
        fix = s_SpeakerFixData;
    } else if (set == STAGE_SET_SMALL_THEATER) {
        fix = s_SpeakerFixData;
    } else if (set == STAGE_SET_LARGE_THEATER) {
        fix = s_TheaterSpeakerFixData;
    }
    if (fix != nullptr) {
        // As for the nozzles, the second name is that of the entry after the first one found.
        for (s32 i = 0; i < 2; i++, fix++) {
            object = FindFreeObject(m_Objects, STAGE_OBJECT_MAX);
            if (object == nullptr) {
                break;
            }
            if (set == STAGE_SET_GYMNASIUM) {
                object->m_Rotation.set_y(i == 0 ? 20.0f : -20.0f);
            } else if (set == STAGE_SET_SMALL_THEATER) {
                object->m_Rotation.set_y(0.0f);
            } else if (set == STAGE_SET_LARGE_THEATER) {
                object->m_Rotation.set_y(theaterRotY);
            }
            fix = FindStageFixData(fix->m_Name, stageName);
            SetupTurnedObject(object, fix, id);
            object->m_Mobj = mobj::MobjHandle(FindStageMobj(fix->m_Name));
            if ((mobj = object->m_Mobj.get()) != nullptr) {
                mobj->changeAnime("静止", 0, 0.0f, false, false);
                HoldFrame(object, 0.0f);
                if (set == STAGE_SET_GYMNASIUM) {
                    mobj = object->m_Mobj.get();
                    if (object->m_Position.get_x() < 0.0f) {
                        mobj->changeAnime("Decal_L", 1, 0.0f, false, false);
                        object->m_Mobj->setBakeFade("Mt_Speaker", 1.0f);
                    } else {
                        mobj->changeAnime("Decal_R", 1, 0.0f, false, false);
                        object->m_Mobj->setBakeFade("Mt_Speaker", 0.0f);
                    }
                } else if (set == STAGE_SET_LARGE_THEATER) {
                    const bool isLeft = object->m_Position.get_x() < 0.0f;
                    mobj = object->m_Mobj.get();
                    if (isLeft) {
                        mobj->setBakeFade("Mt_SpeakerBIn", 1.0f);
                        object->m_Mobj.get()->setBakeFade("Mt_SpeakerBOut", 1.0f);
                    } else {
                        mobj->setBakeFade("Mt_SpeakerBIn", 0.0f);
                        object->m_Mobj.get()->setBakeFade("Mt_SpeakerBOut", 0.0f);
                    }
                }
            }
            object->m_Shown = true;
            id++;
            theaterRotY = -10.0f;
        }
    } else {
        FindStageMobj("speaker_l")->hide();
        FindStageMobj("speaker_r")->hide();
    }

    // The floor, still, with its stage set's pattern on channel 1 (切り替え1 to 4); its 39 floor
    // locators ("Lct_Floor1" on) are made.
    fix = &s_FloorFixData;
    if ((object = FindFreeObject(m_Objects, STAGE_OBJECT_MAX)) != nullptr) {
        fix = FindStageFixData(fix->m_Name, stageName);
        SetupObject(object, fix, id);
        object->m_Mobj = mobj::MobjHandle(FindStageMobj(object->m_FixData->m_Name));
        if ((mobj = object->m_Mobj.get()) != nullptr) {
            mobj->changeAnime("静止", 0, 0.0f, false, false);
            HoldFrame(object, 0.0f);
            const char* pattern;
            if (set == STAGE_SET_GYMNASIUM) {
                pattern = "切り替え1";
            } else if (set == STAGE_SET_SMALL_THEATER) {
                pattern = "切り替え2";
            } else if (set == STAGE_SET_LARGE_THEATER) {
                pattern = "切り替え3";
            } else {
                pattern = "切り替え4";
            }
            object->m_Mobj->changeAnime(pattern, 1, 0.0f, false, false);
            object->m_Mobj->m_ModelLoads.m_Model->setAnimeFrame(0.0f, 0);
            mobj::SetAnimeSpeedOf(object->m_Mobj.operator->(), 0.0f, 0);
        }
        for (s32 i = 1; i < 40; i++) {
            char name[0x100];
            std::sprintf(name, "Lct_Floor%d", i);
            if (gfx::models::DefaultObj* obj = object->m_Mobj->m_ModelLoads.m_Model->getCurrentObj()) {
                obj->m_Locators->find(name);
            }
        }
        object->m_Shown = true;
        id++;
        fix++;
    }

    // The lighting rig of stage sets 1 to 3, from its set's own stage data, stopped with its
    // lights off; the battle set's lighting timing becomes its stay delay.
    if (FindStageMobj("lighting") != nullptr) {
        // The gymnasium has no lighting map object; `fix` would still be the entry after the floor's.
        switch (static_cast<u16>(set)) {
        case STAGE_SET_SMALL_THEATER:
            fix = FindLightingData("bti_02");
            break;
        case STAGE_SET_LARGE_THEATER:
            fix = FindLightingData("bti_03");
            break;
        case STAGE_SET_OPERA_HOUSE:
            fix = FindLightingData("bti_04");
            break;
        }
        if ((object = FindFreeObject(m_Objects, STAGE_OBJECT_MAX)) != nullptr) {
            StageObjectFixData* lighting = const_cast<StageObjectFixData*>(fix);
            lighting->m_StayDelay = lightingDelay;
            SetupObject(object, lighting, id);
            object->m_Mobj = mobj::MobjHandle(FindStageMobj(object->m_FixData->m_Name));
            if ((mobj = object->m_Mobj.get()) != nullptr) {
                mobj->changeAnime("停止、消灯", 0, 0.0f, false, false);
                HoldFrame(object, 0.0f);
            }
            object->m_Shown = true;
        }
    }

    // The stage's scripts: the set's start, then the control of each area that has objects.
    const char* initEvent = bgSet->m_InitEvent;
    if (initEvent != nullptr && initEvent[0] != '\0') {
        unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "stg_init_evt", 0, initEvent, 0);
    }
    RunCtrlEvent(m_Events[1], counts[stage::BTLBGSETBELONG_A1P], bgSet->m_A1CtrlEvent, "stg_a1p_ctrl_evt");
    RunCtrlEvent(m_Events[2], counts[stage::BTLBGSETBELONG_A1E], bgSet->m_A1CtrlEvent, "stg_a1e_ctrl_evt");
    RunCtrlEvent(m_Events[3], counts[stage::BTLBGSETBELONG_A1PE], bgSet->m_A1CtrlEvent, "stg_a1pe_ctrl_evt");
    RunCtrlEvent(m_Events[4], counts[stage::BTLBGSETBELONG_A2P], bgSet->m_A2CtrlEvent, "stg_a2p_ctrl_evt");
    RunCtrlEvent(m_Events[5], counts[stage::BTLBGSETBELONG_A2E], bgSet->m_A2CtrlEvent, "stg_a2e_ctrl_evt");
    RunCtrlEvent(m_Events[6], counts[stage::BTLBGSETBELONG_A2PE], bgSet->m_A2CtrlEvent, "stg_a2pe_ctrl_evt");
    RunCtrlEvent(m_Events[7], counts[stage::BTLBGSETBELONG_BP], bgSet->m_BCtrlEvent, "stg_bp_ctrl_evt");
    RunCtrlEvent(m_Events[8], counts[stage::BTLBGSETBELONG_BE], bgSet->m_BCtrlEvent, "stg_be_ctrl_evt");
    RunCtrlEvent(m_Events[9], counts[stage::BTLBGSETBELONG_BPE], bgSet->m_BCtrlEvent, "stg_bpe_ctrl_evt");
    RunCtrlEvent(m_Events[10], counts[stage::BTLBGSETBELONG_C], bgSet->m_CCtrlEvent, "stg_c_ctrl_evt");

    // A side of an area without objects counts as knocked down from the start, as does each wall
    // the set has none of; the A2R walls always do. Without an iron frame the stage has it off and
    // the frame's body hides.
    if (counts[stage::BTLBGSETBELONG_A1P] == 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_A1P;
    }
    if (counts[stage::BTLBGSETBELONG_A1E] == 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_A1E;
    }
    if (counts[stage::BTLBGSETBELONG_A1PE] == 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_A1;
    }
    if (counts[stage::BTLBGSETBELONG_A2P] == 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_A2P;
    }
    if (counts[stage::BTLBGSETBELONG_A2E] == 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_A2E;
    }
    if (counts[stage::BTLBGSETBELONG_A2PE] == 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_A2;
    }
    if (counts[stage::BTLBGSETBELONG_A2RP] == 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_A2RP;
    }
    if (counts[stage::BTLBGSETBELONG_A2RE] == 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_A2RE;
    }
    if (counts[stage::BTLBGSETBELONG_A2RPE] == 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_A2R;
    }
    if (counts[stage::BTLBGSETBELONG_BP] == 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_BP;
    }
    if (counts[stage::BTLBGSETBELONG_BE] == 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_BE;
    }
    if (counts[stage::BTLBGSETBELONG_BPE] == 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_B;
    }
    if (bgSet->m_NoWallA1 != 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_A1P | STAGE_FLAG_DESTROYED_A1E | STAGE_FLAG_DESTROYED_A1;
    }
    if (bgSet->m_NoWallA2 != 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_A2P | STAGE_FLAG_DESTROYED_A2E | STAGE_FLAG_DESTROYED_A2;
    }
    if (bgSet->m_NoWallB != 0) {
        m_Flags |= STAGE_FLAG_DESTROYED_BP | STAGE_FLAG_DESTROYED_BE | STAGE_FLAG_DESTROYED_B;
    }
    m_Flags |= STAGE_FLAG_DESTROYED_A2RP | STAGE_FLAG_DESTROYED_A2RE | STAGE_FLAG_DESTROYED_A2R;
    if (!hasIronFrame.m_Set) {
        m_Flags |= STAGE_FLAG_IRON_FRAME_OFF;
        if (mobj::Mobj* body = FindStageMobj("if_body")) {
            body->hide();
        }
    }

    // The speakers' cones move to the music.
    m_SpeakerEvent = unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "speaker_ctrl", 0,
                                    "btl_stage_speaker_cone_anime", 0);
}

/** The part of a battle map object (wld::btl::mobj::Mobj) the stage uses. */
class StageMobj : public wld::HandlePtr {
public:
    /** Takes the object out of the battle. */
    virtual void remove();
};

/** Stops the context `handle` names if it is registered and runs, and empties the handle. */
static inline void StopRunningEvent(as::ContextHandle& handle) {
    as::Context* context = handle.get();
    if (context != nullptr && context->m_HandleIndex != as::HandlePtr::INVALID_INDEX &&
        as::g_HandleTable[context->m_HandleIndex].ptr == context &&
        context->m_State == as::Context::STATE_RUNNING) {
        as::ContextHandle running(context);
        as::g_Manager->stopContext(running, true);
        handle.m_Index = as::HandlePtr::INVALID_INDEX;
        handle.m_Serial = 0;
        handle.m_Ptr = nullptr;
    }
}

/** Whether `a` and `b` differ in x, y or z. */
static inline bool Differs(const math::Vec3& a, const math::Vec3& b) {
    return a.get_x() != b.get_x() || a.get_y() != b.get_y() || a.get_z() != b.get_z();
}

/**
 * Where the map object of `object` goes: the object's position, offset and shake, in display
 * units.
 */
static inline math::Vec3 DispPosition(const StageObject& object) {
    math::Vec3 pos = object.m_Position + object.m_OffsetPosition + object.m_Shake;
    f32 scale = ui::g_DispScale;
    return math::Vec3(pos.get_x() * scale, pos.get_y() * scale, pos.get_z() * scale);
}

/**
 * Sets the baked lighting fade of the material `material` of the map object `mobj` to `rate`,
 * if the fade names one.
 */
static inline void SetMaterialBakeFade(mobj::Mobj* mobj, const char* material, f32 rate) {
    if (material == nullptr || material[0] == '\0') {
        return;
    }
    mobj->setBakeFade(material, rate);
}

/**
 * Fades the baked lighting of the materials of fade `index` of the object's fixed data with the
 * animation of its map object `mobj`, while the animation the fade names plays.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) static inline void FadeBakedLighting(const StageObject* object, mobj::Mobj* mobj,
                                                                    const StageObjectFixData* fix, s32 index) {
    const StageObjectBakeFade& fade = fix->m_BakeFades[index];
    const char* fadeAnime = fade.m_Anime;
    if (fadeAnime == nullptr || fadeAnime[0] == '\0') {
        return;
    }
    chr::ModelCtrl& loads = mobj->m_ModelLoads;
    // The model's animation playing now on the first channel.
    const char* anime = loads.m_AnimeNames[0].c_str();
    const char* playing = mobj->getMotionAnimeName(anime);
    if (playing == nullptr) {
        playing = anime;
        if (playing == nullptr) {
            return;
        }
    }
    // FAKE: the first fade's name through the pointer read above, the others' read again from the object; the
    // two are the same.
    if (std::strcmp(playing, index == 0 ? fadeAnime : object->m_FixData->m_BakeFades[index].m_Anime) != 0) {
        return;
    }
    // The frame of the render object's first animation (0 without one).
    f32 frame = mobj->getAnimeFrame(0);
    if (frame >= fade.m_StartFrame) {
        f32 rate = IntplValue(0.0f, 1.0f, 0, static_cast<s32>(frame - fade.m_StartFrame),
                              static_cast<s32>(fade.m_EndFrame - fade.m_StartFrame), false);
        SetMaterialBakeFade(mobj, fade.m_Materials[0], rate);
        SetMaterialBakeFade(mobj, fade.m_Materials[1], rate);
        SetMaterialBakeFade(mobj, fade.m_Materials[2], rate);
        SetMaterialBakeFade(mobj, fade.m_Materials[3], rate);
    } else {
        SetMaterialBakeFade(mobj, fade.m_Materials[0], 0.0f);
        SetMaterialBakeFade(mobj, fade.m_Materials[1], 0.0f);
        SetMaterialBakeFade(mobj, fade.m_Materials[2], 0.0f);
        SetMaterialBakeFade(mobj, fade.m_Materials[3], 0.0f);
    }
}

/**
 * The stage's frame: each object's map object follows the object, shows or hides with it and fades the baked
 * lighting of its materials with its animation.
 */
void StageWork::main() {
    for (s32 i = 0; i < STAGE_OBJECT_MAX; i++) {
        StageObject* object = &m_Objects[i];
        if (object->m_Id <= 0) {
            continue;
        }
        mobj::Mobj* mobj = object->m_Mobj.get();

        // The map object is moved when a part of the object's transform changed since the last
        // move, or on request.
        bool moved = false;
        if (Differs(object->m_Position, object->m_LastPosition)) {
            moved = true;
            object->m_LastPosition = object->m_Position;
        }
        if (Differs(object->m_OffsetPosition, object->m_LastOffsetPosition)) {
            moved = true;
            object->m_LastOffsetPosition = object->m_OffsetPosition;
        }
        if (Differs(object->m_Shake, object->m_LastShake)) {
            moved = true;
            object->m_LastShake = object->m_Shake;
        }
        if (Differs(object->m_Rotation, object->m_LastRotation)) {
            moved = true;
            object->m_LastRotation = object->m_Rotation;
        }
        if (Differs(object->m_Scale, object->m_LastScale)) {
            moved = true;
            object->m_LastScale = object->m_Scale;
        }
        if (object->m_Flags & STAGE_OBJECT_FLAG_UPDATE) {
            object->m_Flags &= ~STAGE_OBJECT_FLAG_UPDATE;
            moved = true;
        }
        s32 belong = object->m_Belong;
        if (belong >= stage::BTLBGSETBELONG_B && belong <= stage::BTLBGSETBELONG_BPE && Differs(m_BRotation, m_LastBRotation)) {
            moved = true;
            m_LastBRotation = m_BRotation;
        }

        switch (belong) {
        case stage::BTLBGSETBELONG_A1:
        case stage::BTLBGSETBELONG_A1P:
        case stage::BTLBGSETBELONG_A1E:
        case stage::BTLBGSETBELONG_A1PE:
        case stage::BTLBGSETBELONG_A2:
        case stage::BTLBGSETBELONG_A2P:
        case stage::BTLBGSETBELONG_A2E:
        case stage::BTLBGSETBELONG_A2PE:
        case stage::BTLBGSETBELONG_A2R:
        case stage::BTLBGSETBELONG_A2RP:
        case stage::BTLBGSETBELONG_A2RE:
        case stage::BTLBGSETBELONG_A2RPE:
            // The background walls: scaled (mirrored on the flipped side) and turned.
            if (moved && mobj != nullptr) {
                math::Vec3 pos = DispPosition(*object);
                f32 scaleX = object->m_Scale.get_x();
                if (object->m_FixData->m_FlipSide) {
                    scaleX = -scaleX;
                }
                math::Vec3 rot = object->m_Rotation;
                math::Vec3 scale(scaleX, object->m_Scale.get_y(), object->m_Scale.get_z());
                mobj->m_Rot = rot;
                mobj->m_Position = pos;
                mobj->m_Scale = scale;
            }
            break;
        case stage::BTLBGSETBELONG_B:
        case stage::BTLBGSETBELONG_BP:
        case stage::BTLBGSETBELONG_BE:
        case stage::BTLBGSETBELONG_BPE:
            // The back wall turns as one.
            if (moved && mobj != nullptr) {
                math::Vec3 pos = DispPosition(*object);
                math::Vec3 rot = m_BRotation;
                mobj->m_Position = pos;
                mobj->m_Rot = rot;
            }
            break;
        case stage::BTLBGSETBELONG_C:
        case stage::BTLBGSETBELONG_NOZZLE:
        case stage::BTLBGSETBELONG_SPOT_LIGHT:
            if (moved && mobj != nullptr) {
                math::Vec3 pos = DispPosition(*object);
                math::Vec3 rot = object->m_Rotation;
                mobj->m_Position = pos;
                mobj->m_Rot = rot;
            }
            break;
        case stage::BTLBGSETBELONG_IRON_FRAME:
            if (moved && mobj != nullptr) {
                math::Vec3 pos = DispPosition(*object);
                math::Vec3 rot = object->m_Rotation;
                math::Vec3 scale = object->m_Scale;
                mobj->m_Position = pos;
                mobj->m_Rot = rot;
                mobj->m_Scale = scale;
            }
            // The iron frame hides while the stage has it off.
            object->m_Flags = (object->m_Flags & ~STAGE_OBJECT_FLAG_HIDE) |
                              ((m_Flags & STAGE_FLAG_IRON_FRAME_OFF) != 0 ? STAGE_OBJECT_FLAG_HIDE : 0);
            break;
        case stage::BTLBGSETBELONG_CURTAIN:
        case stage::BTLBGSETBELONG_SEAT:
        case stage::BTLBGSETBELONG_SPEAKER:
        case stage::BTLBGSETBELONG_FLOOR:
        case stage::BTLBGSETBELONG_LIGHTING:
        case stage::BTLBGSETBELONG_LIGHTING + 1:
            if (moved && mobj != nullptr) {
                math::Vec3 pos = DispPosition(*object);
                math::Vec3 rot = object->m_Rotation;
                math::Vec3 scale = object->m_Scale;
                mobj->m_Position = pos;
                mobj->m_Rot = rot;
                mobj->m_Scale = scale;
            }
            break;
        }
        if (mobj == nullptr) {
            continue;
        }

        // Shown or hidden after STAGE_OBJECT_FLAG_HIDE.
        if (!(object->m_Flags & STAGE_OBJECT_FLAG_HIDE)) {
            if (!object->m_Shown) {
                mobj->show();
                object->m_Shown = true;
            }
        } else if (object->m_Shown) {
            mobj->hide();
            object->m_Shown = false;
        }

        // The baked lighting the object's animations fade in (the theatre's lights coming on as
        // an object opens, and the like).
        const StageObjectFixData* fix = object->m_FixData;
        FadeBakedLighting(object, mobj, fix, 0);
        FadeBakedLighting(object, mobj, fix, 1);
        FadeBakedLighting(object, mobj, fix, 2);
        FadeBakedLighting(object, mobj, fix, 3);
        FadeBakedLighting(object, mobj, fix, 4);
        FadeBakedLighting(object, mobj, fix, 5);
        FadeBakedLighting(object, mobj, fix, 6);
    }
}

void StageWork::end() {
    for (s32 i = 0; i < STAGE_OBJECT_MAX; i++) {
        StageObject* object = &m_Objects[i];
        if (object->m_Id > 0) {
            StageMobj* mobj = static_cast<StageMobj*>(object->m_Mobj.util::HandleBase::get());
            if (mobj != nullptr) {
                mobj->remove();
                object->m_Mobj.reset();
            }
        }
    }
    StopRunningEvent(m_Events[0]);
    StopRunningEvent(m_Events[1]);
    StopRunningEvent(m_Events[2]);
    StopRunningEvent(m_Events[3]);
    StopRunningEvent(m_Events[4]);
    StopRunningEvent(m_Events[5]);
    StopRunningEvent(m_Events[6]);
    StopRunningEvent(m_Events[7]);
    StopRunningEvent(m_Events[8]);
    StopRunningEvent(m_Events[9]);
    StopRunningEvent(m_Events[10]);
    StopRunningEvent(m_NozzleTurnEvent[0]);
    StopRunningEvent(m_NozzleTurnEvent[1]);
    StopRunningEvent(m_NozzleTurnEvent[2]);
    StopRunningEvent(m_FogEvent);
    StopRunningEvent(m_FallFrameEvent);
    StopRunningEvent(m_ObjectFallEvent);
    StopRunningEvent(m_SpeakerEvent);
}

/** True while the context `handle` names runs. */
static inline bool IsBusy(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

/** True while the context `handle` names is registered and runs. */
// FAKE: unit::IsRunningEvent written out, so that the handle's serial is read before the table's.
__attribute__((always_inline)) static inline bool IsRunningSerialFirst(const as::ContextHandle& handle) {
    as::Context* context = nullptr;
    if (handle.m_Index != as::HandlePtr::INVALID_INDEX) {
        as::HandleEntry& entry = as::g_HandleTable[handle.m_Index];
        if (entry.ptr != nullptr) {
            u64 serial = handle.m_Serial;
            context = entry.serial == serial ? static_cast<as::Context*>(entry.ptr) : nullptr;
        }
    }
    return context != nullptr && context->m_HandleIndex != as::HandlePtr::INVALID_INDEX &&
           as::g_HandleTable[context->m_HandleIndex].ptr == context &&
           context->m_State == as::Context::STATE_RUNNING;
}

/**
 * Runs the function `func` of the stage's script as the event of nozzle `nozzle` and sets the
 * nozzle's turn state to `turn`, unless the nozzle's event still runs (`busy`: what IsBusy
 * said of it).
 */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) static inline void RunNozzleEvent(StageWork* stage, u32 nozzle, bool busy,
                                                                 s32 turn, const char* func) {
    as::ContextHandle& event = stage->m_NozzleTurnEvent[nozzle];
    if (busy && !IsRunningSerialFirst(event)) {
        event.reset();
    } else if (unit::IsEventBusy(event)) {
        return;
    }
    stage->m_NozzleTurn[nozzle] = turn;
    as::ContextHandle handle = unit::RunEvent(g_StageScript.getAs<res::ResScript>(), func, nozzle, func, 0);
    event = handle;
    as::Context* context = handle.get();
    if (context != nullptr) {
        context->m_BattleUnitId = nozzle;
    }
}

/** Starts turning nozzle `nozzle` unless it turns already. */
void StartNozzleTurn(u32 nozzle) {
    StageWork* stage = g_BattleWork->m_StageWork;
    if (stage->m_NozzleDir[nozzle] == stage::NOZZLE_DIR_SIDE) {
        return;
    }
    RunNozzleEvent(stage, nozzle, IsBusy(stage->m_NozzleTurnEvent[nozzle]), 1, "_nozzle_turn_event");
}

/** Turns nozzle `nozzle` the other way: back when it stands turned, else out. */
void StageNozzleTurn(s32 nozzle) {
    StageWork* stage = g_BattleWork->m_StageWork;
    u32 no = nozzle;
    s32 dir = stage->m_NozzleDir[no];
    bool busy = IsBusy(stage->m_NozzleTurnEvent[no]);
    if (dir != stage::NOZZLE_DIR_SIDE) {
        RunNozzleEvent(stage, no, busy, 1, "_nozzle_turn_event");
    } else {
        RunNozzleEvent(stage, no, busy, 0, "_nozzle_return_event");
    }
}

void StageWork::dispellFogFromBomb(const math::Vec3& pos) {
    f32 width = data::GetParamData("BARREL_DISPEL_FOG_WIDTH", 0)->m_Value;
    if (pos.get_x() < -width) {
        if (m_FogTurnCountP > 0) {
            m_FogTurnCountP = 0;
            unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "fog_p_end", 0, "_fog_work_end_p", 0);
        }
    } else {
        if (!(pos.get_x() > width) && m_FogTurnCountP > 0) {
            m_FogTurnCountP = 0;
            unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "fog_p_end", 0, "_fog_work_end_p", 0);
        }
        if (m_FogTurnCountE > 0) {
            m_FogTurnCountE = 0;
            unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "fog_e_end", 0, "_fog_work_end_e", 0);
        }
    }
}

void StageWork::closeWall() {
    if (m_Flags & STAGE_FLAG_WALL_CLOSED) {
        return;
    }
    m_Flags |= STAGE_FLAG_WALL_CLOSED;
    m_CloseWallEvent = unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "_close_wall_event", 0,
                                      "_close_wall_event", 0);
}

bool StageWork::nozzleWorkCheck(bool aftereffect, u32 kind) {
    if (pouch::g_PouchData->batStageSet <= 0) {
        return false;
    }
    if (g_BattleWork->m_BattleFlags & (BATTLEFLAG_BADGE_SWITCH | BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA)) {
        return false;
    }
    if (m_NozzleWorkStarted) {
        return false;
    }
    s32 maxCount = static_cast<s32>(data::GetParamData("NOZZLE_MAX_COUNT", 0)->m_Value);
    if (m_NozzleDoneCount >= maxCount) {
        return false;
    }
    // An aftereffect that hits Mario's side may be cancelled while he is low on HP: under ADJUST_PLAYER_HP2
    // percent by the ADJUST_HP2_NOZZLE_CANCEL percent chance, under ADJUST_PLAYER_HP1 percent by
    // ADJUST_HP1_NOZZLE_CANCEL.
    if (aftereffect && (m_NozzleType == stage::NOZZLE_TYPE_NORMAL || m_NozzleType == stage::NOZZLE_TYPE_EXPLOSION || m_NozzleType == stage::NOZZLE_TYPE_FIRE) &&
        (kind == stage::NOZZLE_TARGET_P || kind == stage::NOZZLE_TARGET_PE)) {
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        f32 hp1 = data::GetParamData("ADJUST_PLAYER_HP1", 0)->m_Value;
        s32 hp2 = static_cast<s32>(data::GetParamData("ADJUST_PLAYER_HP2", 0)->m_Value);
        f32 cancel1 = data::GetParamData("ADJUST_HP1_NOZZLE_CANCEL", 0)->m_Value;
        f32 cancel2 = data::GetParamData("ADJUST_HP2_NOZZLE_CANCEL", 0)->m_Value;
        s32 roll = math::Randi(99);
        s32 rate = mario->m_Hp * 100 / mario->m_MaxHp;
        s32 c1 = static_cast<s32>(cancel1);
        if (rate <= hp2) {
            if (roll < static_cast<s32>(cancel2)) {
                return false;
            }
        } else if (rate <= static_cast<s32>(hp1) && roll < c1) {
            return false;
        }
    }

    // The nozzle type, picked once by the weights of the stage's set.
    StageWork* stage = g_BattleWork->m_StageWork;
    if (stage->m_NozzleType == -1) {
        const s32* rates = stage->m_AttackData->m_NozzleTypeRates;
        u32 roll = Irand(rates[0] + rates[1] + rates[2]);
        s32 type;
        if (static_cast<s32>(roll -= rates[0]) < 0) {
            type = stage::NOZZLE_TYPE_NORMAL;
        } else if (static_cast<s32>(roll -= rates[1]) < 0) {
            type = stage::NOZZLE_TYPE_EXPLOSION;
        } else if (static_cast<s32>(roll -= rates[2]) < 0) {
            type = stage::NOZZLE_TYPE_FIRE;
        } else {
            type = STAGE_NOZZLE_TYPE_NONE;
        }
        stage->m_NozzleType = type;
    }
    m_NozzleWorkKind = kind;

    // The work event goes in the third nozzle event; one still running keeps it.
    as::ContextHandle& event = m_NozzleTurnEvent[2];
    if (IsBusy(event)) {
        as::Context* ctx = event.get();
        if (ctx->m_HandleIndex == as::HandlePtr::INVALID_INDEX ||
            as::g_HandleTable[ctx->m_HandleIndex].ptr != ctx) {
            event.reset();
        }
    }
    if (unit::IsEventBusy(event)) {
        return true;
    }
    if (aftereffect) {
        event = unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "_nozzle_work_event_1", 0, "_nozzle_work_event_1", 0);
    } else {
        event = unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "_nozzle_work_event_0", 0, "_nozzle_work_event_0", 0);
    }
    m_NozzleWorkStarted = true;
    return true;
}

// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) bool StageWork::turnFog() {
    // Runs the end script of whichever fogs ran out this turn: fog_pe_end for both, fog_p_end for
    // the player's side, fog_e_end for the enemies'. False when that leaves no fog.
    bool result;
    if (m_FogTurnCountP <= 0) {
        if (m_FogTurnCountE <= 0) {
            return true;
        }
        m_FogTurnCountE--;
        if (m_FogTurnCountE != 0) {
            return true;
        }
        result = false;
        goto e_end;
    }
    m_FogTurnCountP--;
    if (m_FogTurnCountE > 0) {
        m_FogTurnCountE--;
        // FAKE: both counts in variables of their own, so that they are tested in this order.
        int p = m_FogTurnCountP;
        int e = m_FogTurnCountE;
        result = p != 0 || e != 0;
        if (m_FogTurnCountP == 0 && m_FogTurnCountE == 0) {
            unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "fog_pe_end", 0, "_fog_work_end_pe", 0);
            return result;
        }
        if (m_FogTurnCountP == 0) {
            goto p_end;
        }
        if (m_FogTurnCountE == 0) {
            goto e_end;
        }
        return result;
    }
    if (m_FogTurnCountP == 0) {
        result = false;
        goto p_end;
    }
    return true;
e_end:
    unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "fog_e_end", 0, "_fog_work_end_e", 0);
    return result;
p_end:
    unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "fog_p_end", 0, "_fog_work_end_p", 0);
    return result;
}

s32 StageWork::endFog() {
    if (m_FogTurnCountP > 0) {
        m_FogTurnCountP = 0;
        unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "fog_p_end", 0, "_fog_work_end_p", 0);
    }
    if (m_FogTurnCountE > 0) {
        m_FogTurnCountE = 0;
        unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "fog_e_end", 0, "_fog_work_end_e", 0);
    }
    return 0;
}

/** Starts the stage's "_object_fall_event", keeps it in `member` and returns a copy of it. */
// FAKE: a function of its own that copies the handle by hand, so that the copy is made in the place of the
// result.
static inline as::ContextHandle RunObjectFall(as::ContextHandle& member) {
    as::ContextHandle event = unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "_object_fall_event", 0,
                                             "_object_fall_event", 0);
    member = event;
    as::ContextHandle result;
    result.m_Serial = event.m_Serial;
    result.m_Index = event.m_Index;
    result.m_Ptr = result.get();
    return result;
}

// FAKE: noinline: the original calls it out of line, and clang would inline it.
__attribute__((noinline)) as::ContextHandle StageWork::objectFallCheck() {
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_NO_FALL_OBJECT) {
        return as::ContextHandle();
    }
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
        return as::ContextHandle();
    }
    if (unit::IsRunningEvent(m_ObjectFallEvent)) {
        return as::ContextHandle();
    }
    return RunObjectFall(m_ObjectFallEvent);
}

/** True while the context `handle` names is registered and runs. */
static inline bool IsEventRunning(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_HandleIndex != as::HandlePtr::INVALID_INDEX &&
           as::g_HandleTable[context->m_HandleIndex].ptr == context &&
           context->m_State == as::Context::STATE_RUNNING;
}

/** Stops the context `handle` names, if any. */
static inline void StopEvent(const as::ContextHandle& handle) {
    as::ContextHandle context(handle.get());
    as::g_Manager->stopContext(context, true);
}

/**
 * Knocks over a background wall (`name`, "_object_turn_event_A1P" and the like) by the set's
 * function `func` (the name itself without one), unless a fall runs already or the battle is on
 * the audience's area: the control event of its area stops and the fall becomes the stage's
 * current event (m_Events[0]).
 */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) static inline void RunWallFallEvent(StageWork* stage, as::ContextHandle& ctrl, const char* func, const char* name) {
    if (IsEventRunning(stage->m_Events[0]) || (g_BattleWork->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA)) {
        return;
    }
    StopEvent(ctrl);
    ctrl.reset();
    if (IsBusy(stage->m_Events[0]) && IsEventRunning(stage->m_Events[0])) {
        StopEvent(stage->m_Events[0]);
    }
    if (func == nullptr || func[0] == '\0') {
        func = name;
    }
    as::ContextHandle handle = unit::RunEvent(g_StageScript.getAs<res::ResScript>(), name, 0, func, 0);
    if (handle.get() != nullptr) {
        stage->m_Events[0] = handle;
    }
}

/**
 * Knocks over an A2 wall as RunWallFallEvent does the others, but whatever runs (outside the audience's
 * area), and without its fall becoming the stage's current event.
 */
static inline void RunA2FallEvent(as::ContextHandle& ctrl, const char* func, const char* name) {
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) {
        return;
    }
    StopEvent(ctrl);
    ctrl.reset();
    if (func == nullptr || func[0] == '\0') {
        func = name;
    }
    unit::RunEvent(g_StageScript.getAs<res::ResScript>(), name, 0, func, 0);
}

/** The weight index `roll` falls in among `num` weights (`num` when past them all). */
static inline s32 PickRate(const s32* rates, s32 num, u32 roll) {
    s32 i = 0;
    for (; i < num; i++) {
        if (static_cast<s32>(roll -= rates[i]) < 0) {
            break;
        }
    }
    return i;
}

/** unit::IsRunningEvent on a copy of `src`. */
// FAKE: always_inline: a call would lose the copy.
__attribute__((always_inline)) static inline bool IsRunningCopy(const as::ContextHandle& src) {
    as::ContextHandle event;
    event = src;
    return unit::IsRunningEvent(event);
}

/** Puts the handle `src` in `dst`. */
// FAKE: `src` by value, so that each call has a copy of its own.
__attribute__((always_inline)) static inline void SetEvent(as::ContextHandle& dst, as::ContextHandle src) {
    dst = src;
}

/** Turns nozzle `turn`, or both for NOZZLE_NO_MAX, when the stage may attack. */
static inline void TurnNozzles(StageWork* stage, s32 turn) {
    if (pouch::g_PouchData->batStageSet > 0 &&
        !(g_BattleWork->m_BattleFlags & (BATTLEFLAG_BADGE_SWITCH | BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA))) {
        if (turn == stage::NOZZLE_NO_MAX) {
            StartNozzleTurn(stage::NOZZLE_NO_LEFT);
            StartNozzleTurn(stage::NOZZLE_NO_RIGHT);
        } else {
            StartNozzleTurn(turn);
        }
        stage->m_NozzleTurnStarted = true;
    }
}

/** A roll for the weights `rates` (0 when they add up to 0). */
static inline s32 RollRates(const s32* rates, s32 num) {
    s32 total = 0;
    for (s32 i = 0; i < num; i++) {
        total += rates[i];
    }
    return total != 0 ? math::Randi(std::abs(total) - 1) : 0;
}

/**
 * An attack's effect on the stage, by the weapon's weights: the background walls it knocks over (A1 and A2 in
 * front, B at the back once every A1 wall is down; Mario low on HP may spare his side), then the fog, the
 * nozzles' turn and work, the falling frame and the falling objects.
 */
void StageWork::aftereffect(data::WEAPON* weapon) {
    // Nothing happens before the game's flag GSWF_BTL_LECTURE_STAGE_BREAK is set, except in the lecture of
    // the falling walls (BATTLEFLAG_LECTURE_WALL_FALL_A1), and never with BATTLEFLAG_BADGE_SWITCH.
    bool lecture = pouch::g_Switch->getGswf("GSWF_BTL_LECTURE_STAGE_BREAK");
    if (!lecture && !(g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_WALL_FALL_A1)) {
        return;
    }
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BADGE_SWITCH) {
        return;
    }

    // The front walls: the weights pick all of them, an A1 wall (P, E or the centre), an A2 wall
    // alone, or nothing. The wall-fall lecture takes every A1 wall.
    const s32* rates = weapon->m_StageEffectRates;
    u32 roll = RollRates(rates, 8);
    bool fallA1P = false;
    bool fallA1E = false;
    bool fallA1PE = false;
    bool fallA2P = false;
    bool fallA2E = false;
    bool fallA2PE = false;
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_WALL_FALL_A1) {
        fallA1P = fallA1E = fallA1PE = true;
    } else if (static_cast<s32>(roll -= rates[0]) < 0) {
        fallA1P = fallA1E = fallA1PE = true;
        fallA2P = fallA2E = fallA2PE = true;
    } else if (static_cast<s32>(roll -= rates[1]) < 0) {
        fallA1P = true;
    } else if (static_cast<s32>(roll -= rates[2]) < 0) {
        fallA1E = true;
    } else if (static_cast<s32>(roll -= rates[3]) < 0) {
        fallA1PE = true;
    } else if (static_cast<s32>(roll -= rates[4]) < 0) {
        fallA2P = true;
    } else if (static_cast<s32>(roll -= rates[5]) < 0) {
        fallA2E = true;
    } else if (static_cast<s32>(roll -= rates[6]) < 0) {
        fallA2PE = true;
    }

    // An A1 wall takes the standing A2 walls behind it along.
    if (fallA1P) {
        if (!(m_Flags & STAGE_FLAG_DESTROYED_A2P)) {
            fallA2P = true;
        }
        if (!(m_Flags & STAGE_FLAG_DESTROYED_A2)) {
            fallA2PE = true;
        }
    }
    if (fallA1E) {
        if (!(m_Flags & STAGE_FLAG_DESTROYED_A2E)) {
            fallA2E = true;
        }
        if (!(m_Flags & STAGE_FLAG_DESTROYED_A2)) {
            fallA2PE = true;
        }
    }
    if (fallA1PE) {
        if (!(m_Flags & STAGE_FLAG_DESTROYED_A2)) {
            fallA2PE = true;
        }
        if (!(m_Flags & STAGE_FLAG_DESTROYED_A2P)) {
            fallA2P = true;
        }
        if (!(m_Flags & STAGE_FLAG_DESTROYED_A2E)) {
            fallA2E = true;
        }
    }

    // The back walls, once every A1 wall is down, by the second weights (P, E, both); each takes
    // the standing A2 walls in front of it along.
    bool fallBP = false;
    bool fallBE = false;
    bool fallBPE = false;
    const u32 A1_DESTROYED = STAGE_FLAG_DESTROYED_A1P | STAGE_FLAG_DESTROYED_A1E | STAGE_FLAG_DESTROYED_A1;
    if ((m_Flags & A1_DESTROYED) == A1_DESTROYED) {
        const s32* backRates = weapon->m_StageBackEffectRates;
        switch (PickRate(backRates, 3, RollRates(backRates, 4))) {
        case 0:
            fallBP = true;
            break;
        case 1:
            fallBE = true;
            break;
        case 2:
            fallBPE = true;
            break;
        }
        if (m_Flags & STAGE_FLAG_DESTROYED_BP) {
            fallBP = false;
        }
        if (m_Flags & STAGE_FLAG_DESTROYED_BE) {
            fallBE = false;
        }
        // A finished side pair and centre leave nothing of row B to fall.
        bool backWhole = fallBPE;
        if ((m_Flags & STAGE_FLAG_DESTROYED_BP) && (m_Flags & STAGE_FLAG_DESTROYED_BE)) {
            fallBPE = false;
        }
        if (!(m_Flags & STAGE_FLAG_DESTROYED_B)) {
            fallBPE = backWhole;
        }
        if (fallBP) {
            if (!(m_Flags & STAGE_FLAG_DESTROYED_A2P)) {
                fallA2P = true;
            }
            if (!(m_Flags & STAGE_FLAG_DESTROYED_A2)) {
                fallA2PE = true;
            }
        }
        if (fallBE) {
            if (!(m_Flags & STAGE_FLAG_DESTROYED_A2E)) {
                fallA2E = true;
            }
            if (!(m_Flags & STAGE_FLAG_DESTROYED_A2)) {
                fallA2PE = true;
            }
        }
        if (fallBPE) {
            if (!(m_Flags & STAGE_FLAG_DESTROYED_A2)) {
                fallA2PE = true;
            }
            if (!(m_Flags & STAGE_FLAG_DESTROYED_A2P)) {
                fallA2P = true;
            }
            if (!(m_Flags & STAGE_FLAG_DESTROYED_A2E)) {
                fallA2E = true;
            }
        }
    }

    // Walls already down stay down.
    const u32 A2_DESTROYED = STAGE_FLAG_DESTROYED_A2P | STAGE_FLAG_DESTROYED_A2E | STAGE_FLAG_DESTROYED_A2;
    if (m_Flags & STAGE_FLAG_DESTROYED_A1P) {
        fallA1P = false;
    }
    if (m_Flags & STAGE_FLAG_DESTROYED_A1E) {
        fallA1E = false;
    }
    if ((m_Flags & A1_DESTROYED) == A1_DESTROYED) {
        fallA1PE = false;
    }
    if (m_Flags & STAGE_FLAG_DESTROYED_A2P) {
        fallA2P = false;
    }
    if (m_Flags & STAGE_FLAG_DESTROYED_A2E) {
        fallA2E = false;
    }
    if ((m_Flags & A2_DESTROYED) == A2_DESTROYED) {
        fallA2PE = false;
    }

    // With Mario low on HP the falls on his side (P and both sides) may be spared: under
    // ADJUST_PLAYER_HP2 percent by the ADJUST_HP2_STAGE_DESTROY_CANCEL percent chance, under
    // ADJUST_PLAYER_HP1 percent by ADJUST_HP1_STAGE_DESTROY_CANCEL (not in the wall-fall lecture).
    if (!(g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_WALL_FALL_A1) &&
        (fallA1P || fallA1PE || fallBP || fallBPE)) {
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        f32 hp1 = data::GetParamData("ADJUST_PLAYER_HP1", 0)->m_Value;
        s32 hp2 = static_cast<s32>(data::GetParamData("ADJUST_PLAYER_HP2", 0)->m_Value);
        f32 cancel1 = data::GetParamData("ADJUST_HP1_STAGE_DESTROY_CANCEL", 0)->m_Value;
        f32 cancel2 = data::GetParamData("ADJUST_HP2_STAGE_DESTROY_CANCEL", 0)->m_Value;
        s32 cancelRoll = math::Randi(99);
        s32 rate = mario->m_Hp * 100 / mario->m_MaxHp;
        s32 c1 = static_cast<s32>(cancel1);
        bool cancel = false;
        if (rate <= hp2) {
            if (cancelRoll < static_cast<s32>(cancel2)) {
                cancel = true;
            }
        } else if (rate <= static_cast<s32>(hp1) && cancelRoll < c1) {
            cancel = true;
        }
        if (cancel) {
            fallA1P = fallA1PE = false;
            fallA2P = fallA2PE = false;
            fallBP = fallBPE = false;
        }
    }

    // The falls, each by the set's function for its wall row.
    if (fallA1P) {
        RunWallFallEvent(this, m_Events[1], g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_A1FallEvent,
                         "_object_turn_event_A1P");
    }
    if (fallA1E) {
        RunWallFallEvent(this, m_Events[2], g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_A1FallEvent,
                         "_object_turn_event_A1E");
    }
    if (fallA1PE) {
        RunWallFallEvent(this, m_Events[3], g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_A1FallEvent,
                         "_object_turn_event_A1PE");
    }
    if (fallA2P) {
        RunA2FallEvent(m_Events[4], g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_A2FallEvent,
                       "_object_turn_event_A2P");
    }
    if (fallA2E) {
        RunA2FallEvent(m_Events[5], g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_A2FallEvent,
                       "_object_turn_event_A2E");
    }
    if (fallA2PE) {
        RunA2FallEvent(m_Events[6], g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_A2FallEvent,
                       "_object_turn_event_A2PE");
    }
    if (fallBP) {
        RunWallFallEvent(this, m_Events[7], g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_BFallEvent,
                         "_object_turn_event_BP");
    }
    if (fallBE) {
        RunWallFallEvent(this, m_Events[8], g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_BFallEvent,
                         "_object_turn_event_BE");
    }
    if (fallBPE) {
        RunWallFallEvent(this, m_Events[9], g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_BFallEvent,
                         "_object_turn_event_BPE");
    }
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_LECTURE_WALL_FALL_A1) {
        return;
    }

    // The stage's own attacks need stage set 1 or above, outside the badge switch and the
    // audience's area.
    const u32 NO_STAGE_ATTACK = BATTLEFLAG_BADGE_SWITCH | BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA;

    // The fog: on the player's side, the enemies' or both by the fog weights, once no fog counts and below
    // FOG_MAX_COUNT fogs.
    const s32* fogRates = weapon->m_FogRates;
    u32 fogRoll = RollRates(fogRates, 4);
    s32 fogType;
    if (fogRoll < static_cast<u32>(fogRates[0])) {
        fogType = stage::NOZZLE_TYPE_MIST_P;
    } else if (fogRoll < static_cast<u32>(fogRates[0] + fogRates[1])) {
        fogType = stage::NOZZLE_TYPE_MIST_E;
    } else if (fogRoll < static_cast<u32>(fogRates[0] + fogRates[1] + fogRates[2])) {
        fogType = stage::NOZZLE_TYPE_MIST_PE;
    } else {
        fogType = STAGE_FOG_TYPE_NONE;
    }
    if (fogType < STAGE_FOG_TYPE_NONE) {
        if (!IsEventRunning(m_FogEvent) && pouch::g_PouchData->batStageSet > 0 &&
            !(g_BattleWork->m_BattleFlags & NO_STAGE_ATTACK) && m_FogTurnCountP < 1 && m_FogTurnCountE < 1 &&
            static_cast<s32>(data::GetParamData("FOG_MAX_COUNT", 0)->m_Value) > m_FogCount) {
            m_FogType = fogType;
            if (IsBusy(m_FogEvent) && !IsRunningCopy(m_FogEvent)) {
                m_FogEvent.reset();
            }
            if (!IsBusy(m_FogEvent)) {
                SetEvent(m_FogEvent, unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "_fog_work_event_1", 0,
                                                    "_fog_work_event_1", 0));
            }
            m_FogCount++;
        }
    }

    // The nozzles' turn: the left, the right (its weight raised by m_NozzleBonusRate) or both.
    const s32* turnRates = weapon->m_NozzleTurnRates;
    u32 turnRate1 = (turnRates[1] > 0 ? m_NozzleBonusRate : 0) + turnRates[1];
    s32 turnTotal = turnRate1 + turnRates[0] + turnRates[2] + turnRates[3];
    u32 turnRoll = turnTotal != 0 ? math::Randi(std::abs(turnTotal) - 1) : 0;
    if (turnRoll < static_cast<u32>(turnRates[0])) {
        TurnNozzles(this, stage::NOZZLE_NO_LEFT);
    } else if (turnRoll < turnRates[0] + turnRate1) {
        TurnNozzles(this, stage::NOZZLE_NO_RIGHT);
    } else if (turnRoll < turnRates[0] + turnRate1 + turnRates[2]) {
        TurnNozzles(this, stage::NOZZLE_NO_MAX);
    }

    // The nozzles' work: at the player's side, for which the left nozzle must have turned towards the stage,
    // at the enemies', for which the right one must (its weight raised by m_NozzleBonusRate, cleared when it
    // is picked), or at both.
    const s32* workRates = weapon->m_NozzleWorkRates;
    s32 workRate0 = workRates[0];
    if (m_NozzleTurn[0] != 1) {
        workRate0 = 0;
    }
    s32 workRate1 = workRates[1];
    if (m_NozzleTurn[1] != 1) {
        workRate1 = 0;
    }
    if (workRate1 != 0) {
        workRate1 += m_NozzleBonusRate;
    }
    s32 workTotal = workRate0 + workRate1 + (workRates[2] + workRates[3]);
    u32 workRoll = workTotal != 0 ? math::Randi(std::abs(workTotal) - 1) : 0;
    if (workRoll < static_cast<u32>(workRate0)) {
        nozzleWorkCheck(true, stage::NOZZLE_TARGET_P);
    } else if (workRoll < static_cast<u32>(workRate0 + workRate1)) {
        m_NozzleBonusRate = 0;
        nozzleWorkCheck(true, stage::NOZZLE_TARGET_E);
    } else if (workRoll < static_cast<u32>(workRate0 + workRate1 + workRates[2])) {
        nozzleWorkCheck(true, stage::NOZZLE_TARGET_PE);
    }

    // The falling frame, by its percent chance, while the iron frame stands.
    if (static_cast<u32>(math::Randi(99)) < static_cast<u32>(weapon->m_FallFrameRate) &&
        !(m_Flags & (STAGE_FLAG_IRON_FRAME_OFF | STAGE_FLAG_FRAME_FALLEN)) &&
        !(g_BattleWork->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA)) {
        m_FallFrameEvent = unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "_fall_frame_event", 0,
                                          "_fall_frame_event", 0);
    }
    // The falling objects, by their percent chance, once the iron frame is gone.
    if (m_Flags & STAGE_FLAG_IRON_FRAME_OFF) {
        if (static_cast<u32>(math::Randi(99)) < static_cast<u32>(weapon->m_ObjectFallRate)) {
            objectFallCheck();
        }
    }
}

/** The unit with index `id`, or null (GameCube TTYD's BattleGetUnitPtr). */
unit::BTLUNIT* BattleGetUnitPtr(BattleWork* work, s32 id) {
    if (id >= 0 && id < UNIT_MAX) {
        return work->m_Units[id];
    }
    return nullptr;
}

/** Puts `unit` (or null) at index `id` of the units (GameCube TTYD's BattleSetUnitPtr). */
void BattleSetUnitPtr(BattleWork* work, s32 id, unit::BTLUNIT* unit) {
    if (id < 0 || id >= UNIT_MAX) {
        return;
    }
    work->m_Units[id] = unit;
}

/**
 * The state of sequence `type` of the battle (GameCube TTYD's BattleGetSeq).
 */
s32 BattleGetSeq(BattleWork* work, s32 type) {
    switch (type) {
    case SEQ_STAGE:
        return work->m_SeqStage;
    case SEQ_INIT:
        return work->m_SeqInit;
    case SEQ_FIRST_ACT:
        return work->m_SeqFirstAct;
    case SEQ_TURN:
        return work->m_SeqTurn;
    case SEQ_PHASE:
        return work->m_Phase;
    case SEQ_MOVE:
        return work->m_SeqMove;
    case SEQ_ACT:
        return work->m_SeqAct;
    case SEQ_END:
        return work->m_SeqEnd;
    }
    return 0;
}

/** Sets the state of sequence `type` of the battle (GameCube TTYD's BattleSetSeq). */
void BattleSetSeq(BattleWork* work, s32 type, s32 seq) {
    switch (type) {
    case SEQ_STAGE:
        work->m_SeqStage = seq;
        break;
    case SEQ_INIT:
        work->m_SeqInit = seq;
        break;
    case SEQ_FIRST_ACT:
        work->m_SeqFirstAct = seq;
        break;
    case SEQ_TURN:
        work->m_SeqTurn = seq;
        break;
    case SEQ_PHASE:
        work->m_Phase = seq;
        break;
    case SEQ_MOVE:
        work->m_SeqMove = seq;
        break;
    case SEQ_ACT:
        work->m_SeqAct = seq;
        break;
    case SEQ_END:
        work->m_SeqEnd = seq;
        break;
    }
}

// FAKE: in this file and not beside its callers in seq.cpp, so that the compiler does not see its code there.
unit::BTLUNIT* BattleGetMarioPtr(BattleWork* work) {
    return work->getMario();
}

// FAKE: the two functions below are in this file and not in seq.cpp, so that the compiler does not see their
// code there.
void RunPuniEscapeEvent(AudienceWork* audience) {
    if (audience->m_BaseFlags & audience::BATTLE_AUDIENCEBASE_FLAG_PUNI_ALL_ESCAPE_TRG) {
        audience->m_Event = unit::RunEvent("msg_puni_all_escape", "btlaud_msg_puni_all_escape_with_camera", 0);
        audience->m_BaseFlags &= ~audience::BATTLE_AUDIENCEBASE_FLAG_PUNI_ALL_ESCAPE_TRG;
    }
}

s32 CountElementAPStars(ui::UIElementAP& ui) {
    s32 num = 0;
    const ui::UIElementAP::Star* star = ui.m_Stars;
    for (s32 i = 0; i < 100; i++, star++) {
        num += star->m_Active & 1;
    }
    return num;
}

/** Whether the unit is dead (its STATUS_DEAD turns are not 0). */
bool IsUnitDead(unit::BTLUNIT* unit) {
    s32 turn;
    s32 power;
    unit->getStatus(STATUS_DEAD, &turn, &power);
    return turn != 0;
}

// FAKE: a test of CommandWork::makeACMasterActClassTable; in this file so that the compiler does not see its
// code there (wld/btl/seq_command.h).
bool IsACMasterSelectAction(BattleWork* wp, u32 mask) {
    return (wp->m_ACMasterSelectAction & mask) != 0;
}

}  // namespace btl
}  // namespace wld
