// The enemy's picture and notes that Tattle shows (unit wld/btl/ui/ui_monosiri_view, 0x71007eddbc).

#include "wld/btl/ui/ui_monosiri_view.h"

#include <cstring>
#include <string>

#include "snd/fade.h"
#include "snd/snd.h"
#include "ui/hud/monosiri.h"
#include "ui/manager.h"
#include "wld/btl/data/unit_data.h"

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

// The values the tattle log shows as text instead of a number.
static const s32 MONOSIRI_VALUE_NONE = 888;
static const s32 MONOSIRI_VALUE_UNKNOWN = 999;

// Writes `value` into the pane `pane`: a number, "-" or "?".
static void SetMonosiriValue(UILayer* layer, s32 value, char16_t* buffer, const char* pane) {
    if (value == MONOSIRI_VALUE_NONE) {
        layer->setText("MainMenuLog_List_Enemy17", pane, 0x20004, 1.0f);
    } else if (value == MONOSIRI_VALUE_UNKNOWN) {
        layer->setText("MainMenuLog_List_Enemy16", pane, 0x20004, 1.0f);
    } else {
        layer->setText("MainMenuLog_List_Enemy05", value, buffer, 0x100, pane, 0x20004, 1.0f);
    }
}

// The message the place line uses: "etc" for the kinds met in more places than listed.
static const char* GetPlaceFormat(const char* kind) {
    const ::ui::hud::MonosiriData* entry = ::ui::hud::GetMonosiriData(kind);
    return entry != nullptr && entry->placeEtc ? "MainMenuLog_List_Enemy09_etc" : "MainMenuLog_List_Enemy09";
}

// The label of the place where the kind `kind` was met: its fixed place, else the place of the
// tattle log's place table, else its own place, else "menu_monosiri_nara".
static const char* GetPlace(const char* kind) {
    const ::ui::hud::MonosiriData* entry = ::ui::hud::GetMonosiriData(kind);
    if (entry != nullptr &&
        (entry->placeFixed || (entry->place != nullptr && std::strcmp(entry->place, "menu_monosiri_nara") == 0))) {
        return entry->place;
    }
    s32 index = ::ui::hud::GetMonosiriPlaceIndex(kind);
    if (index != 0) {
        return ::ui::hud::g_MonosiriPlaces[index].label;
    }
    if (entry != nullptr && entry->place != nullptr) {
        return entry->place;
    }
    return "menu_monosiri_nara";
}

// 0x71007ee36c
void UIMonosiriView::draw() {
    if (m_State == MONOSIRI_VIEW_STATE_SHOWN) {
        const ::ui::hud::MonosiriData* monosiri = ::ui::hud::GetMonosiriData(m_Data->m_Name);
        m_Memo->setText(monosiri->name, "Txt_EnemyName", 0x20004, 1.0f);
        m_Memo->setText(monosiri->name, "Txt_EnemyName_Sdw", 0x20004, 1.0f);

        m_Memo->setText(GetPlaceFormat(m_Data->m_Name), GetPlace(m_Data->m_Name), m_PlaceText, 0x100,
                        "Txt_EnemyPlace_Num", 0x20004, 1.0f);

        SetMonosiriValue(m_Memo, monosiri->attack, m_PowerText, "Txt_Attack_Num");
        SetMonosiriValue(m_Memo, monosiri->defense, m_PowerText, "Txt_Defense_Num");
        auto mut_h43 = m_Memo;
        SetMonosiriValue(m_Memo, m_Data->m_MaxHp, m_HpText, "Txt_HP_Num");
        mut_h43->setText("MainMenuLog_List_Enemy10", "Txt_HP", 0x20001, 1.0f);
        m_Memo->setText("MainMenuLog_List_Enemy11", "Txt_Attack", 0x20001, 1.0f);
        m_Memo->setText("MainMenuLog_List_Enemy12", "Txt_Defense", 0x20001, 1.0f);
        m_Memo->setText("MainMenuLog_List_Enemy13", "Txt_EnemyPlace", 0x20001, 1.0f);

        if (monosiri->picture < 0) {
            m_Photo->changeAnime("List_Enemy_Thumb_Unknown", 0, 0, 0.0f);
        } else {
            // The thumbnail is the texture named by the picture number in the UI's second file.
            m_Photo->replaceTexture("Cmn_Dummy_AM", std::to_string(monosiri->picture).c_str(),
                                    nn::gfx::ResTextureFile::ResCast(::ui::g_Manager->m_Files[1]->getData()));
            m_Photo->changeAnime("List_Enemy_Thumb_Open", 0, 0, 0.0f);
        }
    }
    UIBase::draw();
}

// 0x71007ee8a0
void UIMonosiriView::open(const data::UNITDATA* data) {
    // Every kind of Moamoa shares the first one's notes.
    if (std::strstr(data->m_Name, "MOAMOA") != nullptr) {
        data = data::g_UnitDataTable.Find("UNITKIND_ENEMY_MOAMOA");
    }
    m_Data = data;
    m_Position = math::Vec3(0.0f, 0.0f, 80.0f);
    m_Base->m_Position = math::Vec3();
    m_Base->changeAnime("AC_Layout_KURS2_In", 0, 0, 0.0f);
    m_Base->show();
    m_Base->setFollow("Lct_EnemyThumbnail", m_Photo, false);
    m_Base->setFollow("Lct_EnemyStatus", m_Memo, false);
    m_Photo->m_Position = math::Vec3();
    m_Photo->show();
    m_Memo->m_Position = math::Vec3();
    m_Memo->show();
    snd::se::Play("window_in", "SE_BTL_KURS_Learning_Window_In", snd::Fade(0.0f), 0.0f, 1.0f);
    m_State = MONOSIRI_VIEW_STATE_SHOWN;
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
