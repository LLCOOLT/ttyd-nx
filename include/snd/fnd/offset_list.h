#pragma once

// snd::fnd::OffsetList<T>: an intrusive doubly linked list of T objects whose links (a Node) sit
// at m_Offset bytes into each object. The mixer slots keep their voices in such lists. The name is
// descriptive (docs/NAME_PROVENANCE.md); every use is inline.

#include "types.h"

namespace snd {
namespace fnd {

template <typename T>
class OffsetList {
public:
    /** The links inside a listed object. */
    struct Node {
        T* prev;
        T* next;
    };

    Node& GetNode(T* obj) const { return *reinterpret_cast<Node*>(reinterpret_cast<uintptr_t>(obj) + m_Offset); }

    T* Front() const { return *m_pHead; }
    T* Back() const { return *m_pTail; }

    /** Appends `obj`. */
    void PushBack(T* obj) {
        GetNode(obj).prev = nullptr;
        GetNode(obj).next = nullptr;
        T** end;
        if (Back() == nullptr) {
            m_Tail = obj;
            end = &m_Head;
        } else {
            end = &m_Tail;
            GetNode(m_Tail).next = obj;
            GetNode(obj).prev = Back();
        }
        *end = obj;
    }

    /** Unlinks `obj`. */
    void Erase(T* obj) {
        Node* node = &GetNode(obj);
        if (node->prev == nullptr) {
            m_Head = node->next;
        } else {
            GetNode(node->prev).next = node->next;
            node = &GetNode(obj);
        }
        if (node->next == nullptr) {
            m_Tail = node->prev;
        } else {
            GetNode(node->next).prev = node->prev;
            node = &GetNode(obj);
        }
        node->prev = nullptr;
        GetNode(obj).next = nullptr;
    }

    T* m_Head;
    T* m_Tail;
    // The offset of the Node in a T.
    s64 m_Offset;
    // Point at m_Head and m_Tail.
    T** m_pHead;
    T** m_pTail;
};

}  // namespace fnd
}  // namespace snd
