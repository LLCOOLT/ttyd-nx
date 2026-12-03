#pragma once

// The display of an action command that holds the stick to the left (RTTI
// wld::btl::ui::UIKeepLeft, vtable 0x7100ee2e28).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// A light of the display.
struct UIKeepLeftPoint {
    UILayer* m_Layer;  // AC_Parts_Smalllight
    u8 pad_8[0x30 - 0x8];
};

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

    UILayer* m_Base;  // 0x1f0: AC_Layout
    UILayer* m_Hammer;  // 0x1f8: AC_Hammer
    UIKeepLeftPoint m_Points[9];  // 0x200
    UILayer* m_Star;  // 0x3b0: AC_Parts_Redstar
    UILayer* m_Stick;  // 0x3b8: AC_Parts_Stick
    UILayer* m_Check;  // 0x3c0: AC_Parts_Check
    u8 pad_3c8[0x3f0 - 0x3c8];
    // How long the stick has been held (draw, while the action command takes input).
    f32 m_HoldTime;  // 0x3f0
    // The last light lit, -1 for none.
    s32 m_LitPoint;  // 0x3f4
    // KEEP_LEFT_STATE_*
    s32 m_State;  // 0x3f8
};

// UIKeepLeft::m_State: off, shown, closing.
const s32 KEEP_LEFT_STATE_NONE = 0;
const s32 KEEP_LEFT_STATE_SHOWN = 1;
const s32 KEEP_LEFT_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
