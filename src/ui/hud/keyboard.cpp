// ui::hud::Keyboard, the on-screen keyboard (unit ui/hud/keyboard, 0x71009ab980).

#include "ui/hud/items.h"

#include "gfx/lct/locator.h"
#include "math/vector.h"
#include "ui/ui.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace ui {
namespace hud {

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

}  // namespace hud
}  // namespace ui
