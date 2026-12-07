#pragma once

// wld::chr::color (namespace from RTTI: wld::chr::color::SetGoldTexture's lambda): the badge
// colours a character's model can be drawn with. Not decompiled yet; the names are invented after
// the chr natives that wrap them (NAME_PROVENANCE.md).

#include "types.h"
#include "wld/chr/handle.h"

namespace wld {
namespace chr {

class ModelCtrl;

namespace color {

// The event SetBadgeColor sends the character (Chr::onEvent) once its textures changed.
struct OnSetBadgeColor {};

// Which super emblem badge tints the model: none, the L emblem, the W emblem or both.
enum Color : s32 {
    COLOR_NONE = 0,
    COLOR_L = 1,
    COLOR_W = 2,
    COLOR_LW = 3,
};

void SetBadgeColor(ChrHandle handle);                // 0x710095c500
void SetBadgeColor(ChrHandle handle, Color color);   // 0x710095c710
Color GetBadgeColor();                               // 0x710095c850
// Asks for the texture `texture` of the "character/pera" directory for render object `index`
// when its file exists. Defined beside ModelSet::requestTexture, so SetBadgeColor's lambda inlines
// it only at link time.
void RequestMarioTexture(ModelCtrl& loads, s32 index, const char* texture);
// Only inlined copies exist; its lambda is 0x710095cd98.
void SetGoldTexture(ChrHandle handle);

}  // namespace color
}  // namespace chr
}  // namespace wld
