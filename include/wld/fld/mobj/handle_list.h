#pragma once

// The script types mobj::HandleIterator and mobj::HandleList (RTTI wld::fld::mobj::HandleIterator,
// wld::fld::mobj::HandleList): wld::chr's, for the map objects of the field.

#include <list>

#include "types.h"
#include "wld/chr/handle_list.h"
#include "wld/fld/mobj/mobj.h"

namespace wld {
namespace fld {
namespace mobj {

/** The script type for a walk over a list of map objects. */
class HandleIterator : public chr::HandleIterator {
public:
    HandleIterator() {}
    Mobj* get() const override { return static_cast<Mobj*>(**this); }

    MobjHandle GetHandle() { return MobjHandle(get()); }
};

/** The script type for a list of map objects. */
class HandleList : public chr::HandleList {
public:
    explicit HandleList(const std::list<chr::Chr*>& list) : chr::HandleList(list) {}
    Mobj* getFront() const override { return static_cast<Mobj*>(front()); }
    Mobj* getBack() const override { return static_cast<Mobj*>(back()); }

    MobjHandle getFrontHandle() { return MobjHandle(getFront()); }
    MobjHandle getBackHandle() { return MobjHandle(getBack()); }
};

}  // namespace mobj
}  // namespace fld
}  // namespace wld
