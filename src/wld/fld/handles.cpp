#include "wld/btl/map/map.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/item/item.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/handle.h"

// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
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
