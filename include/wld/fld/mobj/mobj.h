#pragma once

// A map object (RTTI wld::fld::mobj::Mobj, derived from wld::mobj::MobjBase, a character;
// constructor 0x71004379d8). Only what the natives use is mapped.

#include "math/vector.h"
#include "types.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/handle.h"

namespace wld {
namespace fld {
namespace mobj {

class Mobj : public chr::Chr {
public:
    // Its node has wld::mobj::MobjBase's between it and Chr's.
    static const chr::ChrType* GetStaticType();

    // The position of the item locator `index` (0x71004422b0).
    math::Vec3 getItemLct(s32 index);
};

}  // namespace mobj
}  // namespace fld

namespace chr {
// Out of line (0x710041d700): three levels of the type tree are not inlined.
template <>
fld::mobj::Mobj* DynamicCast<fld::mobj::Mobj>(Chr* chr);
}  // namespace chr

namespace fld {
namespace mobj {

// The script type mobj::Handle (0x20 bytes; RTTI wld::fld::mobj::MobjHandle). Its vtable is defined
// outside the natives.
}  // namespace mobj
}  // namespace fld
}  // namespace wld

// FAKE: util::Handle<Mobj>'s vtable is reached through the GOT, as when another unit defines it.
extern template class util::Handle<wld::fld::mobj::Mobj>;

namespace wld {
namespace fld {
namespace mobj {

class MobjHandle : public Handle<Mobj> {
public:
    MobjHandle() {}
    explicit MobjHandle(Mobj* mobj) : Handle<Mobj>(mobj) {}
    MobjHandle(const MobjHandle& h) : Handle<Mobj>(h.get()) {}
    explicit MobjHandle(const chr::ChrHandle& h) : Handle<Mobj>(chr::DynamicCast<Mobj>(h.get())) {}
    virtual ~MobjHandle();
    MobjHandle& operator=(const MobjHandle& h) = default;

    // The script's opImplConv to chr::Handle (0x710056ac40).
    chr::ChrHandle toChrHandle() const;
};

// The map object called `name` (0x71003f83c0).
MobjHandle GetHandle(const char* name, MobjHandle owner);

}  // namespace mobj
}  // namespace fld
}  // namespace wld
