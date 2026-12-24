// The pause menu's party menu: the wheel of partners and their moves.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/shapes/text_pane.h"
#include "math/matrix.h"
#include "msg/pm2.h"
#include "msg/text_writer.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/fnd/string_find.h"
#include "snd/snd.h"
#include "wld/btl/data/unit_data.h"
#include "ui/hud/hud.h"
#include "ui/hud/win_root.h"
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

/** The moves of each partner that the party menu lists: two at the start, one more with each rank. */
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

/** A partner of the party menu. */
struct WinPartyEntry {
    s32 id;               // its party id
    s32 icon;             // the icon of its name (the Yoshi's follows its colour)
    const char* name;     // the message of its name
    const char* explain;  // the message of the explanation window
    const char** skills;  // its moves (WIN_PARTY_SKILL_COUNT)
};

const s32 WIN_PARTY_ENTRY_COUNT = 7;
const s32 WIN_PARTY_ENTRY_YOSHI = 3;
/** The Yoshi's name icon for colour 0; the colours from 6 on share 0x15e. */
const s32 WIN_PARTY_YOSHI_ICON = 0x158;
const s32 WIN_PARTY_YOSHI_ICON_COLORS = 6;

/** The partners in the order of the menu's wheel. */
WinPartyEntry g_WinPartyEntries[WIN_PARTY_ENTRY_COUNT] = {
    {pouch::PARTY_CHRISTINE, 0x155, "name_party0", "msg_menu_party_kuri", s_KuriSkills},
    {pouch::PARTY_NOKOTARO, 0x156, "name_party1", "msg_menu_party_noko", s_NokoSkills},
    {pouch::PARTY_CLOUD, 0x15f, "name_party4", "msg_menu_party_cloud", s_CloudSkills},
    {pouch::PARTY_YOSHI, 0x158, "name_party3_naming", "msg_menu_party_yoshi", s_YoshiSkills},
    {pouch::PARTY_VIVIAN, 0x160, "name_party5", "msg_menu_party_vivi", s_ViviSkills},
    {pouch::PARTY_BARREL, 0x157, "name_party2", "msg_menu_party_bom", s_BomSkills},
    {pouch::PARTY_CHUCHULINA, 0x161, "name_party6", "msg_menu_party_chu", s_ChuSkills},
};

namespace {

/** The party menu's layout. */
inline Layer& PartyMenu() {
    return g_WinModel.m_Menus[WIN_MENU_PARTY];
}

/** Points the menu's cursor finger at (x, y). */
inline void SetCursorPos(WinWork* wp, f32 x, f32 y) {
    if (wp->cursorX != x || wp->cursorY != y) {
        wp->cursorX = x;
        wp->cursorY = y;
    }
}

/** Whether partner `id` joined the party and is not away. */
inline bool IsPartyIn(s32 id) {
    const pouch::PouchParty& party = pouch::g_PouchData->party[id];
    bool joined = party.joined;
    bool away = party.away;
    return joined && !away;
}

}  // namespace

/** Makes the party menu's list of partners as the pause menu opens. */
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
    wp->partyState = WIN_PARTY_STATE_WHEEL;
    wp->partyAngle = wp->partyAngleTo = 360.0f / wp->partyCount * cursor;
    wp->partySkillCount = pouch->party[g_WinPartyEntries[wp->partyEntry].id].lv + 2;
    u8 color = pouch->party[pouch::PARTY_YOSHI].color;
    g_WinPartyEntries[WIN_PARTY_ENTRY_YOSHI].icon =
        color < WIN_PARTY_YOSHI_ICON_COLORS ? WIN_PARTY_YOSHI_ICON + color
                                            : WIN_PARTY_YOSHI_ICON + WIN_PARTY_YOSHI_ICON_COLORS;
}

/** Shows none of the partner's moves as chosen. */
void winPartySkillsReset(WinWork* wp) {
    for (s32 i = 0; i < WIN_PARTY_SKILL_COUNT; i++) {
        winMenuPlayPartAnim(wp, WIN_MENU_PARTY, ("Lct_Skill" + std::to_string(i + 1)).c_str(),
                            "Btn_Select_Skill_Default", 0, false, false, false);
    }
}

/** Shows the key guides that change the partner as usable or not. */
void winPartyChangeButtons(WinWork* wp, bool enable) {
    winMenuPlayAnim(wp, WIN_MENU_PARTY,
                    enable ? "MainMenu_Party_KeyAssign_Enable" : "MainMenu_Party_KeyAssign_Disable", 2, false, false,
                    false);
    winMenuPlayAnim(wp, WIN_MENU_PARTY, enable ? "MainMenu_Party_Change_Off" : "MainMenu_Party_Change_On", 3, false,
                    false, false);
}

