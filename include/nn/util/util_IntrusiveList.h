#pragma once

// nn::util::IntrusiveList from the NintendoSDK, header-only. A list is a ring of nodes through its
// own root node; an unlinked node points at itself. The RTTI of fs::File names its base
// nn::util::IntrusiveListBaseNode<fs::File, fs::File>, derived from nn::util::IntrusiveListNode.

#include <stddef.h>

namespace nn {
namespace util {

class IntrusiveListNode {
public:
    IntrusiveListNode() {
        m_Prev = this;
        m_Next = this;
    }

    bool IsLinked() const { return m_Next != this; }
    IntrusiveListNode* GetPrev() const { return m_Prev; }
    IntrusiveListNode* GetNext() const { return m_Next; }

    // Splices the ring that holds `node` in before this node.
    void LinkPrev(IntrusiveListNode* node) {
        IntrusiveListNode* last = node->m_Prev;
        node->m_Prev = m_Prev;
        last->m_Next = this;
        m_Prev->m_Next = node;
        m_Prev = last;
    }

    // Splices the ring that holds `node` in after this node.
    void LinkNext(IntrusiveListNode* node) {
        IntrusiveListNode* last = node->m_Prev;
        node->m_Prev = this;
        last->m_Next = m_Next;
        m_Next->m_Prev = last;
        m_Next = node;
    }

    // Takes this node out of its ring and leaves it linked to itself.
    void Unlink() { Unlink(m_Next); }

    // Takes the nodes from this one up to `last` (exclusive) out of the ring.
    void Unlink(IntrusiveListNode* last) {
        IntrusiveListNode* lastPrev = last->m_Prev;
        m_Prev->m_Next = last;
        last->m_Prev = m_Prev;
        lastPrev->m_Next = this;
        m_Prev = lastPrev;
    }

private:
    IntrusiveListNode* m_Prev;
    IntrusiveListNode* m_Next;
};

template <class T, class Tag = T>
class IntrusiveListBaseNode : public IntrusiveListNode {};

template <class T, class Tag = T>
class IntrusiveListBaseNodeTraits {
public:
    static IntrusiveListNode& GetNode(T& item) { return static_cast<IntrusiveListBaseNode<T, Tag>&>(item); }
    static T& GetItem(IntrusiveListNode& node) {
        return static_cast<T&>(static_cast<IntrusiveListBaseNode<T, Tag>&>(node));
    }
};

template <class T, class NodeTraits>
class IntrusiveList {
public:
    class iterator {
    public:
        iterator() : m_Node(NULL) {}
        explicit iterator(IntrusiveListNode* node) : m_Node(node) {}

        T& operator*() const { return NodeTraits::GetItem(*m_Node); }
        T* operator->() const { return &NodeTraits::GetItem(*m_Node); }
        iterator& operator++() {
            m_Node = m_Node->GetNext();
            return *this;
        }
        iterator& operator--() {
            m_Node = m_Node->GetPrev();
            return *this;
        }
        bool operator==(const iterator& other) const { return m_Node == other.m_Node; }
        bool operator!=(const iterator& other) const { return m_Node != other.m_Node; }

        IntrusiveListNode* GetNode() const { return m_Node; }

    private:
        IntrusiveListNode* m_Node;
    };

    iterator begin() { return iterator(m_Root.GetNext()); }
    iterator end() { return iterator(&m_Root); }
    bool empty() const { return !m_Root.IsLinked(); }

    T& front() { return NodeTraits::GetItem(*m_Root.GetNext()); }
    T& back() { return NodeTraits::GetItem(*m_Root.GetPrev()); }

    void push_back(T& item) { m_Root.LinkPrev(&NodeTraits::GetNode(item)); }
    void push_front(T& item) { m_Root.LinkNext(&NodeTraits::GetNode(item)); }

    iterator insert(iterator position, T& item) {
        position.GetNode()->LinkPrev(&NodeTraits::GetNode(item));
        return iterator(&NodeTraits::GetNode(item));
    }

    iterator erase(iterator position) {
        if (position == end()) {
            return end();
        }
        iterator next(position.GetNode()->GetNext());
        position.GetNode()->Unlink();
        return next;
    }

    void erase(T& item) { erase(iterator(&NodeTraits::GetNode(item))); }

private:
    IntrusiveListNode m_Root;
};

}  // namespace util
}  // namespace nn
