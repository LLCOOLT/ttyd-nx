// The field characters looked up by name (0x71003f7cd0-0x71003f8850): the GetHandle functions the
// script natives call, with the handle templates' members.
//
// The GetHandle functions do not match yet (8 bytes short each): on the find path main keeps the
// store of util::Handle<T>'s vtable and the first clearing of the handle (HandleBase's
// constructor) and drops set()'s, where ours keeps set()'s clearing and drops the vtable store.
// The "me" and empty paths already match.

#include <string.h>

#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/handle.h"
#include "wld/fld/player/manager.h"

namespace wld {
namespace fld {

namespace player {

PlayerHandle GetHandle(const char* name, PlayerHandle owner) {
    if (name == nullptr || name[0] == '\0') {
        return PlayerHandle();
    }
    if (strcmp(name, "me") == 0) {
        return owner;
    }
    return PlayerHandle(fld::g_Manager->m_PlayerManager->find(name));
}

}  // namespace player

namespace npc {

NpcHandle GetHandle(const char* name, NpcHandle owner) {
    if (name == nullptr || name[0] == '\0') {
        return NpcHandle();
    }
    if (strcmp(name, "me") == 0) {
        return owner;
    }
    return NpcHandle(fld::g_Manager->m_NpcManager->find(name));
}

}  // namespace npc

namespace party {

PartyHandle GetHandle(const char* name, PartyHandle owner) {
    if (name == nullptr || name[0] == '\0') {
        return PartyHandle();
    }
    if (strcmp(name, "me") == 0) {
        return owner;
    }
    return PartyHandle(fld::g_Manager->m_PartyManager->find(name));
}

}  // namespace party

namespace item {

Item* Find(const char* name) {
    for (chr::Chr& chr : fld::g_Manager->m_ItemManager->m_ChrList) {
        if (strcmp(chr.m_Name, name) == 0) {
            return chr::DynamicCast<Item>(&chr);
        }
    }
    return nullptr;
}

ItemHandle GetHandle(const char* name, ItemHandle owner) {
    if (name == nullptr || name[0] == '\0') {
        return ItemHandle();
    }
    if (strcmp(name, "me") == 0) {
        return owner;
    }
    return ItemHandle(Find(name));
}

}  // namespace item

namespace mobj {

Mobj* Find(const char* name) {
    for (chr::Chr& chr : fld::g_Manager->m_MobjManager->m_ChrList) {
        if (strcmp(chr.m_Name, name) == 0) {
            return chr::DynamicCast<Mobj>(&chr);
        }
    }
    return nullptr;
}

MobjHandle GetHandle(const char* name, MobjHandle owner) {
    if (name == nullptr || name[0] == '\0') {
        return MobjHandle();
    }
    if (strcmp(name, "me") == 0) {
        return owner;
    }
    return MobjHandle(Find(name));
}

}  // namespace mobj

namespace gmap {

GmapHandle GetHandle(const char* name, GmapHandle owner) {
    if (name == nullptr || name[0] == '\0') {
        return GmapHandle();
    }
    if (strcmp(name, "me") == 0) {
        return owner;
    }
    return GmapHandle(fld::g_Manager->m_GmapManager->find(name));
}

}  // namespace gmap

}  // namespace fld
}  // namespace wld

// The handle templates' vtables and deleting destructors live here in main (0x71003f8788...);
// the headers' extern template declarations keep the other units from emitting them.
template class util::Handle<wld::fld::player::Player>;
template class util::Handle<wld::fld::npc::Npc>;
template class util::Handle<wld::fld::party::Party>;
template class util::Handle<wld::fld::item::Item>;
template class util::Handle<wld::fld::mobj::Mobj>;
template class util::Handle<wld::fld::gmap::Gmap>;
