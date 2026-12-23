// The first active partner, a helper of the field's partner manager (src/wld/fld/party/manager.cpp).
#pragma once

namespace wld {
namespace fld {
namespace party {

class Party;

/** The first partner of Manager::getActivePartyList, or null when none is out. */
Party* GetFirstActiveParty();

}  // namespace party
}  // namespace fld
}  // namespace wld
