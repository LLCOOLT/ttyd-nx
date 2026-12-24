#pragma once

// The game's sequences: one step of a state machine that owns no character (RTTI wld::base::Seq,
// and wld::base::SeqManager<Id> with Id the enum of the machine's states, e.g. wld::fld::StateId).

#include <cstring>
#include <vector>

#include "types.h"

namespace wld {
namespace base {

/**
 * One state of a sequence manager. The manager calls enter when it changes to the state and exit when it leaves it;
 * the owner calls update every frame. m_Step is a state's own progress, reset to 0 by every change.
 */
class Seq {
public:
    /** The state `name` with the id `id`. */
    Seq(const char* name, s32 id) {
        std::strcpy(m_Name, name);
        // FAKE: the step is set before the id, which gives the copy of a short name its order.
        m_Step = 0;
        m_Id = id;
        m_Locked = false;
    }
    virtual ~Seq() {}
    virtual void enter() {}   // slot 2
    virtual void update() = 0;  // slot 3
    virtual void exit() {}    // slot 4

    char m_Name[0x40];  // 0x08: "Idle", "FieldMain", ...
    s32 m_Id;           // 0x48: the id the manager knows the state by
    s32 m_Step;         // 0x4c
    bool m_Locked;      // 0x50
};
static_assert(sizeof(Seq) == 0x58, "Seq layout");
static_assert(offsetof(Seq, m_Locked) == 0x50, "Seq layout");

/** A machine of sequence states; `Id` is the enum of their ids. */
template <class Id>
class SeqManager {
public:
    /** A machine of `num` empty state slots. */
    explicit SeqManager(u32 num) : m_Seqs(num), m_Current(nullptr), m_Changed(false) {
        for (u32 i = 0; i < num; i++) {
            m_Seqs[i] = nullptr;
        }
    }
    virtual ~SeqManager();

    /** Leaves the current state for the state `id`; nothing happens when it is the current one already. */
    void change(Id id) {
        Seq* current = m_Current;
        if (current != nullptr) {
            if (current->m_Id == id) {
                return;
            }
            current->exit();
        }
        m_Current = m_Seqs[id];
        m_Current->m_Step = 0;
        m_Current->enter();
        m_Changed = true;
    }

    std::vector<Seq*> m_Seqs;  // 0x08: by id, owned
    Seq* m_Current;            // 0x20
    bool m_Changed;            // 0x28: set by a change
};

/** Deletes the states, then frees their table. */
template <class Id>
SeqManager<Id>::~SeqManager() {
    for (u32 i = 0; i < m_Seqs.capacity(); i++) {
        Seq*& seq = m_Seqs[i];
        if (seq != nullptr) {
            delete seq;
            seq = nullptr;
        }
    }
}

}  // namespace base
}  // namespace wld
