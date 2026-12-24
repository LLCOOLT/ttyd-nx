#include "util/handle.h"
#include "util/handle_construct.h"

#include "fake.h"

namespace util {

/** Has nothing to do: a handle does not own its object. */
HandleBase::~HandleBase() {}

/** Makes the handle name `object`, or nothing when that is null or no longer owns its slot. */
// FAKE: the same as assign(), but in another file than its callers, so that their code is joined only at the last step
// of the build.
void HandleBase::setLink(HandlePtr* object) {
    m_Index = HANDLE_INDEX_NONE;
    m_Type = HANDLE_TYPE_NONE;
    m_Serial = 0;
    m_Object = nullptr;
    if (object != nullptr) {
        u32 index = object->m_Index;
        if (index != HANDLE_INDEX_NONE) {
            HandleSlot& slot = g_HandleSlots[object->m_Type][index];
            if (slot.object == object) {
                m_Index = index;
                m_Serial = slot.serial;
                m_Type = object->m_Type;
                m_Object = object;
            }
        }
    }
}

/** True while the slot still holds the object. */
// FAKE: defined here. In the original it is probably an inline function of a header, which another file uses too.
bool HandleBase::isValid() const {
    return get() != nullptr;
}

/**
 * Takes a free slot of the table `type` for `object`, searching from the slot taken last and then from the
 * start; `object` keeps no slot when the table is full.
 */
static inline void RegisterHandle(HandlePtr* object, u32 type) {
    u32 start = g_HandleNext[type];
    HandleSlot* slots = g_HandleSlots[type];
    HandleSlot* slot = slots + start;
    u32 index = start;
    for (; index < g_HandleCapacity[type]; index++, slot++) {
        if (slot->serial == 0) {
            slot->serial = ++g_HandleSerials[type];
            slot->object = object;
            object->m_Index = index;
            g_HandleNext[type] = index;
            goto done;
        }
    }
    if (object == nullptr) {
        goto done;
    }
    // FAKE: `start` passes through an empty asm, which does nothing.
    FAKE_VALUE(start);
    slot = slots;
    for (index = 0; index < start; index++, slot++) {
        FAKE_NEW_BLOCK();
        if (slot->serial == 0) {
            slot->serial = ++g_HandleSerials[type];
            slot->object = object;
            object->m_Index = index;
            g_HandleNext[type] = index;
            goto done;
        }
    }
done:
    g_HandleCounts[type]++;
}

/** Takes a slot of the table `type` for this object. */
HandlePtr::HandlePtr(u32 type) : m_Type(type), m_Index(HANDLE_INDEX_NONE) {
    RegisterHandle(this, type);
}

/**
 * The constructor above for an object that may be null: Chr's constructor makes the handle parts of the
 * character and of its camera target with it, before the objects themselves.
 */
// FAKE: a function of our own for what the original does in place.
void ConstructHandlePtr(void* storage, u32 type) {
    HandlePtr* object = new (storage) HandlePtr;
    object->m_Type = type;
    object->m_Index = HANDLE_INDEX_NONE;
    RegisterHandle(object, type);
}

/** Gives the slot back, if it is still this object's. */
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

/** The object `handle` names, or null. */
HandlePtr* GetHandleObject(const HandleBase& handle) {
    return handle.get();
}

}  // namespace util
