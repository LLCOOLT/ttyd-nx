#include "pouch/pouch.h"

namespace pouch {

s32 PouchData::getPartyCount() {
    s32 count = 0;
    for (s32 id = 1; id < PARTY_COUNT; id++) {
        if (party[id].joined) {
            count += !party[id].away;
        }
    }
    return count;
}

}  // namespace pouch
