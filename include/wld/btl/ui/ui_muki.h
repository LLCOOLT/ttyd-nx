#pragma once

// The display of Sweet Treat (RTTI wld::btl::ui::UIMuki, vtable 0x7100ee4238).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// The target points of the base (Lct_TargetPoint_1 to _9) and the panels.
const s32 MUKI_TARGET_POINT_MAX = 9;

class UIMuki : public UIBase {
public:
    using UIBase::UIBase;
    ~UIMuki() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    // The counts of the two gauges, the panels on their target points and the cursor.
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();
    // Opens the display when the game starts (0x710082cc14), and sends the panels out when it
    // ends (0x710082d1fc).
    void start();
    void end();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_SpSkill4_Layout
    UILayer* m_Panels[9] = {};  // 0x1f8: AC_SpSkill4_TargetStar
    UILayer* m_Cursor = nullptr;  // 0x240: AC_SpSkill4_Cursor
    UILayer* m_Button = nullptr;  // 0x248: AC_Parts_Key
    // The texts of the attack and defence counts.
    char16_t m_AttackText[0x100] = {};   // 0x250
    char16_t m_DefenseText[0x100] = {};  // 0x450
    // Where the base's nine target points are on the screen (draw reads them each frame).
    math::Vec3 m_TargetPoints[MUKI_TARGET_POINT_MAX];  // 0x650
    // The frames the press glow has left.
    f32 m_PressTimer = 0.0f;  // 0x6e0
    // MUKI_STATE_*
    s32 m_State = 0;  // 0x6e4
};
static_assert(sizeof(UIMuki) == 0x6f0, "UIMuki layout");
static_assert(offsetof(UIMuki, m_Base) == 0x1f0, "UIMuki layout");
static_assert(offsetof(UIMuki, m_State) == 0x6e4, "UIMuki layout");

// UIMuki::m_State: off, shown, ending, closing (until the base layout's two closing animations
// have played), closed.
const s32 MUKI_STATE_NONE = 0;
const s32 MUKI_STATE_SHOWN = 1;
const s32 MUKI_STATE_END = 2;
const s32 MUKI_STATE_CLOSING = 3;
const s32 MUKI_STATE_CLOSED = 4;

}  // namespace ui
}  // namespace btl
}  // namespace wld
