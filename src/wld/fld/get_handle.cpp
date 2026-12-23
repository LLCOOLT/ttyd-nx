// The field characters looked up by name (0x71003f7cd0-0x71003f8850): the GetHandle functions the
// script natives call, with the handle templates' members.
//
// FAKE: the find paths pass util::Handle<T>::DeferredTag{} so HandleBase::setLink() runs at link
// time after storing util::Handle<T>'s vtable (avoiding pre-LTO dead-store elimination of that
// vtable). npc::GetHandle and party::GetHandle keep noinline so ThinLTO does not import them (< 100
// IR insts) into src/script/chr.cpp and optimize away the caller's util::Handle<T> vtable store.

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
    return PlayerHandle(fld::g_Manager->m_PlayerManager->find(name),
                        util::Handle<Player>::DeferredTag{});
}

}  // namespace player

namespace npc {

// FAKE: noinline, so that the lookups stay calls (see the file's comment).
__attribute__((noinline)) NpcHandle GetHandle(const char* name, NpcHandle owner) {
    if (name == nullptr || name[0] == '\0') {
        return NpcHandle();
    }
    if (strcmp(name, "me") == 0) {
        return owner;
    }
    return NpcHandle(fld::g_Manager->m_NpcManager->find(name), util::Handle<Npc>::DeferredTag{});
}

}  // namespace npc

namespace party {

// FAKE: noinline, so that the lookups stay calls (see the file's comment).
__attribute__((noinline)) PartyHandle GetHandle(const char* name, PartyHandle owner) {
    if (name == nullptr || name[0] == '\0') {
        return PartyHandle();
    }
    if (strcmp(name, "me") == 0) {
        return owner;
    }
    return PartyHandle(fld::g_Manager->m_PartyManager->find(name),
                       util::Handle<Party>::DeferredTag{});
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
    return ItemHandle(Find(name), util::Handle<Item>::DeferredTag{});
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
    return MobjHandle(Find(name), util::Handle<Mobj>::DeferredTag{});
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
    return GmapHandle(fld::g_Manager->m_GmapManager->find(name), util::Handle<Gmap>::DeferredTag{});
}

}  // namespace gmap

}  // namespace fld
}  // namespace wld

// The handle templates' vtables and deleting destructors live here in main (0x71003f8788...);
// the headers' extern template declarations keep the other units from emitting them.
// Kept (possibly original): instantiated here, the file that has the code in main.
template class util::Handle<wld::fld::player::Player>;
template class util::Handle<wld::fld::npc::Npc>;
template class util::Handle<wld::fld::party::Party>;
template class util::Handle<wld::fld::item::Item>;
template class util::Handle<wld::fld::mobj::Mobj>;
template class util::Handle<wld::fld::gmap::Gmap>;
