#pragma once

// The script type chr::Handle (0x20 bytes): a handle to any character. Natives take it by value.
// Its vtable (0x7100eb9b58) is defined with the character code, outside the natives.

#include "types.h"
#include "wld/chr/chr.h"
#include "wld/handle.h"

namespace wld {
namespace chr {

class ChrHandle : public Handle<Chr> {
public:
    ChrHandle() {}
    explicit ChrHandle(Chr* chr) : Handle<Chr>(chr) {}
    // From the handle of a player, NPC, partner, item, map object or the map: the character, if
    // it is one (DynamicCast<Chr>). Out of line in the character unit (0x710041d93c for players,
    // 0x710041daac for NPCs, and the functions after them).
    template <class T>
    ChrHandle(const Handle<T>& h);
    virtual ~ChrHandle();

    ChrHandle& operator=(const ChrHandle& h) {
        set(h.get());
        return *this;
    }
};

// The character called `name` (0x71003f2050). `owner` scopes the search; the natives pass an
// empty handle.
ChrHandle GetHandle(const char* name, ChrHandle owner);

}  // namespace chr
}  // namespace wld
