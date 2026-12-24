#pragma once

// snd::fnd::LinkList<T>: a doubly linked list of objects that hold their own links: each T has a LinkNode<T> member,
// and the list is told its offset in T. The list reads its head and tail through pointers to its own fields. The
// managers of snd::evt keep their actions, events, flags and scripts in such lists.

#include <stddef.h>

#include "types.h"

namespace snd {
namespace fnd {

template <typename T>
struct LinkNode {
    LinkNode() : prev(nullptr), next(nullptr) {}

    T* prev;
    T* next;
};

template <typename T>
class LinkList {
public:
    // The older name of the node type.
    using Link = LinkNode<T>;

    /** An empty list. `offset` is the offset of the LinkNode<T> in T. */
    explicit LinkList(size_t offset) : m_Head(nullptr), m_Tail(nullptr), m_HeadRef(&m_Head), m_TailRef(&m_Tail) {
        m_Offset = offset;
    }

    T* Front() const { return *m_HeadRef; }
    T* Back() const { return *m_TailRef; }
    T* GetNext(T* obj) const { return NodeOf(obj).next; }

    /** Adds `obj` at the end. */
    void PushBack(T* obj) {
        NodeOf(obj).prev = nullptr;
        NodeOf(obj).next = nullptr;
        if (*m_TailRef == nullptr) {
            m_Tail = obj;
            m_Head = obj;
        } else {
            NodeOf(m_Tail).next = obj;
            NodeOf(obj).prev = *m_TailRef;
            m_Tail = obj;
        }
    }

    /** Takes `obj` out of the list. */
    void Erase(T* obj) {
        if (NodeOf(obj).prev == nullptr) {
            m_Head = NodeOf(obj).next;
        } else {
            NodeOf(NodeOf(obj).prev).next = NodeOf(obj).next;
        }
        if (NodeOf(obj).next != nullptr) {
            NodeOf(NodeOf(obj).next).prev = NodeOf(obj).prev;
        } else {
            m_Tail = NodeOf(obj).prev;
        }
        NodeOf(obj).prev = nullptr;
        NodeOf(obj).next = nullptr;
    }

private:
    /** The list only knows its node by offset. */
    LinkNode<T>& NodeOf(T* obj) const {
        return *reinterpret_cast<LinkNode<T>*>(m_Offset + reinterpret_cast<uintptr_t>(obj));
    }

    T* m_Head;
    T* m_Tail;
    size_t m_Offset;
    T** m_HeadRef;
    T** m_TailRef;
};

}  // namespace fnd
}  // namespace snd
