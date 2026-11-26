// ui::hud::PartySelect, the window that changes the partner (unit ui/hud/party_select,
// 0x71009afb04).

#include "ui/hud/items.h"

#include "gfx/lct/locator.h"
#include "ui/ui.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace ui {
namespace hud {

PartySelect::PartySelect(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("PartySelect");
    m_Layer.setup("Info_PartyChange", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Layer.setOnLoaded([this] {
        m_Layer.playAnim("Info_PartyChange_In", 0, false, false, false);
        m_Layer.hide();
        m_Layer.findLocator("Lct_Top");
        m_Layer.findLocator("Lct_Bottom");
        m_Layer.findLocator("Lct_Left");
        m_Layer.findLocator("Lct_Right");
        m_Layer.findLocator("Lct_KURS")->m_IsEnabled = true;
        m_Layer.findLocator("Lct_NOKT")->m_IsEnabled = true;
        m_Layer.findLocator("Lct_BOMB")->m_IsEnabled = true;
        m_Layer.findLocator("Lct_YOSB")->m_IsEnabled = true;
        m_Layer.findLocator("Lct_CLDA")->m_IsEnabled = true;
        m_Layer.findLocator("Lct_VVA")->m_IsEnabled = true;
        m_Layer.findLocator("Lct_TYUR")->m_IsEnabled = true;
    });
    m_Fade.setup("Fade", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_Fade.setOnLoaded([this] { m_Fade.hide(); });
}

}  // namespace hud
}  // namespace ui
