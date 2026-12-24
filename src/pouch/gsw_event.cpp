// The unit of pouch::GswEvent (include/pouch/gsw_event.h), which also defines the pouch copy the
// script's pouch::Push takes; its static initializer constructs it.

#include "pouch/gsw_event.h"
#include "pouch/pouch.h"

namespace pouch {

// FAKE: an inline copy of the constructor in pouch.cpp, for g_PushedPouch below.
inline PouchData::PouchData() : followingParty(0), exParty(0), followerPartyId(0) {
    statusBlinkTime = 60;
}


PouchData g_PushedPouch;

}  // namespace pouch
