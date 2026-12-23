#pragma once

// The display of the timed press on a swinging gauge (RTTI wld::btl::ui::UIPendulumCraneTiming,
// vtable 0x7100ee3d10).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIPendulumCraneTiming : public UIBase {
public:
    using UIBase::UIBase;
    ~UIPendulumCraneTiming() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    // Opens the display when the command starts (0x7100818be4).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base = nullptr;  // 0x1f0: AC_Layout
    UILayer* m_Gauge = nullptr;  // 0x1f8: AC_NOKT3
    UILayer* m_Button = nullptr;  // 0x200: AC_Parts_Key
    UILayer* m_Check = nullptr;  // 0x208: AC_Parts_Check
    // PENDULUM_CRANE_TIMING_STATE_*
    s32 m_State = 0;  // 0x210
};
static_assert(sizeof(UIPendulumCraneTiming) == 0x220, "UIPendulumCraneTiming layout");
static_assert(offsetof(UIPendulumCraneTiming, m_Base) == 0x1f0, "UIPendulumCraneTiming layout");
static_assert(offsetof(UIPendulumCraneTiming, m_State) == 0x210, "UIPendulumCraneTiming layout");

// UIPendulumCraneTiming::m_State: off, shown, closing.
const s32 PENDULUM_CRANE_TIMING_STATE_NONE = 0;
const s32 PENDULUM_CRANE_TIMING_STATE_SHOWN = 1;
const s32 PENDULUM_CRANE_TIMING_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
