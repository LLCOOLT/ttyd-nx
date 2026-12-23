#pragma once

// The display of an action command that presses buttons in time with a gauge (RTTI
// wld::btl::ui::UIGaugeTiming2, vtable 0x7100ee3e50).

#include <stddef.h>

#include "snd/handle_ptr.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// A button of the display and the layer that goes with it.
struct UIGaugeTiming2Key {
    UILayer* m_Button;  // AC_Parts_Key
    UILayer* m_Check;  // AC_Parts_Check
};

class UIGaugeTiming2 : public UIBase {
public:
    using UIBase::UIBase;
    ~UIGaugeTiming2() override;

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
    // Opens the display when the command starts (0x710081c1ac).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_Layout
    UILayer* m_Gauge = nullptr;  // 0x1f8: AC_YOSB3
    UIGaugeTiming2Key m_Keys[4] = {};  // 0x200
    // GAUGE_TIMING2_STATE_*
    s32 m_State = 0;  // 0x240
    u8 pad_244[0x248 - 0x244];
    // The sound of the gauge.
    snd::Handle m_Sound;  // 0x248
};
static_assert(sizeof(UIGaugeTiming2) == 0x260, "UIGaugeTiming2 layout");
static_assert(offsetof(UIGaugeTiming2, m_Base) == 0x1f0, "UIGaugeTiming2 layout");
static_assert(offsetof(UIGaugeTiming2, m_Sound) == 0x248, "UIGaugeTiming2 layout");

// UIGaugeTiming2::m_State: off, shown, closing.
const s32 GAUGE_TIMING2_STATE_NONE = 0;
const s32 GAUGE_TIMING2_STATE_SHOWN = 1;
const s32 GAUGE_TIMING2_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
