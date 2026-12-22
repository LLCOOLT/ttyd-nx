#include "util/handle.h"
#include "util/handle_construct.h"

#include "fake.h"

namespace util {

HandleBase::~HandleBase() {}

// FAKE: main has HandleBase::set at 0x71002f0ae8 and keeps the intermediate Handle<T> vtable store
// before set() in wld::fld::*::GetHandle; defining setLink here defers inlining until ThinLTO
// (docs/FAKES.md).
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

// FAKE: main has it among the cases natives (0x710057b494), inline in some header, but reaches it
// through the GOT from every registration (cases, chr): defined in this file, it is outside
// every registration's unit.
bool HandleBase::isValid() const {
    return get() != nullptr;
}

// Takes a free slot of the table `type` for `object`, searching from the slot taken last and then from the start;
// `object` keeps no slot when the table is full.
static inline void RegisterHandle(HandlePtr* object, u32 type) {
    u32 start = g_HandleNext[type];
    HandleSlot* slots = g_HandleSlots[type];
    HandleSlot* slot = slots + start;
    u32 index = start;
    for (; index < g_HandleCapacity[type]; index++, slot++) {
        if (slot->serial == 0) {
            slot->serial = ++g_HandleSerials[type];
            goto found;
        }
    }
    if (object == nullptr) {
        goto done;
    }
    // FAKE: `start` lives six instructions longer, and the found slot's stores are behind a goto
    // (docs/FAKES.md): where the constructor is inlined in a loop, main's register allocation takes `start`
    // before the search's index.
    FAKE_VALUE(start);
    FAKE_VALUE(start);
    FAKE_VALUE(start);
    slot = slots;
    for (index = 0; index < start; index++, slot++) {
        if (slot->serial == 0) {
            // FAKE: a block of its own (docs/FAKES.md): main's register allocation saw one more block here.
            FAKE_NEW_BLOCK();
            slot->serial = ++g_HandleSerials[type];
            goto found;
        }
    }
    goto done;
found:
    slot->object = object;
    object->m_Index = index;
    g_HandleNext[type] = index;
done:
    g_HandleCounts[type]++;
}

HandlePtr::HandlePtr(u32 type) : m_Type(type), m_Index(HANDLE_INDEX_NONE) { RegisterHandle(this, type); }

// The constructor above for an object that is not known not to be null: Chr's constructor makes the handle parts
// of the character and of its camera target with it, before the objects themselves (docs/FAKES.md); main tests the
// target for null between the two searches. Here, because a unit that constructs a HandlePtr inline takes the
// vtable's GOT load into the destructor below.
void ConstructHandlePtr(void* storage, u32 type) {
    HandlePtr* object = new (storage) HandlePtr;
    object->m_Type = type;
    object->m_Index = HANDLE_INDEX_NONE;
    RegisterHandle(object, type);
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

// The object `handle` names, or null: HandleBase::get out of line, so that ThinLTO inlines it only at
// the link and the callers keep the lookup's null path in front of their first access (main's
// npc natives PushActionPrev, PeriodActionPrevAnim). Probably the game's handle accessor of this unit.
HandlePtr* GetHandleObject(const HandleBase& handle) {
    return handle.get();
}

}  // namespace util
