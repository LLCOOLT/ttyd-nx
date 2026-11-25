#pragma once

// The gauge display of the action commands that mash a button or the stick by levels (RTTI
// wld::btl::ui::UIRepeatDlyLv, vtable 0x7100ee39f0).

#include "snd/handle_ptr.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

class UIRepeatDlyLv : public UIBase {
public:
    ~UIRepeatDlyLv() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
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
    UILayer* m_Mash;  // 0x208: AC_Parts_Mash
    UILayer* m_Key2;  // 0x210: AC_Parts_Key
    UILayer* m_Stick;  // 0x218: AC_Parts_Stick
    UILayer* m_Check;  // 0x220: AC_Parts_Check
    UILayer* m_Star;  // 0x228: AC_Parts_Redstar
    u8 pad_230[0x268 - 0x230];
    // The sounds of the gauge.
    snd::Handle m_Sounds[4];  // 0x268
    u8 pad_2a8[0x4b0 - 0x2a8];
    // REPEAT_DLY_LV_STATE_*
    s32 m_State;  // 0x4b0
};

// UIRepeatDlyLv::m_State: off, shown, closing.
const s32 REPEAT_DLY_LV_STATE_NONE = 0;
const s32 REPEAT_DLY_LV_STATE_SHOWN = 1;
const s32 REPEAT_DLY_LV_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
