// The caption, telop, save mark, explanation, counters, key guides, status bar and select window
// of the HUD (unit ui/hud/select_window). Only their small virtual slots are decompiled so far.

#include "ui/hud/select_window.h"

#include <algorithm>
#include <cstring>

#include "gfx/anim/anim_set.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "ui/hud/items.h"
#include "wld/fld/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace ui {
namespace hud {

// The scene called `name` of the renderer, or null (as in the HUD's natives). Not file-local, so
// that its lambda does not take a number from the callbacks' ones.
inline gfx::SceneObj* FindScene(const char* name) {
    std::vector<gfx::Renderer::Entry>& scenes = gfx::g_Manager->m_Renderer->m_Entries;
    std::vector<gfx::Renderer::Entry>::iterator it = std::find_if(
        scenes.begin(), scenes.end(),
        [name](const gfx::Renderer::Entry& s) { return strcmp(s.m_Name, name) == 0; });
    if (it != scenes.end() && it->m_Obj != nullptr) {
        return dynamic_cast<gfx::SceneObj*>(it->m_Obj.get());
    }
    return nullptr;
}

namespace {

// Whether the layout's animation on channel 0 is still playing.
inline bool IsAnimPlaying(Layer& layer) {
    if (layer.m_Parts.empty()) {
        return false;
    }
    gfx::ModelAnim* anim = layer.m_Model->m_Obj->m_AnimSet->m_Anims[0];
    return anim != nullptr && !anim->isEnd();
}

}  // namespace

Caption::Caption(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("caption");
    m_Layer.setup("Info_Place_Sub", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

Caption::~Caption() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

void Caption::close() {
    if (m_State < CAPTION_STATE_CLOSE && !m_Holding) {
        m_State = CAPTION_STATE_CLOSE;
    }
}

bool Caption::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    m_Layer.refresh();
    m_Prepared = true;
    return true;
}

void Caption::setMessage(const char* msgLabel, const char* stayMsgLabel, bool overwrite,
                         bool openRequest) {
    // Messages that replace the one shown without a new request.
    struct Pair {
        const char* from;
        const char* to;
    };
    Pair pairs[] = {
        {"Info_Place_gor01", "Info_Place_gor00"},
        {"Info_Place_gor02", "Info_Place_gor00"},
        {nullptr, nullptr},
    };
    if (m_Stopped) {
        return;
    }
    const char* stay = stayMsgLabel != nullptr ? stayMsgLabel : msgLabel;
    if (pouch::g_PouchData->side != 0) {
        return;
    }
    if (overwrite) {
        m_Texts[2] = msgLabel;
        m_Texts[3] = pouch::g_PouchData->mapName.c_str();
    }
    if (msgLabel == nullptr || msgLabel[0] == '\0') {
        m_OpenRequest = false;
        m_Texts[0].clear();
        return;
    }
    const char* shown = m_Texts[0].c_str();
    for (const Pair* pair = pairs; pair->from != nullptr; pair++) {
        if (strcmp(shown, pair->from) == 0 && strcmp(msgLabel, pair->to) == 0) {
            m_OpenRequest = false;
            m_Texts[0] = msgLabel;
            m_Texts[1] = stay;
            return;
        }
    }
    s32 msgDiff = strcmp(shown, msgLabel);
    s32 stayDiff = strcmp(m_Texts[1].c_str(), stay);
    m_Texts[0] = msgLabel;
    m_Texts[1] = stay;
    if (openRequest && !m_OpenRequest && msgDiff != 0 && stayDiff != 0) {
        m_Timer = 0;
        m_OpenRequest = true;
    }
}

void Caption::open(bool holding, bool useStay, bool force) {
    if (m_Stopped || pouch::g_PouchData->side != 0) {
        return;
    }
    if (sys::proc::g_Manager->find("ShopMain") != nullptr) {
        return;
    }
    if (m_Texts[0].empty()) {
        return;
    }
    m_Holding = holding;
    if (!force && holding && !m_OpenRequest) {
        return;
    }
    if (m_State >= 1 && m_State <= 3) {
        return;
    }
    if (useStay) {
        m_Texts[0] = m_Texts[1];
    }
    m_OpenRequest = false;
    m_State = 1;
}

Telop::Telop(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("telop");
    m_Layer.setup("Info_Place", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

Telop::~Telop() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

void Telop::close() {
    if (m_State < CAPTION_STATE_CLOSE && !m_Holding) {
        m_State = CAPTION_STATE_CLOSE;
    }
}

bool Telop::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    if (m_Layer.m_Model != nullptr) {
        m_Layer.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 20.0f, 0.0f};
    }
    m_Layer.refresh();
    m_Prepared = true;
    return true;
}

SaveEffect::~SaveEffect() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

void SaveEffect::close() {}

bool SaveEffect::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    if (m_Layer.m_Model != nullptr) {
        math::Vec3 pos(m_Pos.x, m_Pos.y, 100.0f);
        m_Layer.m_Model->m_Translate = pos._v;
    }
    m_Layer.m_Model->m_Visible = true;
    m_Prepared = true;
    return true;
}

void SaveEffect::update() {
    if (!prepare()) {
        return;
    }
    switch (m_State) {
        case 0:
            if (m_SkipIn) {
                m_Layer.playAnim("Save_Trans_Wait", 0, false, false, false);
                m_State = 2;
            } else {
                m_Layer.playAnim("Save_Trans_In", 0, false, false, false);
                m_State++;
            }
            break;
        case 1:
            if (!IsAnimPlaying(m_Layer)) {
                m_Layer.playAnim("Save_Trans_Wait", 0, false, false, false);
                m_State++;
            }
            break;
        case 2:
            if (m_EndRequested) {
                m_State = 3;
            }
            break;
        case 3:
            m_Layer.playAnim("Save_Trans_Out", 0, false, false, false);
            m_State++;
            break;
        case 4:
            if (!IsAnimPlaying(m_Layer)) {
                m_State = 5;
            }
            break;
        case 5:
            m_State = 6;
            m_Destroy = true;
            break;
    }
    m_Layer.update();
}

Explain::~Explain() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

void Explain::close() { m_Destroy = true; }

PuniCounter::PuniCounter(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("Info_Puni");
    m_Layer.setup("Info_Puni", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

PuniCounter::~PuniCounter() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

void PuniCounter::close() { m_Layer.playAnim("Info_Puni_Out", 0, false, false, false); }

void PuniCounter::update() {
    if (!prepare()) {
        return;
    }
    switch (m_State) {
        case 0:
            if (m_Count > 0) {
                m_Layer.show();
                m_Layer.playAnim("Info_Puni_In", 0, false, false, false);
                m_State = 1;
            }
            break;
        case 1:
            m_State = 2;
            break;
        case 2:
            if (m_Count > 0) {
                m_Count--;
            } else {
                m_State = 3;
            }
            break;
        case 3:
            close();
            m_State++;
            break;
        case 4:
            if (!IsAnimPlaying(m_Layer)) {
                m_Layer.refresh();
                m_State = 0;
            }
            break;
    }
    m_Layer.update();
}

bool PuniCounter::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    m_Layer.refresh();
    m_Layer.playAnim("Info_Puni_Off", 0, false, false, false);
    m_Prepared = true;
    return true;
}

Timer::Timer(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("Info_Timer");
    m_Layer.setup("Info_Timer", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

Timer::~Timer() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

void Timer::close() {
    m_Layer.playAnim("Info_Timer_Out", 0, false, false, false);
    bool playing = false;
    if (!m_Layer.m_Parts.empty()) {
        gfx::ModelAnim* anim = m_Layer.m_Model->m_Obj->m_AnimSet->m_Anims[0];
        if (anim != nullptr) {
            playing = !anim->isEnd();
        }
    }
    if (!playing) {
        m_Closed = true;
    }
}

void Timer::update() {
    if (!prepare()) {
        return;
    }
    switch (m_State) {
        case 0:
            if (m_Count > 0) {
                m_Layer.show();
                m_Layer.playAnim("Info_Timer_In", 0, false, false, false);
                if (m_Closed) {
                    m_Closed = false;
                    const char* pos =
                        wld::fld::g_Manager->isBattle() ? "Info_Timer_Pos_Battle" : "Info_Timer_Pos_Default";
                    if (m_EventPos) {
                        pos = "Info_Timer_Pos_Event";
                    }
                    m_Layer.playAnim(pos, 1, false, false, false);
                }
                m_State = 1;
            }
            break;
        case 1:
            m_State = 2;
            break;
        case 2:
            if (m_Count > 0) {
                m_Count--;
            } else {
                m_State = 3;
            }
            break;
        case 3:
            close();
            m_State++;
            break;
        case 4:
            if (!IsAnimPlaying(m_Layer)) {
                m_Closed = true;
                m_Layer.refresh();
                m_State = 0;
            }
            break;
    }
    m_Layer.update();
}

bool Timer::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    if (m_Layer.m_Model != nullptr) {
        m_Layer.m_Model->m_Translate = vdupq_n_f32(0.0f);
    }
    m_Layer.refresh();
    m_Prepared = true;
    return true;
}

KpaUI::KpaUI(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("KpaUI");
    m_KeyLayer.setup("Info_kpa", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_ButtonLayer.setup("Info_Status_Key", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

KpaUI::~KpaUI() {
    m_KeyLayer.finalize();
    m_ButtonLayer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

void KpaUI::show() {
    m_KeyLayer.show();
    bool life = m_LifeShown;
    m_KeyLayer.playAnim(life ? "Info_kpa_Life_On" : "Info_kpa_Life_Off", 1, false, false, false);
    if (life) {
        m_KeyLayer.showLocator("Lct_KPA");
    } else {
        m_KeyLayer.hideLocator("Lct_KPA");
    }
    m_ButtonLayer.show();
    if (!m_KeyLayer.m_Parts.empty()) {
        gfx::ModelAnim* anim = m_KeyLayer.m_Model->m_Obj->m_AnimSet->m_Anims[0];
        if (anim != nullptr) {
            anim->m_Speed = 1.0f;
        }
    }
}

void KpaUI::setKey(const char* lct, const char* textNode, const char* msgLabel, const char* typeAnim,
                   const char* inAnim) {
    if (textNode != nullptr && msgLabel != nullptr) {
        std::string shadowNode = textNode + std::string("_Sdw");
        m_ButtonLayer.setPartText(lct, textNode, msgLabel);
        m_ButtonLayer.setPartText(lct, shadowNode.c_str(), msgLabel);
    }
    if (typeAnim != nullptr) {
        m_ButtonLayer.playPartAnim(lct, typeAnim, 0, false, false, false);
    }
    if (inAnim != nullptr) {
        m_ButtonLayer.playPartAnim(lct, inAnim, 1, false, false, false);
    }
}

void KpaUI::keySettingHide() {
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_1", "Unit_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_3", "Unit_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.refresh();
}

void KpaUI::keySettingGround() {
    setKey("Lct_KeyAssign_1", "Txt_KeyAssign_L", "KPA_KeyAssign_Hipdrop", "Unit_Status_Key_Type_Other",
           "Unit_Status_Key_L_In");
    setKey("Lct_KeyAssign_2", "Txt_KeyAssign_M", "KPA_KeyAssign_Breath", "Unit_Status_Key_Type_B",
           "Unit_Status_Key_M_In");
    setKey("Lct_KeyAssign_3", "Txt_KeyAssign_M", "KPA_KeyAssign_Jump", "Unit_Status_Key_Type_A",
           "Unit_Status_Key_M_In");
    m_ButtonLayer.playAnim("Info_Status_Key_Pos_kpa", 0, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.show();
}

void KpaUI::keySettingSea() {
    setKey("Lct_KeyAssign_1", "Txt_KeyAssign_M", "KPA_KeyAssign_Breath", "Unit_Status_Key_Type_B",
           "Unit_Status_Key_M_In");
    setKey("Lct_KeyAssign_2", "Txt_KeyAssign_M", "KPA_KeyAssign_Swim", "Unit_Status_Key_Type_A",
           "Unit_Status_Key_M_In");
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_3", "Unit_Status_Key_Hide", 0, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Pos_kpa", 0, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.show();
}

void KpaUI::keySettingPlane() {
    setKey("Lct_KeyAssign_3", "Txt_KeyAssign_M", "Game_Key_yuu00_Up", "Unit_Status_Key_Type_Other",
           "Unit_Status_Key_M_In");
    setKey("Lct_KeyAssign_2", "Txt_KeyAssign_M", "Game_Key_yuu00_Down", "Unit_Status_Key_Type_Other",
           "Unit_Status_Key_M_In");
    setKey("Lct_KeyAssign_1", "Txt_KeyAssign_M", "Game_Key_yuu00_Release", "Unit_Status_Key_Type_B",
           "Unit_Status_Key_M_In");
    m_ButtonLayer.playAnim("Info_Status_Key_Pos_yuu", 0, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.show();
}

void KpaUI::keySettingRoll() {
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_3", "Unit_Status_Key_Hide", 0, false, false, false);
    setKey("Lct_KeyAssign_2", "Txt_KeyAssign_M", "Game_Key_yuu02_Jamp", "Unit_Status_Key_Type_A",
           "Unit_Status_Key_M_In");
    setKey("Lct_KeyAssign_1", "Txt_KeyAssign_M", "Game_Key_yuu02_SmallJamp", "Unit_Status_Key_Type_B",
           "Unit_Status_Key_M_In");
    m_ButtonLayer.playAnim("Info_Status_Key_Pos_yuu", 0, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.show();
}

void KpaUI::keySettingPaper() {
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_3", "Unit_Status_Key_Hide", 0, false, false, false);
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Hide", 0, false, false, false);
    setKey("Lct_KeyAssign_1", "Txt_KeyAssign_M", "Game_Key_yuu03_Paper", "Unit_Status_Key_Type_Other",
           "Unit_Status_Key_M_In");
    m_ButtonLayer.playAnim("Info_Status_Key_Pos_yuu", 0, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.show();
}

void KpaUI::close() { m_Destroy = true; }

bool KpaUI::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_KeyLayer.isLoaded() || !m_ButtonLayer.isLoaded()) {
        return false;
    }
    m_KeyLayer.build();
    m_KeyLayer.playAnim("Info_kpa_Coin_Loop", 0, false, false, false);
    m_KeyLayer.refresh();
    m_ButtonLayer.build();
    m_ButtonLayer.refresh();
    m_KeyLayer.playPartAnim("Lct_KPA", "N_WaitA1", 0, false, false, false);
    m_KeyLayer.getPartModel("Lct_KPA")->m_Obj->m_MenuDrawMode = gfx::models::DefaultObj::MENU_DRAW_MODE;
    m_LifeShown = false;
    m_KeyLayer.playAnim("Info_kpa_Life_Off", 1, false, false, false);
    m_KeyLayer.hideLocator("Lct_KPA");
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_1", "Unit_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_3", "Unit_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.refresh();
    m_Prepared = true;
    return true;
}

void KpaUI::update() {
    if (prepare()) {
        m_KeyLayer.update();
        m_ButtonLayer.update();
    }
}

Status::Status(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("Shop_Normal");
    m_Layer.setup("Shop_Normal", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_KeyLayer.setup("Info_System_Key", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

Status::~Status() {
    m_KeyLayer.finalize();
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

void Status::close() {}

bool Status::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded() || !m_KeyLayer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    if (m_Layer.m_Model != nullptr) {
        m_Layer.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, -210.0f, 0.0f};
    }
    m_Layer.refresh();
    m_KeyLayer.build();
    m_KeyLayer.refresh();
    m_Layer.playAnim("Shop_Normal_Name_Hide", 0, false, false, false);
    m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_In", 1, false, false, false);
    m_Layer.setPartText("Lct_Info_Shop_01", "Txt_Title", "Shop_Info_02");
    m_Layer.setPartText("Lct_Info_Shop_01", "Txt_Num", "Shop_Info_Num0", 34, 0, 0, 0);
    m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_Hide", 1, false, false, false);
    m_Layer.playPartAnim("Lct_Info_Shop_02", "Info_Shop_Type_Item", 0, false, false, false);
    m_Layer.playPartAnim("Lct_Info_Shop_02", "Info_Shop_In", 1, false, false, false);
    m_Layer.setPartText("Lct_Info_Shop_02", "Txt_Title", "Shop_Info_01");
    m_Layer.playPartAnim("Lct_Info_Shop_02", "Info_Shop_Hide", 1, false, false, false);
    m_Layer.playPartAnim("Lct_Info_Shop_03", "Info_Shop_Hide", 0, false, false, false);
    monteOn(false, false);
    m_Prepared = true;
    return true;
}

void Status::monteOn(bool show, bool onlyLayout) {
    m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_Type_Monte", 0, false, false, false);
    if (!show) {
        if (m_TokenState != TOKEN_STATE_NONE) {
            m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_Out", 1, false, false, false);
            m_TokenState = TOKEN_STATE_OUT;
        }
        return;
    }
    m_TokenKind = TOKEN_KIND_MONTE;
    m_MonteChanging = pouch::g_PouchData->monte;
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num_Sdw", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
    if (m_TokenState != TOKEN_STATE_SHOWN) {
        m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_In", 1, false, false, false);
        m_TokenState = TOKEN_STATE_IN;
    }
    m_Layer.show();
    m_Layer.playAnim(onlyLayout ? "Shop_Normal_Layout_TokenOnly" : "Shop_Normal_Layout_TokenOn", 1, false, false,
                     false);
}

void Status::updateTokenCount(s32 count) {
    s32 shown = m_MonteChanging;
    s32 step = 0;
    if (count < shown) {
        step = shown - count < 10 ? -1 : (count - shown) / 4;
    } else if (count > shown) {
        step = count - shown < 10 ? 1 : (count - shown) / 4;
    }
    m_MonteChanging = shown + step;
    if (m_TokenState == TOKEN_STATE_SHOWN) {
        if (step > 0) {
            if (m_TokenKind == TOKEN_KIND_MONTE) {
                snd::se::Play("", "SE_SYS_MOTMCoin_Get", snd::Fade(0.0f), 0.0f, 1.0f);
            }
        } else if (step < 0) {
            if (m_TokenKind == TOKEN_KIND_MONTE) {
                snd::se::Play("", "SE_SYS_MOTMCoin_Pay", snd::Fade(0.0f), 0.0f, 1.0f);
            } else if (m_TokenKind == TOKEN_KIND_STAR_PIECE) {
                snd::se::Play("", "SE_SYS_Star_Pay", snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }
    }
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num_Sdw", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
}

void Status::setupItem() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 have = 0;
    for (s32 i = 0; i < pouch::HAVE_ITEM_COUNT; i++) {
        if (pouch->haveItems[i] != pouch::ITEM_NULL) {
            have++;
        }
    }
    pouch = pouch::g_PouchData;
    s32 slots = pouch->checkItem("ITEM_KEY_POUCH") != 0 ? 20 : 15;
    s32 free = 0;
    for (s32 i = 0; i < slots; i++) {
        if (pouch->haveItems[i] == pouch::ITEM_NULL) {
            free++;
        }
    }
    s32 max = free + have;
    m_Layer.setPartText("Lct_Info_Shop_01", "Txt_Title", "Shop_Info_01");
    m_Layer.setPartText("Lct_Info_Shop_01", "Txt_Num_Top", "Shop_Info_Num_Top", have, 0, 0, 0);
    m_Layer.setPartText("Lct_Info_Shop_01", "Txt_Num_Top_Sdw", "Shop_Info_Num_Top", have, 0, 0, 0);
    m_Layer.setPartText("Lct_Info_Shop_01", "Txt_Num_Bottom", "Shop_Info_Num_Bottom", max, 0, 0, 0);
    m_Layer.setPartText("Lct_Info_Shop_01", "Txt_Num_Bottom_Sdw", "Shop_Info_Num_Bottom", max, 0, 0, 0);
}

void Status::itemOn(bool yuu) {
    if (yuu) {
        m_ShopItemOn = true;
        setupItem();
        m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_Type_Item", 0, false, false, false);
        m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_In", 1, false, false, false);
        return;
    }
    m_TokenKind = TOKEN_KIND_ITEM;
    setupItem();
    m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_Type_Item", 0, false, false, false);
    m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_In", 1, false, false, false);
    m_Layer.show();
    m_Layer.playAnim("Shop_Normal_Layout_TokenOff", 1, false, false, false);
}

void Status::shineOn() {
    m_TokenKind = TOKEN_KIND_SHINE;
    m_MonteChanging = pouch::g_PouchData->superCoin;
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num_Sdw", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
    m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_Type_Shine", 0, false, false, false);
    if (m_TokenState != TOKEN_STATE_SHOWN) {
        m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_In", 1, false, false, false);
        m_TokenState = TOKEN_STATE_IN;
    }
    m_Layer.show();
    m_Layer.playAnim("Shop_Normal_Layout_TokenOn", 1, false, false, false);
}

void Status::starPieceOn() {
    m_TokenKind = TOKEN_KIND_STAR_PIECE;
    m_MonteChanging = pouch::g_PouchData->starPiece;
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num_Sdw", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
    m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_Type_Starpiece", 0, false, false, false);
    if (m_TokenState != TOKEN_STATE_SHOWN) {
        m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_In", 1, false, false, false);
        m_TokenState = TOKEN_STATE_IN;
    }
    m_Layer.show();
    m_Layer.playAnim("Shop_Normal_Layout_TokenOn", 1, false, false, false);
}

void Status::update() {
    if (!prepare()) {
        return;
    }
    if (m_CountsHeld == 0) {
        switch (m_TokenKind) {
            case TOKEN_KIND_MONTE:
                updateTokenCount(pouch::g_PouchData->monte);
                break;
            case TOKEN_KIND_STAR_PIECE:
                updateTokenCount(pouch::g_PouchData->starPiece);
                break;
            case TOKEN_KIND_SHINE:
                updateTokenCount(pouch::g_PouchData->superCoin);
                break;
            case TOKEN_KIND_ITEM:
                setupItem();
                break;
        }
        if (m_ShopItemOn) {
            setupItem();
        }
    }
    if (m_TokenState == TOKEN_STATE_IN) {
        if (m_Layer.isPartAnimEnd("Lct_Info_Token", 1)) {
            m_TokenState = TOKEN_STATE_SHOWN;
        }
    } else if (m_TokenState == TOKEN_STATE_OUT) {
        if (m_Layer.isPartAnimEnd("Lct_Info_Token", 1)) {
            m_TokenState = TOKEN_STATE_NONE;
            m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_Hide", 1, false, false, false);
        }
    }
    m_Layer.update();
    m_KeyLayer.update();
}

const UISelectWindowData* SelectWork::getWindowData() const {
    s32 index = getKindIndex();
    wld::res::ResElf* elf = g_Wld->m_UiData.getAs<wld::res::ResElf>();
    if (elf->m_File != nullptr) {
        const UISelectWindowData* data = static_cast<const UISelectWindowData*>(
            elf->getSymbol("wld::fld::data::s_UISelectWindowData"));
        if (data != nullptr) {
            return &data[index];
        }
    }
    return nullptr;
}

void SelectWork::updateCursorPos(bool immediate) {
    s32 index = getKindIndex();
    const UISelectWindowData* data = static_cast<const UISelectWindowData*>(
        g_Wld->m_UiData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_UISelectWindowData"));
    f32 x = basePos.get_x() + data[index].offsetX;
    f32 y = basePos.get_y() - rowHeight * (cursor - top);
    if (!immediate) {
        x = cursorPos.x + (x - cursorPos.x) * 0.5f;
        y = cursorPos.y + (y - cursorPos.y) * 0.5f;
    }
    cursorPos.x = x;
    cursorPos.y = y;
}

std::string SelectWindow::getAnimName(const char* name) {
    s32 index = m_Work->getKindIndex();
    const UISelectWindowData* data = static_cast<const UISelectWindowData*>(
        g_Wld->m_UiData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_UISelectWindowData"));
    return std::string(data[index].animPrefix) + std::string(name);
}

void SelectWindow::build() {
    m_Layer.setup("Cursor_Finger", m_Node, FindScene("fldScene2d"), false);
    m_Layer.setOnLoaded([this] { m_Layer.hide(); });
    buildWindow(m_Work->getKindIndex());
}

void SelectWindow::buildWindow(s32 kind) {
    SceneNode* root = m_Node;
    gfx::SceneObj* scene = FindScene("fldScene2d");
    const UISelectWindowData* data = static_cast<const UISelectWindowData*>(
        g_Wld->m_UiData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_UISelectWindowData"));
    m_WindowLayer.setup(data[kind].layoutName, root, scene, false);
    m_WindowLayer.setOnLoaded([kind, this] {
        m_WindowLayer.hide();
        if (m_WindowLayer.m_Model != nullptr) {
            m_WindowLayer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, -2000.0f)._v;
        }
        m_WindowLayer.setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
        const char* keyLabel = "Wdw_Select_Item_Key";
        if (kind == WINMGR_SELECT_SHOP_RECEIVE) {
            keyLabel = "Wdw_Select_Item_Key_03";
        }
        if (kind == WINMGR_SELECT_MODE_PARTYDOWN || kind == WINMGR_SELECT_MODE_MARIOLEVELDOWN) {
            keyLabel = "Wdw_Select_Item_Key_02";
        }
        m_WindowLayer.setText(std::string("Txt_Key"), std::string(keyLabel));
    });
}

SelectWindow::~SelectWindow() {
    m_Layer.finalize();
    m_WindowLayer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

bool SelectWindow::prepare() { return m_Prepared; }

void SelectWindow::setArgTitle(const char* title) {
    if (title != nullptr) {
        m_ArgTitle = std::string(title);
    } else {
        m_ArgTitle.clear();
    }
}

}  // namespace hud
}  // namespace ui
