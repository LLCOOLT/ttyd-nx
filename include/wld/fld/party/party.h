#pragma once

// A partner on the field (RTTI wld::fld::party::Party, a character; constructor 0x7100423090).
// Only what the natives use is mapped.

#include "types.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/handle.h"

namespace wld {
namespace fld {
namespace party {

class Party : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Party, chr::Chr>(); }
};

// The script type party::Handle (0x20 bytes; RTTI wld::fld::party::PartyHandle). Its vtable is defined
// outside the natives.
}  // namespace party
}  // namespace fld
}  // namespace wld

// FAKE: util::Handle<Party>'s vtable is reached through the GOT, as when another unit defines it.
extern template class util::Handle<wld::fld::party::Party>;

namespace wld {
namespace fld {
namespace party {

class PartyHandle : public Handle<Party> {
public:
    PartyHandle() {}
    explicit PartyHandle(Party* party) : Handle<Party>(party) {}
    PartyHandle(const PartyHandle& h) : Handle<Party>(h.get()) {}
    explicit PartyHandle(const chr::ChrHandle& h) : Handle<Party>(chr::DynamicCast<Party>(h.get())) {}
    virtual ~PartyHandle();
    PartyHandle& operator=(const PartyHandle& h) = default;

    // The script's opImplConv to chr::Handle (0x710057690c).
    chr::ChrHandle toChrHandle() const;
};

// The partner called `name` (0x71003f7ff0), among those of `owner`'s script.
PartyHandle GetHandle(const char* name, PartyHandle owner);

}  // namespace party
}  // namespace fld
}  // namespace wld

// FAKE: see wld::chr::StaticChrType.
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::party::Party, wld::chr::Chr>();
