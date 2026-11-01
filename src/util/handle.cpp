#include "util/handle.h"

namespace util {

HandleBase::~HandleBase() {}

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
