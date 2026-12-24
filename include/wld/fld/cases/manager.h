#pragma once

// The field's event cases (RTTI wld::fld::cases::Manager): what runs when the player touches,
// enters or leaves something.

#include <string.h>

#include "collision/fast_alloc.h"
#include "types.h"
#include "util/handle.h"
#include "wld/fld/cases/obj.h"

namespace wld {
namespace fld {
namespace player {
class Player;
}  // namespace player
namespace cases {

/** The cases of the map: what may happen, what it waits for and the script function it then runs. */
class Manager {
public:
    static const u32 OBJ_NUM = 256;

    Manager();
    virtual ~Manager();

    /**
     * Sets a case up from `data` and returns it; when the same case (name, argument and function) exists
     * already, it only gains the type of `data`.
     */
    ObjHandle entry(EntryData& data);
    /**
     * Disables the cases called `name` that run `func`, or all of them when `func` is null; `arg` picks the cases with
     * a script argument, null the others.
     */
    void cancel(const char* name, const void* arg, const char* func);
    /** Enables them again. */
    void uncancel(const char* name, const void* arg, const char* func);

    /** The enabled case called `name` that runs `func`, or null. */
    Obj* find(const char* name, const void* arg, const char* func) {
        for (u32 i = 0; i < OBJ_NUM; i++) {
            Obj* obj = m_Active[i];
            if (obj != nullptr && (obj->m_Flags & Obj::FLAG_ENABLED) != 0 && obj->isSame(name, arg) &&
                strcmp(obj->m_Func, func) == 0) {
                return util::GetRegistered(obj);
            }
        }
        return nullptr;
    }

    /** Makes the `num` cases, all of them unused (the field's setup, with OBJ_NUM). */
    void initialize(u32 num);
    /**
     * Checks every case in use against `player`, and runs the ones met: when some have FLG_LOCK only the one of
     * them with the lowest priority (at a draw the nearest, with FLG_PLAYER_NEAR), else all of them. While the
     * function of a locking case runs, waits for its end.
     */
    void checkPlayer(player::Player* player);

    // The cases' slots.
    util::FastAllocLite<Obj, 0> m_ObjAlloc;  // 0x8
    // Every case, the ones in use and the unused ones (m_FreeCount of them).
    Obj* m_Objs[OBJ_NUM];    // 0x30
    Obj* m_Active[OBJ_NUM];  // 0x830
    Obj* m_Free[OBJ_NUM];    // 0x1030
    // The cases checkPlayer found met this frame.
    Obj* m_Hits[OBJ_NUM];  // 0x1830
    // The case whose function runs; no other case runs until its context ends.
    Obj* m_Current;  // 0x2030
    u32 m_FreeCount;  // 0x2038
    // While set, sys::SetSystemFlag leaves m_IsSystemBusy alone.
    bool m_KeepsSystemBusy;  // 0x203c
    // Whether one of the system flags that stop the field's events is set (STOP, EVENT, BERO,
    // ITEMGET, MENU, DEBUG_PAUSE or BTL).
    bool m_IsSystemBusy;  // 0x203d
};
static_assert(sizeof(Manager) == 0x2040, "Manager layout");
static_assert(offsetof(Manager, m_IsSystemBusy) == 0x203d, "Manager layout");

// The event cases' manager, while a field exists (the field's finalize deletes it).
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace cases
}  // namespace fld
}  // namespace wld
