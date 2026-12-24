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

    /** Splices the ring that holds `node` in before this node. */
    void LinkPrev(IntrusiveListNode* node) {
        IntrusiveListNode* last = node->m_Prev;
        node->m_Prev = m_Prev;
        last->m_Next = this;
        m_Prev->m_Next = node;
        m_Prev = last;
    }

    /** Splices the ring that holds `node` in after this node. */
    void LinkNext(IntrusiveListNode* node) {
        IntrusiveListNode* last = node->m_Prev;
        node->m_Prev = this;
        last->m_Next = m_Next;
        m_Next->m_Prev = last;
        m_Next = node;
    }

    /** Takes this node out of its ring and leaves it linked to itself. */
    void Unlink() { Unlink(m_Next); }

    /** Takes the nodes from this one up to `last` (exclusive) out of the ring. */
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

/** The traits of a list whose items hold their node in member `Member` (as in NintendoSDK). */
template <class T, IntrusiveListNode T::* Member>
class IntrusiveListMemberNodeTraits {
public:
    static IntrusiveListNode& GetNode(T& item) { return item.*Member; }
    static T& GetItem(IntrusiveListNode& node) {
        return *reinterpret_cast<T*>(reinterpret_cast<char*>(&node) -
                                     reinterpret_cast<size_t>(&(static_cast<T*>(nullptr)->*Member)));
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
        iterator operator++(int) {
            iterator old = *this;
            m_Node = m_Node->GetNext();
            return old;
        }
        iterator operator--(int) {
            iterator old = *this;
            m_Node = m_Node->GetPrev();
            return old;
        }
        bool operator==(const iterator& other) const { return m_Node == other.m_Node; }
        bool operator!=(const iterator& other) const { return m_Node != other.m_Node; }

        IntrusiveListNode* GetNode() const { return m_Node; }

    private:
        IntrusiveListNode* m_Node;
    };

    class const_iterator {
    public:
        const_iterator() : m_Node(NULL) {}
        explicit const_iterator(const IntrusiveListNode* node) : m_Node(node) {}

        const T& operator*() const {
            return NodeTraits::GetItem(*const_cast<IntrusiveListNode*>(m_Node));
        }
        const T* operator->() const {
            return &NodeTraits::GetItem(*const_cast<IntrusiveListNode*>(m_Node));
        }
        const_iterator& operator++() {
            m_Node = m_Node->GetNext();
            return *this;
        }
        const_iterator& operator--() {
            m_Node = m_Node->GetPrev();
            return *this;
        }
        const_iterator operator++(int) {
            const_iterator old = *this;
            m_Node = m_Node->GetNext();
            return old;
        }
        const_iterator operator--(int) {
            const_iterator old = *this;
            m_Node = m_Node->GetPrev();
            return old;
        }
        bool operator==(const const_iterator& other) const { return m_Node == other.m_Node; }
        bool operator!=(const const_iterator& other) const { return m_Node != other.m_Node; }

        const IntrusiveListNode* GetNode() const { return m_Node; }

    private:
        const IntrusiveListNode* m_Node;
    };

    iterator begin() { return iterator(m_Root.GetNext()); }
    iterator end() { return iterator(&m_Root); }
    const_iterator begin() const { return const_iterator(m_Root.GetNext()); }
    const_iterator end() const { return const_iterator(&m_Root); }
    bool empty() const { return !m_Root.IsLinked(); }

    /** The position of `item`, which must be in this list. */
    iterator iterator_to(T& item) { return iterator(&NodeTraits::GetNode(item)); }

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

    /** Counts the items (a walk of the ring). */
    int size() const {
        int count = -1;
        const IntrusiveListNode* node = &m_Root;
        do {
            node = node->GetNext();
            count++;
        } while (node != &m_Root);
        return count;
    }
    void pop_front() { erase(begin()); }
    void pop_back() { erase(iterator(m_Root.GetPrev())); }
    /** Unlinks every item, front first. */
    void clear() {
        while (!empty()) {
            pop_front();
        }
    }

private:
    IntrusiveListNode m_Root;
};

}  // namespace util
}  // namespace nn
