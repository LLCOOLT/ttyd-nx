// The first active partner, a helper of the field's partner manager (src/wld/fld/party/manager.cpp).
#pragma once

namespace wld {
namespace fld {
namespace party {

class Party;

// The first partner of Manager::getActivePartyList, or null when none is out. Not in main as a
// function: link-time inlining put it into its callers (gor_00's gundan1000tai_areacheck keeps its
// closing tail call because the list's stack slot comes in only then).
Party* GetFirstActiveParty();

}  // namespace party
}  // namespace fld
}  // namespace wld
