#pragma once

// The display of the special move whose layouts are AC_SpSkill2 (the button row that the
// SAC_DEKA_* parameters time; RTTI wld::btl::ui::UIDeka, vtable 0x7100ee40d0).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// One of the display's two plates (AC_SpSkill2).
struct UIDekaPlate {
    UILayer* m_Layer;
    u8 pad_8[0x40 - 0x8];
};

// The base, the button and the check of one of the display's buttons.
struct UIDekaKey {
    UILayer* m_Base;    // AC_SpSkill2_KeyBase
    UILayer* m_Button;  // AC_Parts_Key
    UILayer* m_Check;   // AC_Parts_Check
    u8 pad_18[0x40 - 0x18];
};

const s32 DEKA_PLATE_MAX = 2;
const s32 DEKA_KEY_MAX = 16;

class UIDeka : public UIBase {
public:
    ~UIDeka() override;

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
    u8 pad_1f8[0x200 - 0x1f8];
    UIDekaPlate m_Plates[DEKA_PLATE_MAX];  // 0x200
    UIDekaKey m_Keys[DEKA_KEY_MAX];  // 0x280
    u8 pad_680[0x68c - 0x680];
    // DEKA_STATE_*
    s32 m_State;  // 0x68c
};

// UIDeka::m_State: off, shown, closing.
const s32 DEKA_STATE_NONE = 0;
const s32 DEKA_STATE_SHOWN = 1;
const s32 DEKA_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
