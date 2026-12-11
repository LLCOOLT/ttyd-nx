#pragma once

// scene::Scene (RTTI name): the base of the game's top-level scenes (scene::scenes::A_Boot,
// A_Logo, B_Title, ...). Each scene is a process (sys::proc::Proc) under the scene manager;
// the manager creates them by name from the registered scene entries.

#include "sys/proc/proc.h"
#include "types.h"

namespace wld {
namespace res {
class Manager;
// The world's resources, as kept with the other start-up objects (0x71025250a0;
// wld::res::g_Manager holds them too).
extern Manager* g_ResManager;
}  // namespace res
}  // namespace wld

namespace scene {

// The resource category a scene's own resources load into (wld::res::Manager).
const u32 RES_CATEGORY_SCENE = 5;

class Manager;
class Scene;

// A script thread a scene runs: a handle into the script manager's table of 0x2000 threads
// (index 0x2000 is no thread) and the thread object it resolved to. The layout matches
// as::util::notice::Manager's thread fields; the script area owns the real type.
struct ScriptThread {
    static const u32 NO_THREAD = 0x2000;

    ScriptThread() : serial(0), index(NO_THREAD), object(nullptr) {}

    u64 serial;
    u32 index;
    void* object;
};

class Scene : public sys::proc::Proc {
public:
    explicit Scene(Manager* manager) : m_Manager(manager), m_IsActive(true), m_Step(0) {}
    // C_Load's constructor leaves m_Step unset (it runs its own m_LoadStep).
    struct NoStep {};
    Scene(Manager* manager, NoStep) : m_Manager(manager), m_IsActive(true) {}

    // Three hooks every scene leaves empty (0x7100313a7c, 0x7100313a80, 0x7100313a84).
    virtual void Hook3() {}
    virtual void Hook4() {}
    virtual void Hook5() {}

    Manager* m_Manager;
    bool pad_60;
    bool m_IsActive;
    // The state of the scene's exec() state machine.
    s32 m_Step;
};

// A scene the manager can create by name, and the scenes its debug menu offers (label, scene
// name pairs).
struct SceneEntry {
    const char* name;
    Scene* (*create)(Manager* manager, const char* name);
    const char* const* menu;
    s32 id;
    s32 menuSize;
};

// The registered scenes, null-terminated (0x710251cac8), and how many (0x710251cac0).
// Defined in a unit not decompiled yet.
extern s32 g_SceneEntryCount;
extern const SceneEntry* g_SceneEntries[];

// Registers a scene entry from a static initialiser.
class SceneRegistrar {
public:
    explicit SceneRegistrar(const SceneEntry* entry) {
        g_SceneEntries[g_SceneEntryCount++] = entry;
        g_SceneEntries[g_SceneEntryCount] = nullptr;
    }
};

}  // namespace scene
