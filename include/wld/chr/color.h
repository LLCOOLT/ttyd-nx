#pragma once

// wld::chr::color (namespace from RTTI: wld::chr::color::SetGoldTexture's lambda): the badge
// colours a character's model can be drawn with. Not decompiled yet; the names are invented after
// the chr natives that wrap them (NAME_PROVENANCE.md).

#include "types.h"
#include "wld/chr/handle.h"

namespace wld {
namespace chr {
namespace color {

void SetBadgeColor(ChrHandle handle);             // 0x710095c500
void SetBadgeColor(ChrHandle handle, s32 color);  // 0x710095c710
s32 GetBadgeColor();                              // 0x710095c850
// Only inlined copies exist; its lambda is 0x710095cd98.
void SetGoldTexture(ChrHandle handle);

}  // namespace color
}  // namespace chr
}  // namespace wld
