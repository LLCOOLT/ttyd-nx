// The field map's Idle state (wld::fld::gmap::state::Idle).

#include "wld/fld/gmap/state.h"

namespace wld {
namespace fld {
namespace gmap {
namespace state {

Idle::Idle(const char* name, GmapStateId id) : GmapState(name, id) {}

void Idle::enter(Gmap* gmap) {}

void Idle::update(Gmap* gmap) {}

void Idle::postCollision(Gmap* gmap) {}

void Idle::exit(Gmap* gmap) {}

}  // namespace state
}  // namespace gmap
}  // namespace fld
}  // namespace wld
