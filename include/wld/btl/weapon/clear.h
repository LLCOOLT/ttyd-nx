#pragma once

// The reset of the audience's present weapon (AudienceWork::clear): the weapon's fields cleared
// one by one. FAKE (docs/FAKES.md): main has no function of its own for it; this one is defined in
// another unit so that it is inlined only after the link.

namespace wld {
namespace btl {
namespace data {
struct WEAPON;

// Zeroes the first 0xe8 bytes after the weapon's name, the attack event and the status block.
void ClearWeaponFields(WEAPON* weapon);
}  // namespace data
}  // namespace btl
}  // namespace wld
