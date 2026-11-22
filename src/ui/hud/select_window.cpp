// The caption, telop, save mark, explanation, counters, key guides, status bar and select window
// of the HUD (unit ui/hud/select_window). Only their small virtual slots are decompiled so far.

#include "ui/hud/select_window.h"

#include "gfx/anim/anim_set.h"
#include "gfx/models/default_obj.h"
#include "ui/hud/items.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace ui {
namespace hud {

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
        m_Layer.m_Model->m_Visible = true;
    }
    m_Prepared = true;
    return true;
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

void KpaUI::close() { m_Destroy = true; }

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
