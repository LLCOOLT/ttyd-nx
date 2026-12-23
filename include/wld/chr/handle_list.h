#pragma once

// The script types HandleIterator (0x10 bytes, a value) and HandleList (reference counted) of the `npc`,
// `party`, `item` and `mobj` namespaces: a snapshot of a manager's characters and a position in it.
// wld::chr::HandleIterator derives from std::list<Chr*>::iterator (after its vtable), wld::chr::HandleList
// from std::list<Chr*>; each namespace derives its own.

#include <list>

#include "angelscript.h"
#include "types.h"
#include "wld/chr/chr.h"

namespace wld {
namespace chr {

class HandleIterator : public std::list<Chr*>::iterator {
public:
    HandleIterator() {}
    explicit HandleIterator(std::list<Chr*>::iterator it) : std::list<Chr*>::iterator(it) {}
    virtual ~HandleIterator() {}
    /** The character at the position. */
    virtual Chr* get() const { return **this; }

    bool operator==(const HandleIterator& it) const {
        std::list<Chr*>::iterator other = it;
        return static_cast<const std::list<Chr*>::iterator&>(*this) == other;
    }
    HandleIterator& operator++() {
        std::list<Chr*>::iterator::operator++();
        return *this;
    }
    /** The script's opPostInc returns the iterator itself, as opPreInc does. */
    HandleIterator& operator++(int) {
        std::list<Chr*>::iterator::operator++();
        return *this;
    }
    HandleIterator& operator--() {
        std::list<Chr*>::iterator::operator--();
        return *this;
    }
    HandleIterator& operator--(int) {
        std::list<Chr*>::iterator::operator--();
        return *this;
    }
};

class HandleList : public std::list<Chr*> {
public:
    explicit HandleList(const std::list<Chr*>& list) : std::list<Chr*>(list), m_RefCount(1) {}
    virtual ~HandleList() {}
    virtual Chr* getFront() const = 0;
    virtual Chr* getBack() const = 0;

    void addRef() { asAtomicInc(m_RefCount); }
    void release() {
        if (asAtomicDec(m_RefCount) == 0) {
            delete this;
        }
    }

    HandleIterator begin() { return HandleIterator(std::list<Chr*>::begin()); }
    HandleIterator end() { return HandleIterator(std::list<Chr*>::end()); }
    bool empty() const { return std::list<Chr*>::empty(); }
    s32 size() const { return std::list<Chr*>::size(); }

    s32 m_RefCount;  // 0x20
};
static_assert(sizeof(HandleList) == 0x28, "HandleList layout");
static_assert(offsetof(HandleList, m_RefCount) == 0x20, "HandleList layout");

}  // namespace chr
}  // namespace wld
