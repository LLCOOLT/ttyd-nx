#pragma once

// The field's map as a character (RTTI wld::fld::gmap::Gmap, derived from wld::map::MapBase;
// constructor 0x7100513b1c). Only what the natives use is mapped.

#include "types.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/handle.h"

namespace wld {
namespace fld {
namespace gmap {

class Gmap : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Gmap, chr::Chr>(); }
};

// The script type gmap::Handle (0x20 bytes; RTTI wld::fld::gmap::GmapHandle). Its vtable is defined
// outside the natives.
}  // namespace gmap
}  // namespace fld
}  // namespace wld

// FAKE: util::Handle<Gmap>'s vtable is reached through the GOT, as when another unit defines it.
extern template class util::Handle<wld::fld::gmap::Gmap>;

namespace wld {
namespace fld {
namespace gmap {

class GmapHandle : public Handle<Gmap> {
public:
    GmapHandle() {}
    explicit GmapHandle(Gmap* gmap) : Handle<Gmap>(gmap) {}
    GmapHandle(const GmapHandle& h) : Handle<Gmap>(h.get()) {}
    explicit GmapHandle(const chr::ChrHandle& h) : Handle<Gmap>(chr::DynamicCast<Gmap>(h.get())) {}
    virtual ~GmapHandle();
    GmapHandle& operator=(const GmapHandle& h) = default;

    // The script's opImplConv to chr::Handle (0x71005154ac).
    chr::ChrHandle toChrHandle() const;
};

}  // namespace gmap
}  // namespace fld
}  // namespace wld

// FAKE: see wld::chr::StaticChrType.
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::gmap::Gmap, wld::chr::Chr>();
