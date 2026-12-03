#pragma once

// The base of the field's and the battle's items (RTTI wld::item::ItemBase, a character). The
// item classes still derive from wld::chr::Chr directly; only the overrides both share are
// declared here.

#include "types.h"
#include "wld/chr/chr.h"

namespace wld {
namespace item {

class ItemBase : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<ItemBase, chr::Chr>(); }

    // The character's moves, hits and children run only while its update is enabled
    // (slots 5, 6 and 10).
    void updateMove() override;      // 0x710055b3f8
    void updateHit() override;       // 0x710055b408
    void updateChildren() override;  // 0x710055b3e8
};

}  // namespace item
}  // namespace wld

// FAKE: see wld::chr::StaticChrType.
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::item::ItemBase, wld::chr::Chr>();
