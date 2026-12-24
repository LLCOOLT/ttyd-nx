// The field map's Prepare state (wld::fld::gmap::state::Prepare).

#include "wld/fld/gmap/state.h"

namespace wld {
namespace fld {
namespace gmap {
namespace state {

Prepare::Prepare(const char* name, GmapStateId id) : GmapState(name, id) {}

void Prepare::postCollision(Gmap* gmap) {}

void Prepare::exit(Gmap* gmap) {}

}  // namespace state
}  // namespace gmap
}  // namespace fld
}  // namespace wld
