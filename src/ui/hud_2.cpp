// The pause menu's party menu (unit ui/hud_2, from 0x710049a520): the wheel of partners and
// their moves.

#include <string>

#include "pouch/pouch.h"
#include "ui/hud/hud.h"
#include "ui/hud/hud_3.h"
#include "ui/hud/items.h"
#include "ui/hud/win_model.h"
#include "ui/layer.h"
#include "ui/manager.h"
#include "wld/chr/chr.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"

// The partners' move names of the battle data ("PARTY_WEAPON_*"), defined with the moves.
namespace wld {
namespace btl {
namespace weapon {

extern const char* PARTY_WEAPON_PKR_NORMAL_JUMP;
extern const char* PARTY_WEAPON_PKR_MONOSIRI;
extern const char* PARTY_WEAPON_PKR_RENZOKU_ZUTSUKI;
extern const char* PARTY_WEAPON_PKR_KISS;
extern const char* PARTY_WEAPON_PNK_NORMAL_ATTACK;
extern const char* PARTY_WEAPON_PNK_SYUBIBIN_KOURA;
extern const char* PARTY_WEAPON_PNK_LV2;
extern const char* PARTY_WEAPON_PNK_LV3_TSURANUKI;
extern const char* PARTY_WEAPON_PWD_NORMAL;
extern const char* PARTY_WEAPON_PWD_LV1;
extern const char* PARTY_WEAPON_PWD_LV2;
extern const char* PARTY_WEAPON_PWD_LV3_KUMO;
extern const char* PARTY_WEAPON_PYS_NORMAL;
extern const char* PARTY_WEAPON_PYS_LV1_SHOT;
extern const char* PARTY_WEAPON_PYS_LV2_MINIMINI;
extern const char* PARTY_WEAPON_PYS_LV3;
extern const char* PARTY_WEAPON_PTR_NORMAL;
extern const char* PARTY_WEAPON_PTR_LV1;
extern const char* PARTY_WEAPON_PTR_LV2;
extern const char* PARTY_WEAPON_PTR_LV3;
extern const char* PARTY_WEAPON_PBM_NORMAL;
extern const char* PARTY_WEAPON_PBM_LV1;
extern const char* PARTY_WEAPON_PBM_LV2;
extern const char* PARTY_WEAPON_PBM_LV3;
extern const char* PARTY_WEAPON_PCR_NORMAL_L;
extern const char* PARTY_WEAPON_PCR_STEAL;
extern const char* PARTY_WEAPON_PCR_MADOWASE;
extern const char* PARTY_WEAPON_PCR_KISS;

}  // namespace weapon
}  // namespace btl
}  // namespace wld

