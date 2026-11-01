#pragma once

// An item on the field (RTTI wld::fld::item::Item, derived from wld::item::ItemBase, a
// character; constructor 0x7100457428). Only what the natives use is mapped.

#include "types.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/handle.h"

namespace wld {
namespace fld {
namespace item {

class Item : public chr::Chr {
public:
    // Its node has wld::item::ItemBase's between it and Chr's.
    static const chr::ChrType* GetStaticType();

    void getItemManual();  // 0x7100459c70

    u8 pad_f20[0xfbc - 0xf20];
    bool m_GetItem;         // 0xfbc (item::IsGetItem)
    u8 pad_fbd[0x1089 - 0xfbd];
    bool m_CheckWaitFall;   // 0x1089 (item::SetCheckWaitFall)
};

}  // namespace item
}  // namespace fld

namespace chr {
// Out of line (0x7100510550): three levels of the type tree are not inlined.
template <>
fld::item::Item* DynamicCast<fld::item::Item>(Chr* chr);
}  // namespace chr

namespace fld {
namespace item {

// The script type item::Handle (0x20 bytes; RTTI wld::fld::item::ItemHandle). Its vtable is defined
// outside the natives.
}  // namespace item
}  // namespace fld
}  // namespace wld

// FAKE: util::Handle<Item>'s vtable is reached through the GOT, as when another unit defines it.
extern template class util::Handle<wld::fld::item::Item>;

namespace wld {
namespace fld {
namespace item {

class ItemHandle : public Handle<Item> {
public:
    ItemHandle() {}
    explicit ItemHandle(Item* item) : Handle<Item>(item) {}
    ItemHandle(const ItemHandle& h) : Handle<Item>(h.get()) {}
    explicit ItemHandle(const chr::ChrHandle& h) : Handle<Item>(chr::DynamicCast<Item>(h.get())) {}
    virtual ~ItemHandle();
    ItemHandle& operator=(const ItemHandle& h) = default;

    // The script's opImplConv to chr::Handle (0x7100557784).
    chr::ChrHandle toChrHandle() const;
};

// The item called `name` (0x71003f8180).
ItemHandle GetHandle(const char* name, ItemHandle owner);

}  // namespace item
}  // namespace fld
}  // namespace wld
