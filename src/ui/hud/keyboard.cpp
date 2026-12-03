// ui::hud::Keyboard, the on-screen keyboard (unit ui/hud/keyboard, 0x71009ab980).

#include "ui/hud/items.h"

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "math/vector.h"
#include "nn/util/util_CharacterEncoding.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "ui/ui.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace ui {
namespace hud {

// 0x71009ab980
Keyboard::Keyboard(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("Keyboard");
    m_Window.setup("Wdw_Common", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, true);
    m_KeyboardLayer.setup("Wdw_Keyboard", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, true);
    m_KeyboardLayer.setOnLoaded([this] {
        Layer& layer = m_KeyboardLayer;
        if (layer.m_Model != nullptr) {
            layer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, -2000.0f)._v;
        }
        layer.findLocator("Lct_Btn_Word_1_1");
        layer.findLocator("Lct_Btn_Word_1_2");
        layer.findLocator("Lct_Btn_Word_1_3");
        layer.findLocator("Lct_Btn_Word_2");
        layer.findLocator("Lct_Btn_Word_3");
        layer.findLocator("Txt_InputWord_1");
        layer.findLocator("Txt_InputWord_2");
        layer.findLocator("Lct_Btn_Decision");
        layer.playAnim("Wdw_Keyboard_Cursor_Input_Loop", 0, false, false, false);
        layer.playAnim("Wdw_Keyboard_Screen_Out", 1, false, false, false);
        layer.setAnimEnd(1);
        layer.playPartAnim("Lct_Btn_Decision", "Btn_Common_Keyboard_Default", 0, false, false, false);
        layer.findLocator("Cursor_Input")->m_IsEnabled = true;
    });
    m_Cursor.setup("Cursor_Finger", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, true);
    m_Cursor.setOnLoaded([this] {
        if (m_Cursor.m_Model != nullptr) {
            m_Cursor.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, -2000.0f)._v;
        }
        m_Cursor.playAnim("Cursor_Finger1_Loop", 0, false, false, false);
    });
    m_Keys.reserve(8);
    for (s32 i = 0; i < 8; i++) {
        m_Keys.push_back(nullptr);
    }
}

// 0x71009ac00c
// 0x71009ac230: the deleting destructor
Keyboard::~Keyboard() {
    for (u64 i = 0; i < m_KeyModels.size(); i++) {
        m_KeyModels[i]->m_Layer.finalize();
    }
    m_Cursor.finalize();
    m_KeyboardLayer.finalize();
    m_Window.finalize();
    g_SceneNodes->removeNode(m_Node);
}

// 0x71009ac274
void Keyboard::close() { m_Destroy = true; }

// 0x71009af2d0
// 0x71009af2e0: the deleting destructor
KeyModel::~KeyModel() {}

// 0x71009ac280
std::string Keyboard::getInputWord() {
    std::string word("");
    // The empty slots after the last typed key are not part of the word.
    s32 trailing = 0;
    for (KeyModel* key : m_Keys) {
        trailing = key == nullptr ? trailing + 1 : 0;
    }
    u16 space = ' ';
    for (u64 i = 0; m_Keys.size() - trailing > i; i++) {
        KeyModel* key = m_Keys.at(i);
        char utf8[0x40] = {};
        if (key != nullptr) {
            nn::util::ConvertStringUtf16NativeToUtf8(utf8, sizeof(utf8), key->m_Text, key->m_TextLength);
        } else {
            nn::util::ConvertStringUtf16NativeToUtf8(utf8, sizeof(utf8), &space, 1);
        }
        word.append(utf8);
    }
    return word.c_str();
}

