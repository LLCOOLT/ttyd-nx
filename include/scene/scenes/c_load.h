#pragma once

// scene::scenes::C_Load (RTTI name): the file select (load) scene. It shows the save slots as
// layers, the pouch of each slot read from its save file, a cursor and the key guide. Member
// names are invented (NAME_PROVENANCE.md); only the members its decompiled code uses are mapped.

#include <stddef.h>

#include <string>

#include "math/vector.h"
#include "pouch/pouch.h"
#include "scene/scene.h"
#include "types.h"
#include "ui/layer.h"

namespace ui {
namespace hud {
class Selector;
}
}

namespace scene {
namespace scenes {

class C_Load : public Scene {
public:
    static const s32 SAVE_SLOT_COUNT = 4;
    // The pouches read from the save files: one per slot and two more.
    static const s32 POUCH_COUNT = 6;

    // m_Mode values that show a key guide: the L-type and the M-type keys.
    static const s32 MODE_KEY_TYPE_L = 2;
    static const s32 MODE_KEY_TYPE_M = 7;

    // Inlined into Create.
    explicit C_Load(Manager* manager);
    // 0x7100a1aea4.
    ~C_Load() override;
    // 0x7100a1b304.
    bool exec() override;

    // Creates the scene under the scene manager (0x7100a21ce8).
    static Scene* Create(Manager* manager, const char* name);

    // Plays the arrow animation of the slot under the cursor: how it points from slot
    // m_Cursor to m_Target, or its "off" animation (0x7100a20624).
    void playArrowAnim(bool off);
    // Shows the key guide of the current mode, with its sound when `sound` is set (0x7100a20704).
    void openKeyGuide(bool sound);
    // Moves the cursor over the two rows of two slots with the directions pressed this frame;
    // true when it moved (0x7100a207ec).
    bool moveCursor();
    // Opens the slot window: the slots move in from their "out" places with the slot the pouch
    // was saved to selected (0x7100a1e6c0).
    void openWindow();
    // Shows pouch `pouch` on slot `slot`'s layer (0x7100a1eb4c).
    void setupSlot(s32 slot, s32 pouch);
    // Starts moving the slots towards mode `mode`: m_Mode becomes 1 (moving) until the timer
    // runs out, and each slot's target place is picked from the base layer's locators
    // (0x7100a20a78).
    void changeMode(s32 mode);
    // Starts loading the seven layers, each with a callback that sets it up once built (inlined
    // into exec).
    void CreateSaveSlot();

    // The states of exec (m_LoadStep).
    enum LoadStep : s32 {
        LOAD_STEP_CREATE = 0,      // loads the script and the layers
        LOAD_STEP_WAIT_LAYERS = 1, // waits for them, then starts "void load::start()"
        LOAD_STEP_WAIT_SCRIPT = 2, // waits for that thread
        LOAD_STEP_WAIT_MSG = 3,    // waits for the messages, then reads slot 0
        LOAD_STEP_READ_SLOT = 4,   // reads slot m_Cursor
        LOAD_STEP_WAIT_SLOT = 5,   // waits for the read and takes the pouch
        LOAD_STEP_OPENED = 6,
        LOAD_STEP_SELECT = 7,      // the slot window runs
        LOAD_STEP_END = 8,
    };

    pouch::PouchData m_Pouches[POUCH_COUNT];  // 0x68
    // Whether each slot's file was read (an empty slot has none).
    bool m_SlotHasData[SAVE_SLOT_COUNT];  // 0x21278
    u8 pad_2127c[0x21280 - 0x2127c];
    s32 m_Cursor;  // 0x21280: the slot under the cursor, negative while there is none
    s32 m_LoadStep;  // 0x21284: LOAD_STEP_*
    u8 pad_21288[0x21290 - 0x21288];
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
    s32 m_Target;     // 0x21ce0: the slot the cursor moves to
    s32 m_StartCursor;  // 0x21ce4: the slot the cursor starts on when the window is reopened
    s32 m_SubStep;    // 0x21ce8: openWindow resets it
    u8 pad_21cec[0x21cf0 - 0x21cec];
    std::string m_WindowText;  // 0x21cf0: the message label of the window's Txt_Wdw
    ui::hud::Selector* m_Selector;  // 0x21d08: the yes/no question, while one is open
    // A handle (vtable 0x7100f0e100; serial, index 0x4000 when empty, group 5) the destructor
    // releases. FIXME: its type is not mapped.
    u8 pad_21d10[0x21d30 - 0x21d10];
};
static_assert(sizeof(C_Load) == 0x21d30, "C_Load layout");

static_assert(offsetof(C_Load, m_Pouches) == 0x68, "C_Load layout");
static_assert(offsetof(C_Load, m_SlotLayers) == 0x21410, "C_Load layout");
static_assert(offsetof(C_Load, m_KeyGuideLayer) == 0x21af0, "C_Load layout");
static_assert(offsetof(C_Load, m_Target) == 0x21ce0, "C_Load layout");

}  // namespace scenes
}  // namespace scene
