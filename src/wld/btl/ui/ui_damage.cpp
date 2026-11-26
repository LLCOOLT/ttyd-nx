// The numbers that rise from a unit (unit wld/btl/ui/ui_damage, 0x710083cafc).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIDamage::~UIDamage() {}

void UIDamage::release() {
    UIBase::release();
    for (s32 i = 0; i < DAMAGE_NUMBER_MAX; i++) {
        m_Numbers[i].m_Damage = nullptr;
        m_Numbers[i].m_Recovery = nullptr;
    }
}

void UIDamage::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

void UIDamage::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
}

void UIDamage::hide() {
    m_Visible = false;
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    for (s32 i = 0; i < DAMAGE_NUMBER_MAX; i++) {
        m_Numbers[i].m_Damage->hide();
        m_Numbers[i].m_Recovery->hide();
    }
}

void UIDamage::setup() {
    for (s32 i = 0; i < DAMAGE_NUMBER_MAX; i++) {
        if (!m_Numbers[i].m_Damage->isReady()) {
            return;
        }
        if (!m_Numbers[i].m_Recovery->isReady()) {
            return;
        }
    }
    for (s32 i = 0; i < DAMAGE_NUMBER_MAX; i++) {
        m_Numbers[i].m_Damage->createLocator("Txt_Num");
        m_Numbers[i].m_Recovery->createLocator("Txt_Num");
        m_Numbers[i].m_Damage->hide();
        m_Numbers[i].m_Recovery->hide();
    }
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    show();
    m_Ready = true;
    m_State = 1;
}

const UIType* UIDamage::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
