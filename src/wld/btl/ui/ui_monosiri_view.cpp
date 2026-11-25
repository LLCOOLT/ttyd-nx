// The enemy's picture and notes that Tattle shows (unit wld/btl/ui/ui_monosiri_view, 0x71007eddbc).

#include "wld/btl/ui/ui_monosiri_view.h"

namespace wld {
namespace btl {
namespace ui {

UIMonosiriView::~UIMonosiriView() {}

void UIMonosiriView::entry() {
    if (isEntried()) {
        return;
    }
    m_State = MONOSIRI_VIEW_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Photo = new UILayer(m_Manager);
    addChild(m_Photo);
    m_Photo->load("photo", "ui/menu", "List_Enemy_Thumb");
    m_Memo = new UILayer(m_Manager);
    addChild(m_Memo);
    m_Memo->load("memo", "ui/menu", "List_Enemy_Status");
    UIBase::entry();
}

void UIMonosiriView::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIMonosiriView::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == MONOSIRI_VIEW_STATE_END && m_Base->isAnimeLooped(0)) {
        hide();
        m_State = MONOSIRI_VIEW_STATE_NONE;
        if (isDeleteRequested()) {
            release();
        }
    }
}

void UIMonosiriView::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 80.0f);
    m_Base->show();
}

void UIMonosiriView::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Photo->hide();
    m_Memo->hide();
}

void UIMonosiriView::setup() {
    if (m_Base->isReady() && m_Photo->isReady() && m_Memo->isReady()) {
        m_Base->createLocator("Lct_EnemyThumbnail");
        m_Base->createLocator("Lct_EnemyStatus");
        m_Base->hide();
        m_Ready = true;
    }
}

const UIType* UIMonosiriView::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