namespace {

// Draws `model` in the off-screen pass the name entry renders to.
inline void SetOffScreen(Layer& layer) {
    layer.m_Model->m_Obj->m_DisplayType = 2;
    layer.m_Model->m_Obj->m_RenderPass = 0x80;
}

// The pad's buttons pressed this frame. TODO: main reads the trigger at 0x3f8 of the pad object
// behind GOT 0x7100f0c3e0 (bit 0 A, bit 1 B), which is not mapped.
inline u32 GetTrigger() { return 0; }
const u32 TRIGGER_A = 0x1;
const u32 TRIGGER_B = 0x2;

// The key `key` leads to in direction `dir`, or null for no direction.
inline KeyModel** NextKey(KeyModel* key, u32 dir) {
    switch (dir) {
    case KEY_DIR_UP:
        return &key->m_Next[0];
    case KEY_DIR_DOWN:
        return &key->m_Next[1];
    case KEY_DIR_LEFT:
        return &key->m_Next[2];
    case KEY_DIR_RIGHT:
        return &key->m_Next[3];
    }
    return nullptr;
}

// Whether the animation on channel `channel` of `layer` is still playing.
inline bool IsAnimPlaying(Layer& layer, s32 channel) {
    if (layer.m_Parts.empty()) {
        return false;
    }
    gfx::ModelAnim* anim = layer.m_Model->m_Obj->m_AnimSet->m_Anims[channel];
    return anim != nullptr && !anim->isEnd();
}

}  // namespace

// 0x71009ac450
void Keyboard::setupToOffScreen() {
    if (m_Window.isLoaded()) {
        SetOffScreen(m_Window);
    }
    if (m_KeyboardLayer.isLoaded()) {
        SetOffScreen(m_KeyboardLayer);
    }
    if (m_KeyboardLayer.isLoaded()) {
        m_KeyboardLayer.getPartModel("Lct_Btn_Decision")->m_Obj->m_DisplayType = 2;
        m_KeyboardLayer.getPartModel("Lct_Btn_Decision")->m_Obj->m_RenderPass = 0x80;
    }
    if (m_Cursor.isLoaded()) {
        SetOffScreen(m_Cursor);
    }
    if (m_Window.isLoaded()) {
        SetOffScreen(m_Window);
    }
    for (u64 i = 0; i < m_KeyModels.size(); i++) {
        if (m_KeyModels[i]->m_Layer.isLoaded()) {
            SetOffScreen(m_KeyModels[i]->m_Layer);
        }
    }
    if (m_CursorKey->m_Layer.isLoaded()) {
        SetOffScreen(m_CursorKey->m_Layer);
    }
    for (s32 i = 0; i < 4; i++) {
        KeyModel* key = m_DecisionNext[i];
        if (key->m_Layer.isLoaded()) {
            SetOffScreen(key->m_Layer);
        }
    }
}

