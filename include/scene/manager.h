#pragma once

// scene::Manager (RTTI name; derived from sys::proc::Proc, destructors 0x7100313d00,
// 0x7100313da4): runs the top-level scenes. Only the parameters the scenes read are mapped; the
// names are invented (NAME_PROVENANCE.md).

#include <memory>

#include "sys/proc/proc.h"
#include "types.h"

namespace scene {

// The parameters a scene is started with: named texts in records of 0xc0 bytes (the name first).
// The manager empties them whenever it changes scenes.
class Params {
public:
    static const s32 RECORD_COUNT = 32;

    Params() {
        for (s32 i = 0; i < RECORD_COUNT; i++) {
            m_Records[i].name[0] = '\0';
        }
    }

    struct Record {
        char name[0x40];
        char value[0x80];
    };

    // The text named `name`, or "" (0x71003146dc).
    const char* get(const char* name);
    // Sets the text named `name` (or the first empty record) from a printf format; with no record
    // free, nothing happens (0x7100314114).
    void set(const char* name, const char* format, ...);

    Record m_Records[RECORD_COUNT];
};

struct SceneEntry;
class Scene;

class Manager : public sys::proc::Proc {
public:
    // Defined in manager.cpp (inlined in StartGame at the link): an inline one would make ~Manager reach
    // its vtable through the GOT.
    Manager();
    // Frees the parameters (0x7100313d00).
    ~Manager() override;

    // Replaces the scene when one asked (m_ChangeRequest, m_HasNextEntry) and keeps the tick
    // count below a second (0x7100313e64).
    bool exec() override;

    // The registered scene called `name` (`length` characters; all of it when 0), or the entry
    // kept for "<restart>" (0x70) or "<prev>" (0x78); null if none (0x710031404c).
    const SceneEntry* findEntry(const char* name, size_t length);

    // The registered scenes, null-terminated (g_SceneEntries).
    const SceneEntry* const* m_Entries;  // 0x58
    // A scene asks to be replaced: the debug menu label (s_Menu) of the scene to go to, and
    // the request.
    bool m_ChangeRequest;  // 0x60
    // A scene picked the next one itself: the flag and the scene's entry.
    bool m_HasNextEntry;  // 0x61
    u8 pad_62[0x68 - 0x62];
    const SceneEntry* m_NextEntry;  // 0x68
    // The entry of the scene running now and of the one before it.
    const SceneEntry* m_CurrentEntry;  // 0x70
    const SceneEntry* m_PrevEntry;     // 0x78
    // The scene running now.
    Scene* m_Scene;  // 0x80
    const char* m_NextLabel;  // 0x88
    // Cleared with m_NextLabel at each change of scene; its setter is not mapped.
    bool m_LabelSet;  // 0x90
    // System ticks, kept below one second.
    s64 m_Tick;  // 0x98
    std::unique_ptr<Params> m_Params;  // 0xa0
};
static_assert(sizeof(Manager) == 0xa8, "Manager layout");
static_assert(offsetof(Manager, m_Entries) == 0x58, "Manager layout");
static_assert(offsetof(Manager, m_PrevEntry) == 0x78, "Manager layout");
static_assert(offsetof(Manager, m_Params) == 0xa0, "Manager layout");

// The scene manager (reached through the GOT slot 0x7100f0cec0; wld::GetSeq reads it).
extern Manager* g_Manager;

}  // namespace scene
