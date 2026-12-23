#pragma once

// The handle lookup of util::Handle<T>::get() with the handle's own serial number read between the slot's
// object test and the slot's serial. util::Handle<T>::get() reads the slot's serial first.

#include "types.h"
#include "util/handle.h"

namespace wld {

/** The handle's object, or null when it is gone; the handle's serial is read before the slot. */
template <class H>
auto GetSerialFirst(const H& handle) -> decltype(handle.get()) {
    if (handle.m_Index == util::HANDLE_INDEX_NONE) {
        return nullptr;
    }
    util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
    u64 serial = handle.m_Serial;
    if (slot.object != nullptr && slot.serial == serial) {
        return static_cast<decltype(handle.get())>(slot.object);
    }
    return nullptr;
}

}  // namespace wld
