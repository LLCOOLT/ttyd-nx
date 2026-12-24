#pragma once

// scene::scenes::C_Load (RTTI name): the file select (load) scene. It shows the save slots as
// layers, the pouch of each slot read from its save file, a cursor and the key guide. Member
// names are invented (docs/NAME_PROVENANCE.md).

#include <stddef.h>

#include <string>

#include "math/vector.h"
#include "msg/handle.h"
#include "pouch/pouch.h"
#include "scene/scene.h"
#include "types.h"
#include "ui/layer.h"

namespace ui {
namespace hud {
class Selector;
}
}  // namespace ui

namespace scene {
namespace scenes {

class C_Load : public Scene {
public:
    static const s32 SAVE_SLOT_COUNT = 4;
    // The pouches read from the save files: one per slot and two more.
    static const s32 POUCH_COUNT = 6;

    /** Starts at the first step, without a mode, with the save slot in use as the current one. */
    explicit C_Load(Manager* manager);
    ~C_Load() override;
    bool exec() override;

    /** Creates the scene under the scene manager. */
    static Scene* Create(Manager* manager, const char* name);

    /**
     * Plays the arrow animation of the slot under the cursor: how it points from slot m_Cursor to
     * m_Target, or its "off" animation.
     */
    void playArrowAnim(bool off);
    /** Shows the key guide of the current mode, with its sound when `sound` is set. */
    void openKeyGuide(bool sound);
    /**
     * Moves the cursor over the two rows of two slots with the directions pressed this frame; true
     * when it moved.
     */
    bool moveCursor();
    /**
     * Opens the slot window: the slots move in from their "out" places with the slot the pouch was
     * saved to selected.
     */
    void openWindow();
    /** Shows the pouch m_Pouches[pouch] on slot `slot`'s layer. */
    void setupSlot(s32 slot, s32 pouch);
    /**
     * Starts moving the slots towards mode `mode`: m_Mode is MODE_MOVE until the timer runs
     * out, and each slot's target place is picked from the base layer's locators.
     */
    void changeMode(s32 mode);
    /** Starts loading the seven layers, each with a callback that sets it up once built. */
    void CreateSaveSlot();
    /** The slot window's step: its text, then the current mode. */
    void updateSelect();

    /** The states of exec (m_LoadStep). */
    enum LoadStep : s32 {
        LOAD_STEP_CREATE = 0,       // loads the script and the layers
        LOAD_STEP_WAIT_LAYERS = 1,  // waits for them, then starts "void load::start()"
        LOAD_STEP_WAIT_SCRIPT = 2,  // waits for that thread
        LOAD_STEP_WAIT_SAVE = 3,    // waits for the save thread, then reads slot 0
        LOAD_STEP_READ_SLOT = 4,    // reads slot m_Cursor
        LOAD_STEP_WAIT_SLOT = 5,    // waits for the read and takes the pouch
        LOAD_STEP_OPENED = 6,
        LOAD_STEP_SELECT = 7,       // the slot window runs (m_Mode)
        LOAD_STEP_START = 8,        // a slot was picked to play: the window leaves
        LOAD_STEP_WAIT_OUT = 9,     // waits for it, reads the slot, runs "void load::gamestart()"
        LOAD_STEP_WAIT_START = 10,  // waits for that thread and the read
        LOAD_STEP_FADE = 11,        // then waits for the delayed graphics work and goes on
        LOAD_STEP_WAIT_FADE = 12,   // to m_NextStep
        LOAD_STEP_NEW_GAME = 13,    // no file: the new game looks for a file in slots 0 to 3
        LOAD_STEP_CHECK_0 = 14,
        LOAD_STEP_CHECK_1 = 15,
        LOAD_STEP_CHECK_2 = 16,
        LOAD_STEP_CHECK_3 = 17,
        LOAD_STEP_CONTINUE = 18,    // the slot's game goes on
        LOAD_STEP_TO_BOOT = 19,     // back to the boot menu
        LOAD_STEP_TO_TITLE = 20,    // back to the title
    };

