// The display of Power Lift (unit wld/btl/ui/ui_bakugame, 0x71008286dc).

#include "wld/btl/ui/ui_bakugame.h"

#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ui/sound.h"

namespace wld {
namespace btl {
namespace ui {

UIBakugame::~UIBakugame() {}

void UIBakugame::entry() {
    if (isEntried()) {
        return;
    }
    m_State = BAKUGAME_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_SpSkill3_Layout");
    m_Keys[0].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[0].m_Button);
    m_Keys[0].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[0].m_Mash = new UILayer(m_Manager);
    addChild(m_Keys[0].m_Mash);
    m_Keys[0].m_Mash->load("mash", "ui/battle", "AC_Parts_Mash");
    m_Keys[1].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[1].m_Button);
    m_Keys[1].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[1].m_Mash = new UILayer(m_Manager);
    addChild(m_Keys[1].m_Mash);
    m_Keys[1].m_Mash->load("mash", "ui/battle", "AC_Parts_Mash");
    m_Keys[2].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[2].m_Button);
    m_Keys[2].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[2].m_Mash = new UILayer(m_Manager);
    addChild(m_Keys[2].m_Mash);
    m_Keys[2].m_Mash->load("mash", "ui/battle", "AC_Parts_Mash");
    m_Gauge = new UILayer(m_Manager);
    addChild(m_Gauge);
    m_Gauge->load("gauge", "ui/battle", "AC_Gauge_Meter");
    m_Bomb = new UIModel(m_Manager);
    addChild(m_Bomb);
    m_Bomb->load("bomb", "mobj/battle", "Mobj_StarBomb_btl");
    UIBase::entry();
}

void UIBakugame::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIBakugame::show() {}

void UIBakugame::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Keys[0].m_Mash->hide();
    m_Keys[0].m_Button->hide();
    m_Keys[1].m_Mash->hide();
    m_Keys[1].m_Button->hide();
    m_Keys[2].m_Mash->hide();
    m_Keys[2].m_Button->hide();
    m_Gauge->hide();
    m_Bomb->hide();
    if (m_Sound.isValid()) {
        se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

void UIBakugame::setup() {
    if (m_Base->isReady() && m_Keys[0].m_Mash->isReady() && m_Keys[0].m_Button->isReady() && m_Keys[1].m_Mash->isReady() && m_Keys[1].m_Button->isReady() && m_Keys[2].m_Mash->isReady() && m_Keys[2].m_Button->isReady() && m_Bomb->isReady()) {
        m_Base->createLocator("Lct_Key_Enemy");
        m_Base->createLocator("Lct_Key_Party");
        m_Base->createLocator("Lct_Key_Audience");
        m_Base->createLocator("Lct_Mash_Enemy");
        m_Base->createLocator("Lct_Mash_Party");
        m_Base->createLocator("Lct_Mash_Audience");
        m_Base->hide();
        m_Keys[0].m_Mash->hide();
        m_Keys[0].m_Button->hide();
        m_Keys[1].m_Mash->hide();
        m_Keys[1].m_Button->hide();
        m_Keys[2].m_Mash->hide();
        m_Keys[2].m_Button->hide();
        m_Gauge->hide();
        m_Bomb->hide();
        m_Ready = true;
    }
}

const UIType* UIBakugame::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
