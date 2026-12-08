#pragma once

// The state machines of the field's characters (RTTI wld::base::State<T> and
// wld::base::StateManager<T, Id>, with T the owner: wld::fld::player::Player, wld::fld::npc::Npc).

#include <cstring>
#include <memory>
#include <vector>

#include "types.h"

namespace wld {
namespace base {

// One state of the owner's machine. The manager calls enter when it changes to the state, update
// and postCollision every frame (before and after the owner's collision), and exit when it
// leaves it.
template <class T>
class State {
public:
    State() {}
    State(const char* name, s32 id) {
        for (u32 i = 0; i < sizeof(m_Name); i++) {
            m_Name[i] = 0;
        }
        std::strcpy(m_Name, name);
        m_Id = id;
        m_Locked = false;
    }
    virtual ~State() {}
    virtual void enter(T* owner) {}          // slot 2
    virtual void update(T* owner) {}         // slot 3
    virtual void postCollision(T* owner) {}  // slot 4
    virtual void exit(T* owner) {}           // slot 5

    char m_Name[0x40];  // 0x08: "Idle", "Init", ...
    s32 m_Id;           // 0x48: the Id the manager knows the state by
    bool m_Locked;      // 0x4c: no change away from the state while set
};

template <class T, class Id>
class StateManager {
public:
    StateManager() {}
    // A machine of `num` empty state slots.
    StateManager(T* owner, u32 num)
        : m_States(num), m_Owner(owner), m_Current(nullptr), m_Prev(nullptr), m_Changed(false),
          m_Request(-1) {
        for (u32 i = 0; i < num; i++) {
            m_States[i] = nullptr;
        }
    }
    virtual ~StateManager();

    // Leaves the current state for the state `id` (none while the current one is locked or is
    // already `id`).
    // FAKE: always_inline (docs/FAKES.md): main inlines change(Id) at all call sites
    // (e.g. Mobj::directReaction, Stay::update) and has no out-of-line 1-arg instantiation.
    __attribute__((always_inline)) inline void change(Id id) {
        m_Request = -1;
        State<T>* current = m_Current;
        if (current != nullptr) {
            if (current->m_Locked || current->m_Id == id) {
                return;
            }
            m_Request = id;
            current->exit(m_Owner);
            m_Prev = m_Current;
        }
        m_Current = m_States[id].get();
        m_Current->enter(m_Owner);
        m_Changed = true;
    }

    // The same, returning whether it changed; with `force` also away from a locked state or to
    // the current one again. Out of line in the player's states (Player's instance 0x7100516a30).
    bool change(Id id, bool force) {
        m_Request = -1;
        State<T>* current = m_Current;
        if (current != nullptr) {
            if ((current->m_Locked && !force) || (current->m_Id == id && !force)) {
                return false;
            }
            m_Request = id;
            current->exit(m_Owner);
            m_Prev = m_Current;
        }
        m_Current = m_States[id].get();
        m_Current->enter(m_Owner);
        m_Changed = true;
        return true;
    }

    // Runs the current state's update.
    void update() {
        m_Changed = false;
        if (m_Current != nullptr) {
            m_Current->update(m_Owner);
        }
    }

    // Runs the current state's postCollision.
    void postCollision() {
        m_Changed = false;
        if (m_Current != nullptr) {
            m_Current->postCollision(m_Owner);
        }
    }

    std::vector<std::unique_ptr<State<T>>> m_States;  // 0x08: by Id
    T* m_Owner;            // 0x20
    State<T>* m_Current;   // 0x28
    State<T>* m_Prev;      // 0x30
    bool m_Changed;        // 0x38: set by a change
    s32 m_Request;         // 0x3c: the Id being changed to, -1 when none
};

// Deletes the states, then frees their table.
template <class T, class Id>
StateManager<T, Id>::~StateManager() {
    for (u32 i = 0; i < m_States.capacity(); i++) {
        m_States[i].reset();
    }
}

}  // namespace base
}  // namespace wld
