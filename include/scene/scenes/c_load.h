#pragma once

// scene::scenes::C_Load (RTTI name): the file select (load) scene. It shows the save slots as
// layers, the pouch of each slot read from its save file, a cursor and the key guide. Member
// names are invented (NAME_PROVENANCE.md); only the members its decompiled code uses are mapped.

#include <stddef.h>

#include "math/vector.h"
#include "pouch/pouch.h"
#include "scene/scene.h"
#include "types.h"
#include "ui/layer.h"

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

    // Not decompiled yet (inlined into Create).
    explicit C_Load(Manager* manager);
    // Not decompiled yet (0x7100a1aea4).
    ~C_Load() override;
    // Not decompiled yet (0x7100a1b304).
    bool exec() override;

    // Creates the scene under the scene manager (0x7100a21ce8). Not decompiled yet.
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
    // Shows pouch `pouch` on slot `slot`'s layer (0x7100a1eb4c). Not decompiled yet.
    void setupSlot(s32 slot, s32 pouch);

    pouch::PouchData m_Pouches[POUCH_COUNT];  // 0x68
    u8 pad_21278[0x21280 - 0x21278];
    s32 m_Cursor;  // 0x21280: the slot under the cursor, negative while there is none
    u8 pad_21284[0x212b0 - 0x21284];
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
    u8 pad_21ce4[0x21ce8 - 0x21ce4];
    s32 m_SubStep;    // 0x21ce8: openWindow resets it
};

static_assert(offsetof(C_Load, m_Pouches) == 0x68, "C_Load layout");
static_assert(offsetof(C_Load, m_SlotLayers) == 0x21410, "C_Load layout");
static_assert(offsetof(C_Load, m_KeyGuideLayer) == 0x21af0, "C_Load layout");
static_assert(offsetof(C_Load, m_Target) == 0x21ce0, "C_Load layout");

}  // namespace scenes
}  // namespace scene
