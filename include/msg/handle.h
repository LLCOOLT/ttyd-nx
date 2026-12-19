#pragma once

// Handles to messages. RTTI: msg::HandlePtr derives from util::HandlePtr, the base of every object
// that util::Handle<T> can refer to; msg::Handle<T> derives from util::Handle<T>.

#include "fake.h"
#include "util/handle.h"

namespace msg {

// The handle table of messages.
const u32 HANDLE_TYPE_MESSAGE = 3;

class HandlePtr : public util::HandlePtr {
public:
    HandlePtr() : util::HandlePtr(HANDLE_TYPE_MESSAGE) {}
};

// A handle to a message window (RTTI msg::Handle<msg::Message>, msg::Handle<msg::SelectMessage>;
// script type msg::MessageHandle).
template <class T>
class Handle : public util::Handle<T> {
public:
    Handle() = default;
    Handle(const Handle& other) = default;
    // A handle to `object` (through its private msg::HandlePtr base; T makes Handle a friend).
    // FAKE: the lookup runs in util::Handle<T>'s constructor (setLink, inlined at link time); see docs/FAKES.md.
    explicit Handle(T* object) : util::Handle<T>(static_cast<msg::HandlePtr*>(object), typename util::Handle<T>::PtrTag()) {}
    // Names `object` in a handle already constructed (empty).
    // FAKE: the same lookup as Handle(T*), after the whole handle is built (setLink inlined at link
    // time); see docs/FAKES.md.
    void link(T* object) { this->setLink(static_cast<msg::HandlePtr*>(object)); }

    // The script's MessageHandle::opAssign (0x7100610fcc, member-wise; defaulted in
    // src/script/msg.cpp, which instantiates it).
    // FAKE: hidden visibility, so that the registration takes its address with adrp/add.
    __attribute__((visibility("hidden"))) Handle& operator=(const Handle& other);

    // The message, or null when it is gone.
    T* get() const { return static_cast<T*>(static_cast<msg::HandlePtr*>(util::HandleBase::get())); }

    // operator-> again, for script::WaitMessage's read of the choice (0x7100617f10).
    // FAKE: the slot's object is read as a 64-bit word (docs/FAKES.md), so GVN does not carry the
    // object from the earlier operator-> into the merge of WaitMessage's two end tests; main reads
    // it again there from the slot, with the serial number and the handle's serial carried over.
    T* getSetWord() const {
        u32 index = this->m_Index;
        util::HandleSlot& slot = util::g_HandleSlots[this->m_Type][index];
#if MATCHING
        u64 object = *reinterpret_cast<const u64*>(&slot.object);
        return slot.serial == this->m_Serial ? reinterpret_cast<T*>(object) : nullptr;
#else
        T* object = static_cast<T*>(static_cast<msg::HandlePtr*>(slot.object));
        return slot.serial == this->m_Serial ? object : nullptr;
#endif
    }

    // The same without the tests of an empty handle, for a handle known to be set.
    T* operator->() const {
        u32 index = this->m_Index;
        util::HandleSlot& slot = util::g_HandleSlots[this->m_Type][index];
        T* object = static_cast<T*>(static_cast<msg::HandlePtr*>(slot.object));
        return slot.serial == this->m_Serial ? object : nullptr;
    }
};

class Message;

}  // namespace msg
