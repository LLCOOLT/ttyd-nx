// FAKE: the destructors of the battle objects' handles. The game defines them inline (as for the
// field characters' handles, src/wld/fld/handles.cpp); defined here, link-time optimisation still
// sees the empty bodies, and the vtables stay out of the units that reach them through the GOT.

#include "wld/btl/handle.h"

namespace wld {
namespace btl {

item::ItemHandle::~ItemHandle() {}
mobj::MobjHandle::~MobjHandle() {}
effect::EffectHandle::~EffectHandle() {}
unit::ModelHandle::~ModelHandle() {}

}  // namespace btl
}  // namespace wld