// 0x71009ac7b0
void Keyboard::moveCursor(u32 dir) {
    snd::se::Play("", "SE_SYS_Keyboard_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
    u32 decisionDir = m_DecisionDir;
    if (decisionDir == 0) {
        // On a key: leave the grid for the decision button at its edge, or go to the next key.
        m_CursorKey->playAnim("Unit_Keyboard_Default");
        if (m_CursorKey->m_EdgeDirs & dir) {
            m_DecisionDir = dir;
            m_KeyboardLayer.playPartAnim("Lct_Btn_Decision", "Btn_Common_Keyboard_Select", 0, true, false, false);
            return;
        }
        if (KeyModel** next = NextKey(m_CursorKey, dir)) {
            m_CursorKey = *next;
        }
        m_CursorKey->playAnim("Unit_Keyboard_Select");
        return;
    }
    // On the decision button.
    m_DecisionDir = 0;
    m_KeyboardLayer.playPartAnim("Lct_Btn_Decision", "Btn_Common_Keyboard_Default", 0, true, false, false);
    if (decisionDir == dir) {
        // On through the edge, to the key past the one it left.
        if (KeyModel** next = NextKey(m_CursorKey, dir)) {
            m_CursorKey = *next;
        }
    } else if ((decisionDir | dir) != (KEY_DIR_LEFT | KEY_DIR_RIGHT) &&
               (decisionDir | dir) != (KEY_DIR_UP | KEY_DIR_DOWN)) {
        // Sideways: to the key the button leads to that way, staying when there is none.
        KeyModel* key = nullptr;
        switch (dir) {
        case KEY_DIR_UP:
            key = m_DecisionNext[0];
            break;
        case KEY_DIR_DOWN:
            key = m_DecisionNext[1];
            break;
        case KEY_DIR_LEFT:
            key = m_DecisionNext[2];
            break;
        case KEY_DIR_RIGHT:
            key = m_DecisionNext[3];
            break;
        }
        if (key == nullptr) {
            m_DecisionDir = decisionDir;
            m_KeyboardLayer.playPartAnim("Lct_Btn_Decision", "Btn_Common_Keyboard_Select", 0, true, false, false);
            return;
        }
        m_CursorKey = key;
    }
    // Back the way it came: the key it left.
    m_CursorKey->playAnim("Unit_Keyboard_Select");
}

// 0x71009acefc
bool Keyboard::prepare() {
    if (m_Window.m_Parts.empty() || m_KeyboardLayer.m_Parts.empty() || m_Cursor.m_Parts.empty()) {
        return false;
    }
    for (u64 i = 0; m_KeyModels.size() > i; i++) {
        if (m_KeyModels[i]->m_Layer.m_Parts.empty()) {
            return false;
        }
    }
    return true;
}

// 0x71009acf90
void Keyboard::update() {
    switch (m_State) {
    case 0:
        // TODO (9024 bytes in all): builds the key grid. For each character of message
        // "Keyboard_Btn_Word" (a line feed starts a new row, a blank leaves a gap), a KeyModel is
        // made with layout "Btn_Common_Keyboard_Word" on m_Node (KeyModel::setup), placed on the
        // keyboard's locators and linked to its neighbours (m_Next, m_EdgeDirs, m_DecisionNext);
        // the key of the region's default character (by the language at 0x710251c740) gets
        // m_IsDefault.
        m_State++;
        break;
    case 1:
        if (!prepare()) {
            break;
        }
        m_State++;
        break;
    case 2:
        // TODO: puts the keyboard on the window's "Lct_IO" (Layer::attach), prints the title
        // (msg_nameent_4 for m_Type 2, else msg_nameent_3) and "msg_nameent_ok" on Txt_Title and
        // Txt_Confirmation, moves the cursor to the default key, plays the keys' animations and
        // SE_SYS_Keyboard_Window_Open.
        setupToOffScreen();
        m_State++;
        break;
    case 3: {
        m_State = 4;
        // The finger cursor points at the key under the cursor.
        gfx::lct::Locator* locator = m_CursorKey->m_Layer.findLocator("Lct_C_");
        if (m_Cursor.m_Model != nullptr) {
            // TODO: main copies the locator's position (Locator + 0xd0, or zero without one)
            // into the cursor model's translation.
            (void)locator;
        }
        break;
    }
    case 4:
        if (IsAnimPlaying(m_KeyboardLayer, 1) || !m_Waited) {
            break;
        }
        // TODO: the input step. The stick moves the cursor (moveCursor); A types the key's
        // characters into m_Keys at m_InputPos (SE_SYS_Keyboard_Select) or, on the decision
        // button, decides the word (Btn_Common_Keyboard_Push, SE_SYS_Keyboard_Decide1, then
        // Wdw_Keyboard_Screen_In and Wdw_Keyboard_Select_Loop, and m_State 5); B deletes the
        // last key (SE_SYS_Keyboard_Delete, or SE_SYS_Keyboard_Back / _Back_Cancel when the word
        // is empty); the Txt_InputWord texts and the Cursor_Input locator follow m_InputPos.
        break;
    case 5: {
        if (IsAnimPlaying(m_KeyboardLayer, 1)) {
            break;
        }
        u32 trigger = GetTrigger();
        if (trigger & TRIGGER_A) {
            snd::se::Play("", "SE_SYS_Keyboard_Decide2", snd::Fade(0.0f), 0.0f, 1.0f);
            snd::se::Play("", "SE_SYS_Keyboard_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
            m_State++;
            break;
        }
        if (trigger & TRIGGER_B) {
            m_KeyboardLayer.playAnim("Wdw_Keyboard_Screen_Out", 1, false, false, false);
            snd::se::Play("", "SE_SYS_Keyboard_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
            m_KeyboardLayer.removeAnime(2);
            m_Cursor.show();
            gfx::lct::Locator* locator = m_KeyboardLayer.findLocator("Cursor_Input");
            if (!locator->m_IsEnabled) {
                locator->m_IsEnabled = true;
            }
            m_State = 4;
        }
        break;
    }
    case 6:
        m_Finished = true;
        m_State = 7;
        break;
    default:
        break;
    }
    for (u64 i = 0; i < m_KeyModels.size(); i++) {
        m_KeyModels[i]->m_Layer.update();
    }
    m_Window.update();
    if (!m_KeyboardLayer.m_IsAttached) {
        m_KeyboardLayer.update();
    }
    m_Cursor.update();
}

}  // namespace hud
}  // namespace ui
