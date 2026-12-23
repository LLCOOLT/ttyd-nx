#pragma once

// The class of the script type chr::Handle, by itself, so that the headers wld/chr/chr.h includes and
// wld/chr/chr.h can hold members of it. The functions that need a complete Chr are defined at the end
// of wld/chr/chr.h; the handles' lookups are declared in wld/chr/handle.h.

#include "wld/handle.h"

namespace wld {
namespace chr {

class Chr;

// A handle to any character (0x20 bytes). Its vtable (0x7100eb9b58) is defined with its destructor,
// outside the natives (src/wld/chr/chr_handle.cpp).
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

    ChrHandle& operator=(const ChrHandle& h);
};

}  // namespace chr
}  // namespace wld
