#include "snd/handle_ptr.h"

#include <string.h>

namespace snd {

fnd::Mutex g_HandleMutex;
HandleEntry g_HandleTable[HandlePtr::INVALID_INDEX];
u64 g_HandleSerial;

/** Empties the handle table. */
void ClearHandles() {
    g_HandleMutex.Lock();
    memset(g_HandleTable, 0, sizeof(g_HandleTable));
    g_HandleSerial = 0;
    g_HandleMutex.Unlock();
}

/** Whether the object still exists; forgets it if not. */
bool Handle::isValid() const {
    if (m_Index == HandlePtr::INVALID_INDEX) {
        return false;
    }
    g_HandleMutex.Lock();
    HandleEntry& entry = g_HandleTable[m_Index];
    if (entry.ptr == nullptr) {
        g_HandleMutex.Unlock();
        m_Index = HandlePtr::INVALID_INDEX;
        return false;
    }
    u64 entrySerial = entry.serial;
    u64 serial = m_Serial;
    g_HandleMutex.Unlock();
    if (entrySerial != serial) {
        m_Index = HandlePtr::INVALID_INDEX;
        return false;
    }
    return true;
}

/** Points the handle at `ptr`. */
void Handle::Set(const HandlePtr* ptr) {
    u32 index = ptr->GetIndex();
    if (index == HandlePtr::INVALID_INDEX) {
        return;
    }
    g_HandleMutex.Lock();
    if (g_HandleTable[index].ptr == ptr) {
        m_Index = index;
        m_Serial = g_HandleTable[index].serial;
    }
    g_HandleMutex.Unlock();
}

/** The object, or null if it is gone. */
HandlePtr* Handle::GetPtr() {
    if (m_Index == HandlePtr::INVALID_INDEX) {
        return nullptr;
    }
    g_HandleMutex.Lock();
    HandleEntry& entry = g_HandleTable[m_Index];
    HandlePtr* ptr = entry.ptr;
    if (ptr == nullptr || entry.serial != m_Serial) {
        ptr = nullptr;
        m_Index = HandlePtr::INVALID_INDEX;
    }
    g_HandleMutex.Unlock();
    return ptr;
}

/** Takes a free table entry. */
void HandlePtr::Register() {
    g_HandleMutex.Lock();
    HandleEntry* entry = g_HandleTable;
    for (u32 i = 0; i < INVALID_INDEX; i++, entry++) {
        if (entry->serial == 0) {
            g_HandleSerial++;
            entry->serial = g_HandleSerial;
            entry->ptr = this;
            m_Index = i;
            break;
        }
    }
    g_HandleMutex.Unlock();
}

/** Releases the entry. */
void HandlePtr::Unregister() {
    u32 index = m_Index;
    if (index == INVALID_INDEX) {
        return;
    }
    g_HandleMutex.Lock();
    HandleEntry& entry = g_HandleTable[index];
    if (entry.serial != 0 && entry.ptr == this) {
        entry.serial = 0;
        entry.ptr = nullptr;
    }
    g_HandleMutex.Unlock();
}

}  // namespace snd
