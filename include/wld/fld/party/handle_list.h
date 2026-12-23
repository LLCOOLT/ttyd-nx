#pragma once

// The script types party::HandleIterator and party::HandleList (RTTI wld::fld::party::HandleIterator,
// wld::fld::party::HandleList): wld::chr's, for the partners of the field.

#include <list>

#include "types.h"
#include "wld/chr/handle_list.h"
#include "wld/fld/party/party.h"

namespace wld {
namespace fld {
namespace party {

/** The script type for a walk over a list of partners. */
class HandleIterator : public chr::HandleIterator {
public:
    HandleIterator() {}
    Party* get() const override { return static_cast<Party*>(**this); }

    PartyHandle GetHandle() { return PartyHandle(get()); }
};

/** The script type for a list of partners. */
class HandleList : public chr::HandleList {
public:
    explicit HandleList(const std::list<chr::Chr*>& list) : chr::HandleList(list) {}
    Party* getFront() const override { return static_cast<Party*>(front()); }
    Party* getBack() const override { return static_cast<Party*>(back()); }

    PartyHandle getFrontHandle() { return PartyHandle(getFront()); }
    PartyHandle getBackHandle() { return PartyHandle(getBack()); }
};

}  // namespace party
}  // namespace fld
}  // namespace wld
