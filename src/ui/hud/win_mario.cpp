// The pause menu's Mario menu.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/pera_chara.h"
#include "gfx/shapes/text_pane.h"
#include "msg/manager.h"
#include "msg/pm2.h"
#include "msg/text_writer.h"
#include "nn/util/util_CharacterEncoding.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/data/data.h"
#include "snd/fade.h"
#include "snd/fnd/string_find.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "sys/qqsort.h"
#include "sys/system.h"
#include "ui/hud/win_root.h"
#include "ui/hud/items.h"
#include "ui/hud/monosiri.h"
#include "ui/hud/win_model.h"
#include "ui/layer.h"
#include "ui/manager.h"
#include "wld/btl/data/unit_data.h"
#include "wld/chr/color.h"
#include "wld/chr/pera_model.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/data/ui_data.h"
#include "wld/fld/data/ui_mail_data.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res.h"
#include "wld/res/res_texture.h"
#include "gfx/scene_obj.h"
#include "ui/hud/win_mario_rank.h"

#include "win_menu.h"

namespace ui {
namespace hud {

/** Plays the pressed motion of the special move the cursor is on. */
// FAKE: weak: its callers still pass `wp`, although nothing here reads it.
__attribute__((weak)) void winMarioSkillPush(WinWork* wp, s32 cursor) {
    if (cursor >= WIN_MARIO_CURSOR_SKILL) {
        std::string part = "Lct_Sp_Skill" + std::to_string(cursor - WIN_MARIO_CURSOR_SKILL + 1);
        g_WinModel.m_Menus[WIN_MENU_MARIO].playPartAnim(part.c_str(), "Btn_Select_Skill_Push", 0, true, false, false);
    }
}

/** FindScene2d's result: the scene in a struct, which is returned like a number. */
struct ScenePtr {
    gfx::SceneObj* m_Scene;
};
/** The HUD's 2D scene ("fldScene2d") among the renderer's objects, where the Mario menu's windows go, or null. */
// FAKE: noinline: the original calls it as a function from winMarioMain.
__attribute__((noinline)) static ScenePtr FindScene2d(gfx::Renderer* renderer) {
    std::vector<gfx::Renderer::Entry>& scenes = renderer->m_Entries;
    const char* name = "fldScene2d";
    std::vector<gfx::Renderer::Entry>::iterator it = std::find_if(
        scenes.begin(), scenes.end(),
        [name](const gfx::Renderer::Entry& s) { return strcmp(s.m_Name, name) == 0; });
    if (it != scenes.end() && it->m_Obj != nullptr) {
        return ScenePtr{dynamic_cast<gfx::SceneObj*>(it->m_Obj.get())};
    }
    return ScenePtr{nullptr};
}

/** Moves the Mario menu's cursor from place `from` to `to`. */
void winMarioCursorMove(WinWork* wp, s32 from, s32 to) {
    if (from != to) {
        Layer& menu = g_WinModel.m_Menus[WIN_MENU_MARIO];
        if (from == WIN_MARIO_CURSOR_CONTROLS) {
            menu.playPartAnim("Lct_Btn", "Btn_Common_MAR_Default", 0, false, false, false);
        } else if (static_cast<u32>(from - WIN_MARIO_CURSOR_SKILL) < WIN_MARIO_SKILL_COUNT) {
            std::string part = "Lct_Sp_Skill" + std::to_string(from - WIN_MARIO_CURSOR_SKILL + 1);
            menu.playPartAnim(part.c_str(), "Btn_Select_Skill_Default", 0, false, false, false);
        }
        // The special moves' buttons play their own cursor sound instead of the common one.
        bool skillSe = false;
        if (to == WIN_MARIO_CURSOR_CONTROLS) {
            menu.playPartAnim("Lct_Btn", "Btn_Common_MAR_Select", 0, false, false, false);
        } else if (static_cast<u32>(to - WIN_MARIO_CURSOR_SKILL) < WIN_MARIO_SKILL_COUNT) {
            std::string part = "Lct_Sp_Skill" + std::to_string(to - WIN_MARIO_CURSOR_SKILL + 1);
            menu.playPartAnim(part.c_str(), "Btn_Select_Skill_Select", 0, false, false, false);
            snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
            skillSe = true;
        }
        if (!skillSe && from >= 0) {
            snd::se::Play("", "SE_SYS_Menu_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        wp->marioCursor = to;
    }
}

/** Hides Mario and puts his model back to normal as the menu closes. */
void winMarioExit(WinWork* wp) {
    WinModel& model = g_WinModel;
    Layer& chr = model.m_MarioChr;
    chr.hideOutOfLine();
    gfx::models::DefaultObj* obj = chr.m_Model->m_Obj;
    obj->setTextureFile(0, nullptr);
    // Each material takes the textures of its resource again.
    nn::g3d::ModelObj& g3dModel = obj->m_G3dModel;
    s32 materialCount = g3dModel.GetMaterialCount();
    for (s32 i = 0; i < materialCount; i++) {
        nn::g3d::MaterialObj* material = g3dModel.GetMaterial(i);
        s32 textureCount = material->GetResource()->GetTextureCount();
        for (s32 j = 0; j < textureCount; j++) {
            material->SetTexture(j, material->GetResource()->GetTexture(j));
        }
    }
    if (!chr.m_Parts.empty()) {
        if (chr.m_Model->m_SoundSignal.GetPtr() != nullptr) {
            snd::SoundSignal::StartAnime(chr.m_Model->m_SoundSignal.Get<snd::SoundSignal>(),
                                         chr.m_Model->m_SignalTarget, "N_WaitA1", 0);
        }
        chr.m_Model->m_Obj->m_AnimSet->play("N_WaitA1", 0, 0);
    }
    if (model.m_Res0.isValid()) {
        wld::res::ReleaseHandle(wld::res::g_ResManager, wld::res::ResHandle(model.m_Res0.get()));
        model.m_Res0 = wld::res::ResHandle();
    }
    if (model.m_Res1.isValid()) {
        wld::res::ReleaseHandle(wld::res::g_ResManager, wld::res::ResHandle(model.m_Res1.get()));
        model.m_Res1 = wld::res::ResHandle();
    }
    g_Manager->removeBind("MainMenu_MAR_Controller");
    g_Manager->removeBind("MainMenu_MAR_Controller_Parent");
    g_Manager->removeBind("Wdw_AcImg");
}

namespace {

/** The number of special moves Mario has learned. */
inline s32 WinMarioSkillCount(const WinWork* wp) {
    return wp->marioSkillCount;
}

/** The weapon of Mario's special move `index`. */
inline const wld::btl::data::WEAPON* FindMarioSkillWeapon(s32 index) {
    const char* name = g_MarioSkillWeapons[index];
    snd::fnd::StringFind<wld::btl::data::WEAPON>::SearchData** found =
        wld::btl::data::g_WeaponTable.SearchHash(name, snd::fnd::CalcCrc32(name, 0));
    return found != nullptr ? (*found)->m_Data : nullptr;
}

/** Moves the layout of menu `menu` to `pos` once it is built. */
inline void SetMenuPosVec(s32 menu, math::Vec3 pos) {
    if (static_cast<u32>(menu) < WIN_MENU_COUNT && !g_WinModel.m_Menus[menu].m_Parts.empty() &&
        g_WinModel.m_Menus[menu].m_Model != nullptr) {
        g_WinModel.m_Menus[menu].m_Model->m_Translate = pos._v;
    }
}

}  // namespace

/** Draws the Mario menu on sheet `sheet`: level, rank, equipment and special moves. */
void winMarioDisp(s32 camera, WinWork* wp, s32 sheet) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_MARIO];
    SetMenuPosVec(WIN_MENU_MARIO,
                  math::Vec3(wp->sheets[sheet].x, wp->sheets[sheet].y, sheet != 0 ? -50.0f : 0.0f));
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_Lv", "MainMenuMario_Status_00", pouch->level, 0);
    // The title of the highest rank reached.
    const WinMarioRank* rank = nullptr;
    for (const WinMarioRank* r = g_WinMarioRanks; pouch->level >= r->level && r->level >= 0; r++) {
        rank = r;
    }
    const char* title = rank != nullptr ? rank->title : nullptr;
    if (!menu.m_Parts.empty()) {
        s32 width = winSetPartText(wp, &menu, nullptr, "Txt_Rank", "MainMenuMario_Status_06", title);
        // The title is centred on the locator: it moves left by half its width.
        bool empty = menu.m_Parts.empty();
        f32 x = static_cast<f32>(-30 - width / 2);
        if (!empty) {
            gfx::lct::Locator* lct = menu.findLocator("Lct_Rank");
            if (lct != nullptr) {
                lct->m_IsEnabled = true;
                gfx::SrtOrderVec3* translate = lct->m_Translate;
                translate->setX(x);
                translate->setY(0.0f);
                translate->setZ(0.0f);
            }
        }
    }
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_HpNum1", "MainMenuMario_Status_04", pouch->hp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_HpNum1_Sdw", "MainMenuMario_Status_04", pouch->hp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_HpNum2", "MainMenuMario_Status_04", pouch->maxHp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_HpNum2_Sdw", "MainMenuMario_Status_04", pouch->maxHp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_FpNum1", "MainMenuMario_Status_04", pouch->fp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_FpNum1_Sdw", "MainMenuMario_Status_04", pouch->fp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_FpNum2", "MainMenuMario_Status_04", pouch->maxFp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_FpNum2_Sdw", "MainMenuMario_Status_04", pouch->maxFp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_BpNum", "MainMenuMario_Status_04", pouch->maxBp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_BpNum_Sdw", "MainMenuMario_Status_04", pouch->maxBp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_CoinNum", "MainMenuMario_Info3_07", pouch->coin, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_StarPieceNum", "MainMenuMario_Info3_07", pouch->starPiece, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_StarPointNum", "MainMenuMario_Info3_07", pouch->starPoint, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_ShineNum", "MainMenuMario_Info3_07", pouch->superCoin, 0);
    // The identity matrix is asked for and not used.
    static_cast<void>(math::Mtx43::Identity());
    winMarioSpAnim(wp, pouch::g_PouchData->ap, pouch::g_PouchData->maxAp);
    // The selection frame follows the cursor: channel 2's animation is held at the cursor
    // place's frame (g_WinMarioCursors).
    menu.playAnim("MainMenu_MAR_Select", 2, false, false, false);
    menu.setAnimSpeed(2, 0.0f);
    menu.setAnimFrame(2, static_cast<f32>(g_WinMarioCursors[wp->marioCursor].selectFrame));
    // The special moves' buttons: the name and the cost of each move held, blank for the others.
    for (s32 i = 0; i < WIN_MARIO_SKILL_COUNT; i++) {
        std::string part = "Lct_Sp_Skill" + std::to_string(i + 1);
        if (i < WinMarioSkillCount(wp)) {
            winSetPartText(wp, &menu, part.c_str(), "Txt_", "MainMenuMario_SpSkill_01",
                           FindMarioSkillWeapon(i)->m_MsgName);
            winSetPartText(wp, &menu, part.c_str(), "Txt_Point", "MainMenuMario_SpSkill_02",
                           FindMarioSkillWeapon(i)->m_SpCost, 0);
        } else {
            winSetPartText(wp, &menu, part.c_str(), "Txt_", nullptr, 0, 0);
            winSetPartText(wp, &menu, part.c_str(), "Txt_Point", nullptr, 0, 0);
        }
    }
    // The key assignment part shows while the cursor is on a special move.
    menu.playAnim(static_cast<u32>(wp->marioCursor - WIN_MARIO_CURSOR_SKILL) < WIN_MARIO_SKILL_COUNT
                      ? "MainMenu_MAR_KeyAssign_Enable"
                      : "MainMenu_MAR_KeyAssign_Disable",
                  3, false, false, false);
}

namespace {

/**
 * Sets layout `layer` up to load `name` under the HUD's root in its 2D scene (as Layer::setup, inlined here
 * with the scene of FindScene2d).
 */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void SetupWinLayer(Layer* layer, const char* name, bool visible) {
    SceneNode* root = g_SceneNodes->findRoot();
    gfx::SceneObj* scene = FindScene2d(gfx::g_Manager->m_Renderer).m_Scene;
    layer->finalize();
    layer->m_Root = root;
    layer->m_Scene = scene;
    layer->m_Name = name;
    layer->m_Visible = visible;
    layer->m_Model = nullptr;
    layer->m_State = 0;
    layer->load();
}

/** Holds the animation on channel 1 of `layer` at `frame`. */
inline void HoldAnimFrame(Layer* layer, f32 frame) {
    if (!layer->m_Parts.empty()) {
        if (gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[1].get()) {
            anim->m_Speed = 0.0f;
        }
        layer->setAnimFrame(1, frame);
    }
}

/** Hides locator `name` of `layer` and what is on it. */
inline void HideLocatorNode(Layer* layer, const char* name) {
    gfx::lct::Locator* locator = layer->findLocator(name);
    if (!locator->m_IsEnabled) {
        locator->m_IsEnabled = true;
    }
    locator->m_IsVisible = false;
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

/** The partners that have joined and are not away. */
inline s32 CountPresentPartners() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 count = 0;
    for (s32 i = 1; i < pouch::PARTY_COUNT; i++) {
        if (pouch->party[i].joined) {
            count += !pouch->party[i].away;
        }
    }
    return count;
}

}  // namespace

// g_MarioSkillWeapons (win_root.h) is defined with the battle's weapon names (seq_command.h). In the order of
// WIN_MARIO_CURSOR_SKILL it holds "MARIO_WEAPON_GENKI0", "MARIO_WEAPON_DEKA", "MARIO_WEAPON_BAKUGAME",
// "MARIO_WEAPON_MUKI", "MARIO_WEAPON_SCISSOR", "MARIO_WEAPON_GENKI1", "MARIO_WEAPON_SUKI" and
// "MARIO_WEAPON_ZUBASTAR".

namespace {

/** Puts the button of special move `number` (from 1) back to its unselected look. */
inline void ResetSkillButton(s32 number) {
    g_WinModel.m_Menus[WIN_MENU_MARIO].playPartAnim(
        std::string(std::move(std::to_string(number).insert(0, "Lct_Sp_Skill"))).c_str(), "Btn_Select_Skill_Default",
        0, false, false, false);
}

/** How many badges `id` Mario has on. */
inline s32 CountEquippedBadges(const char* id) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 count = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch->equipBadges[i] == id) {
            count++;
        }
    }
    return count;
}

}  // namespace

