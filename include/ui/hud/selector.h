#pragma once

// The HUD's level-up and counter helpers (unit ui/hud/selector, 0x71009702a0).

#include "types.h"
#include <string>
#include <vector>

#include "ui/hud/item.h"
#include "ui/layer.h"
#include "ui/ui.h"

namespace ui {
namespace hud {

// Sets Mario's level stats (0x7100970630).
void SetMarioLevel(s16 hp, s16 fp, s16 bp, bool* badgeClear);

// The selector (RTTI ui::hud::Selector; its code follows 0x710097bb50). Only its slots are declared.
class Selector : public Item {
public:
    // One cell of the selector (RTTI ui::hud::Selector::Cell); only the destructor is mapped.
    class Cell {
    public:
        virtual ~Cell();  // 0x710097b848

        u8 pad_8[0x10 - 0x8];
        SceneNode* m_Node;  // 0x10: null until the cell has its node
        u8 pad_18[0x38 - 0x18];
        std::string m_Texts[2];  // 0x38
        s32 m_Index;  // 0x68: the index getChoiceIndex reports for the cell
    };

    // One row of choices the message offers: its text, and the coins or Monte its View button
    // shows, 0 for none (the button reads them as "Btn_Select_Talk_View_Coin" and "_Monte").
    struct Row {
        char16_t m_Text[0x80];
        s32 m_Length;  // 0x100: the characters of m_Text
        s32 m_Coins;   // 0x104
        s32 m_Monte;   // 0x108
    };

    bool prepare() override;  // 0x710097c04c (nothing to wait for)
    // Takes the explanation window away if the selector showed it, frees the cells and asks for
    // destruction (0x710097c364).
    void close() override;

    // The choice the cursor is on, the cursor itself when it is off the list (0x710097eff4), and
    // the index the cell of choice `choice` stands for, -1 for none (0x710097f324).
    s32 getChoice();
    s32 getChoiceIndex(s32 choice);
    // Gives the rows the coins (0x710097f584) or Monte (0x710097f690) of the choices set in
    // `mask`, in order, as many as there are rows.
    void setRowCoins(const s32* coins, u32 mask);
    void setRowMonte(const s32* monte, u32 mask);
    // Plays the closing sound, hides the cursor, plays the window's closing animation and empties
    // the cells' second texts (0x710097e4c4).
    void startOut();
    // Plays the decision sound, or the cancel sound when `cancel` and the selector has one
    // (0x710097e5f8), and the cancel sound with "SE_SYS_Cancel" for none (0x710097e788).
    void playDecideSE(bool cancel);
    void playCancelSE();

    Row m_Rows[6];  // 0x60
    u8 pad_6a8[0x6c0 - 0x6a8];
    s32 m_State;  // 0x6c0: 4 once the selector has closed
    u8 pad_6c4[0x6d8 - 0x6c4];
    std::vector<Cell*> m_Cells;  // 0x6d8: one per offered choice, in order
    bool pad_6f0;
    bool pad_6f1;
    bool m_Decided;  // 0x6f2: a choice was made
    u8 pad_6f3;
    bool pad_6f4;
    u8 pad_6f5[0x6fc - 0x6f5];
    s32 m_Cursor;  // 0x6fc: the cell the cursor is on, negative off the list
    u8 pad_700[0x702 - 0x700];
    bool m_ShowsExplain;  // 0x702: the explanation window shows the choices' texts
    u8 pad_703;
    u32 m_Choices;  // 0x704: bit n set when choice n is offered
    u8 pad_708[0x720 - 0x708];
    s32 m_RowCount;  // 0x720
    u8 pad_724[0x738 - 0x724];
    // The sounds of closing, of a decision and of cancelling; empty for the defaults.
    std::string m_CloseSE;   // 0x738
    std::string m_DecideSE;  // 0x750
    std::string m_CancelSE;  // 0x768
    SceneNode* pad_780;
    u8 pad_788[0x790 - 0x788];
    Layer pad_790;
    Layer m_CursorFinger;  // 0x8f0: Cursor_Finger1_Loop
    Layer m_Window;        // 0xa50: Wdw_Common
};
static_assert(offsetof(Selector, m_State) == 0x6c0, "Selector layout");
static_assert(offsetof(Selector, m_Choices) == 0x704, "Selector layout");
static_assert(offsetof(Selector, m_RowCount) == 0x720, "Selector layout");
static_assert(offsetof(Selector, m_Window) == 0xa50, "Selector layout");
static_assert(offsetof(Selector::Cell, m_Index) == 0x68, "Selector::Cell layout");

// Closes the open message windows showing message `msg` (0x710097a7f0), and whether none shows
// it any more (0x710097aae0). Not decompiled yet.
void CloseMessage(const char* msg);
bool IsMessageClosed(const char* msg);

// The animations the speaker of message window `window` plays while talking and while waiting
// (0x7100977c20). Not decompiled yet.
void SetMessageTalkPose(s32 window, const char* talk, const char* stay);

}  // namespace hud
}  // namespace ui
