#pragma once

// The base of the field's and the battle's map objects (RTTI wld::mobj::MobjBase, a character).
// Only its node in the characters' type tree is mapped.

#include "wld/chr/chr.h"

namespace wld {
namespace mobj {

class MobjBase : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<MobjBase, chr::Chr>(); }
};

}  // namespace mobj
}  // namespace wld

// FAKE: see wld::chr::StaticChrType.
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::mobj::MobjBase, wld::chr::Chr>();