/** Shows the Mario menu's cursor and explanation as its tab opens. */
void winMarioInit(WinWork* wp) {
    // The cursor finger points at the part of the cursor's place.
    math::Vec3 pos = winGetLocatorPos(wp, WIN_MENU_MARIO, g_WinMarioCursors[wp->marioCursor].part, nullptr);
    if (__builtin_isnan(pos.get_x()) || __builtin_isnan(pos.get_y()) || __builtin_isnan(pos.get_z())) {
        if (wp->cursorX != -960.0f || wp->cursorY != -1080.0f) {
            wp->cursorX = -960.0f;
            wp->cursorY = -1080.0f;
        }
    } else if (f32 x = pos.get_x(), y = pos.get_y(); wp->cursorX != x || wp->cursorY != y) {
        if (x > 3840.0f || x < -3840.0f || y > 2160.0f || y < -2160.0f) {
            // As in winCursorPosSet, y is clamped from the clamped x.
            x = std::fmax(std::min(x, 1920.0f), -1920.0f);
            y = std::fmax(std::min(x, 1080.0f), -1080.0f);  // BUG: from x, not y
        }
        wp->cursorX = x;
        wp->cursorY = y;
    }

    Explain* explain = g_Manager->m_Explain;
    explain->m_InRequested = true;
    explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
    explain->m_HeldByMenu = true;
    explain->m_Shown = true;

    const char* explainLabel;
    if (wp->marioCursor == WIN_MARIO_CURSOR_HAMMER) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        u32 lv = 0;
        if (pouch->checkItem("ITEM_KEY_HAMMER_LV3") != 0) {
            lv = 3;
        } else if (pouch->checkItem("ITEM_KEY_KAITEN_HAMMER") != 0) {
            lv = 2;
        } else if (pouch->checkItem("ITEM_KEY_HAMMER_LV1") != 0) {
            lv = 1;
        }
        pouch->hammerLv = static_cast<char>(lv);
        static const char* const s_HammerExplain[] = {nullptr, "msg_hammer_1", "msg_hammer_2", "msg_hammer_3"};
        explainLabel = s_HammerExplain[lv];
    } else if (wp->marioCursor == WIN_MARIO_CURSOR_BOOTS) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        u32 lv = 0;
        if (pouch->checkItem("ITEM_KEY_BELLOWS") != 0) {
            lv = 3;
        } else if (pouch->checkItem("ITEM_KEY_BOOTS_LV2") != 0) {
            lv = 2;
        } else if (pouch->checkItem("ITEM_KEY_BOOTS_LV1") != 0) {
            lv = 1;
        }
        pouch->bootsLv = static_cast<char>(lv);
        static const char* const s_BootsExplain[] = {nullptr, "msg_boots_1", "msg_boots_2", "msg_boots_3"};
        explainLabel = s_BootsExplain[lv];
    } else {
        explainLabel = g_WinMarioCursors[wp->marioCursor].explain;
    }
    winExplainSet(wp, WIN_MENU_MARIO, explainLabel, "", "", -1);
    wp->reserved_230 = 0;
    wp->marioState = 0;
    wp->reserved_238 = 0;

    // The skill buttons Lct_Sp_Skill1 to 8.
    for (s32 i = 1; i <= WIN_MARIO_SKILL_COUNT; i++) {
        ResetSkillButton(i);
    }
    winMarioCursorMove(wp, -1, wp->marioCursor);

    // Mario's picture wears the texture of the emblem badges he has on.
    Layer& chr = g_WinModel.m_MarioChr;
    chr.show();
    gfx::models::DefaultObj* obj = chr.m_Model->m_Obj;
    obj->setTextureFile(0, nullptr);
    // The materials' own textures back.
    nn::g3d::ModelObj* g3dModel = &obj->m_G3dModel;
    s32 materialCount = g3dModel->GetMaterialCount();
    for (s32 i = 0; i < materialCount; i++) {
        nn::g3d::MaterialObj* mat = g3dModel->GetMaterial(i);
        const nn::g3d::ResMaterial* res = mat->GetResource();
        s32 textureCount = res->GetTextureCount();
        for (s32 j = 0; j < textureCount; j++) {
            mat->SetTexture(j, mat->GetResource()->GetTexture(j));
        }
    }

    bool hasTexture = false;
    const char* texPath = nullptr;
    bool isDefault = true;  // Mario wears the texture of his own model
    if (pouch::g_PouchData->isLWEmblemEquipped()) {
        texPath = "contents:/character/pera/MAR.WL.bntx";
        hasTexture = true;
        isDefault = false;
    } else if (CountEquippedBadges("ITEM_BADGE_SUPER_EMBLEM_L") > 0) {
        texPath = "contents:/character/pera/MAR.L.bntx";
        hasTexture = true;
        isDefault = false;
    } else if (CountEquippedBadges("ITEM_BADGE_SUPER_EMBLEM_W") > 0) {
        texPath = "contents:/character/pera/MAR.W.bntx";
        hasTexture = true;
        isDefault = false;
    }

    if (g_WinModel.m_Res0.get() != nullptr) {
        wld::res::ResTexture* curTex = g_WinModel.m_Res0.getAs<wld::res::ResTexture>();
        if (isDefault || strcmp(curTex->m_Name, texPath) != 0) {
            if (wld::res::Res* old = g_WinModel.m_Res1.get()) {
                wld::res::ReleaseHandle(wld::res::g_ResManager, wld::res::ResHandle(old));
            }
            g_WinModel.m_Res1 = g_WinModel.m_Res0;
            g_WinModel.m_Res0 = wld::res::ResHandle();
        }
    }

    bool load = g_WinModel.m_Res0.get() == nullptr && hasTexture;
    if (load) {
        g_WinModel.m_Res0 = wld::res::g_ResManager->loadNow<wld::res::ResTexture>(texPath);
    }

    if (g_WinModel.m_Res0.get() != nullptr) {
        wld::res::ResTexture* tex = g_WinModel.m_Res0.getAs<wld::res::ResTexture>();
        obj->setTextureFile(0, nn::gfx::ResTextureFile::ResCast(tex->m_File->getData()));
    }

    s32 goldCount = CountEquippedBadges("ITEM_BADGE_SUPER_EMBLEM_GOLD");
    gfx::models::PeraChara* pera = static_cast<gfx::models::PeraChara*>(obj);
    if (!pera->m_KeepsYFlipBits) {
        pera->m_YFlipBits[6] = goldCount > 0;
    }

    if (!chr.m_Parts.empty()) {
        if (chr.m_Model->m_SoundSignal.GetPtr() != nullptr) {
            snd::SoundSignal::StartAnime(chr.m_Model->m_SoundSignal.Get<snd::SoundSignal>(),
                                         chr.m_Model->m_SignalTarget, "N_WaitA1", 0);
        }
        chr.m_Model->m_Obj->m_AnimSet->play("N_WaitA1", 0, 0);
    }
}

