#pragma once

// The HUD's level-up and counter helpers and the selector (unit ui/hud/selector, 0x71009702a0);
// the message windows the selector belongs to are in ui/hud/message_window.h.

#include "types.h"
#include <string>
#include <vector>

#include "msg/handle.h"
#include "ui/hud/item.h"
#include "ui/layer.h"
#include "ui/ui.h"

namespace msg {
class Message;
namespace pm2 {
struct InsertValues;
}
}  // namespace msg

namespace ui {
namespace hud {

// Sets Mario's level stats (0x7100970630).
void SetMarioLevel(s16 hp, s16 fp, s16 bp, bool* badgeClear);

// The selector: the choice buttons a message offers (RTTI ui::hud::Selector; 0x710097bb50 onward).
class Selector : public Item {
public:
    // One cell of the selector (RTTI ui::hud::Selector::Cell); only the destructor is mapped.
    class Cell {
    public:
        explicit Cell(Selector* selector);
        virtual ~Cell();  // 0x710097b848

        Selector* m_Selector;  // 0x08
        SceneNode* m_Node;  // 0x10: null until the cell has its node
        msg::Handle<msg::Message> m_Handle;  // 0x18
        std::string m_Texts[2];  // 0x38
        s32 m_Index;  // 0x68: the index getChoiceIndex reports for the cell
        u8 pad_6c[0x70 - 0x6c];
        math::Vec3 m_Pos;  // 0x70: the selector's m_CellPos when it opened
        u8 m_Selected;  // 0x80: the cursor is on the cell
        u8 pad_81[0x83 - 0x81];
        bool m_Enabled;  // 0x83
        bool pad_84;     // 0x84
        bool m_CanX;     // 0x85
        u8 pad_86[2];
        s32 m_State;     // 0x88: 0, 1 when the cursor comes on it while it is active, then 2
    };

    // One row of choices the message offers: its text, and the coins or Monte its View button
    // shows, 0 for none (the button reads them as "Btn_Select_Talk_View_Coin" and "_Monte").
    struct Row {
        char16_t m_Text[0x80];
        s32 m_Length = 0;  // 0x100: the characters of m_Text
        s32 m_Coins = 0;   // 0x104
        s32 m_Monte = 0;   // 0x108
    };

    // Makes the node "Selector" and loads Wdw_Select_Talk, Cursor_Finger and Wdw_Common, the
    // first on the last's Lct_IO (0x710097bb50).
    explicit Selector(Manager* manager);
    ~Selector() override;     // 0x710097c054
    void update() override;   // 0x710097cca8
    bool prepare() override;  // 0x710097c04c (nothing to wait for)

    // Takes the choices of message `label` (expanded with `values` when given) that `choices`
    // offers, one row per line (0x710097f79c), and reads one line of it: the cursor tag sets the
    // default row; returns the next line (0x710097f8e8). Names invented.
    void setup(const char* label, const msg::pm2::InsertValues* values, u32 choices);
    const char16_t* readRow(const char16_t* text);
    // Adds a row with the first `length` characters of `text` and its cell, null once there are
    // six rows (0x710097eb80; name invented).
    Cell* addRow(const char16_t* text, s32 length);
    // The choice the row `row` stands for, -1 for none (0x710097e84c; name invented).
    s32 getRowChoice(s32 row);
    // Whether the animation of button `row` (Lct_Btn<row + 1>) has ended (0x710097c404), and
    // the state step that waits for all six (0x710097e440). Names invented.
    bool isButtonAnimEnd(s32 row);
    void waitButtonsAnimEnd();
    // Plays animation `anim` on button `row`, its Disable variant for the disabled choice
    // (0x710097c60c; name invented).
    void playButtonAnim(s32 row, const char* anim, s32 channel);
    // The size of the buttons, "S", "M" or "L", by the widest row and the label's style
    // (0x710097c7f0; name invented).
    std::string getButtonSize();
    // Moves the cursor with the pad and decides or cancels (0x710097def4; name invented).
    void updateCursor();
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

    static const s32 ROW_COUNT = 6;

