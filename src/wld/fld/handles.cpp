// FAKE: the destructors of the field characters' handles. The game defines them inline (their
// deleting destructors sit in msg/message, 0x71002a5cbc..., and as/context, 0x710030067c...);
// defined here, link-time optimisation still sees the empty bodies, and the vtables stay out of
// the units that reach them through the GOT.

#include "wld/btl/map/map.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/item/item.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/handle.h"

namespace wld {
namespace fld {

player::PlayerHandle::~PlayerHandle() {}
npc::NpcHandle::~NpcHandle() {}
party::PartyHandle::~PartyHandle() {}
gmap::GmapHandle::~GmapHandle() {}
mobj::MobjHandle::~MobjHandle() {}
item::ItemHandle::~ItemHandle() {}

}  // namespace fld
}  // namespace wld

// FAKE: see wld::chr::StaticChrType.
template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::player::Player, wld::chr::Chr>();
template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::npc::Npc, wld::chr::Chr>();
template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::party::Party, wld::chr::Chr>();
template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::gmap::Gmap, wld::chr::Chr>();
template const wld::chr::ChrType* wld::chr::StaticChrType<wld::mobj::MobjBase, wld::chr::Chr>();
template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::mobj::Mobj, wld::mobj::MobjBase>();
template const wld::chr::ChrType* wld::chr::StaticChrType<wld::item::ItemBase, wld::chr::Chr>();
template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::item::Item, wld::item::ItemBase>();
template const wld::chr::ChrType* wld::chr::StaticChrType<wld::map::MapBase, wld::chr::Chr>();
template const wld::chr::ChrType* wld::chr::StaticChrType<wld::btl::map::Map, wld::map::MapBase>();