namespace {

/** The Mario menu's states (WinWork::marioState). */
enum WinMarioState {
    WIN_MARIO_STATE_IDLE = 0,       // moving the cursor
    WIN_MARIO_STATE_SKILL_IN = 1,   // a special move's picture is open
    WIN_MARIO_STATE_SKILL_OUT = 2,
    WIN_MARIO_STATE_CTRL_LOAD = 3,  // the window of the controls: loading, opening, open, closing
    WIN_MARIO_STATE_CTRL_IN = 4,
    WIN_MARIO_STATE_CTRL_OPEN = 5,
    WIN_MARIO_STATE_CTRL_OUT = 6,
};

/** The item that must be held to reach cursor place `index`, null for none. */
inline const char* MarioCursorReqItem(s32 index) {
    return g_WinMarioCursors[index].reqItem;
}

/** The explanation of cursor place `index`. */
inline const char* MarioCursorExplain(s32 index) {
    return g_WinMarioCursors[index].explain;
}

/** The cursor place next to `index` in direction `dir`. */
inline u8 MarioCursorDir(s32 index, s32 dir) {
    return g_WinMarioCursors[index].next[dir];
}

/** Whether the animation on channel 0 of `layer` has ended, true when there is none. */
inline bool IsLayerAnimEnded(Layer* layer) {
    if (layer->m_Parts.empty()) {
        return true;
    }
    gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
    return anim == nullptr || anim->isEnd();
}

/** Whether the animation on channel 0 of the part on locator `part` has ended, true when there is none. */
inline bool IsPartAnimEnded(Layer* layer, const char* part) {
    for (std::map<gfx::lct::Locator*, BindModel*>::const_iterator it = layer->m_PartModels.begin();
         it != layer->m_PartModels.end(); ++it) {
        if (std::strcmp(part, it->first->m_Name) == 0) {
            BindModel* model = it->second;
            if (model == nullptr) {
                return true;
            }
            gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[0].get();
            return anim == nullptr || anim->isEnd();
        }
    }
    return true;
}

/** Makes locator `name` visible, enabling it first when hidden. */
inline void ShowLocatorNode(Layer* layer, const char* name) {
    gfx::lct::Locator* locator = layer->findLocator(name);
    if (!locator->m_IsVisible) {
        if (!locator->m_IsEnabled) {
            locator->m_IsEnabled = true;
        }
        locator->m_IsVisible = true;
    }
}

/** Hides the small Mario on locator `fromPart`, shows the one on `toPart` and plays `anim` on it. */
inline void SwitchControllerPart(Layer* layer, const char* fromPart, const char* toPart, const char* anim) {
    layer->removeAnime(fromPart, 0);
    HideLocatorNode(layer, fromPart);
    ShowLocatorNode(layer, toPart);
    layer->playPartAnim(toPart, anim, 0, false, false, false);
}

/**
 * The label of the explanation for the cursor at `cursor`: that of the best hammer or boots held on their places,
 * whose level the pouch then stores; else that of `place`, where the cursor was at the start of the frame.
 */
inline const char* ResolveMarioExplain(WinWork* wp, s32 cursor, s32 place) {
    const char* explainLabel;
    if (cursor == WIN_MARIO_CURSOR_HAMMER) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        u32 lv = 0;
        if (pouch->checkItem("ITEM_KEY_HAMMER_LV3") != 0) {
            lv = 3;
        } else if (pouch->checkItem("ITEM_KEY_KAITEN_HAMMER") != 0) {
            lv = 2;
        } else if (pouch->checkItem("ITEM_KEY_HAMMER_LV1") != 0) {
            lv = 1;
        }
        pouch->hammerLv = static_cast<char>(lv);
        static const char* const s_HammerExplain[] = {nullptr, "msg_hammer_1", "msg_hammer_2", "msg_hammer_3"};
        explainLabel = s_HammerExplain[lv];
    } else if (cursor == WIN_MARIO_CURSOR_BOOTS) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        u32 lv = 0;
        if (pouch->checkItem("ITEM_KEY_BELLOWS") != 0) {
            lv = 3;
        } else if (pouch->checkItem("ITEM_KEY_BOOTS_LV2") != 0) {
            lv = 2;
        } else if (pouch->checkItem("ITEM_KEY_BOOTS_LV1") != 0) {
            lv = 1;
        }
        pouch->bootsLv = static_cast<char>(lv);
        static const char* const s_BootsExplain[] = {nullptr, "msg_boots_1", "msg_boots_2", "msg_boots_3"};
        explainLabel = s_BootsExplain[lv];
    } else {
        explainLabel = MarioCursorExplain(place);
    }
    return explainLabel;
}

