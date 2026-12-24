#pragma once

// snd::fnd::Crc32List: a table of names hashed with snd::fnd::CalcCrc32 (class names from RTTI),
// kept in the sound library's memory and guarded by a recursive mutex like snd::fnd::FastAlloc.

#include "nn/os/os_Mutex.h"
#include "snd/proxy.h"
#include "types.h"

namespace snd {
namespace fnd {

class Crc32List {
public:
    /** A name and its hash. */
    struct Entry {
        u32 hash;
        char name[0x80];
    };

    /** The table's storage. */
    class List {
    public:
        List() : m_Entries(nullptr), m_Count(0), m_Capacity(0) { nn::os::InitializeMutex(&m_Mutex, true, 0); }
        /** Frees the table and finalizes the mutex. */
        virtual ~List() {
            Destroy();
            nn::os::FinalizeMutex(&m_Mutex);
        }

        /** Frees the entries. */
        void Destroy() {
            if (m_Entries != nullptr) {
                snd::Free(m_Entries);
                m_Entries = nullptr;
            }
        }

        Entry* m_Entries;           // 0x08
        u32 m_Count;                // 0x10
        u32 m_Capacity;             // 0x14
        nn::os::MutexType m_Mutex;  // 0x18
    };

    Crc32List() : m_Initialized(false) {}
    virtual ~Crc32List();

    /** Sets up room for `count` names, none used (snd::Manager's constructor). */
    void Initialize(u32 count) {
        m_List.Destroy();
        m_List.m_Entries = static_cast<Entry*>(snd::Alloc(static_cast<size_t>(count) * sizeof(Entry), 0x20));
        m_List.m_Count = 0;
        m_List.m_Capacity = count;
        m_Initialized = true;
    }

    /** Frees the table, as snd::Manager's destructor does before the members go. */
    void Finalize() {
        m_List.Destroy();
        m_Initialized = false;
    }

    List m_List;          // 0x08
    bool m_Initialized;   // 0x40
};
static_assert(sizeof(Crc32List) == 0x48, "Crc32List layout");
static_assert(offsetof(Crc32List, m_Initialized) == 0x40, "Crc32List layout");
static_assert(sizeof(Crc32List::List) == 0x38, "Crc32List::List layout");
static_assert(offsetof(Crc32List::List, m_Mutex) == 0x18, "Crc32List::List layout");

}  // namespace fnd

// The flag names the sound data refers to: InitializeTriggerData and SetupSeqVoiceInfo replace the names
// in the data with their positions in it.
extern fnd::Crc32List g_FlagNames;
}  // namespace snd
