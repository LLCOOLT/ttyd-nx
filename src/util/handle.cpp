#include "util/handle.h"

namespace util {

HandleBase::~HandleBase() {}

HandlePtr::HandlePtr(u32 type) : m_Type(type), m_Index(HANDLE_INDEX_NONE) {
    u32 start = g_HandleNext[type];
    HandleSlot* slots = g_HandleSlots[type];
    HandleSlot* found = nullptr;
    u32 index = start;
    for (HandleSlot* slot = slots + start; index < g_HandleCapacity[type]; index++, slot++) {
        if (slot->serial == 0) {
            found = slot;
            break;
        }
    }
    if (found == nullptr) {
        index = 0;
        for (HandleSlot* slot = slots; index < start; index++, slot++) {
            if (slot->serial == 0) {
                found = slot;
                break;
            }
        }
    }
    if (found != nullptr) {
        found->serial = ++g_HandleSerials[type];
        found->object = this;
        m_Index = index;
        g_HandleNext[type] = index;
    }
    g_HandleCounts[type]++;
}

HandlePtr::~HandlePtr() {
    u32 type = m_Type;
    if (m_Index != HANDLE_INDEX_NONE) {
        HandleSlot& slot = g_HandleSlots[type][m_Index];
        if (slot.serial != 0 && slot.object == this) {
            slot.serial = 0;
            slot.object = nullptr;
            m_Type = HANDLE_TYPE_NONE;
            m_Index = HANDLE_INDEX_NONE;
        }
    }
    g_HandleCounts[type]--;
}

}  // namespace util