namespace ui {
namespace hud {

namespace {

using namespace wld::btl::weapon;

// The four moves of each partner the party menu lists.
const s32 WIN_PARTY_SKILL_COUNT = 4;
const char* s_KuriSkills[WIN_PARTY_SKILL_COUNT] = {
    PARTY_WEAPON_PKR_NORMAL_JUMP, PARTY_WEAPON_PKR_MONOSIRI, PARTY_WEAPON_PKR_RENZOKU_ZUTSUKI,
    PARTY_WEAPON_PKR_KISS};
const char* s_NokoSkills[WIN_PARTY_SKILL_COUNT] = {
    PARTY_WEAPON_PNK_NORMAL_ATTACK, PARTY_WEAPON_PNK_SYUBIBIN_KOURA, PARTY_WEAPON_PNK_LV2,
    PARTY_WEAPON_PNK_LV3_TSURANUKI};
const char* s_CloudSkills[WIN_PARTY_SKILL_COUNT] = {
    PARTY_WEAPON_PWD_NORMAL, PARTY_WEAPON_PWD_LV1, PARTY_WEAPON_PWD_LV2, PARTY_WEAPON_PWD_LV3_KUMO};
const char* s_YoshiSkills[WIN_PARTY_SKILL_COUNT] = {
    PARTY_WEAPON_PYS_NORMAL, PARTY_WEAPON_PYS_LV1_SHOT, PARTY_WEAPON_PYS_LV2_MINIMINI,
    PARTY_WEAPON_PYS_LV3};
const char* s_ViviSkills[WIN_PARTY_SKILL_COUNT] = {
    PARTY_WEAPON_PTR_NORMAL, PARTY_WEAPON_PTR_LV1, PARTY_WEAPON_PTR_LV2, PARTY_WEAPON_PTR_LV3};
const char* s_BomSkills[WIN_PARTY_SKILL_COUNT] = {
    PARTY_WEAPON_PBM_NORMAL, PARTY_WEAPON_PBM_LV1, PARTY_WEAPON_PBM_LV2, PARTY_WEAPON_PBM_LV3};
const char* s_ChuSkills[WIN_PARTY_SKILL_COUNT] = {
    PARTY_WEAPON_PCR_NORMAL_L, PARTY_WEAPON_PCR_STEAL, PARTY_WEAPON_PCR_MADOWASE,
    PARTY_WEAPON_PCR_KISS};

}  // namespace

// A partner of the party menu.
struct WinPartyEntry {
    s32 id;               // its party id
    s32 icon;             // the icon of its name (the Yoshi's follows its colour)
    const char* name;     // the message of its name
    const char* explain;  // the message of the explanation window
    const char** skills;  // its moves (WIN_PARTY_SKILL_COUNT)
};

const s32 WIN_PARTY_ENTRY_COUNT = 7;
const s32 WIN_PARTY_ENTRY_YOSHI = 3;
// The Yoshi's name icon for colour 0; the colours from 6 on share 0x15e.
const s32 WIN_PARTY_YOSHI_ICON = 0x158;
const s32 WIN_PARTY_YOSHI_ICON_COLORS = 6;

WinPartyEntry g_WinPartyEntries[WIN_PARTY_ENTRY_COUNT] = {
    {1, 0x155, "name_party0", "msg_menu_party_kuri", s_KuriSkills},
    {2, 0x156, "name_party1", "msg_menu_party_noko", s_NokoSkills},
    {5, 0x15f, "name_party4", "msg_menu_party_cloud", s_CloudSkills},
    {4, 0x158, "name_party3_naming", "msg_menu_party_yoshi", s_YoshiSkills},
    {6, 0x160, "name_party5", "msg_menu_party_vivi", s_ViviSkills},
    {3, 0x157, "name_party2", "msg_menu_party_bom", s_BomSkills},
    {7, 0x161, "name_party6", "msg_menu_party_chu", s_ChuSkills},
};

namespace {

// The party menu's layout.
inline Layer& PartyMenu() {
    return g_WinModel.m_Menus[WIN_MENU_PARTY];
}

// Points the menu's cursor finger at (x, y).
inline void SetCursorPos(WinWork* wp, f32 x, f32 y) {
    if (wp->cursorX != x || wp->cursorY != y) {
        wp->cursorX = x;
        wp->cursorY = y;
    }
}

// Whether partner `id` joined the party and is not away.
inline bool IsPartyIn(s32 id) {
    const pouch::PouchParty& party = pouch::g_PouchData->party[id];
    bool joined = party.joined;
    bool away = party.away;
    return joined && !away;
}

}  // namespace

void winPartyListMake(WinWork* wp) {
    wp->partyCount = 0;
    for (s32 i = 0; i < WIN_PARTY_ENTRY_COUNT; i++) {
        if (IsPartyIn(g_WinPartyEntries[i].id)) {
            wp->partyIds[wp->partyCount] = g_WinPartyEntries[i].id;
            wp->partyCount++;
        }
    }
    pouch::PouchData* pouch = pouch::g_PouchData;
    wp->partyCursor = 0;
    s32 following = pouch->followingParty;
    for (s32 i = 0; i < wp->partyCount; i++) {
        if (following == wp->partyIds[i]) {
            wp->partyCursor = i;
            break;
        }
    }
    s32 cursor = wp->partyCursor;
    s32 id = wp->partyIds[cursor];
    for (s32 i = 0; i < WIN_PARTY_ENTRY_COUNT; i++) {
        if (g_WinPartyEntries[i].id == id) {
            wp->partyEntry = i;
            break;
        }
    }
    wp->partyFront = cursor;
    wp->partyState = 0;
    wp->partyAngle = wp->partyAngleTo = 360.0f / wp->partyCount * cursor;
    wp->partySkillCount = pouch->party[g_WinPartyEntries[wp->partyEntry].id].lv + 2;
    u8 color = pouch->party[pouch::PARTY_YOSHI].color;
    g_WinPartyEntries[WIN_PARTY_ENTRY_YOSHI].icon =
        color < WIN_PARTY_YOSHI_ICON_COLORS ? WIN_PARTY_YOSHI_ICON + color
                                            : WIN_PARTY_YOSHI_ICON + WIN_PARTY_YOSHI_ICON_COLORS;
}

// FAKE: weak keeps the call from winPartyInit and its unread argument (as winItemButtonsUpdate).
__attribute__((weak)) void winPartySkillsReset(WinWork* wp) {
    for (s32 i = 0; i < WIN_PARTY_SKILL_COUNT; i++) {
        PartyMenu().playPartAnim(("Lct_Skill" + std::to_string(i + 1)).c_str(), "Btn_Select_Skill_Default",
                                 0, false, false, false);
    }
}

void winPartyChangeButtons(WinWork* wp, bool enable) {
    PartyMenu().playAnim(enable ? "MainMenu_Party_KeyAssign_Enable" : "MainMenu_Party_KeyAssign_Disable",
                         2, false, false, false);
    PartyMenu().playAnim(enable ? "MainMenu_Party_Change_Off" : "MainMenu_Party_Change_On", 3, false,
                         false, false);
}

void winPartyInit(WinWork* wp) {
    if (wp->partyCount == 0) {
        SetCursorPos(wp, -1000.0f, 0.0f);
        if (!PartyMenu().m_Parts.empty()) {
            PartyMenu().hideLocator(nullptr);
        }
        return;
    }
    wp->partyTimer = 0.0f;
    wp->partyState = 0;
    wp->partyAngle = wp->partyAngleTo = 360.0f / wp->partyCount * wp->partyCursor;
    SetCursorPos(wp, -200.0f, 20.0f);
    winPartySkillsReset(wp);
    winPartyChangeButtons(wp, false);
    Explain* explain = g_Manager->m_Explain;
    explain->m_InRequested = true;
    explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
    explain->m_Ending = true;
    explain->m_Shown = true;
    winExplainSet(wp, 0, g_WinPartyEntries[wp->partyEntry].explain, "", "", -1);
    for (s32 i = 0; i < wp->partyCount; i++) {
        Layer& chr = g_WinModel.m_PartyChrs[wp->partyIds[i]];
        chr.show();
        wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
        chr.playAnim(mario->m_Pera->m_Type == wld::chr::PERA_DOT ? "N_StopA1" : "N_WaitA1", 0, false,
                     false, false);
    }
}

void winPartyExit(WinWork* wp) {
    for (s32 id = 1; id <= WIN_PARTY_CHR_COUNT; id++) {
        g_WinModel.m_PartyChrs[id].hide();
    }
    g_Manager->removeBind("Wdw_AcImg");
    wp->partyTimer = 0.0f;
}

void winPartyAcImgOut() {
    if (!g_WinModel.m_Fade.m_Parts.empty()) {
        g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
    }
    g_Manager->findBind("Wdw_AcImg")->playAnim("Wdw_AcImg_Out", 0, false, false, false);
}

void winPartySkillCursor(WinWork* wp, s32 from, s32 to) {
    if (from == to) {
        return;
    }
    if (from >= 0) {
        PartyMenu().playPartAnim(("Lct_Skill" + std::to_string(from + 1)).c_str(),
                                 "Btn_Select_Skill_Default", 0, false, false, false);
    }
    if (to >= 0) {
        PartyMenu().playPartAnim(("Lct_Skill" + std::to_string(to + 1)).c_str(),
                                 "Btn_Select_Skill_Select", 0, false, false, false);
    }
}

}  // namespace hud
}  // namespace ui
