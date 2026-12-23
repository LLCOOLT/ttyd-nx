#pragma once

// The break slot of the battle (the BINGO slot; GameCube TTYD's battle_break_slot.c): three reels
// that fill as the audience grows, then spin, and pay out when they stop on the same item. The
// work is one global object; the UI draws it (wld::btl::ui::UIBreakSlot).

#include "as/handle.h"
#include "math/vector.h"
#include "snd/handle_ptr.h"
#include "types.h"
#include "wld/res/res.h"

namespace wld {
namespace btl {

// One reel of the slot (0x90 bytes).
struct BreakSlotReel {
    s32 m_Kind;    // 0x0: the reel's number
    u32 m_Flags;   // 0x4: BREAKSLOT_REEL_FLAG_*
    // BREAKSLOT_REEL_STATE_*: UIBreakSlot::update runs the reel's moves.
    s32 m_State;   // 0x8
    // The frames of the reel's state so far.
    f32 m_Count;   // 0xc
    // The item the reel shows now (BREAKSLOT_ITEM_KIND_*).
    s32 m_Item;    // 0x10
    u8 pad_14[0x18 - 0x14];
    // The items around the reel, m_CardNum of them; m_Index is the one shown.
    s32* m_Cards;    // 0x18
    s32 m_CardNum;   // 0x20
    s32 m_Index;     // 0x24
    u8 pad_28[0x30 - 0x28];
    math::Vec3 m_Pos;     // 0x30: where its icon is drawn
    math::Vec3 m_Scroll;  // 0x40: the scroll of the spinning reel (y, 0 to 400 per item)
    math::Vec3 m_Rot;     // 0x50
    math::Vec3 m_Scale;   // 0x60
    math::Vec3 m_Pivot;   // 0x70
    // The scroll per frame while it spins, and what slows it once it is stopped.
    f32 m_SpinSpeed;  // 0x80
    f32 m_SpinAccel;  // 0x84
    u8 m_Alpha;       // 0x88
    u8 pad_89[0x90 - 0x89];
};
static_assert(sizeof(BreakSlotReel) == 0x90, "BreakSlotReel layout");

// BreakSlotReel::m_Flags: the reel is drawn.
const u32 BREAKSLOT_REEL_FLAG_DISP = 0x1;
// The reel's shown item slides out (BattleBreakSlot_HideReel in the GameCube game).
const u32 BREAKSLOT_REEL_FLAG_HIDE = 0x2;

const s32 BREAKSLOT_REEL_NUM = 3;

// The slot (0x220 bytes at 0x7100ee0970: 0x211 used, rounded up to the 16-byte alignment of
// the reels' vectors).
struct BreakSlotWork {
    // BATTLE_BREAKSLOT_FLAG_* (btl::ui::OnBreakSlotFlag).
    u32 m_Flags;       // 0x0
    // The step of BattleBreakSlot_Main (0 to 9).
    s32 m_Phase;       // 0x4
    f32 m_PhaseTimer;  // 0x8
    // The reel the next point fills (BattleBreakSlot_PointInc).
    s32 m_ReelNo;      // 0xc
    // The turns the BINGO's boost lasts (btl::ui::BreakSlotGetBreakTurn).
    s32 m_BreakTurn;   // 0x10
    // What the star power of an act is multiplied by while the boost lasts
    // (AudienceWork::inviteApInfoReport).
    f32 m_BreakRate;  // 0x14
    u8 pad_18[0x20 - 0x18];
    BreakSlotReel m_Reels[BREAKSLOT_REEL_NUM];  // 0x20
    // The loop of the spinning reels ("SE_BTL_CMN_Slot_Reach_Spin_lp").
    snd::Handle m_SpinSe;  // 0x1d0
    // The announcement of the result ("breakslot_msg") and the effect of the BINGO.
    as::ContextHandle m_MsgEvent;     // 0x1e0
    as::ContextHandle m_EffectEvent;  // 0x1f8
    // The audience came in with the BINGO and still cheers (btl::ui::IsBingoIn).
    u8 m_BingoIn;  // 0x210
    u8 pad_211[0x220 - 0x211];
};
static_assert(sizeof(BreakSlotWork) == 0x220, "BreakSlotWork layout");

// The slot (0x7100ee0970). FIXME: wld/btl/ui/ui.h declares three of its members as globals of
// their own (ui::g_BreakSlotFlags, g_BreakSlotBreakTurn, g_BreakSlotBingoIn), which the script
// natives use.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) BreakSlotWork g_BreakSlotWork;

// The script module the slot's events run from (0x7102573b88: "breakslot", "breakslot_msg";
// FIXME: the name is ours, and the module may be the battle's common one).
extern __attribute__((visibility("hidden"))) res::ResHandle g_BreakSlotScript;

// Resets the slot (0x71007923e8; the battle's start and the UI's entry pass g_BreakSlotWork).
void BattleBreakSlot_Init(BreakSlotWork* work);
// One frame of the slot's sequence (0x7100792b70; BattleWork::main).
void BattleBreakSlot_Main();
// Frees the reels' items (0x7100794390; BattleWork::end).
void BattleBreakSlot_End();
// Fills the next reel with an item (0x71007944a0; AudienceWork::inviteApInfoReport).
void BattleBreakSlot_PointInc();
// Starts a filled slot; whether its sequence or announcement still runs (0x71007952d0).
bool BattleBreakSlot_CheckReaction();
// Counts a turn off the BINGO's boost (0x7100795530; AudienceWork::checkReactionPerPhase).
void BattleBreakSlot_DecBreakTurn();

}  // namespace btl
}  // namespace wld
