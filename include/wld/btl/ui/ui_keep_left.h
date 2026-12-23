#pragma once

// The display of an action command that holds the stick to the left (RTTI
// wld::btl::ui::UIKeepLeft, vtable 0x7100ee2e28).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// A light of the display.
struct UIKeepLeftPoint {
    UILayer* m_Layer = nullptr;  // AC_Parts_Smalllight
    // Placement and scale (provisional names; set by the constructor).
    math::Vec3 m_Position = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x10
    math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x20
};
static_assert(sizeof(UIKeepLeftPoint) == 0x30, "UIKeepLeftPoint layout");
static_assert(offsetof(UIKeepLeftPoint, m_Scale) == 0x20, "UIKeepLeftPoint layout");

class UIKeepLeft : public UIBase {
public:
    using UIBase::UIBase;
    ~UIKeepLeft() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    // The part of draw() that follows the action command.
    void drawAC();
    // Shows the display for a new command (0x71007e7104).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_Layout
    UILayer* m_Hammer = nullptr;  // 0x1f8: AC_Hammer
    UIKeepLeftPoint m_Points[9];  // 0x200
    UILayer* m_Star = nullptr;  // 0x3b0: AC_Parts_Redstar
    UILayer* m_Stick = nullptr;  // 0x3b8: AC_Parts_Stick
    UILayer* m_Check = nullptr;  // 0x3c0: AC_Parts_Check
    math::Vec3 m_CheckPosition = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x3d0 (provisional names)
    math::Vec3 m_CheckScale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x3e0
    // How long the stick has been held (draw, while the action command takes input).
    f32 m_HoldTime = 0.0f;  // 0x3f0
    // The last light lit, -1 for none.
    s32 m_LitPoint = 0;  // 0x3f4
    // KEEP_LEFT_STATE_*
    s32 m_State = 0;  // 0x3f8
};
static_assert(sizeof(UIKeepLeft) == 0x400, "UIKeepLeft layout");
static_assert(offsetof(UIKeepLeft, m_Base) == 0x1f0, "UIKeepLeft layout");
static_assert(offsetof(UIKeepLeft, m_Star) == 0x3b0, "UIKeepLeft layout");
static_assert(offsetof(UIKeepLeft, m_State) == 0x3f8, "UIKeepLeft layout");

// UIKeepLeft::m_State: off, shown, closing.
const s32 KEEP_LEFT_STATE_NONE = 0;
const s32 KEEP_LEFT_STATE_SHOWN = 1;
const s32 KEEP_LEFT_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
