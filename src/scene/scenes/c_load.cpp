#include "scene/scenes/c_load.h"

#include <string>

#include "snd/fade.h"
#include "snd/snd.h"

namespace scene {
namespace scenes {

namespace {

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "起動メニューに戻る", "A_Boot",
    "*タイトル", "B_Title",
    "*マップチェンジ", "D_GamePlay",
};

SceneEntry s_Entry = {"C_Load", C_Load::Create, s_Menu, 3, 4};

SceneRegistrar s_Registrar(&s_Entry);

// The animation channel of a slot's arrow.
const s32 ARROW_CHANNEL = 1;
// The animation channel of a slot's selected state.
const s32 SLOT_STATE_CHANNEL = 6;

// The directions in pouch::PouchData::buttonTrigger and stickTrigger.
const u32 BUTTON_LEFT_RIGHT = 0x30;
const u32 BUTTON_UP_DOWN = 0xc0;
const u32 STICK_UP_DOWN = 0x30000;
const u32 STICK_LEFT_RIGHT = 0xc0000;

}  // namespace

void C_Load::playArrowAnim(bool off) {
    if (m_Cursor < 0) {
        return;
    }
    if (off) {
        if (m_Target < 0) {
            m_SlotLayers[m_Cursor].playAnim("SaveSlot_Arrow_Off", ARROW_CHANNEL, false, false, false);
        } else {
            m_SlotLayers[m_Target].playAnim("SaveSlot_Arrow_Off", ARROW_CHANNEL, false, false, false);
        }
        return;
    }
    // The slots are two rows of two: the same row, the same column or diagonal.
    if (m_Target / 2 == m_Cursor / 2) {
        m_SlotLayers[m_Target].playAnim("SaveSlot_Arrow_Side", ARROW_CHANNEL, false, false, false);
    } else if (m_Target % 2 == m_Cursor % 2) {
        m_SlotLayers[m_Target].playAnim("SaveSlot_Arrow_UnderTop", ARROW_CHANNEL, false, false, false);
    } else {
        m_SlotLayers[m_Target].playAnim("SaveSlot_Arrow_Diagonal", ARROW_CHANNEL, false, false, false);
    }
}

void C_Load::openKeyGuide(bool sound) {
    if (m_Mode == MODE_KEY_TYPE_M) {
        m_KeyGuideLayer.playAnim("Info_System_Key_TypeM", 1, false, false, false);
        m_KeyGuideLayer.playAnim("Info_System_Key_In", 0, false, false, false);
    } else if (m_Mode == MODE_KEY_TYPE_L) {
        m_KeyGuideLayer.playAnim("Info_System_Key_TypeL", 1, false, false, false);
        m_KeyGuideLayer.playAnim("Info_System_Key_In", 0, false, false, false);
    }
    if (sound) {
        snd::se::Play("", "SE_SYS_Title_SaveMenu_Info", snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

bool C_Load::moveCursor() {
    s32 prev = m_Cursor;
    if ((pouch::g_PouchData->buttonTrigger & BUTTON_LEFT_RIGHT) != 0 ||
        (pouch::g_PouchData->stickTrigger & STICK_LEFT_RIGHT) != 0) {
        // The other slot of the row.
        m_Cursor = m_Cursor / 2 * 2 + (m_Cursor + 1) % 2;
    } else if ((pouch::g_PouchData->buttonTrigger & BUTTON_UP_DOWN) != 0 ||
               (pouch::g_PouchData->stickTrigger & STICK_UP_DOWN) != 0) {
        // The other slot of the column.
        m_Cursor = m_Cursor % 2 + (m_Cursor / 2 + 1) % 2 * 2;
    }
    if (m_Mode == MODE_KEY_TYPE_M) {
        // The slot being copied cannot be picked.
        if (m_Cursor == m_Target) {
            m_Cursor = prev;
        }
        if (m_Cursor != prev) {
            playArrowAnim(false);
        }
    }
    if (m_Cursor != prev) {
        m_SlotLayers[prev].playAnim("SaveSlot_State_SelectToDefault", SLOT_STATE_CHANNEL, false, false, false);
        m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_DefaultToSelect", SLOT_STATE_CHANNEL, false, false, false);
        gfx::lct::Locator* locator = m_SlotLayers[m_Cursor].findLocator("Lct_C_");
        if (m_CursorLayer.m_Model != nullptr) {
            const nn::util::Vector3f& pos = locator != nullptr
                                                ? reinterpret_cast<const nn::util::Vector3f&>(locator->m_WorldPos)
                                                : nn::util::Vector3f::ConstantZero;
            m_CursorLayer.m_Model->m_Translate = pos._v;
        }
        snd::se::Play("", "SE_SYS_Title_SaveMenu_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    return prev != m_Cursor;
}

void C_Load::openWindow() {
    m_Cursor = pouch::g_PouchData->saveSlot;
    snd::se::Play("", "SE_SYS_Title_SaveMenu_In", snd::Fade(0.0f), 0.0f, 1.0f);
    m_BaseLayer.playAnim("SaveSlot_Layout_Wdw_In", 0, false, false, false);
    m_SubStep = 0;
    m_BaseLayer.setText("Txt_Wdw", "SaveSlot_Wdw_Select_Play");
    for (s32 i = 0; i < SAVE_SLOT_COUNT; i++) {
        std::string out = "Lct_Out_";
        out += std::to_string(i + 1).c_str();
        std::string in = "Lct_In_";
        in += std::to_string(i + 1).c_str();
        m_SlotOutPos[i] = m_BaseLayer.getLocatorPos(out.c_str(), nullptr);
        m_SlotInPos[i] = m_BaseLayer.getLocatorPos(in.c_str(), nullptr);
        m_SlotLayers[i].show();
        if (m_SlotLayers[i].m_Model != nullptr) {
            m_SlotLayers[i].m_Model->m_Translate = m_SlotOutPos[i]._v;
        }
        setupSlot(i, i);
    }
    m_SlotLayers[m_Cursor].playAnim("SaveSlot_State_Select", SLOT_STATE_CHANNEL, false, false, false);
    snd::se::Play("", "SE_SYS_Title_SaveMenu_Info", snd::Fade(0.0f), 0.0f, 1.0f);
    m_KeyGuideLayer.playAnim("Info_System_Key_In", 0, false, false, false);
    m_Mode = 1;
    m_NextMode = 2;
    m_Timer = 0.0f;
    m_TimerStep = 0.05f;
    m_Target = -1;
}

}  // namespace scenes
}  // namespace scene