/**
 * The place a sideways step lands on in the special-move row: `place`, or the last move's place when
 * `skillIdx` is past the `count` moves.
 */
inline s32 SkillRowPlace(s32 place, s32 count, s32 skillIdx) {
    return count > skillIdx ? place : count + WIN_MARIO_CURSOR_SKILL - 1;
}

/** The directions of WinMarioCursor::next. */
const s32 MARIO_CURSOR_UP = 0;
const s32 MARIO_CURSOR_DOWN = 1;
const s32 MARIO_CURSOR_LEFT = 2;
const s32 MARIO_CURSOR_RIGHT = 3;

/**
 * Moves the cursor in direction `DIR` (MARIO_CURSOR_*) to the next place that can be reached: one whose item is
 * held, or a special move that is learned. `padMask` is the direction's bit in WinWork::repeat, a fresh press.
 * False when the first place that way is closed to a held stick: the menu then skips the rest of its frame.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
template <s32 DIR>
__attribute__((always_inline)) inline bool StepMarioCursor(WinWork* wp, u32 padMask) {
    s64 next = wp->marioCursor;
    bool freshPress = (wp->repeat & padMask) != 0;
    bool horizontal = DIR >= MARIO_CURSOR_LEFT;
    u32 raw = MarioCursorDir(static_cast<s32>(next), DIR);
    if ((raw & 0x80) != 0 && !freshPress) {
        return false;
    }
    for (;;) {
        next = raw & 0x7f;
        if (next == WIN_MARIO_CURSOR_STAR_POWER) {
            if (WinMarioSkillCount(wp) != 0) {
                break;
            }
        } else {
            s32 skillIdx = static_cast<s32>(next) - WIN_MARIO_CURSOR_SKILL;
            if (static_cast<u32>(skillIdx) < WIN_MARIO_SKILL_COUNT) {
                s32 count = WinMarioSkillCount(wp);
                if (horizontal) {
                    if (count > 0) {
                        next = SkillRowPlace(static_cast<s32>(next), count, skillIdx);
                        break;
                    }
                } else if (count > skillIdx) {
                    break;
                }
            } else {
                // The places that need no item, one bit each.
                const u64 noReqMask =
                    ((1ull << WIN_MARIO_CURSOR_COUNT) - 1) &
                    ~(1ull << WIN_MARIO_CURSOR_HAMMER | 1ull << WIN_MARIO_CURSOR_BOOTS |
                      1ull << WIN_MARIO_CURSOR_SLIT | 1ull << WIN_MARIO_CURSOR_PLANE |
                      1ull << WIN_MARIO_CURSOR_SHIP | 1ull << WIN_MARIO_CURSOR_ROLL);
                if (((noReqMask >> next) & 1) != 0 ||
                    pouch::g_PouchData->checkItem(MarioCursorReqItem(static_cast<s32>(next))) != 0) {
                    break;
                }
            }
        }
        raw = MarioCursorDir(static_cast<s32>(next), DIR);
        if ((raw & 0x80) != 0 && !freshPress) {
            return true;
        }
    }
    winMarioCursorMove(wp, wp->marioCursor, static_cast<s32>(next));
    return true;
}

/**
 * Runs the three small Marios of the controller window, which show the hammer, the spin and the jumps in a loop:
 * each waits a second, then plays its animations one after the other. A state is the number of the animation that
 * is playing, 0 while it waits: every case starts the next one, the last case the wait.
 */
