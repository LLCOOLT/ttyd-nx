#pragma once

// The display of Bobbery's Bomb Squad throws (RTTI wld::btl::ui::UIShot, vtable 0x7100ee3c70).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// The number of throws.
const s32 SHOT_BUTTON_COUNT = 3;

class UIShot : public UIBase {
public:
    using UIBase::UIBase;
    ~UIShot() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    // Opens the display when the command starts (0x7100817b08).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_BOMB2_Layout
    UILayer* m_InputBase = nullptr;  // 0x1f8: AC_Input_Key
    UILayer* m_Arrow = nullptr;  // 0x200: AC_BOMB2_Arrow
    UILayer* m_Buttons[SHOT_BUTTON_COUNT] = {};  // 0x208: AC_Parts_Key
    // SHOT_STATE_*
    s32 m_State = 0;  // 0x220
};
static_assert(sizeof(UIShot) == 0x230, "UIShot layout");
static_assert(offsetof(UIShot, m_Base) == 0x1f0, "UIShot layout");
static_assert(offsetof(UIShot, m_State) == 0x220, "UIShot layout");

// UIShot::m_State: off, shown, closing.
const s32 SHOT_STATE_NONE = 0;
const s32 SHOT_STATE_SHOWN = 1;
const s32 SHOT_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
