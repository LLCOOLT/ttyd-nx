#pragma once

// snd::fnd::LinkList<T>: an intrusive doubly linked list of T, whose links sit in each object at
// the offset given to the list. The name is invented; the shape is from the trigger manager.
// The sound library's doubly linked list of objects, threaded through a
// LinkNode<T> member of T whose byte offset the list is given when it is made. The list keeps
// pointers to its own head and tail fields and reads them through those. The managers of
// snd::evt keep their actions, events, flags and scripts in such lists.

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

    // `offset` is the offset of the LinkNode<T> in T.
    // The offset is stored after the head and tail pointers (snd::evt::Manager's constructor
    // writes it last for each of its four lists).
    explicit LinkList(size_t offset) : m_Head(nullptr), m_Tail(nullptr), m_HeadRef(&m_Head), m_TailRef(&m_Tail) {
        m_Offset = offset;
    }

    T* Front() const { return *m_HeadRef; }
    T* Back() const { return *m_TailRef; }
    // FIXME: GetFirst/GetNext are the trigger manager's names for Front and the node's next.
    T* GetFirst() const { return Front(); }
    T* GetNext(T* obj) const { return NodeOf(obj).next; }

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
    // The list only knows its node by offset, as the original does.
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
