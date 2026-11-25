// The field map's Main state (wld::fld::gmap::state::Main).

#include "wld/fld/gmap/state.h"

namespace wld {
namespace fld {
namespace gmap {
namespace state {

Main::Main(const char* name, GmapStateId id) : State(name, id) {}

void Main::enter(Gmap* gmap) {}

void Main::update(Gmap* gmap) {}

void Main::postCollision(Gmap* gmap) {}

void Main::exit(Gmap* gmap) {}

}  // namespace state
}  // namespace gmap
}  // namespace fld
}  // namespace wld