    Row m_Rows[ROW_COUNT];  // 0x60
    std::string m_Label;  // 0x6a8: the message the choices come from
    s32 m_State;  // 0x6c0: 4 once the selector has closed
    s32 m_Wait;   // 0x6c4: frames update() waits before the next step
    // How update() places the cells (the constructor sets 999, 500 and 90): the rows of a column and the steps
    // from column to column and from row to row.
    s32 m_ColumnRows;  // 0x6c8
    s32 m_ColumnStep;  // 0x6cc
    s32 m_RowStep;     // 0x6d0
    s32 pad_6d4;
    std::vector<Cell*> m_Cells;  // 0x6d8: one per offered choice, in order
    bool m_CellsActive;  // 0x6f0: the enabled cells take the cursor; set when the choices are shown, cleared by close
    bool m_StateActive;  // 0x6f1: set and cleared with it; update() steps m_State only with both set
    bool m_Decided;  // 0x6f2: a choice was made
    bool m_Opened;  // 0x6f3: update() has filled the rows and started the opening animations
    bool m_Answered;  // 0x6f4: a choice was taken or cancelled, the pad is not read any more
    // Cleared by the cursor tag of a row that has a default; the other byte is preset to 1.
    bool m_NoDefault = true;  // 0x6f5
    bool m_AnsweredWithX = false;  // 0x6f6: the choice was taken with X (Cell::m_CanX)
    u8 pad_6f7;
    s32 m_DefaultChoice;  // 0x6f8: the offered choice the cursor tag names, -1 for none
    s32 m_Cursor;  // 0x6fc: the cell the cursor is on, negative off the list
    u8 pad_700;
    bool m_Scrolls;  // 0x701: the cells move up as the cursor goes down the list
    bool m_ShowsExplain;  // 0x702: the explanation window shows the choices' texts
    bool m_SkipOpenAnim;  // 0x703: the window opens at the end of its in animation
    u32 m_Choices;  // 0x704: bit n set when choice n is offered
    u8 pad_708[0x710 - 0x708];
    math::Vec3 m_CellPos;  // 0x710: where the cells open (each cell's m_Pos)
    s32 m_RowCount;  // 0x720
    s32 m_DisabledChoice = -1;  // 0x724: the choice shown disabled, -1 for none
    s32 m_CursorRow;  // 0x728: the row the cursor is on (the cursor tag sets the first)
    s32 m_DecideWait;  // 0x72c: frames update() waits once decided (the cursor shows from 0)
    s32 m_AnswerWait;  // 0x730: frames the pad cannot take a choice yet; moving the cursor ends the wait
    bool m_SelectAnimRequested;  // 0x734: m_DecideWait has run out, the cursor's row still has to look selected
    bool m_CancelPlusMinus;  // 0x735: Plus and Minus cancel as B does (WindowParam::cancelPlusMinus)
    u8 pad_736[2];
    // The sounds of closing, of a decision and of cancelling; empty for the defaults.
    std::string m_CloseSE;   // 0x738
    std::string m_DecideSE;  // 0x750
    std::string m_CancelSE;  // 0x768
    SceneNode* m_Node;  // 0x780: "Selector"
    u8 pad_788[0x790 - 0x788];
    Layer m_Layer;  // 0x790: Wdw_Select_Talk, the buttons on Lct_Btn1 to Lct_Btn6
    Layer m_CursorFinger;  // 0x8f0: Cursor_Finger1_Loop
    Layer m_Window;        // 0xa50: Wdw_Common
};
static_assert(offsetof(Selector, m_State) == 0x6c0, "Selector layout");
static_assert(offsetof(Selector, m_CellsActive) == 0x6f0, "Selector layout");
static_assert(offsetof(Selector, m_Scrolls) == 0x701, "Selector layout");
static_assert(offsetof(Selector, m_Choices) == 0x704, "Selector layout");
static_assert(offsetof(Selector, m_AnswerWait) == 0x730, "Selector layout");
static_assert(offsetof(Selector, m_RowCount) == 0x720, "Selector layout");
static_assert(offsetof(Selector, m_Window) == 0xa50, "Selector layout");
static_assert(offsetof(Selector::Cell, m_Index) == 0x68, "Selector::Cell layout");
static_assert(sizeof(Selector::Row) == 0x10c, "Selector::Row layout");
static_assert(offsetof(Selector::Row, m_Monte) == 0x108, "Selector::Row layout");

// Closes the open message windows showing message `msg` (0x710097a7f0; GameCube
// msgWindow_ForceClose), and whether none shows it any more (0x710097aae0).
void CloseMessage(const char* msg);
bool IsMessageClosed(const char* msg);

// The animations the speaker of message window `window` plays while talking and while waiting
// (0x7100977c20).
void SetMessageTalkPose(s32 window, const char* talk, const char* stay);
// The message window whose speaker is called `speaker`, or -1 (0x710097b620), and gives window
// `window` the voice `voice` ("Enable" and "Disable" switch it; 0x71009779c0).
s32 FindMessageWindow(const char* speaker);
void SetMessageVoice(s32 window, const char* voice);

struct SelectWork;
// Opens the select window of kind `type` (selector.cpp; inlined into SelectIndex_Create at link
// time).
SelectWork* OpenSelectIndexWindow(s32 type, bool restoreCursor);

}  // namespace hud
}  // namespace ui