/** Shows the party menu's wheel and explanation as its tab opens. */
void winPartyInit(WinWork* wp) {
    if (wp->partyCount == 0) {
        SetCursorPos(wp, -1000.0f, 0.0f);
        if (!PartyMenu().m_Parts.empty()) {
            PartyMenu().hideLocator(nullptr);
        }
        return;
    }
    wp->partyTimer = 0.0f;
    wp->partyState = WIN_PARTY_STATE_WHEEL;
    wp->partyAngle = wp->partyAngleTo = 360.0f / wp->partyCount * wp->partyCursor;
    SetCursorPos(wp, -200.0f, 20.0f);
    winPartySkillsReset(wp);
    winPartyChangeButtons(wp, false);
    Explain* explain = g_Manager->m_Explain;
    explain->m_InRequested = true;
    explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
    explain->m_HeldByMenu = true;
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

/** Hides the partners as the party menu closes. */
void winPartyExit(WinWork* wp) {
    for (s32 id = 1; id <= WIN_PARTY_CHR_COUNT; id++) {
        g_WinModel.m_PartyChrs[id].hideOutOfLine();
    }
    g_Manager->removeBind("Wdw_AcImg");
    wp->partyTimer = 0.0f;
}

/** Takes the window with a move's picture out. */
void winPartyAcImgOut() {
    if (!g_WinModel.m_Fade.m_Parts.empty()) {
        g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
    }
    g_Manager->findBind("Wdw_AcImg")->playAnim("Wdw_AcImg_Out", 0, false, false, false);
}

/** Shows move `to` of the partner as chosen and move `from` as not; -1 for none. */
void winPartySkillCursor(WinWork* wp, s32 from, s32 to) {
    if (from == to) {
        return;
    }
    if (from >= 0) {
        winMenuPlayPartAnim(wp, WIN_MENU_PARTY, ("Lct_Skill" + std::to_string(from + 1)).c_str(),
                            "Btn_Select_Skill_Default", 0, false, false, false);
    }
    if (to >= 0) {
        winMenuPlayPartAnim(wp, WIN_MENU_PARTY, ("Lct_Skill" + std::to_string(to + 1)).c_str(),
                            "Btn_Select_Skill_Select", 0, false, false, false);
    }
}

namespace {

/** The move pictures' animations, by party menu entry. */
const char* const s_AcImgTypes[WIN_PARTY_ENTRY_COUNT] = {
    "Wdw_AcImg_Type_KURS",
    "Wdw_AcImg_Type_NOKT",
    "Wdw_AcImg_Type_CLDA",
    "Wdw_AcImg_Type_YOSB",
    "Wdw_AcImg_Type_VVA",
    "Wdw_AcImg_Type_BOMB",
    "Wdw_AcImg_Type_TYUR",
};

/** The weapon of the party move called `name` (g_WinPartyEntries[entry].skills[skill]). */
// FAKE: a copy of winGetWeapon in this file, as the original tests its result for null below.
inline const wld::btl::data::WEAPON* PartySkillWeapon(const char* name) {
    const snd::fnd::StringFind<wld::btl::data::WEAPON>& table = wld::btl::data::g_WeaponTable;
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    snd::fnd::StringFind<wld::btl::data::WEAPON>::SearchData** found =
        table.Search(table.m_Sorted, table.m_Count, hash, name, 0);
    return found != nullptr ? (*found)->m_Data : nullptr;
}

/** Sets WinWork::partyEntry to the party menu entry of partner `id`. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
inline __attribute__((always_inline)) void SetPartyEntry(WinWork* wp, s32 id) {
    for (s32 i = 0; i < WIN_PARTY_ENTRY_COUNT; i++) {
        if (g_WinPartyEntries[i].id == id) {
            wp->partyEntry = i;
            return;
        }
    }
}

/** Prints `length` units of `text` from the writer's origin in the style of `style`. */
inline void PrintStyled(msg::TextWriter* writer, const char16_t* text, s32 length, const char* style) {
    writer->StartPrint();
    writer->resetCursor();
    msg::SetTextStyle(writer, style);
    {
        nn::font::TextWriterBase<u16> printer(*writer);
        printer.PrintImpl(msg::AsU16(text), length, 0, nullptr, nullptr);
        writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
    }
    writer->EndPrint();
}

/** The text writer of node `node` of the layer's own model; the node must exist. */
inline msg::TextWriter* NodeWriter(Layer* layer, const char* node) {
    return layer->findUI(layer->m_Model, node)->m_TextPane.get()->m_Writer.get();
}

/** Shows the layer and its parts (a copy of Layer::show). */
inline void ShowLayer(Layer& layer) {
    for (const std::unique_ptr<BindModel>& part : layer.m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (layer.m_ScissorTop != nullptr) {
        layer.m_ScissorTop->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    if (layer.m_ScissorBottom != nullptr) {
        layer.m_ScissorBottom->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
}

/** Shows the thin black fade just behind a window at depth `z` and fades it in. */
inline void FadeInBehind(f32 z) {
    Layer& fade = g_WinModel.m_Fade;
    if (fade.m_Parts.empty()) {
        return;
    }
    if (!fade.isShown()) {
        ShowLayer(fade);
    }
    if (fade.m_Model != nullptr) {
        fade.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, z - 1.0f, 0.0f};
    }
    fade.playAnim("Fade_Thin_Black_In", 0, false, false, false);
}

/** The renderer's object called `name`, or null (a copy of Renderer::findObj). */
inline gfx::RenderObj* FindSceneObj(gfx::Renderer& renderer, const char* name) {
    std::vector<gfx::Renderer::Entry>::iterator it = renderer.m_Entries.begin();
    std::vector<gfx::Renderer::Entry>::iterator end = renderer.m_Entries.end();
    for (; it != end; ++it) {
        if (std::strcmp(it->m_Name, name) == 0) {
            break;
        }
    }
    if (it == end) {
        return nullptr;
    }
    return it->m_Obj.get();
}

}  // namespace

/**
 * Opens the window with the picture of move `skill` of party menu entry `entry`, its name, its action command
 * and its note ("Wdw_AcImg").
 */
void party_skill_guide_disp(s32 entry, s32 skill) {
    Layer* window = g_Manager->addBind("Wdw_AcImg");
    SceneNode* root = g_SceneNodes->m_First;
    while (root != nullptr && std::strcmp(root->m_Name, "root") != 0) {
        root = root->m_Next;
    }
    gfx::SceneObj* scene = dynamic_cast<gfx::SceneObj*>(FindSceneObj(*gfx::g_Manager->m_Renderer, "fldScene2d"));
    window->setup("Wdw_AcImg", root, scene, false);
    f32 z = 210.0f;
    window->setOnLoaded([window, entry, skill, z] {
        FadeInBehind(z);
        window->playAnim("Wdw_AcImg_In", 0, false, false, false);
        window->playAnim(s_AcImgTypes[entry], 1, false, false, false);
        window->setAnimSpeed(1, 0.0f);
        window->setAnimFrame(1, static_cast<f32>(skill));
        if (window->m_Model != nullptr) {
            window->m_Model->m_Translate = float32x4_t{0.0f, 0.0f, z, 0.0f};
        }
        const wld::btl::data::WEAPON* weapon = PartySkillWeapon(g_WinPartyEntries[entry].skills[skill]);

        {
            msg::pm2::InsertValues title;
            title.values[0] = msg::Message::Value(weapon->m_MsgName);
            char16_t text[0x80];
            s32 length = msg::pm2::ExpandText(title, text, 0x100, "Wdw_AcImg_00");
            PrintStyled(NodeWriter(window, "Txt_Title"), text, length, "Wdw_AcImg_00");
        }
        {
            msg::pm2::InsertValues ac;
            ac.values[0] = msg::Message::Value(weapon->m_MsgAc);
            char16_t text[0x80];
            s32 length = msg::pm2::ExpandText(ac, text, 0x100, "Wdw_AcImg_02");
            PrintStyled(NodeWriter(window, "Txt_Ac"), text, length, "Wdw_AcImg_02");
        }

        std::string note = weapon->m_MsgNote;
        msg::TextWriter* writer = NodeWriter(window, "Txt_Note");
        writer->StartPrint();
        writer->resetCursor();
        msg::PrintLabel(writer, note.c_str());
        writer->EndPrint();
    });
}

/**
 * One frame of the party menu: the wheel of partners, the moves of the front one, and the window with a move's
 * picture. Returns -2 to close the menu, -1 or 1 for the tab to the left or right, 0 to stay.
 */
s32 winPartyMain(WinWork* wp) {
    s32 count = wp->partyCount;
    if (count == 0) {
        u32 trigger = wp->trigger;
        if (!(trigger & WIN_KEY_B)) {
            if (trigger & WIN_KEY_L) {
                return -1;
            }
            if (trigger & WIN_KEY_R) {
                return 1;
            }
            if (!(trigger & WIN_KEY_CLOSE)) {
                return 0;
            }
        }
        wp->partyChanged = 0;
        return -2;
    }
    // The chosen partner's animation plays out before the menu closes.
    if (wp->partyTimer > 0.0f) {
        wp->partyTimer -= pouch::g_PouchData->fieldTimeStep;
        if (!(wp->partyTimer <= 0.0f)) {
            return 0;
        }
        wp->partyChanged = 1;
        wp->partyTimer = 1.0f;
        return -2;
    }
    switch (wp->partyState) {
    case WIN_PARTY_STATE_WHEEL: {
        // FAKE: the sheet is read from the global work here, not from `wp`.
        if (g_WinWork.sheets[0].state == WIN_SHEET_STATE_SHOWN) {
            u32 trigger = wp->trigger;
            if (trigger & WIN_KEY_A) {
                wp->partyTimer = pouch::g_PouchData->fieldTimeStep * 7.0f;
                s32 id = wp->partyIds[wp->partyCursor];
                Layer& chr = g_WinModel.m_PartyChrs[id];
                wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
                if (mario->m_Pera->m_Type == wld::chr::PERA_DOT) {
                    chr.playAnim("N_TalkA1", 0, false, false, true);
                } else {
                    switch (id) {
                    case pouch::PARTY_CHRISTINE:
                        chr.playAnim("N_KissA1", 0, false, false, true);
                        snd::se::Play("", "SE_SYS_Menu_Party_Decide_KURS", snd::Fade(0.0f), 0.0f, 1.0f);
                        break;
                    case pouch::PARTY_NOKOTARO:
                        chr.playAnim("N_AppealA1", 0, false, false, true);
                        snd::se::Play("", "SE_SYS_Menu_Party_Decide_NOKT", snd::Fade(0.0f), 0.0f, 1.0f);
                        break;
                    case pouch::PARTY_CLOUD:
                        chr.playAnim("N_AppealB1", 0, false, false, true);
                        snd::se::Play("", "SE_SYS_Menu_Party_Decide_CLDA", snd::Fade(0.0f), 0.0f, 1.0f);
                        break;
                    case pouch::PARTY_YOSHI:
                        chr.playAnim("N_BoastA1", 0, false, false, true);
                        snd::se::Play("", "SE_SYS_Menu_Party_Decide_YOSB", snd::Fade(0.0f), 0.0f, 1.0f);
                        break;
                    case pouch::PARTY_VIVIAN:
                        chr.playAnim("N_AttackD1", 0, false, false, true);
                        snd::se::Play("", "SE_SYS_Menu_Party_Decide_VVA", snd::Fade(0.0f), 0.0f, 1.0f);
                        break;
                    case pouch::PARTY_BARREL:
                        chr.playAnim("N_AppealB1", 0, false, false, true);
                        snd::se::Play("", "SE_SYS_Menu_Party_Decide_BOMB", snd::Fade(0.0f), 0.0f, 1.0f);
                        break;
                    case pouch::PARTY_CHUCHULINA:
                        chr.playAnim("N_AttackB1", 0, false, false, true);
                        snd::se::Play("", "SE_SYS_Menu_Party_Decide_TYUR", snd::Fade(0.0f), 0.0f, 1.0f);
                        break;
                    }
                }
                snd::se::Play("", "SE_SYS_Menu_Decide_Partner", snd::Fade(0.0f), 0.0f, 1.0f);
                break;
            }
            if (wp->stickRepeat & WIN_KEY_STICK_DOWN) {
                // Down goes to the partner's moves.
                wp->partySkill = 0;
                wp->partyState = WIN_PARTY_STATE_SKILL;
                winPartySkillCursor(wp, -1, 0);
                winPartyChangeButtons(wp, true);
                snd::se::Play("", "SE_SYS_Menu_Party_Cursor_In", snd::Fade(0.0f), 0.0f, 1.0f);
            } else {
                if (trigger & WIN_KEY_B) {
                    wp->partyChanged = 0;
                    return -2;
                }
                if (trigger & WIN_KEY_L) {
                    return -1;
                }
                if (trigger & WIN_KEY_R) {
                    return 1;
                }
                if (trigger & WIN_KEY_CLOSE) {
                    wp->partyChanged = 0;
                    return -2;
                }
                // The wheel turns once it is near where it turns to. Each turn plays its own sound and then looks for
                // the front partner's entry.
                if ((wp->repeat & WIN_KEY_STICK_LEFT) && std::fabs(wp->partyAngle - wp->partyAngleTo) < 20.0f) {
                    s32 wheelCount = wp->partyCount;
                    s32 prev = wp->partyCursor;
                    s32 next = prev - 1;
                    if (prev < 1) {
                        do {
                            next += wheelCount;
                        } while (next < 0);
                    }
                    wp->partyCursor = next;
                    wp->partyAngleTo = 360.0f / static_cast<f32>(wheelCount) * static_cast<f32>(next);
                    while (wp->partyAngle < wp->partyAngleTo) {
                        wp->partyAngle += 360.0f;
                    }
                    if (prev != next) {
                        snd::VoiceHandle voice =
                            snd::se::Play("", "SE_SYS_Menu_Party_Ring_Turn", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    SetPartyEntry(wp, wp->partyIds[wp->partyCursor]);
                } else if ((wp->repeat & WIN_KEY_STICK_RIGHT) && std::fabs(wp->partyAngle - wp->partyAngleTo) < 20.0f) {
                    s32 wheelCount = wp->partyCount;
                    s32 prev = wp->partyCursor;
                    s32 next = prev + 1;
                    while (next >= wheelCount) {
                        next -= wheelCount;
                    }
                    wp->partyCursor = next;
                    wp->partyAngleTo = 360.0f / static_cast<f32>(wheelCount) * static_cast<f32>(next);
                    while (wp->partyAngle > wp->partyAngleTo) {
                        wp->partyAngle -= 360.0f;
                    }
                    if (prev != next) {
                        snd::VoiceHandle voice =
                            snd::se::Play("", "SE_SYS_Menu_Party_Ring_Turn", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    SetPartyEntry(wp, wp->partyIds[wp->partyCursor]);
                } else {
                    goto explain;
                }
            }
        }
    explain:
        if (wp->cursorX != -60.0f || wp->cursorY != 125.0f) {
            wp->cursorX = -60.0f;
            wp->cursorY = 125.0f;
        }
        wp->partySkillCount = pouch::g_PouchData->party[g_WinPartyEntries[wp->partyEntry].id].lv + 2;
        winExplainSet(wp, 0, g_WinPartyEntries[wp->partyEntry].explain, "", "", -1);
        break;
    }
    case WIN_PARTY_STATE_SKILL: {
        u32 trigger = wp->trigger;
        if (trigger & WIN_KEY_A) {
            wp->partyState = WIN_PARTY_STATE_IMG_IN;
            winMenuPlayPartAnim(wp, WIN_MENU_PARTY, ("Lct_Skill" + std::to_string(wp->partySkill + 1)).c_str(),
                                "Btn_Select_Skill_Push", 0, true, false, false);
            party_skill_guide_disp(wp->partyEntry, wp->partySkill);
            snd::se::Play("", "SE_SYS_Menu_Party_Window_Open", snd::Fade(0.0f), 0.0f, 1.0f);
        } else if (wp->stickRepeat & WIN_KEY_STICK_UP) {
            s32 prev = wp->partySkill;
            if (prev == 0) {
                // Up from the first move goes back to the wheel.
                snd::se::Play("", "SE_SYS_Menu_Party_Cursor_Out", snd::Fade(0.0f), 0.0f, 1.0f);
                wp->partyState = WIN_PARTY_STATE_WHEEL;
                winPartySkillCursor(wp, wp->partySkill, -1);
                winPartyChangeButtons(wp, false);
            } else {
                wp->partySkill = prev - 1;
                if (prev < 1) {
                    wp->partySkill = wp->partySkillCount - 1;
                }
                winPartySkillCursor(wp, prev, wp->partySkill);
                snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
            }
        } else if (wp->stickRepeat & WIN_KEY_STICK_DOWN) {
            s32 prev = wp->partySkill;
            s32 next = prev + 1 < wp->partySkillCount ? prev + 1 : 0;
            // Only `repeat` wraps to the first move, not the stick's own.
            u32 wraps = wp->repeat & WIN_KEY_STICK_DOWN;
            if (wraps == 0 && next < prev) {
                next = prev;
            }
            wp->partySkill = next;
            winPartySkillCursor(wp, prev, wp->partySkill);
            snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
        } else {
            if ((wp->repeat & WIN_KEY_STICK_LEFT) && std::fabs(wp->partyAngle - wp->partyAngleTo) < 20.0f) {
                if (count < 2) {
                    return 0;
                }
                s32 wheelCount = wp->partyCount;
                s32 prev = wp->partyCursor;
                s32 next = prev - 1;
                while (next < 0) {
                    next += wheelCount;
                }
                wp->partyCursor = next;
                wp->partyAngleTo = 360.0f / static_cast<f32>(wheelCount) * static_cast<f32>(next);
                while (wp->partyAngle < wp->partyAngleTo) {
                    wp->partyAngle += 360.0f;
                }
                if (prev != next) {
                    snd::VoiceHandle voice =
                        snd::se::Play("", "SE_SYS_Menu_Party_Ring_Turn", snd::Fade(0.0f), 0.0f, 1.0f);
                }
                SetPartyEntry(wp, wp->partyIds[wp->partyCursor]);
            } else if ((wp->repeat & WIN_KEY_STICK_RIGHT) && std::fabs(wp->partyAngle - wp->partyAngleTo) < 20.0f) {
                if (count < 2) {
                    return 0;
                }
                s32 wheelCount = wp->partyCount;
                s32 prev = wp->partyCursor;
                s32 next = prev + 1;
                while (next >= wheelCount) {
                    next -= wheelCount;
                }
                wp->partyCursor = next;
                wp->partyAngleTo = 360.0f / static_cast<f32>(wheelCount) * static_cast<f32>(next);
                while (wp->partyAngle > wp->partyAngleTo) {
                    wp->partyAngle -= 360.0f;
                }
                if (prev != next) {
                    snd::VoiceHandle voice =
                        snd::se::Play("", "SE_SYS_Menu_Party_Ring_Turn", snd::Fade(0.0f), 0.0f, 1.0f);
                }
                SetPartyEntry(wp, wp->partyIds[wp->partyCursor]);
            } else {
                if (trigger & WIN_KEY_B) {
                    wp->partyChanged = 0;
                    return -2;
                }
                if (trigger & WIN_KEY_CLOSE) {
                    wp->partyChanged = 0;
                    return -2;
                }
                if (trigger & WIN_KEY_L) {
                    return -1;
                }
                if (trigger & WIN_KEY_R) {
                    return 1;
                }
                goto skill;
            }
            winPartySkillsReset(wp);
            winPartySkillCursor(wp, -1, wp->partySkill);
        }
    skill:
        {
            // A partner of a lower rank has fewer moves: the cursor stays on the last one.
            s32 lv = pouch::g_PouchData->party[g_WinPartyEntries[wp->partyEntry].id].lv;
            wp->partySkillCount = lv + 2;
            s32 skillNow = wp->partySkill;
            s32 last = lv + 1;
            if (skillNow > last) {
                wp->partySkill = last;
                winPartySkillCursor(wp, skillNow, last);
            }
            std::string part = "Lct_Skill";
            part += std::to_string(wp->partySkill + 1);
            math::Vec3 pos = winGetLocatorPos(wp, WIN_MENU_PARTY, part.c_str(), "Lct_C_");
            f32 x = vgetq_lane_f32(pos._v, 0);
            f32 y = vgetq_lane_f32(pos._v, 1);
            if (wp->cursorX != x || wp->cursorY != y) {
                if (!__builtin_isnan(x) && !__builtin_isnan(y)) {
                    if (x > 3840.0f || x < -3840.0f || y > 2160.0f || y < -2160.0f) {
                        x = std::fmax(std::min(x, 1920.0f), -1920.0f);
                        y = std::fmax(std::min(x, 1080.0f), -1080.0f);  // BUG: from x, not y
                    }
                    wp->cursorX = x;
                    wp->cursorY = y;
                }
            }
            const char* skillName = g_WinPartyEntries[wp->partyEntry].skills[wp->partySkill];
            winExplainSet(wp, 0, winGetWeapon(skillName)->m_MsgExplain, "", "", -1);
            break;
        }
    }
    case WIN_PARTY_STATE_IMG_IN: {
        // The move picture's window opens.
        Layer* window = g_Manager->findBind("Wdw_AcImg");
        if (window == nullptr) {
            return 0;
        }
        if (!window->m_Parts.empty()) {
            gfx::ModelAnim* anim = window->m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
            if (anim == nullptr || anim->isEnd()) {
                wp->partyState = WIN_PARTY_STATE_IMG;
                return 0;
            }
        }
        break;
    }
    case WIN_PARTY_STATE_IMG:
        if (wp->trigger & WIN_KEY_B) {
            wp->partyState = WIN_PARTY_STATE_IMG_OUT;
            if (!g_WinModel.m_Fade.m_Parts.empty()) {
                g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
            }
            g_Manager->findBind("Wdw_AcImg")->playAnim("Wdw_AcImg_Out", 0, false, false, false);
            snd::se::Play("", "SE_SYS_Menu_Party_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
        } else if (wp->trigger & WIN_KEY_CLOSE) {
            winPartyAcImgOut();
            snd::se::Play("", "SE_SYS_Menu_Party_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
            wp->partyChanged = 0;
            return -2;
        }
        break;
    case WIN_PARTY_STATE_IMG_OUT: {
        // The window closes, then the moves have the cursor again.
        Layer* window = g_Manager->findBind("Wdw_AcImg");
        if (window == nullptr) {
            return 0;
        }
        gfx::ModelAnim* anim = window->m_Parts.empty() ? nullptr : window->m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
        if (anim == nullptr || anim->isEnd()) {
            g_Manager->removeBind("Wdw_AcImg");
            wp->partyState = WIN_PARTY_STATE_SKILL;
            return 0;
        }
        break;
    }
    }
    return 0;
}

namespace {

/** The locators of the party menu. */
inline gfx::lct::Manager* PartyLocators() {
    return PartyMenu().m_Model->m_Obj->m_Locators.get();
}

/** Starts `name` on `channel` unless it is the animation playing there. */
inline void PlayAnimOnce(gfx::ModelAnimSet* anims, const char* name, s32 channel) {
    if (std::strcmp(anims->m_Anims[channel] != nullptr ? anims->m_Anims[channel]->m_Name : "", name) != 0) {
        anims->play(name, channel, 0);
    }
}

/** Hides the place of partner `id` on the wheel. */
inline void HidePartner(s32 id) {
    gfx::lct::Locator* locator = PartyLocators()->findLocator(g_WinPartyLocators[id]);
    if (!locator->m_IsEnabled) {
        locator->m_IsEnabled = true;
    }
    locator->m_IsVisible = false;
}

}  // namespace

/** Draws the party menu on sheet `sheet`: the wheel of partners and the chosen one's HP and moves. */
void winPartyDisp(s32 camera, WinWork* wp, s32 sheet) {
    f32 x = wp->sheets[sheet].x;
    f32 y = wp->sheets[sheet].y;
    f32 z = sheet != 0 ? -50.0f : 0.0f;
    Layer& menu = PartyMenu();
    if (!menu.m_Parts.empty() && menu.m_Model != nullptr) {
        menu.m_Model->m_Translate = float32x4_t{x, y, z, 0.0f};
    }
    if (wp->partyCount == 0) {
        return;
    }
    const pouch::PouchParty& party = pouch::g_PouchData->party[g_WinPartyEntries[wp->partyEntry].id];
    winMenuSetText(wp, WIN_MENU_PARTY, "Txt_HP_Num1", "MainMenuParty_Info1_01", party.hp, 0);
    winMenuSetText(wp, WIN_MENU_PARTY, "Txt_HP_Num1_Sdw", "MainMenuParty_Info1_01", party.hp, 0);
    winMenuSetText(wp, WIN_MENU_PARTY, "Txt_HP_Num2", "MainMenuParty_Info1_01", party.maxHp, 0);
    winMenuSetText(wp, WIN_MENU_PARTY, "Txt_HP_Num2_Sdw", "MainMenuParty_Info1_01", party.maxHp, 0);
    // The partners' places start hidden; those on the wheel are shown below.
    HidePartner(pouch::PARTY_CHRISTINE);
    HidePartner(pouch::PARTY_NOKOTARO);
    HidePartner(pouch::PARTY_BARREL);
    HidePartner(pouch::PARTY_YOSHI);
    HidePartner(pouch::PARTY_CLOUD);
    HidePartner(pouch::PARTY_VIVIAN);
    HidePartner(pouch::PARTY_CHUCHULINA);
    // FAKE: partyIds, reached from the member before it.
    const s32* ids = &wp->partyChanged + 1;
    for (s32 i = 0; i < wp->partyCount; i++) {
        // The wheel is tilted 13 degrees towards the camera; each partner stands 100 from its
        // centre, the front one at the bottom.
        math::Mtx43 tilt;
        tilt.SetRotateAxis('x', 13.0f);
        math::Mtx43 turn;
        turn.SetRotateAxis('y', 360.0f / static_cast<f32>(wp->partyCount) * static_cast<f32>(i) - wp->partyAngle);
        math::Vec3 pos = tilt.Transform(turn.Transform(math::Vec3(0.0f, 0.0f, 100.0f)));
        s32 id = ids[i];
        if (i == wp->partyCursor) {
            // FAKE: no partner has the id 0; telling the compiler so keeps the two branches apart.
            __builtin_assume(id != 0);
            f32 dx = pos.get_x() * 3.0f;
            f32 dy = pos.get_y() * 3.0f;
            gfx::lct::Locator* locator = PartyLocators()->findLocator(g_WinPartyLocators[id]);
            locator->m_Translate->set(math::Vec3(x + dx, y + dy, pos.get_z() / 10.0f + 10.0f));
            // Flurrie is drawn smaller.
            // FAKE: 0.9f through an annotation, which only steers the compiler.
            f32 small = __builtin_bit_cast(f32, __builtin_annotation(0x3f666666, ""));
            const math::Vec3 smallScale(small, small, small);
            Layer& chr = g_WinModel.m_PartyChrs[id];
            locator->m_Scale->set(id == pouch::PARTY_CLOUD ? smallScale : math::Vec3(1.0f, 1.0f, 1.0f));
            locator = PartyLocators()->findLocator(g_WinPartyLocators[id]);
            if (!locator->m_IsVisible) {
                if (!locator->m_IsEnabled) {
                    locator->m_IsEnabled = true;
                }
                locator->m_IsVisible = true;
            }
            if (wp->partyTimer <= 0.0f) {
                chr.playAnim("N_WalkA1", 0, false, false, false);
            }
        } else {
            f32 dx = pos.get_x() * 3.0f;
            f32 dy = pos.get_y() * 3.0f;
            gfx::lct::Locator* locator = PartyLocators()->findLocator(g_WinPartyLocators[id]);
            locator->m_Translate->set(math::Vec3(x + dx, y + dy, pos.get_z() / 10.0f + 10.0f));
            locator->m_Scale->set(math::Vec3(0.65f, 0.65f, 0.65f));
            locator = PartyLocators()->findLocator(g_WinPartyLocators[id]);
            if (!locator->m_IsVisible) {
                if (!locator->m_IsEnabled) {
                    locator->m_IsEnabled = true;
                }
                locator->m_IsVisible = true;
            }
            Layer& chr = g_WinModel.m_PartyChrs[id];
            wld::fld::player::Player* mario = wld::fld::player::g_Manager->find("mario");
            if (mario->m_Pera->m_Type == wld::chr::PERA_DOT) {
                chr.playAnim("N_StopA1", 0, false, false, false);
            } else {
                chr.playAnim("N_WaitA1", 0, false, false, false);
            }
        }
    }
    // The name of the front partner (the Yoshi's own name).
    if (wp->partyCount > 0) {
        for (s32 i = 0; i < WIN_PARTY_ENTRY_COUNT; i++) {
            if (g_WinPartyEntries[i].id == ids[wp->partyCursor]) {
                const char* partyName = ids[wp->partyCursor] == pouch::PARTY_YOSHI
                                            ? pouch::g_PouchData->getYoshiName()
                                            : g_WinPartyEntries[i].name;
                winSetPartText(wp, &menu, nullptr, "Txt_Name", "MainMenuParty_Name", partyName);
            }
        }
    }
    // The moves of the partner's rank, their FP; the others are blank.
    for (s32 i = 0; i < WIN_PARTY_SKILL_COUNT; i++) {
        std::string part = "Lct_Skill";
        part += std::to_string(i + 1);
        if (i < wp->partySkillCount) {
            const wld::btl::data::WEAPON* weapon = winGetWeapon(g_WinPartyEntries[wp->partyEntry].skills[i]);
            const char* msg = weapon->m_MsgName;
            winSetPartText(wp, &menu, part.c_str(), "Txt_", "MainMenuParty_Skill01", msg);
            weapon = winGetWeapon(g_WinPartyEntries[wp->partyEntry].skills[i]);
            s32 cost = weapon->m_ItemValue;
            winSetPartText(wp, &menu, part.c_str(), "Txt_Point", "MainMenuParty_Skill02", cost, 0);
            if (!menu.m_Parts.empty()) {
                menu.showLocator(part.c_str());
            }
        } else {
            winSetPartText(wp, &menu, part.c_str(), "Txt_", nullptr, 0, 0);
            winSetPartText(wp, &menu, part.c_str(), "Txt_Point", nullptr, 0, 0);
            if (!menu.m_Parts.empty()) {
                menu.hideLocator(part.c_str());
            }
        }
    }
    // The wheel's arrows while it can turn, and the rank's stars.
    if (!menu.m_Parts.empty() && menu.m_Model != nullptr) {
        gfx::ModelAnimSet* anims = menu.m_Model->m_Obj->m_AnimSet;
        if (wp->partyCount >= 2) {
            PlayAnimOnce(anims, "MainMenu_Party_Arrow_On", 0);
        } else {
            PlayAnimOnce(anims, "MainMenu_Party_Arrow_Off", 0);
        }
        PlayAnimOnce(anims, "MainMenu_Party_Rank", 1);
        if (gfx::ModelAnim* rank = anims->m_Anims[1].get()) {
            if (rank->m_FrameCtrl != nullptr) {
                const pouch::PouchParty& now = pouch::g_PouchData->party[g_WinPartyEntries[wp->partyEntry].id];
                rank->setFrame(static_cast<f32>(now.lv));
                rank = anims->m_Anims[1].get();
                if (rank == nullptr) {
                    return;
                }
            }
            rank->m_Speed = 0.0f;
        }
    }
}

}  // namespace hud
}  // namespace ui
