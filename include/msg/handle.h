#pragma once

// Handles to messages. RTTI: msg::HandlePtr derives from util::HandlePtr, the base of every object
// that util::Handle<T> can refer to; msg::Handle<T> derives from util::Handle<T>.

#include "util/handle.h"

namespace msg {

class HandlePtr : public util::HandlePtr {};

// A handle to a message window (RTTI msg::Handle<msg::Message>, msg::Handle<msg::SelectMessage>;
// script type msg::MessageHandle).
template <class T>
class Handle : public util::Handle<T> {
public:
    // The script's MessageHandle::opAssign (0x7100610fcc, member-wise).
    // FAKE: only declared, with hidden visibility, until the msg natives' file defines it (the
    // registration takes its address with adrp/add).
    __attribute__((visibility("hidden"))) Handle& operator=(const Handle& other);
};

class Message;

}  // namespace msg
