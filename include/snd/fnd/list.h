#pragma once

// snd::fnd::List<T>: the sound library's intrusive list. Each T holds a ListNode<T> at a fixed
// offset, which the list keeps (m_Offset); the manager keeps its slots, listeners, actors, voices
// and signals in such lists, and the file manager its files. The list also keeps pointers to its
// own head and tail, through which it reads them. the layout is from
// snd::Manager's and snd::FileManager's code.

#include <stddef.h>

#include "types.h"

namespace snd {
namespace fnd {

template <typename T>
struct ListNode {
    T* prev;
    T* next;
};

template <typename T>
class List {
public:
    explicit List(size_t offset) : m_Head(nullptr), m_Tail(nullptr), m_HeadRef(&m_Head), m_TailRef(&m_Tail) {
        m_Offset = offset;
    }
    /**
     * The default node offset is 0x8a0, where every list of snd::Manager (the fx list array
     * included) threads its objects; FileManager sets its own afterwards.
     */
    List() : List(0x8a0) {}

    ListNode<T>* GetNode(T* item) const {
        return reinterpret_cast<ListNode<T>*>(m_Offset + reinterpret_cast<uintptr_t>(item));
    }

    T* Front() const { return *m_HeadRef; }
    T* Back() const { return *m_TailRef; }
    bool IsEmpty() const { return *m_TailRef == nullptr; }

    /** Appends `item`. */
    void PushBack(T* item) {
        GetNode(item)->prev = nullptr;
        GetNode(item)->next = nullptr;
        if (*m_TailRef == nullptr) {
            m_Tail = item;
            m_Head = item;
        } else {
            GetNode(m_Tail)->next = item;
            GetNode(item)->prev = *m_TailRef;
            m_Tail = item;
        }
    }

    /** Unlinks `item`. */
    void Erase(T* item) {
        ListNode<T>* node = GetNode(item);
        if (node->prev == nullptr) {
            m_Head = node->next;
        } else {
            GetNode(node->prev)->next = node->next;
        }
        node = GetNode(item);
        if (node->next == nullptr) {
            m_Tail = node->prev;
        } else {
            GetNode(node->next)->prev = node->prev;
        }
        GetNode(item)->prev = nullptr;
        GetNode(item)->next = nullptr;
    }

    /** Whether `item` is in the list. */
    bool Contains(T* item) const {
        for (T* it = Front(); it != nullptr; it = GetNode(it)->next) {
            if (it == item) {
                return true;
            }
        }
        return false;
    }

    T* m_Head;
    T* m_Tail;
    size_t m_Offset;
    T** m_HeadRef;
    T** m_TailRef;
};

}  // namespace fnd
}  // namespace snd
