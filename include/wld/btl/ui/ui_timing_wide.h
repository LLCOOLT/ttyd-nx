#pragma once

// The display of the wide timing action command (RTTI wld::btl::ui::UITimingWide, vtable
// 0x7100ee3f90).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// The most targets the display shows keys over.
const s32 TIMING_WIDE_KEY_MAX = 10;

// The key over a target and its plate.
struct UITimingWideKey {
    UILayer* m_Plate;  // AC_VVA4
    UILayer* m_Button;  // AC_Parts_Key
};

class UITimingWide : public UIBase {
public:
    using UIBase::UIBase;
    ~UITimingWide() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    // Starts the display for a new command (0x710081fb4c).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UITimingWideKey m_Keys[TIMING_WIDE_KEY_MAX] = {};  // 0x1f0
    UILayer* m_Fire = nullptr;  // 0x290: AC_Hammer_Fire
    UILayer* m_Stick = nullptr;  // 0x298: AC_Parts_Stick
    // How long the stick has been held.
    f32 m_StickTime = 0.0f;  // 0x2a0
    // The frames the stick's display stays once the command ends (12 for an enemy's command).
    f32 m_CloseSpeed = 0.0f;  // 0x2a4
    // TIMING_WIDE_STATE_*
    s32 m_State = 0;  // 0x2a8
};
static_assert(sizeof(UITimingWide) == 0x2b0, "UITimingWide layout");
static_assert(offsetof(UITimingWide, m_Keys) == 0x1f0, "UITimingWide layout");
static_assert(offsetof(UITimingWide, m_State) == 0x2a8, "UITimingWide layout");

// UITimingWide::m_State: off, shown, closing.
const s32 TIMING_WIDE_STATE_NONE = 0;
const s32 TIMING_WIDE_STATE_SHOWN = 1;
const s32 TIMING_WIDE_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
