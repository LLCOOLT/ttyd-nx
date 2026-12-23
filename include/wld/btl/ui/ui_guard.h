#pragma once

// The button display of the guard and the counter while their lecture or practice shows the
// input (RTTI wld::btl::ui::UIGuard, vtable 0x7100f07a70).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
class ACWork;
namespace ui {

class UIGuard : public UIBase {
public:
    using UIBase::UIBase;
    ~UIGuard() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14 (0x7100abdd08): once the layouts are loaded, hides them, creates their locators
    // and reads the display offset.
    virtual void setup();

    // Shows the display (0x7100abdb08).
    void start();

    // Places the button beside the player and shows whether it is pressed.
    void drawButton(ACWork* ac);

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
    // UIGUARD_STATE_*
    s32 m_State = 0;  // 0x238
};
static_assert(sizeof(UIGuard) == 0x240, "UIGuard layout");
static_assert(offsetof(UIGuard, m_Base) == 0x1f0, "UIGuard layout");
static_assert(offsetof(UIGuard, m_State) == 0x238, "UIGuard layout");

// UIGuard::m_State: off, shown, closing (hidden once the layout's animation ends).
const s32 UIGUARD_STATE_NONE = 0;
const s32 UIGUARD_STATE_SHOWN = 1;
const s32 UIGUARD_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
