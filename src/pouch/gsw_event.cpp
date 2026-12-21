// The unit of pouch::GswEvent (include/pouch/gsw_event.h), which also defines the pouch copy the
// script's pouch::Push takes; its static initializer (0x71002afed0) constructs it.

#include "pouch/gsw_event.h"
#include "pouch/pouch.h"

namespace pouch {

// FAKE: main inlines PouchData's constructor (0x71002a6fa8, defined in pouch.cpp) into this unit's
// static initializer, but ThinLTO will not import it (over the import limit). This inline copy of
// pouch.cpp's definition (same body) lets the compiler inline it here; the out-of-line copy still
// comes from pouch.cpp.
inline PouchData::PouchData() : followingParty(0), exParty(0), followerPartyId(0) {
    statusBlinkTime = 60;
}


PouchData g_PushedPouch;

}  // namespace pouch