inline void UpdateControllerDemos(WinWork* wp) {
    Layer* controller = g_Manager->findBind("MainMenu_MAR_Controller");
    if (controller->m_Parts.empty()) {
        return;
    }
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 hammerLv = pouch->getHammerLv();

    s32& hammerState = wp->marioHammerState;
    s32& spinState = wp->marioSpinState;
    s32& jumpState = wp->marioJumpState;
    f32& hammerTimer = wp->marioHammerTimer;
    f32& spinTimer = wp->marioSpinTimer;
    f32& jumpTimer = wp->marioJumpTimer;

    switch (hammerState) {
    case 0:
        hammerTimer += pouch::g_PouchData->fieldTimeStep;
        if (hammerTimer >= 60.0f) {
            controller->playPartAnim("Lct_MAR_1", hammerLv == 3 ? "N_HammerSwingC3" : "N_HammerSwingB3", 0, false,
                                     false, false);
            hammerState++;
            hammerTimer = 0.0f;
        }
        break;
    case 1:
        if (IsPartAnimEnded(controller, "Lct_MAR_1")) {
            controller->playPartAnim("Lct_MAR_1", "N_GazeA1", 0, false, false, false);
            hammerState++;
        }
        break;
    case 2:
        if (IsPartAnimEnded(controller, "Lct_MAR_1")) {
            controller->removeAnime("Lct_MAR_1", 0);
            HideLocatorNode(controller, "Lct_MAR_1");
            ShowLocatorNode(controller, "Lct_MAR_1_1");
            controller->playPartAnim("Lct_MAR_1_1", hammerLv == 3 ? "N_HammerJ_UIall" : "N_HammerH_UIall", 0, false,
                                         false, false);
            hammerState++;
        }
        break;
    case 3:
        if (IsPartAnimEnded(controller, "Lct_MAR_1_1")) {
            SwitchControllerPart(controller, "Lct_MAR_1_1", "Lct_MAR_1", "N_HammerJ_End");
            hammerState++;
        }
        break;
    case 4:
        if (IsPartAnimEnded(controller, "Lct_MAR_1")) {
            controller->playPartAnim("Lct_MAR_1", "N_WaitA1", 0, false, false, false);
            hammerState = 0;
        }
        break;
    }

    switch (spinState) {
    case 0:
        spinTimer += pouch::g_PouchData->fieldTimeStep;
        if (spinTimer >= 60.0f) {
            controller->playPartAnim("Lct_MAR_2", "N_JumpA1_UI", 0, false, false, false);
            spinState++;
            spinTimer = 0.0f;
        }
        break;
    case 1:
        if (IsPartAnimEnded(controller, "Lct_MAR_2")) {
            controller->playPartAnim("Lct_MAR_2", "N_KururinA1_UI", 0, false, false, false);
            spinState++;
        }
        break;
    case 2:
        if (IsPartAnimEnded(controller, "Lct_MAR_2")) {
            controller->playPartAnim("Lct_MAR_2", "N_KururinA2_UI", 0, false, false, false);
            spinState++;
        }
        break;
    case 3:
        if (IsPartAnimEnded(controller, "Lct_MAR_2")) {
            controller->playPartAnim("Lct_MAR_2", "N_KururinA3_UI", 0, false, false, false);
            spinState++;
        }
        break;
    case 4:
        if (IsPartAnimEnded(controller, "Lct_MAR_2")) {
            controller->playPartAnim("Lct_MAR_2", "N_WaitA1", 0, false, false, false);
            spinState = 0;
        }
        break;
    }

    switch (jumpState) {
    case 0:
        jumpTimer += pouch::g_PouchData->fieldTimeStep;
        if (jumpTimer >= 60.0f) {
            SwitchControllerPart(controller, "Lct_MAR_3", "Lct_MAR_3_1", "N_JumpA1_UI");
            jumpState++;
            jumpTimer = 0.0f;
        }
        break;
    case 1:
        if (IsPartAnimEnded(controller, "Lct_MAR_3_1")) {
            controller->playPartAnim("Lct_MAR_3_1", "N_JumpA3_UI", 0, false, false, false);
            jumpState++;
        }
        break;
    case 2:
        if (IsPartAnimEnded(controller, "Lct_MAR_3_1")) {
            controller->playPartAnim("Lct_MAR_3_1", "N_JumpA5_UI", 0, false, false, false);
            jumpState++;
        }
        break;
    case 3:
        if (IsPartAnimEnded(controller, "Lct_MAR_3_1")) {
            controller->playPartAnim("Lct_MAR_3_1", "N_JumpA6_UI", 0, false, false, false);
            jumpState++;
        }
        break;
    case 4:
        if (IsPartAnimEnded(controller, "Lct_MAR_3_1")) {
            SwitchControllerPart(controller, "Lct_MAR_3_1", "Lct_MAR_3", "N_JumpB1_UI");
            jumpState++;
        }
        break;
    case 5:
        if (IsPartAnimEnded(controller, "Lct_MAR_3")) {
            SwitchControllerPart(controller, "Lct_MAR_3", "Lct_MAR_3_1", "N_FallA3_UI");
            jumpState++;
        }
        break;
    case 6:
        if (IsPartAnimEnded(controller, "Lct_MAR_3_1")) {
            SwitchControllerPart(controller, "Lct_MAR_3_1", "Lct_MAR_3", "N_JumpA1_UI");
            jumpState++;
        }
        break;
    case 7:
        if (IsPartAnimEnded(controller, "Lct_MAR_3")) {
            controller->playPartAnim("Lct_MAR_3", "N_JumpA2_UI", 0, false, false, false);
            jumpState++;
        }
        break;
    case 8:
        if (IsPartAnimEnded(controller, "Lct_MAR_3")) {
            controller->playPartAnim("Lct_MAR_3", "N_WaitA1", 0, false, false, false);
            jumpState = 0;
        }
        break;
    }
}

}  // namespace

