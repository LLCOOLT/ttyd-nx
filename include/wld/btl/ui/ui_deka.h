#pragma once

// The display of the special move whose layouts are AC_SpSkill2 (the button row that the
// SAC_DEKA_* parameters time; RTTI wld::btl::ui::UIDeka, vtable 0x7100ee40d0).

#include <stddef.h>

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// One of the display's two plates (AC_SpSkill2): its layout and the gauge sound of its meter.
// The two vectors are set by the constructor only (meaning not traced).
struct UIDekaPlate {
    UILayer* m_Layer = nullptr;
    u8 pad_8[0x10 - 0x8];
    math::Vec3 m_Offset = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x10
    math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);   // 0x20
    // SE_BTL_CMN_Sp_Dekaku_Gauge_Lv*, played while the meter fills.
    snd::VoiceHandle m_GaugeSe;  // 0x30
};
static_assert(offsetof(UIDekaPlate, m_GaugeSe) == 0x30, "UIDekaPlate layout");

// The base, the button and the check of one of the display's buttons.
struct UIDekaKey {
    UILayer* m_Base = nullptr;    // AC_SpSkill2_KeyBase
    UILayer* m_Button = nullptr;  // AC_Parts_Key
    UILayer* m_Check = nullptr;   // AC_Parts_Check
    u8 pad_18[0x20 - 0x18];
    math::Vec3 m_Offset = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x20
    math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);   // 0x30
};
static_assert(sizeof(UIDekaKey) == 0x40, "UIDekaKey layout");
static_assert(offsetof(UIDekaKey, m_Scale) == 0x30, "UIDekaKey layout");

// The buttons of each plate (the keys are m_Keys[plate * DEKA_PLATE_KEY_MAX + i]).
const s32 DEKA_PLATE_KEY_MAX = 8;
// The gauge sounds, one level further each time a plate opens.
const s32 DEKA_GAUGE_SE_MAX = 5;

const s32 DEKA_PLATE_MAX = 2;
const s32 DEKA_KEY_MAX = 16;

class UIDeka : public UIBase {
public:
    // Out of line: the manager's set-up calls it (0x71008268d8).
    explicit UIDeka(Manager* manager);
    ~UIDeka() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    // Follows ACWork::m_DekaDispStep: opens a plate and its meter, fills the meter, closes it
    // and opens the other, and places each button of the plate on its meter by its timing.
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();
    // Opens the display when the game starts (0x71008282b8).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base;  // 0x1f0: AC_Layout
    u8 pad_1f8[0x200 - 0x1f8];
    UIDekaPlate m_Plates[DEKA_PLATE_MAX];  // 0x200
    UIDekaKey m_Keys[DEKA_KEY_MAX];  // 0x280
    // The ACWork::m_DekaDispStep the display last acted on, the plate in use and the gauge
    // sound the next plate plays (an index into the DEKA_GAUGE_SE_MAX sounds).
    s32 m_DispStep;  // 0x680
    s32 m_Plate;     // 0x684
    s32 m_GaugeSeLv;  // 0x688
    // DEKA_STATE_*
    s32 m_State;  // 0x68c
};
static_assert(sizeof(UIDeka) == 0x690, "UIDeka layout");
static_assert(offsetof(UIDeka, m_Base) == 0x1f0, "UIDeka layout");
static_assert(offsetof(UIDeka, m_State) == 0x68c, "UIDeka layout");

// UIDeka::m_State: off, shown, closing.
const s32 DEKA_STATE_NONE = 0;
const s32 DEKA_STATE_SHOWN = 1;
const s32 DEKA_STATE_END = 2;

}  // namespace ui
}  // namespace btl
}  // namespace wld
