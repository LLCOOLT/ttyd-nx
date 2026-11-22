// The 2D scene's node list (RTTI ui::Manager, 0x7102520578; its code is around 0x71002e8104 and
// not decompiled yet). These two members exist only inlined into their callers.

#include "ui/ui.h"

namespace ui {

SceneNode* SceneNodes::addNode(const char* name, u8 priority) {
    SceneNode* node = new SceneNode;
    node->m_Priority = priority;
    strcpy(node->m_Name, name);
    node->m_UIs = nullptr;
    SceneNode* prev = nullptr;
    SceneNode* cur = m_First;
    while (cur != nullptr && node->m_Priority < cur->m_Priority) {
        prev = cur;
        cur = cur->m_Next;
    }
    if (cur == m_First) {
        m_First = node;
    } else {
        prev->m_Next = node;
    }
    node->m_Next = cur;
    return node;
}

void SceneNodes::removeNode(SceneNode* node) {
    SceneNode* prev = nullptr;
    for (SceneNode* cur = m_First; cur != node && cur != nullptr; cur = cur->m_Next) {
        prev = cur;
    }
    if (prev == nullptr) {
        m_First = node->m_Next;
    } else {
        prev->m_Next = node->m_Next;
    }
    delete node;
}

}  // namespace ui
