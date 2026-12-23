#pragma once

// The display of an action command that presses a row of buttons in turn (RTTI
// wld::btl::ui::UIButtonDown, vtable 0x7100ee3ef0).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// A button of the display and the layer that goes with it.
struct UIButtonDownKey {
    UILayer* m_Button;  // AC_Parts_Key
    UILayer* m_Check;  // AC_Parts_Check
};

class UIButtonDown : public UIBase {
public:
    using UIBase::UIBase;
    ~UIButtonDown() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    // Opens the display when the command starts (0x710081e4d8).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_Layout
    UILayer* m_Plate = nullptr;  // 0x1f8: AC_Input_Key
    UIButtonDownKey m_Keys[7] = {};  // 0x200
    // BUTTON_DOWN_STATE_*
    s32 m_State = 0;  // 0x270
};
static_assert(sizeof(UIButtonDown) == 0x280, "UIButtonDown layout");
static_assert(offsetof(UIButtonDown, m_Base) == 0x1f0, "UIButtonDown layout");
static_assert(offsetof(UIButtonDown, m_State) == 0x270, "UIButtonDown layout");

// UIButtonDown::m_State: off, shown, closing.
const s32 BUTTON_DOWN_STATE_NONE = 0;
const s32 BUTTON_DOWN_STATE_SHOWN = 1;
const s32 BUTTON_DOWN_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