    /** The steps of the slot window (m_Mode). */
    enum Mode : s32 {
        MODE_NONE = 0,               // the window has not been opened yet
        MODE_MOVE = 1,               // the slots move to their places, then m_NextMode
        MODE_SELECT = 2,             // picking a slot to play, copy or delete
        MODE_PLAY_DECIDE = 3,
        MODE_PLAY_ASK = 4,           // opens "SaveSlot_Select_Start"
        MODE_PLAY_WAIT = 5,
        MODE_PLAY = 6,
        MODE_COPY_SELECT = 7,        // picking the slot to copy to
        MODE_COPY_DECIDE = 8,
        MODE_COPY_ASK = 9,           // opens "SaveSlot_Select_Copy" once the message is up
        MODE_COPY_WAIT = 10,
        MODE_COPY_DONE = 11,
        MODE_COPY_DONE_WAIT = 12,
        MODE_DELETE_DECIDE = 13,
        MODE_DELETE_ASK = 14,        // opens "SaveSlot_Select_Delete" once the message is up
        MODE_DELETE_WAIT = 15,
        MODE_DELETE_ASK2 = 16,       // and asks again
        MODE_DELETE_WAIT2 = 17,
        MODE_DELETE_DONE = 18,       // then checks slots 0 to 3 for a file (19 to 22) and
        MODE_DELETE_CHECK_0 = 19,    // deletes the settings when none is left
        MODE_DELETE_CHECK_1 = 20,
        MODE_DELETE_CHECK_2 = 21,
        MODE_DELETE_CHECK_3 = 22,
        MODE_DELETE_DONE_WAIT = 23,
        MODE_BACK = 24,              // the window closes: back to the title
    };

    /** Where the window's text is (m_TextState): it goes out and comes in again when it changes. */
    enum TextState : u32 {
        TEXT_COMING_IN = 0,
        TEXT_SHOWN = 1,
        TEXT_CHANGING = 2,   // goes out, then comes in as m_WindowText
        TEXT_GOING_OUT = 3,  // goes out for a message window
        TEXT_HIDDEN = 4,
    };

    pouch::PouchData m_Pouches[POUCH_COUNT];  // 0x68
    // Whether each slot's file was read (an empty slot has none).
    bool m_SlotHasData[SAVE_SLOT_COUNT];  // 0x21278
    u8 pad_2127c[0x21280 - 0x2127c];
    s32 m_Cursor;  // 0x21280: the slot under the cursor, negative while there is none
    s32 m_LoadStep;  // 0x21284: LOAD_STEP_*
    s32 m_NextStep;  // 0x21288: the step after LOAD_STEP_WAIT_FADE
    ScriptThread m_Thread;  // 0x21290: "void load::start()"
    u8 pad_212a8[0x212b0 - 0x212a8];
    ui::Layer m_BaseLayer;                         // 0x212b0
    ui::Layer m_SlotLayers[SAVE_SLOT_COUNT];       // 0x21410
    ui::Layer m_CursorLayer;                       // 0x21990
    ui::Layer m_KeyGuideLayer;                     // 0x21af0
    // Where each slot's layer sits outside the window and inside it (the base layer's
    // "Lct_Out_<n>" and "Lct_In_<n>" locators).
    math::Vec3 m_SlotOutPos[SAVE_SLOT_COUNT];  // 0x21c50
    math::Vec3 m_SlotInPos[SAVE_SLOT_COUNT];   // 0x21c90
    f32 m_Timer;      // 0x21cd0
    f32 m_TimerStep;  // 0x21cd4
    s32 m_Mode;       // 0x21cd8
    s32 m_NextMode;   // 0x21cdc
    s32 m_Target;     // 0x21ce0: the slot being copied, -1 while none is
    s32 m_StartCursor;  // 0x21ce4: the slot the cursor starts on when the window is reopened
    u32 m_TextState;  // 0x21ce8: TEXT_*
    u8 pad_21cec[0x21cf0 - 0x21cec];
    std::string m_WindowText;  // 0x21cf0: the message label of the window's Txt_Wdw
    ui::hud::Selector* m_Selector;  // 0x21d08: the yes/no question, while one is open
    // The message window of the copy and delete questions.
    msg::Handle<msg::Message> m_Message;  // 0x21d10
};
static_assert(sizeof(C_Load) == 0x21d30, "C_Load layout");

static_assert(offsetof(C_Load, m_Pouches) == 0x68, "C_Load layout");
static_assert(offsetof(C_Load, m_SlotLayers) == 0x21410, "C_Load layout");
static_assert(offsetof(C_Load, m_KeyGuideLayer) == 0x21af0, "C_Load layout");
static_assert(offsetof(C_Load, m_Target) == 0x21ce0, "C_Load layout");

}  // namespace scenes
}  // namespace scene
