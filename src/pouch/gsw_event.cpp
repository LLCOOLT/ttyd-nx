// The copy of the pouch that the script's pouch::Push takes. pouch::GswEvent's functions are in script.cpp.

#include "pouch/gsw_event.h"
#include "pouch/pouch.h"

namespace pouch {

// FAKE: an inline copy of the constructor in pouch.cpp, for g_PushedPouch below.
inline PouchData::PouchData() : followingParty(0), exParty(0), followerPartyId(0) {
    statusBlinkTime = 60;
}

PouchData g_PushedPouch;

}  // namespace pouch
