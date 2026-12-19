// ui::hud::Keyboard, the on-screen keyboard (unit ui/hud/keyboard, 0x71009ab980).

#include "ui/hud/items.h"

#include <string.h>
#include <wctype.h>

#include "font/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/shapes/text_pane.h"
#include "math/vector.h"
#include "msg/manager.h"
#include "msg/text_writer.h"
#include "nn/font/font_TextWriterBase.h"
#include "nn/util/util_CharacterEncoding.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "ui/sound_signal_target.h"
#include "ui/ui.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace ui {
namespace hud {

// 0x71009ab980
Keyboard::Keyboard(Manager* manager) : Item(manager), m_Node(nullptr), m_Type(0), m_Finished(false), m_Waited(false) {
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

// Grid coordinates stored in KeyModel::pad_8 (offsets 0x8 and 0xc).
inline f32& KeyCol(KeyModel* key) { return reinterpret_cast<f32*>(&key->pad_8)[0]; }
inline f32& KeyRow(KeyModel* key) { return reinterpret_cast<f32*>(&key->pad_8)[1]; }

// FAKE: always_inline (docs/FAKES.md): ThinLTO leaves Layer::findUI out of line here where main inlines it.
__attribute__((always_inline)) inline UI* FindUI(const Layer& layer, const char* name) {
    if (layer.m_Model == nullptr || layer.m_Root == nullptr) {
        return nullptr;
    }
    gfx::models::DefaultObj* obj = layer.m_Model->m_Obj;
    UI* ui = layer.m_Root->m_UIs;
    if (obj == nullptr) {
        for (; ui != nullptr; ui = ui->m_Next) {
            if (strcmp(ui->m_Name, name) == 0) {
                return ui;
            }
        }
    } else {
        for (; ui != nullptr; ui = ui->m_Next) {
            if (ui->m_Owner == obj && strcmp(ui->m_Name, name) == 0) {
                return ui;
            }
        }
    }
    return nullptr;
}

// FAKE: always_inline (docs/FAKES.md): keeps both closing snd::Fade temporaries live over the pair so they
// occupy main's two stack slots without extra slots across the switch.
__attribute__((always_inline)) inline void PlayEndSe() {
    snd::se::Play("", "SE_SYS_Keyboard_Decide2", snd::Fade(0.0f), 0.0f, 1.0f);
    snd::se::Play("", "SE_SYS_Keyboard_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
}

// FAKE: always_inline (docs/FAKES.md): gives snd::Fade lifetime markers inside Keyboard::update
// so all callers share the Fade stack slot instead of allocating one per call.
__attribute__((always_inline)) inline void PlaySe(const char* name) {
    snd::se::Play("", name, snd::Fade(0.0f), 0.0f, 1.0f);
}

// FAKE: always_inline (docs/FAKES.md): ThinLTO leaves Layer::refresh out of line here where main inlines hide().
__attribute__((always_inline)) inline void RefreshLayer(Layer& layer) {
    for (const std::unique_ptr<BindModel>& part : layer.m_Parts) {
        part->m_Obj->m_HideFlags |= gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (layer.m_ScissorTop != nullptr) {
        layer.m_ScissorTop->m_Flags |= Layer::OBJECT_DIRTY;
    }
    if (layer.m_ScissorBottom != nullptr) {
        layer.m_ScissorBottom->m_Flags |= Layer::OBJECT_DIRTY;
    }
}

// FAKE: always_inline (docs/FAKES.md): keeps the std::string argument and inlines Layer::playAnim as main does.
__attribute__((always_inline)) inline void PlayKeyAnim(KeyModel* key, const std::string& name, s32 channel) {
    Layer& layer = key->m_Layer;
    layer.m_AnimQueue.clear();
    const char* animName = name.c_str();
    if (layer.m_Parts.empty()) {
        return;
    }
    if (layer.m_Model->m_SoundSignal.GetPtr() != nullptr) {
        snd::SoundSignal* signal = layer.m_Model->m_SoundSignal.Get<snd::SoundSignal>();
        snd::SoundSignal::StartAnime(signal, layer.m_Model->m_SignalTarget, animName, channel);
    }
    layer.m_Model->m_Obj->m_AnimSet->play(animName, channel, 0);
}

// Actual directions corresponding to bits 0x1, 0x2, 0x4, 0x8 in m_Next / m_DecisionNext / m_EdgeDirs.
const u32 KBD_DIR_LEFT = 0x1;
const u32 KBD_DIR_RIGHT = 0x2;
const u32 KBD_DIR_UP = 0x4;
const u32 KBD_DIR_DOWN = 0x8;

inline const nn::util::Vector3f& LocatorPos(gfx::lct::Locator* locator) {
    return locator != nullptr ? reinterpret_cast<const nn::util::Vector3f&>(locator->m_WorldPos)
                              : nn::util::Vector3f::ConstantZero;
}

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
    gfx::ModelAnim* anim = layer.m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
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
    for (KeyModel* key : m_KeyModels) {
        if (key->m_Layer.isLoaded()) {
            SetOffScreen(key->m_Layer);
        }
    }
    KeyModel* cursorKey = m_CursorKey;
    if (cursorKey->m_Layer.isLoaded()) {
        SetOffScreen(cursorKey->m_Layer);
    }
    for (s32 i = 0; i < 4; i++) {
        KeyModel* key = m_DecisionNext[i];
        if (key->m_Layer.isLoaded()) {
            SetOffScreen(key->m_Layer);
        }
    }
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
    case 0: {
        const u16* text = msg::g_Manager->getText("Keyboard_Btn_Word");
        s32 remaining = msg::g_Manager->getTextSize("Keyboard_Btn_Word") / 2;
        s32 col = 0;
        s32 row = 0;
        while (remaining > 0) {
            const u16* next;
            {
                nn::font::CharStrmReader reader = font::g_Manager->m_Font.GetCharStrmReader(0);
                reader.Set(text);
                for (;;) {
                    s32 c = reader.Next();
                    if (c == 0xf) {
                        reader.Next();
                        reader.Next();
                    } else if (c == 0xe) {
                        reader.Next();
                        reader.Next();
                        u32 tagSize = reader.Next();
                        for (u32 n = tagSize / 2; n != 0; n--) {
                            reader.Next();
                        }
                    } else {
                        next = static_cast<const u16*>(reader.GetCurrentPos());
                        break;
                    }
                }
            }
            s32 len = static_cast<s32>(next - text);
            if (*text == u'\n') {
                col = 0;
                row++;
            } else {
                if (iswgraph(*text)) {
                    u16 buf[0x100];
                    msg::g_Manager->copyText(buf, sizeof(buf), text, len * sizeof(u16), false, false);
                    s32 block = row / 9;
                    s32 localRow = row - block * 9;
                    KeyModel* key = new KeyModel;
                    key->m_Layer.setup("Btn_Common_Keyboard_Word", m_Node,
                                       g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, true);
                    key->setup(&key->m_Layer);
                    KeyRow(key) = static_cast<f32>(localRow);
                    KeyCol(key) = static_cast<f32>(block * 5 + col);
                    for (s32 i = 0; i < len; i++) {
                        key->m_Text[i] = text[i];
                    }
                    key->m_TextLength = len;
                    m_KeyModels.push_back(key);
                }
                col++;
            }
            remaining -= len;
            text = next;
        }
        u16 defaultChar = 0x70;
        switch (sys::g_Language) {
        case nn::settings::Language_Japanese:
            defaultChar = 0x30f3;
            break;
        case nn::settings::Language_Chinese:
        case nn::settings::Language_SimplifiedChinese:
            defaultChar = 0x84dd;
            break;
        case nn::settings::Language_Korean:
            defaultChar = 0xd3a0;
            break;
        case nn::settings::Language_Taiwanese:
        case nn::settings::Language_TraditionalChinese:
            defaultChar = 0x85cd;
            break;
        default:
            break;
        }
        for (u64 i = 0; i < m_KeyModels.size(); i++) {
            if (m_KeyModels[i]->m_Text[0] == defaultChar) {
                m_KeyModels[i]->m_IsDefault = true;
                break;
            }
        }
        m_State++;
        break;
    }
    case 1:
        if (!prepare()) {
            break;
        }
        m_State++;
        break;
    case 2: {
        const char* title = m_Type == 2 ? "msg_nameent_4" : "msg_nameent_3";
        const char* confirm = m_Type == 2 ? "msg_nameent_ok_01" : "msg_nameent_ok";
        m_KeyboardLayer.setText("Txt_Title", title);
        m_KeyboardLayer.setText("Txt_Confirmation", confirm);
        if (m_KeyboardLayer.m_Model != nullptr) {
            m_KeyboardLayer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, 0.0f)._v;
        }
        m_Window.attach("Lct_IO", &m_KeyboardLayer);
        nn::util::Vector3f base1 = LocatorPos(m_KeyboardLayer.findLocator("Lct_Btn_Word_1_1"));
        f32 nextColX = LocatorPos(m_KeyboardLayer.findLocator("Lct_Btn_Word_1_2")).GetX();
        f32 nextRowY = LocatorPos(m_KeyboardLayer.findLocator("Lct_Btn_Word_1_3")).GetY();
        nn::util::Vector3f base2 = LocatorPos(m_KeyboardLayer.findLocator("Lct_Btn_Word_2"));
        nn::util::Vector3f base3 = LocatorPos(m_KeyboardLayer.findLocator("Lct_Btn_Word_3"));
        {
            std::vector<math::Vec3> blockOrigins;
            blockOrigins.push_back(base1);
            blockOrigins.push_back(base2);
            blockOrigins.push_back(base3);
            f32 stepX = nextColX - base1.GetX();
            f32 stepY = nextRowY - base1.GetY();
            for (u64 i = 0; i < m_KeyModels.size(); i++) {
                KeyModel* key = m_KeyModels[i];
                key->m_Layer.show();
                s32 col = static_cast<s32>(KeyCol(key));
                s32 block = col / 5;
                s32 clampedBlock = col < 15 ? block : 2;
                s32 colInBlock = col - block * 5;
                s32 row = static_cast<s32>(KeyRow(key));
                math::Vec3 pos = blockOrigins.at(clampedBlock) +
                                 math::Vec3(stepX * static_cast<f32>(colInBlock),
                                            stepY * static_cast<f32>(row), 0.0f) -
                                 math::Vec3(base1);
            m_KeyboardLayer.attach("Lct_Btn_Word_1_1", &key->m_Layer, pos);
            if (m_Type == 0 && key->m_IsDefault) {
                key->playAnim("Unit_Keyboard_Lock");
            }
            if (m_Type == 1) {
                if (key->m_IsDefault) {
                    PlayKeyAnim(key, "Unit_Keyboard_Type_Regain", 1);
                } else {
                    PlayKeyAnim(key, "Unit_Keyboard_Type_Default", 1);
                }
            } else {
                PlayKeyAnim(key, "Unit_Keyboard_Type_Default", 1);
            }
            key->m_Layer.update();
        }
        m_CursorKey = m_KeyModels.at(0);
        m_CursorKey->playAnim("Unit_Keyboard_Select");
        if (m_Window.m_Model != nullptr) {
            m_Window.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, 0.0f)._v;
        }
        PlaySe("SE_SYS_Keyboard_Window_Open");
        s32 lastRow = static_cast<s32>(KeyRow(m_KeyModels.back()));
        for (u64 i = 0; i < m_KeyModels.size(); i++) {
            KeyModel* key = m_KeyModels[i];
            if (m_Type == 0 && key->m_IsDefault) {
                continue;
            }
            s32 col = static_cast<s32>(KeyCol(key));
            s32 row = static_cast<s32>(KeyRow(key));
            KeyModel* right = nullptr;
            KeyModel* down = nullptr;
            u32 j = static_cast<u32>(i) + 1;
            for (u64 k = 0; k < m_KeyModels.size(); k++, j++) {
                KeyModel* other = m_KeyModels[j % m_KeyModels.size()];
                if (m_Type == 0 && other->m_IsDefault) {
                    continue;
                }
                KeyModel* matchRow = static_cast<s32>(KeyRow(other)) == row ? other : nullptr;
                right = right == nullptr ? matchRow : right;
                KeyModel* matchCol = static_cast<s32>(KeyCol(other)) == col ? other : nullptr;
                down = down == nullptr ? matchCol : down;
                if (right != nullptr && down != nullptr) {
                    break;
                }
            }
            if (right != nullptr && down != nullptr) {
                key->m_Next[1] = right;
                right->m_Next[0] = key;
                key->m_Next[3] = down;
                down->m_Next[2] = key;
            }
        }
        KeyModel* decLeft = nullptr;
        KeyModel* decRight = nullptr;
        KeyModel* decUp = nullptr;
        KeyModel* decDown = nullptr;
        s32 bestLeftCol = 0;
        s32 bestRightCol = 0;
        s32 bestUpRow = 0;
        s32 bestDownRow = 0;
        for (u64 i = 0; i < m_KeyModels.size(); i++) {
            KeyModel* key = m_KeyModels[i];
            if (m_Type == 0 && key->m_IsDefault) {
                continue;
            }
            s32 col = static_cast<s32>(KeyCol(key));
            s32 row = static_cast<s32>(KeyRow(key));
            if (row > lastRow) {
                KeyModel* left = key->m_Next[0];
                s32 leftCol = static_cast<s32>(KeyCol(left));
                if (leftCol >= col) {
                    key->m_EdgeDirs |= KBD_DIR_LEFT;
                    if (decLeft == nullptr) {
                        decLeft = left;
                        bestLeftCol = leftCol;
                    } else if (bestLeftCol < leftCol) {
                        decLeft = left;
                        bestLeftCol = leftCol;
                    }
                }
                KeyModel* right = key->m_Next[1];
                s32 rightCol = static_cast<s32>(KeyCol(right));
                if (rightCol <= col) {
                    key->m_EdgeDirs |= KBD_DIR_RIGHT;
                    if (decRight == nullptr) {
                        decRight = right;
                        bestRightCol = rightCol;
                    } else if (bestRightCol > rightCol) {
                        decRight = right;
                        bestRightCol = rightCol;
                    }
                }
            }
            if (col >= 10 && col <= 14) {
                KeyModel* up = key->m_Next[2];
                s32 upRow = static_cast<s32>(KeyRow(up));
                if (upRow >= row) {
                    key->m_EdgeDirs |= KBD_DIR_UP;
                    if (decUp == nullptr) {
                        decUp = up;
                        bestUpRow = upRow;
                    } else if (bestUpRow < upRow) {
                        decUp = up;
                        bestUpRow = upRow;
                    }
                }
                KeyModel* down = key->m_Next[3];
                s32 downRow = static_cast<s32>(KeyRow(down));
                if (downRow <= row) {
                    key->m_EdgeDirs |= KBD_DIR_DOWN;
                    if (decDown == nullptr) {
                        decDown = down;
                        bestDownRow = downRow;
                    } else if (bestDownRow > downRow) {
                        decDown = down;
                        bestDownRow = downRow;
                    }
                }
            }
        }
            m_DecisionNext[0] = decLeft;
            m_DecisionNext[1] = decRight;
            m_DecisionNext[2] = decUp;
            m_DecisionNext[3] = decDown;
        }
        setupToOffScreen();
        m_State++;
        break;
    }
    case 3: {
        m_State = 4;
        // The finger cursor points at the key under the cursor.
        gfx::lct::Locator* locator = m_CursorKey->m_Layer.findLocator("Lct_C_");
        if (m_Cursor.m_Model != nullptr) {
            m_Cursor.m_Model->m_Translate = LocatorPos(locator)._v;
        }
        break;
    }
    case 4: {
        if (IsAnimPlaying(m_KeyboardLayer, 1) || !m_Waited) {
            break;
        }
        bool moved = false;
        // Moves the key cursor in direction `dir` (KEY_DIR_*), to the decision button and back at the
        // grid's edges (0x71009ac7b0; name invented). It marks the move in `moved`.
        auto moveCursor = [&](u32 dir) {
            moved = true;
            snd::se::Play("", "SE_SYS_Keyboard_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            u32 decisionDir = m_DecisionDir;
            if (decisionDir != 0) {
                // On the decision button.
                m_DecisionDir = 0;
                m_KeyboardLayer.playPartAnim("Lct_Btn_Decision", "Btn_Common_Keyboard_Default", 0, true, false, false);
                if (decisionDir == dir) {
                    // On through the edge, to the key past the one it left.
                    switch (dir) {
                    case KEY_DIR_UP:
                        m_CursorKey = m_CursorKey->m_Next[0];
                        break;
                    case KEY_DIR_DOWN:
                        m_CursorKey = m_CursorKey->m_Next[1];
                        break;
                    case KEY_DIR_LEFT:
                        m_CursorKey = m_CursorKey->m_Next[2];
                        break;
                    case KEY_DIR_RIGHT:
                        m_CursorKey = m_CursorKey->m_Next[3];
                        break;
                    }
                    m_CursorKey->playAnim("Unit_Keyboard_Select");
                } else if ((decisionDir | dir) == (KEY_DIR_LEFT | KEY_DIR_RIGHT) ||
                           (decisionDir | dir) == (KEY_DIR_UP | KEY_DIR_DOWN)) {
                    // Back the way it came: the key it left.
                    m_CursorKey->playAnim("Unit_Keyboard_Select");
                } else {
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
                        m_KeyboardLayer.playPartAnim("Lct_Btn_Decision", "Btn_Common_Keyboard_Select",
                                                     0, true, false, false);
                        return;
                    }
                    m_CursorKey = key;
                    m_CursorKey->playAnim("Unit_Keyboard_Select");
                }
                return;
            }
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
        };
        s32 prevInputPos = m_InputPos;
        u32 trigger = hid::g_Manager->m_PadTrigger;
        if ((trigger & (hid::PAD_RIGHT | hid::PAD_LS_RIGHT)) ||
            (hid::g_Manager->m_PadRepeat & (hid::PAD_RIGHT | hid::PAD_LS_RIGHT))) {
            moveCursor(KBD_DIR_RIGHT);
        } else if ((trigger & (hid::PAD_LEFT | hid::PAD_LS_LEFT)) ||
                   (hid::g_Manager->m_PadRepeat & hid::PAD_LEFT) ||
                   (hid::g_Manager->m_PadRepeat & hid::PAD_LS_LEFT)) {
            moveCursor(KBD_DIR_LEFT);
        } else if ((trigger & (hid::PAD_DOWN | hid::PAD_LS_DOWN)) ||
                   (hid::g_Manager->m_PadRepeat & hid::PAD_DOWN) ||
                   (hid::g_Manager->m_PadRepeat & hid::PAD_LS_DOWN)) {
            moveCursor(KBD_DIR_DOWN);
        } else if ((trigger & (hid::PAD_UP | hid::PAD_LS_UP)) ||
                   (hid::g_Manager->m_PadRepeat & hid::PAD_UP) ||
                   (hid::g_Manager->m_PadRepeat & hid::PAD_LS_UP)) {
            moveCursor(KBD_DIR_UP);
        } else if (trigger & hid::PAD_A) {
            if (m_DecisionDir != 0) {
                m_KeyboardLayer.playPartAnim("Lct_Btn_Decision", "Btn_Common_Keyboard_Push", 0, true, false,
                                             false);
                PlaySe("SE_SYS_Keyboard_Decide1");
                m_KeyboardLayer.playAnim("Wdw_Keyboard_Screen_In", 1, false, false, false);
                m_KeyboardLayer.playAnim("Wdw_Keyboard_Select_Loop", 2, false, false, false);
                if (UI* ui = FindUI(m_KeyboardLayer, "Txt_InputSentence")) {
                    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
                    u16 space = u' ';
                    s32 trailing = 0;
                    for (KeyModel* key : m_Keys) {
                        trailing = key == nullptr ? trailing + 1 : 0;
                    }
                    f32 firstWidth = -1.0f;
                    f32 totalWidth = 0.0f;
                    for (u64 i = 0; m_Keys.size() - trailing > i; i++) {
                        KeyModel* key = m_Keys.at(i);
                        nn::font::Rectangle rect = {};
                        if (key != nullptr) {
                            writer->CalcStringRect(&rect, key->m_Text, key->m_TextLength);
                        } else {
                            writer->CalcStringRect(&rect, &space, 1);
                        }
                        f32 w = rect.GetWidth();
                        totalWidth += w;
                        if (i == 0) {
                            firstWidth = w;
                        }
                    }
                    f32 halfTotal = totalWidth * 0.5f;
                    f32 halfFirst = firstWidth * 0.5f;
                    writer->StartPrint();
                    f32 origX = writer->m_OriginX;
                    f32 curX = halfFirst + (origX - halfTotal);
                    writer->SetCursor(curX, writer->m_OriginY);
                    writer->m_OriginX = curX;
                    for (u64 i = 0; m_Keys.size() - trailing > i; i++) {
                        KeyModel* key = m_Keys.at(i);
                        f32 w;
                        {
                            nn::font::TextWriterBase<u16> printer(*writer);
                            if (key != nullptr) {
                                w = printer.PrintImpl(key->m_Text, key->m_TextLength, 0, nullptr, nullptr);
                            } else {
                                w = printer.PrintImpl(&space, 1, 0, nullptr, nullptr);
                            }
                            writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
                        }
                        curX += w;
                        writer->SetCursorX(curX);
                        writer->m_OriginX = curX;
                    }
                    writer->SetCursorX(origX);
                    writer->m_OriginX = origX;
                    writer->EndPrint();
                }
                RefreshLayer(m_Cursor);
                gfx::lct::Locator* locator = m_KeyboardLayer.findLocator("Cursor_Input");
                if (!locator->m_IsEnabled) {
                    locator->m_IsEnabled = true;
                }
                locator->m_IsVisible = false;
                m_State = 5;
                break;
            }
            PlayKeyAnim(m_CursorKey, "Unit_Keyboard_Push", 0);
            if (m_InputPos >= 7) {
                m_DecisionDir = KBD_DIR_LEFT | KBD_DIR_RIGHT | KBD_DIR_UP | KBD_DIR_DOWN;
                moved = true;
                m_KeyboardLayer.playPartAnim("Lct_Btn_Decision", "Btn_Common_Keyboard_Select", 0, true, false,
                                             false);
                m_CursorKey->m_Layer.queueAnim("Unit_Keyboard_Default", 0);
            }
            if (m_CursorKey->m_TextLength >= 1) {
                std::string node = "Txt_InputWord_" + std::to_string(m_InputPos + 1);
                if (UI* ui = FindUI(m_KeyboardLayer, node.c_str())) {
                    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
                    writer->StartPrint();
                    writer->resetCursor();
                    nn::font::TextWriterBase<u16> printer(*writer);
                    printer.PrintImpl(m_CursorKey->m_Text, m_CursorKey->m_TextLength, 0, nullptr, nullptr);
                    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
                    writer->EndPrint();
                }
                m_Keys.at(m_InputPos) = m_CursorKey;
                m_InputPos = m_InputPos >= 7 ? 7 : m_InputPos + 1;
                PlaySe("SE_SYS_Keyboard_Select");
            }
        } else if (trigger & hid::PAD_B) {
            std::string node = "Txt_InputWord_" + std::to_string(prevInputPos + 1);
            if (UI* ui = FindUI(m_KeyboardLayer, node.c_str())) {
                msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
                writer->StartPrint();
                writer->EndPrint();
            }
            if (m_Keys.at(m_InputPos) != nullptr) {
                m_Keys.at(m_InputPos) = nullptr;
                PlaySe("SE_SYS_Keyboard_Delete");
            } else {
                PlaySe(m_InputPos < 1 ? "SE_SYS_Keyboard_Back_Cancel" : "SE_SYS_Keyboard_Back");
            }
            m_InputPos = m_InputPos > 0 ? m_InputPos - 1 : 0;
        } else if (trigger & hid::PAD_L) {
            s32 nextPos = prevInputPos > 0 ? prevInputPos - 1 : 0;
            m_InputPos = nextPos;
            PlaySe(nextPos == prevInputPos ? "SE_SYS_Keyboard_Back_Cancel" : "SE_SYS_Keyboard_Back");
        } else if (trigger & hid::PAD_R) {
            s32 nextPos = prevInputPos >= 7 ? 7 : prevInputPos + 1;
            m_InputPos = nextPos;
            PlaySe(nextPos == prevInputPos ? "SE_SYS_Keyboard_Back_Cancel" : "SE_SYS_Keyboard_Back");
        }
        if (moved) {
            math::Vec3 pos = LocatorPos(m_CursorKey->m_Layer.findLocator("Lct_C_"));
            if (m_DecisionDir != 0) {
                const nn::util::Vector3f& dec = m_KeyboardLayer.getLocatorPos("Lct_Btn_Decision", "Lct_C_");
                pos = math::Vec3(dec.GetX(), dec.GetY(), dec.GetZ());
            }
            if (m_Cursor.m_Model != nullptr) {
                m_Cursor.m_Model->m_Translate = pos._v;
            }
        }
        if (prevInputPos != m_InputPos) {
            f32 x1 = LocatorPos(m_KeyboardLayer.findLocator("Txt_InputWord_1")).GetX();
            f32 x2 = LocatorPos(m_KeyboardLayer.findLocator("Txt_InputWord_2")).GetX();
            f32 cursorX = (x2 - x1) * static_cast<f32>(m_InputPos);
            m_KeyboardLayer.findLocator("Cursor_Input")->m_Translate->setX(cursorX);
        }
        break;
    }
    case 5: {
        if (IsAnimPlaying(m_KeyboardLayer, 1)) {
            break;
        }
        u32 trigger = hid::g_Manager->m_PadTrigger;
        if (trigger & hid::PAD_A) {
            PlayEndSe();
            m_State++;
            break;
        }
        if (trigger & hid::PAD_B) {
            m_KeyboardLayer.playAnim("Wdw_Keyboard_Screen_Out", 1, false, false, false);
            PlaySe("SE_SYS_Keyboard_Cancel");
            m_KeyboardLayer.removeAnime(2);
            m_Cursor.show();
            gfx::lct::Locator* locator = m_KeyboardLayer.findLocator("Cursor_Input");
            if (!locator->m_IsVisible) {
                if (!locator->m_IsEnabled) {
                    locator->m_IsEnabled = true;
                }
                locator->m_IsVisible = true;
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

// Prints `length` units of `text` from the cursor of `writer` through a copy of its base writer
// (KeyModel's lambda; declared in key_model.cpp).
void PrintKeyLabel(msg::TextWriter* writer, const u16* text, s32 length) {
    nn::font::TextWriterBase<u16> printer(*writer);
    printer.PrintImpl(text, length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
}

}  // namespace hud
}  // namespace ui
