// ui::Manager (RTTI), the process that keeps the 2D scene's nodes (ui/ui.h).

#include <cstring>

#include "ui/ui.h"

namespace ui {

// 0x71002e8104 (complete-object destructor)
// 0x71002e8214 (deleting destructor)
Manager::~Manager() {
    for (SceneNode* node = m_First; node != nullptr; node = m_First) {
        SceneNode* next = node->m_Next;
        delete node;
        m_First = next;
    }
}

// 0x71002e833c
SceneNode* Manager::findRoot() {
    SceneNode* node = m_First;
    while (node != nullptr && strcmp(node->m_Name, "root") != 0) {
        node = node->m_Next;
    }
    return node;
}

}  // namespace ui
