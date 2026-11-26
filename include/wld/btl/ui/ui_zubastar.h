#pragma once

// The display of Showstopper (RTTI wld::btl::ui::UIZubastar, vtable 0x7100ee4418).

#include "snd/handle_ptr.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// One of the display's star lines and the state of its drawing.
struct UIZubastarLine {
    UILayer* m_Layer;  // SpSkill8_Line
    bool m_Active;
    u8 pad_9[0x1c - 0x9];
    s32 m_Step;
};

class UIZubastar : public UIBase {
public:
    ~UIZubastar() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    // The part of update() that counts down the press glow; pressing A restarts it.
    void updatePress();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base;  // 0x1f0: AC_Layout
    UILayer* m_Gauge;  // 0x1f8: AC_Gauge_Meter
    UILayer* m_Button;  // 0x200: AC_Parts_Key
    UILayer* m_Mash;  // 0x208: AC_Parts_Mash
    UIZubastarLine m_Lines[16];  // 0x210
    u8 pad_410[0x420 - 0x410];
    // ZUBASTAR_STATE_*
    s32 m_State;  // 0x420
    // Set at each press of A and counted down (update).
    f32 m_PressTimer;  // 0x424
    u8 pad_428[0x430 - 0x428];
    // The sound of the gauge.
    snd::Handle m_Sound;  // 0x430
};

// UIZubastar::m_State: off, shown, closing.
const s32 ZUBASTAR_STATE_NONE = 0;
const s32 ZUBASTAR_STATE_SHOWN = 1;
const s32 ZUBASTAR_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
