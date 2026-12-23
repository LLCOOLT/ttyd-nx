#pragma once

// The script types npc::HandleIterator and npc::HandleList (RTTI wld::fld::npc::HandleIterator,
// wld::fld::npc::HandleList): wld::chr's, for the NPCs of the field.

#include <list>

#include "types.h"
#include "wld/chr/handle_list.h"
#include "wld/fld/npc/npc.h"

namespace wld {
namespace fld {
namespace npc {

/** The script type for a walk over a list of NPCs. */
class HandleIterator : public chr::HandleIterator {
public:
    HandleIterator() {}
    Npc* get() const override { return static_cast<Npc*>(**this); }

    NpcHandle GetHandle() { return NpcHandle(get()); }
};

/** The script type for a list of NPCs. */
class HandleList : public chr::HandleList {
public:
    explicit HandleList(const std::list<chr::Chr*>& list) : chr::HandleList(list) {}
    Npc* getFront() const override { return static_cast<Npc*>(front()); }
    Npc* getBack() const override { return static_cast<Npc*>(back()); }

    NpcHandle getFrontHandle() { return NpcHandle(getFront()); }
    NpcHandle getBackHandle() { return NpcHandle(getBack()); }
};

}  // namespace npc
}  // namespace fld
}  // namespace wld
