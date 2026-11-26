// ui::hud::TouRanking, the ranking window of the Glitz Pit (unit ui/hud/tou_ranking,
// 0x7100ab77dc).

#include "ui/hud/items.h"

#include "gfx/lct/locator.h"
#include "math/vector.h"
#include "ui/ui.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace ui {
namespace hud {

TouRanking::TouRanking(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("TouRanking");
    m_Window.setup("Wdw_Common", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Layer.setup("Wdw_Select_Arena", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Layer.setOnLoaded([this] {
        if (m_Layer.m_Model != nullptr) {
            m_Layer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, -2000.0f)._v;
        }
        m_Layer.setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
        m_Layer.findLocator("Lct_BG_Pos")->m_IsEnabled = true;
    });
    m_Cursor.setup("Cursor_Finger", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Cursor.setOnLoaded([this] {
        if (m_Cursor.m_Model != nullptr) {
            m_Cursor.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, -2000.0f)._v;
        }
        m_Cursor.playAnim("Cursor_Finger1_Loop", 0, false, false, false);
    });
}

TouRanking::~TouRanking() {
    for (Layer& unit : m_Units) {
        unit.finalize();
    }
    m_Cursor.finalize();
    m_Layer.finalize();
    m_Window.finalize();
    g_SceneNodes->removeNode(m_Node);
}

}  // namespace hud
}  // namespace ui
