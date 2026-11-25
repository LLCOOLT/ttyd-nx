#pragma once

// The gauge display of an action command that mashes a button to a star (RTTI
// wld::btl::ui::UIPowerGaugeLv2, vtable 0x7100ee3db0).

#include "snd/handle_ptr.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIPowerGaugeLv2 : public UIBase {
public:
    ~UIPowerGaugeLv2() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base;  // 0x1f0: AC_Layout
    UILayer* m_Gauge;  // 0x1f8: AC_Gauge_Meter
    UILayer* m_Key;  // 0x200: AC_Parts_Key
    UILayer* m_Check;  // 0x208: AC_Parts_Check
    UILayer* m_Star;  // 0x210: AC_Parts_Redstar
    u8 pad_218[0x248 - 0x218];
    // The sounds of the rising gauge and of the full gauge.
    snd::Handle m_Sound;  // 0x248
    snd::Handle m_MaxSound;  // 0x258
    // POWER_GAUGE_LV2_STATE_*
    s32 m_State;  // 0x268
};

// UIPowerGaugeLv2::m_State: off, shown, closing.
const s32 POWER_GAUGE_LV2_STATE_NONE = 0;
const s32 POWER_GAUGE_LV2_STATE_SHOWN = 1;
const s32 POWER_GAUGE_LV2_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
