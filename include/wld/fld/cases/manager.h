#pragma once

// The field's event cases (RTTI wld::fld::cases::Manager): what runs when the player touches,
// enters or leaves something.

#include <string.h>

#include "types.h"
#include "util/handle.h"
#include "wld/fld/cases/obj.h"

namespace wld {
namespace fld {
namespace cases {

class Manager {
public:
    static const u32 OBJ_NUM = 0x100;

    virtual ~Manager();

    // Sets a case up from `data` and returns it; when the same case (name, argument and function)
    // exists already, it only gains the type of `data` (0x710056c504).
    ObjHandle entry(EntryData& data);
    // Disables and re-enables the cases of the map link `name` that run `func`, or all of them
    // when `func` is null; `arg` picks the cases with a script argument, null the others
    // (0x710056c6dc, 0x710056c82c).
    void cancel(const char* name, const void* arg, const char* func);
    void uncancel(const char* name, const void* arg, const char* func);

    // The enabled case called `name` that runs `func`, or null.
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

    u8 pad_8[0x30 - 0x8];
    // Every case, the ones in use and the unused ones (m_FreeCount of them).
    Obj* m_Objs[OBJ_NUM];    // 0x30
    Obj* m_Active[OBJ_NUM];  // 0x830
    Obj* m_Free[OBJ_NUM];    // 0x1030
    u8 pad_1830[0x2038 - 0x1830];
    u32 m_FreeCount;  // 0x2038
};

}  // namespace cases
}  // namespace fld
}  // namespace wld