/**
 * One frame of the Mario menu: moves the cursor, and opens the controller window or a special move's
 * picture. Returns 0 while it stays, -1 and 1 for the tab before and after it, -2 to close the menu.
 */
s32 winMarioMain(WinWork* wp) {
    s32& state = wp->marioState;
    switch (state) {
    case WIN_MARIO_STATE_IDLE: {
        if (g_WinWork.sheets[0].state == WIN_SHEET_STATE_SHOWN) {
            u32 trigger = wp->trigger;
            if (trigger & WIN_KEY_A) {
                s32 cursor = wp->marioCursor;
                if (cursor == WIN_MARIO_CURSOR_CONTROLS) {
                    g_WinModel.m_Menus[WIN_MENU_MARIO].playPartAnim("Lct_Btn", "Btn_Common_MAR_Push", 0, true, false,
                                                                    false);
                    state = WIN_MARIO_STATE_CTRL_LOAD;
                    wp->marioHammerState = 0;
                    wp->marioSpinState = 0;
                    wp->marioJumpState = 0;
                    wp->marioHammerTimer = 0.0f;
                    wp->marioSpinTimer = 0.0f;
                    wp->marioJumpTimer = 0.0f;
                    snd::se::Play("", "SE_SYS_Menu_Operation_Window_In", snd::Fade(0.0f), 0.0f, 1.0f);
                    Layer* parent = g_Manager->addBind("MainMenu_MAR_Controller_Parent");
                    SetupWinLayer(parent, "Wdw_Common", false);
                    Layer* controller = g_Manager->addBind("MainMenu_MAR_Controller");
                    SetupWinLayer(controller, "MainMenu_MAR_Controller", false);
                    f32 z = 210.0f;
                    // Once the controller window has loaded.
                    controller->setOnLoaded([controller, z] {
                        FadeInBehind(z);
                        controller->setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
                        f32 count = 0.0f;
                        if (pouch::GswEvent().CompareLE("STG0_07")) {
                            count += 1.0f;
                        }
                        if (pouch::GswEvent().CompareLE("STG0_17")) {
                            count += 1.0f;
                        }
                        if (pouch::GswEvent().CompareLE("STG1_07")) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->checkItem("ITEM_KEY_PLANE") > 0) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->checkItem("ITEM_KEY_SLIT") > 0) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->getBootsLv() >= 2) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->getHammerLv() >= 2) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->checkItem("ITEM_KEY_ROLL") > 0) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->checkItem("ITEM_KEY_SHIP") > 0) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->getBootsLv() == 3) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->getHammerLv() == 3) {
                            count += 1.0f;
                        }
                        controller->playAnim("MainMenu_MAR_Controller_Open", 1, false, false, false);
                        if (!controller->m_Parts.empty()) {
                            if (gfx::ModelAnim* anim = controller->m_Model->m_Obj->m_AnimSet->m_Anims[1].get()) {
                                anim->m_Speed = 0.0f;
                            }
                            controller->setAnimFrame(1, count);
                        }
                        controller->playAnim(hid::g_Manager->m_IsFullKey ? "MainMenu_MAR_Controller_ProCon"
                                                                          : "MainMenu_MAR_Controller_JoyCon",
                                             0, false, false, false);
                        if (count >= 6.0f) {
                            switch (pouch::g_PouchData->getPartyCount()) {
                            case 0:
                                controller->playAnim("MainMenu_MAR_Controller_Party_Disable", 2, false, false, false);
                                controller->playAnim("MainMenu_MAR_Controller_PartyAbility_Disable", 3, false, false,
                                                     false);
                                controller->playAnim("MainMenu_MAR_Controller_PartyHint_Disable", 5, false, false,
                                                     false);
                                [[fallthrough]];
                            case 1:
                                controller->playAnim("MainMenu_MAR_Controller_PartyChange_Disable", 4, false, false,
                                                     false);
                                break;
                            }
                            if (wld::fld::player::GetMario()->m_Pera->m_Type == wld::chr::PERA_DOT) {
                                controller->playAnim("MainMenu_MAR_Controller_MAR_Dot_Disable", 6, false, false, false);
                            }
                        }
                        controller->playPartAnim("Lct_MAR_1", "N_WaitA1", 0, false, false, false);
                        HideLocatorNode(controller, "Lct_MAR_1_1");
                        controller->playPartAnim("Lct_MAR_2", "N_WaitA1", 0, false, false, false);
                        controller->playPartAnim("Lct_MAR_3", "N_WaitA1", 0, false, false, false);
                        HideLocatorNode(controller, "Lct_MAR_3_1");
                        controller->hide();
                    });
                } else if (static_cast<u32>(cursor - WIN_MARIO_CURSOR_SKILL) < WIN_MARIO_SKILL_COUNT) {
                    winMarioSkillPush(wp, cursor);
                    state = WIN_MARIO_STATE_SKILL_IN;
                    wp->reserved_238 = 0;
                    snd::se::Play("", "SE_SYS_Menu_Special_Window_Open", snd::Fade(0.0f), 0.0f, 1.0f);
                    s32 skill = wp->marioCursor - WIN_MARIO_CURSOR_SKILL;
                    Layer* picture = g_Manager->addBind("Wdw_AcImg");
                    SetupWinLayer(picture, "Wdw_AcImg", false);
                    f32 z = 210.0f;
                    // Once the move picture's window has loaded.
                    picture->setOnLoaded([picture, skill, z] {
                        FadeInBehind(z);
                        picture->playAnim("Wdw_AcImg_In", 0, false, false, false);
                        picture->playAnim("Wdw_AcImg_Type_SpSkill", 1, false, false, false);
                        picture->setAnimSpeed(1, 0.0f);
                        picture->setAnimFrame(1, static_cast<f32>(skill));
                        if (picture->m_Model != nullptr) {
                            picture->m_Model->m_Translate = float32x4_t{0.0f, 0.0f, z, 0.0f};
                        }
                        const wld::btl::data::WEAPON* weapon = FindMarioSkillWeapon(skill);

                        {
                            msg::pm2::InsertValues values;
                            values.values[0] = msg::Message::Value(weapon->m_MsgName);
                            char16_t text[0x80];
                            s32 length = msg::pm2::ExpandText(values, text, 0x100, "Wdw_AcImg_00");
                            PrintStyled(NodeWriter(picture, "Txt_Title"), text, length, "Wdw_AcImg_00");
                        }
                        {
                            msg::pm2::InsertValues values;
                            values.values[0] = msg::Message::Value(weapon->m_MsgAc);
                            char16_t text[0x80];
                            s32 length = msg::pm2::ExpandText(values, text, 0x100, "Wdw_AcImg_02");
                            PrintStyled(NodeWriter(picture, "Txt_Ac"), text, length, "Wdw_AcImg_02");
                        }

                        if (const char* note = weapon->m_MsgNote) {
                            msg::TextWriter* writer = NodeWriter(picture, "Txt_Note");
                            writer->StartPrint();
                            writer->resetCursor();
                            msg::PrintLabel(writer, note);
                            writer->EndPrint();
                        }
                    });
                }
            } else if (trigger & WIN_KEY_B) {
                return -2;
            } else if (trigger & WIN_KEY_L) {
                return -1;
            } else if (trigger & WIN_KEY_R) {
                return 1;
            } else if (trigger & WIN_KEY_CLOSE) {
                return -2;
            } else if (wp->stickRepeat & WIN_KEY_STICK_UP) {
                if (!StepMarioCursor<MARIO_CURSOR_UP>(wp, WIN_KEY_STICK_UP)) {
                    break;
                }
            } else if (wp->stickRepeat & WIN_KEY_STICK_DOWN) {
                if (!StepMarioCursor<MARIO_CURSOR_DOWN>(wp, WIN_KEY_STICK_DOWN)) {
                    break;
                }
            } else if (wp->stickRepeat & WIN_KEY_STICK_LEFT) {
                if (!StepMarioCursor<MARIO_CURSOR_LEFT>(wp, WIN_KEY_STICK_LEFT)) {
                    break;
                }
            } else if (wp->stickRepeat & WIN_KEY_STICK_RIGHT) {
                if (!StepMarioCursor<MARIO_CURSOR_RIGHT>(wp, WIN_KEY_STICK_RIGHT)) {
                    break;
                }
            }
        }
        s32 cursorNow = wp->marioCursor;
        math::Vec3 pos = winGetLocatorPos(wp, WIN_MENU_MARIO, g_WinMarioCursors[cursorNow].part, nullptr);
        f32 x = pos.get_x();
        f32 y = pos.get_y();
        if (__builtin_isnan(x) || __builtin_isnan(y) || __builtin_isnan(pos.get_z())) {
            if (wp->cursorX != -960.0f || wp->cursorY != -1080.0f) {
                wp->cursorX = -960.0f;
                wp->cursorY = -1080.0f;
            }
        } else if (wp->cursorX != x || wp->cursorY != y) {
            if (x > 3840.0f || x < -3840.0f || y > 2160.0f || y < -2160.0f) {
                x = std::fmax(std::min(x, 1920.0f), -1920.0f);
                y = std::fmax(std::min(x, 1080.0f), -1080.0f);  // BUG: from x, not y
            }
            wp->cursorX = x;
            wp->cursorY = y;
        }
        winExplainSet(wp, WIN_MENU_MARIO, ResolveMarioExplain(wp, wp->marioCursor, cursorNow),
                      "", "", -1);
        break;
    }
    case WIN_MARIO_STATE_SKILL_IN: {
        if (!g_Manager->findBind("Wdw_AcImg")->m_Parts.empty() && IsLayerAnimEnded(&g_WinModel.m_Fade) &&
            IsLayerAnimEnded(g_Manager->findBind("Wdw_AcImg"))) {
            u32 trigger = wp->trigger;
            if (trigger & WIN_KEY_B) {
                state = WIN_MARIO_STATE_SKILL_OUT;
                winFadeThinOut();
                g_Manager->findBind("Wdw_AcImg")->playAnim("Wdw_AcImg_Out", 0, false, false, false);
                snd::se::Play("", "SE_SYS_Menu_Special_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
            } else if (trigger & WIN_KEY_CLOSE) {
                winFadeThinOut();
                g_Manager->findBind("Wdw_AcImg")->playAnim("Wdw_AcImg_Out", 0, false, false, false);
                snd::se::Play("", "SE_SYS_Menu_Special_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
                return -2;
            }
        }
        break;
    }
    case WIN_MARIO_STATE_SKILL_OUT: {
        if (IsLayerAnimEnded(&g_WinModel.m_Fade) && IsLayerAnimEnded(g_Manager->findBind("Wdw_AcImg"))) {
            g_Manager->removeBind("Wdw_AcImg");
            state = WIN_MARIO_STATE_IDLE;
        }
        break;
    }
    case WIN_MARIO_STATE_CTRL_LOAD: {
        Layer* parent = g_Manager->findBind("MainMenu_MAR_Controller_Parent");
        Layer* controller = g_Manager->findBind("MainMenu_MAR_Controller");
        if (!parent->m_Parts.empty() && !controller->m_Parts.empty()) {
            controller->show();
            parent->show();
            if (parent->m_Model != nullptr) {
                parent->m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 210.0f, 0.0f};
            }
            parent->attach("Lct_IO", controller);
            parent->playAnim("Wdw_Common_L_In", 0, false, false, false);
            state++;
        }
        break;
    }
    case WIN_MARIO_STATE_CTRL_IN: {
        Layer* parent = g_Manager->findBind("MainMenu_MAR_Controller_Parent");
        if (IsLayerAnimEnded(parent)) {
            state++;
        }
        break;
    }
    case WIN_MARIO_STATE_CTRL_OPEN: {
        if (IsLayerAnimEnded(&g_WinModel.m_Fade)) {
            u32 trigger = wp->trigger;
            if (trigger & WIN_KEY_B) {
                state = WIN_MARIO_STATE_CTRL_OUT;
                if (!g_WinModel.m_Fade.m_Parts.empty()) {
                    g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
                }
                g_Manager->findBind("MainMenu_MAR_Controller_Parent")->playAnim("Wdw_Common_L_Out", 0, false, false,
                                                                               false);
                g_WinModel.m_Menus[WIN_MENU_MARIO].playPartAnim("Lct_Btn", "Btn_Common_MAR_Select", 0, false, false,
                                                                false);
                wp->marioCursor = WIN_MARIO_CURSOR_CONTROLS;
                snd::se::Play("", "SE_SYS_Menu_Operation_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
            } else if (trigger & WIN_KEY_CLOSE) {
                winFadeThinOut();
                g_Manager->findBind("MainMenu_MAR_Controller_Parent")->playAnim("Wdw_Common_L_Out", 0, false, false,
                                                                               false);
                snd::se::Play("", "SE_SYS_Menu_Operation_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
                return -2;
            }
        }
        break;
    }
    case WIN_MARIO_STATE_CTRL_OUT: {
        if (IsLayerAnimEnded(&g_WinModel.m_Fade) &&
            IsLayerAnimEnded(g_Manager->findBind("MainMenu_MAR_Controller_Parent"))) {
            g_Manager->removeBind("MainMenu_MAR_Controller");
            g_Manager->removeBind("MainMenu_MAR_Controller_Parent");
            state = WIN_MARIO_STATE_IDLE;
        }
        break;
    }
    }
    if (static_cast<u32>(state - WIN_MARIO_STATE_CTRL_IN) <= 2) {
        UpdateControllerDemos(wp);
    }
    return 0;
}

}  // namespace hud
}  // namespace ui
