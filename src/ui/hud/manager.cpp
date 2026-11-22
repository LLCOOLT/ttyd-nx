// The HUD manager's unit (0x71006a1c94 onward, inside the code the unit list calls
// wld/btl/ui/ui_layer): the base of the HUD items and the HUD manager.

#include "ui/manager.h"

#include <functional>

#include "sys/proc/proc.h"
#include "ui/hud/item.h"
#include "ui/layer.h"

namespace ui {
namespace hud {

bool Item::isBusy() { return false; }

void Item::draw() {}

Item::~Item() {}

bool Item::prepare() { return true; }

Manager::Manager() {
    sys::proc::g_Manager->CreateMethodChild("hud->main", 0x20, &Manager::main, this);
}

Layer* Manager::addBind(const char* name) {
    m_Binds[name] = new Layer();
    Layer* layer = m_Binds[name];
    layer->setOnLoaded([layer]() { layer->refresh(); });
    return m_Binds[name];
}

Layer* Manager::findBind(const char* name) {
    std::map<std::string, Layer*>::iterator it = m_Binds.find(name);
    return it == m_Binds.end() ? nullptr : it->second;
}

void Manager::removeBind(const char* name) {
    if (m_Binds.find(name) == m_Binds.end()) {
        return;
    }
    m_Binds[name]->finalize();
    m_Binds.erase(name);
}

void Manager::clearBinds() {
    for (std::pair<const std::string, Layer*>& bind : m_Binds) {
        bind.second->finalize();
        delete bind.second;
    }
    m_Binds.clear();
}

}  // namespace hud
}  // namespace ui
