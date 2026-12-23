#pragma once

// The display of the special move whose layouts are AC_SpSkill7 (a row of buttons on two
// plates; RTTI wld::btl::ui::UISuki, vtable 0x7100ee4378).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// One of the display's two plates (AC_Input_Key).
struct UISukiPlate {
    UILayer* m_Layer = nullptr;
    // Placement and scale (provisional names; set by the constructor).
    math::Vec3 m_Position = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x10
    math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x20
};
static_assert(sizeof(UISukiPlate) == 0x30, "UISukiPlate layout");
static_assert(offsetof(UISukiPlate, m_Scale) == 0x20, "UISukiPlate layout");

// The button and the check of one of the display's buttons.
struct UISukiKey {
    UILayer* m_Button = nullptr;  // AC_Parts_Key
    UILayer* m_Check = nullptr;   // AC_Parts_Check
    // Placement and scale (provisional names; set by the constructor).
    math::Vec3 m_Position = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x10
    math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x20
};
static_assert(sizeof(UISukiKey) == 0x30, "UISukiKey layout");
static_assert(offsetof(UISukiKey, m_Scale) == 0x20, "UISukiKey layout");

const s32 SUKI_PLATE_MAX = 2;
const s32 SUKI_KEY_MAX = 14;
// The locators each plate gets (all named Lct_Key_1 on the first plate, Lct_Key_2 on the second).
const s32 SUKI_PLATE_LOCATOR_COUNT = 7;

class UISuki : public UIBase {
public:
    using UIBase::UIBase;
    ~UISuki() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    // Brings each round's plate in and out, and shows each button of the round as the player
    // presses it.
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_Layout
    u8 pad_1f8[0x200 - 0x1f8];
    UISukiPlate m_Plates[SUKI_PLATE_MAX];  // 0x200
    UISukiKey m_Keys[SUKI_KEY_MAX];  // 0x260
    // The ACWork::m_Suki.m_Step the display last acted on, and the plate in use (its keys are
    // m_Keys[plate * SUKI_PLATE_LOCATOR_COUNT + i]).
    s32 m_DispStep = 0;  // 0x500
    s32 m_Plate = 0;     // 0x504
    // SUKI_STATE_*
    s32 m_State = 0;  // 0x508
};
static_assert(sizeof(UISuki) == 0x510, "UISuki layout");
static_assert(offsetof(UISuki, m_Base) == 0x1f0, "UISuki layout");
static_assert(offsetof(UISuki, m_State) == 0x508, "UISuki layout");

// UISuki::m_State: off, shown, closing.
const s32 SUKI_STATE_NONE = 0;
const s32 SUKI_STATE_SHOWN = 1;
const s32 SUKI_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
