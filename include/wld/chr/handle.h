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
    ChrHandle(Chr* chr, typename util::Handle<Chr>::DeferredTag tag) : Handle<Chr>(chr, tag) {}
    ChrHandle(Chr* chr, typename util::Handle<Chr>::SetTag tag) : Handle<Chr>(chr, tag) {}
    // From the handle of a player, NPC, partner, item, map object or the map: the character, if
    // it is one (DynamicCast<Chr>). Out of line in the character unit (0x710041d93c for players,
    // 0x710041daac for NPCs, and the functions after them).
    template <class T>
    ChrHandle(const Handle<T>& h);
    // The same as an assignment (0x710041dc1c for NPCs, 0x710041dedc for partners).
    template <class T>
    ChrHandle& operator=(const Handle<T>& h);
    virtual ~ChrHandle();

    ChrHandle& operator=(const ChrHandle& h) {
        assign(h.get());
        return *this;
    }
};

// The character called `name` (0x71003f2050). `owner` scopes the search; the natives pass an
// empty handle.
ChrHandle GetHandle(const char* name, ChrHandle owner);
// The same search ("me" is `owner`) over the field managers' globals (0x7100510690) and over the
// field manager's sub-managers (0x7100510b60).
ChrHandle GetFieldHandle(const char* name, ChrHandle owner);
ChrHandle GetManagerHandle(const char* name, ChrHandle owner);

}  // namespace chr
}  // namespace wld
