#pragma once

// The action command display for one timed button press (RTTI wld::btl::ui::UITimingA, vtable
// 0x7100ee2d80).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UITimingA : public UIBase {
public:
    using UIBase::UIBase;
    ~UITimingA() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14 (0x71007e53b0): once the layouts are loaded, hides them, creates their locators
    // and reads the display offset.
    virtual void setup();

    // Shows the display for a new action command (0x71007e5110).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;        // 0x1f0: AC_Layout
    UILayer* m_Button = nullptr;      // 0x1f8: AC_Parts_Key
    UILayer* m_ButtonBase = nullptr;  // 0x200: AC_Key_Base
    // Where the key base is placed and its scale (provisional names; set by the constructor).
    math::Vec3 m_ButtonBasePosition = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x210
    math::Vec3 m_ButtonBaseScale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x220
    // Frames the button keeps glowing after a press.
    f32 m_GlowTimer = 0.0f;  // 0x230
    bool m_Pressed = false;   // 0x234
    // The action command's result count at the last press.
    s32 m_ResultCount = 0;  // 0x238
    // UITIMINGA_STATE_*
    s32 m_State = 0;  // 0x23c
};
static_assert(sizeof(UITimingA) == 0x240, "UITimingA layout");
static_assert(offsetof(UITimingA, m_Base) == 0x1f0, "UITimingA layout");
static_assert(offsetof(UITimingA, m_State) == 0x23c, "UITimingA layout");

// UITimingA::m_State: off, shown, closing (hidden once the layout's animation ends).
const s32 UITIMINGA_STATE_NONE = 0;
const s32 UITIMINGA_STATE_SHOWN = 1;
const s32 UITIMINGA_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
