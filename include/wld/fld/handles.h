#pragma once

// The script types gmap::Handle, mobj::Handle, item::Handle, player::Handle, npc::Handle and
// party::Handle (0x20 bytes each; RTTI wld::fld::gmap::GmapHandle, ..., wld::fld::party::PartyHandle).
// Their vtables are defined outside the natives (the player's at 0x7100ebe738). All six
// destructors are inline, as in the game: the map, object and item handles' vtables belong to
// the first unit in link order that uses them (as/context, 0x7100ebf240...), which reaches them
// with adrp/add (as::Context's constructor, 0x71002ff04c), and the player, NPC and partner
// handles' vtables belong to msg/message (Message::setSpeaker, 0x710029ab38, and their deleting
// destructors sit at 0x71002a5cbc..), while every later unit reaches them through the GOT. Out of
// line, every unit that constructs one gets an available_externally copy of the vtable, which
// then loses dso_local, and the owning unit goes through the GOT.
//
// Only the classes' declarations live here, so that headers the objects' own headers include
// (as/context.h) can hold members of these types; the constructors that take an object or another
// handle are defined in the objects' headers (wld/fld/gmap/gmap.h, wld/fld/mobj/mobj.h,
// wld/fld/item/item.h, wld/fld/player/handle.h, wld/fld/npc/npc.h, wld/fld/party/party.h).

#include "types.h"
#include "wld/handle.h"

namespace wld {
namespace chr {
class ChrHandle;
}  // namespace chr
namespace fld {
namespace gmap {
class Gmap;
}  // namespace gmap
namespace mobj {
class Mobj;
}  // namespace mobj
namespace item {
class Item;
}  // namespace item
namespace player {
class Player;
}  // namespace player
namespace npc {
class Npc;
}  // namespace npc
namespace party {
class Party;
}  // namespace party
}  // namespace fld
}  // namespace wld

// Kept (possibly original): util::Handle<T>'s vtable is reached through the GOT, as when another unit defines it.
extern template class util::Handle<wld::fld::gmap::Gmap>;
extern template class util::Handle<wld::fld::mobj::Mobj>;
extern template class util::Handle<wld::fld::item::Item>;
extern template class util::Handle<wld::fld::player::Player>;
extern template class util::Handle<wld::fld::npc::Npc>;
extern template class util::Handle<wld::fld::party::Party>;

namespace wld {
namespace fld {
namespace gmap {

class GmapHandle : public Handle<Gmap> {
public:
    GmapHandle() {}
    // Defined in wld/fld/gmap/gmap.h, where Gmap is complete:
    inline explicit GmapHandle(Gmap* gmap);
    inline GmapHandle(Gmap* gmap, typename util::Handle<Gmap>::DeferredTag tag);
    inline GmapHandle(const GmapHandle& h);
    inline explicit GmapHandle(const chr::ChrHandle& h);
    virtual ~GmapHandle() {}
    GmapHandle& operator=(const GmapHandle& h) = default;

    // The script's opImplConv to chr::Handle (0x71005154ac).
    chr::ChrHandle toChrHandle() const;
};

}  // namespace gmap

namespace mobj {

class MobjHandle : public Handle<Mobj> {
public:
    MobjHandle() {}
    // Defined in wld/fld/mobj/mobj.h, where Mobj is complete:
    inline explicit MobjHandle(Mobj* mobj);
    inline MobjHandle(Mobj* mobj, typename util::Handle<Mobj>::DeferredTag tag);
    inline MobjHandle(const MobjHandle& h);
    inline explicit MobjHandle(const chr::ChrHandle& h);
    virtual ~MobjHandle() {}
    MobjHandle& operator=(const MobjHandle& h) = default;

    // The script's opImplConv to chr::Handle (0x710056ac40).
    chr::ChrHandle toChrHandle() const;
};

}  // namespace mobj

namespace item {

class ItemHandle : public Handle<Item> {
public:
    ItemHandle() {}
    // Defined in wld/fld/item/item.h, where Item is complete:
    inline explicit ItemHandle(Item* item);
    inline ItemHandle(Item* item, typename util::Handle<Item>::DeferredTag tag);
    inline ItemHandle(const ItemHandle& h);
    inline explicit ItemHandle(const chr::ChrHandle& h);
    virtual ~ItemHandle() {}
    ItemHandle& operator=(const ItemHandle& h) = default;

    // The script's opImplConv to chr::Handle (0x7100557784).
    chr::ChrHandle toChrHandle() const;
};

}  // namespace item

namespace player {

class PlayerHandle : public Handle<Player> {
public:
    PlayerHandle() {}
    // Defined in wld/fld/player/handle.h, where Player is complete:
    inline explicit PlayerHandle(Player* player);
    inline PlayerHandle(Player* player, typename util::Handle<Player>::DeferredTag tag);
    inline PlayerHandle(const PlayerHandle& h);
    inline explicit PlayerHandle(const chr::ChrHandle& h);
    virtual ~PlayerHandle() {}
    PlayerHandle& operator=(const PlayerHandle& h) = default;

    // The script's opImplConv to chr::Handle (0x710053b244).
    chr::ChrHandle toChrHandle() const;
};

}  // namespace player

namespace npc {

class NpcHandle : public Handle<Npc> {
public:
    NpcHandle() {}
    // Defined in wld/fld/npc/npc.h, where Npc is complete:
    inline explicit NpcHandle(Npc* npc);
    inline NpcHandle(Npc* npc, typename util::Handle<Npc>::DeferredTag tag);
    inline NpcHandle(const NpcHandle& h);
    inline explicit NpcHandle(const chr::ChrHandle& h);
    virtual ~NpcHandle() {}
    NpcHandle& operator=(const NpcHandle& h) = default;

    // The script's opImplConv to chr::Handle (0x710054c048).
    chr::ChrHandle toChrHandle() const;
};

}  // namespace npc

namespace party {

class PartyHandle : public Handle<Party> {
public:
    PartyHandle() {}
    // Defined in wld/fld/party/party.h, where Party is complete:
    inline explicit PartyHandle(Party* party);
    inline PartyHandle(Party* party, typename util::Handle<Party>::DeferredTag tag);
    inline PartyHandle(const PartyHandle& h);
    inline explicit PartyHandle(const chr::ChrHandle& h);
    virtual ~PartyHandle() {}
    PartyHandle& operator=(const PartyHandle& h) = default;

    // The script's opImplConv to chr::Handle (0x710057690c).
    chr::ChrHandle toChrHandle() const;
};

}  // namespace party
}  // namespace fld
}  // namespace wld
