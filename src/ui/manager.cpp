// ui::Manager (RTTI), the process that keeps the 2D scene's nodes. Declared as ui::SceneNodes
// in ui/ui.h while the name ui::Manager is taken by the alias of ui::hud::Manager.

#include <cstring>

#include "ui/ui.h"

namespace ui {

// 0x71002e8104 (complete-object destructor)
// 0x71002e8214 (deleting destructor)
SceneNodes::~SceneNodes() {
    for (SceneNode* node = m_First; node != nullptr; node = m_First) {
        SceneNode* next = node->m_Next;
        delete node;
        m_First = next;
    }
}

// 0x71002e833c
SceneNode* SceneNodes::findRoot() {
    SceneNode* node = m_First;
    while (node != nullptr && strcmp(node->m_Name, "root") != 0) {
        node = node->m_Next;
    }
    return node;
}

// 0x71002e8380
bool SceneNodes::exec() { return true; }

}  // namespace ui
