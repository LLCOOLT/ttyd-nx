#pragma once

// wld::chr::color: the badge colours a character's model can be drawn with. The names, except the namespace
// and SetGoldTexture, are invented after the chr script functions that wrap them.

#include "types.h"
#include "wld/chr/handle.h"

namespace wld {
namespace chr {

class ModelCtrl;

namespace color {

/** The event SetBadgeColor sends the character (Chr::onEvent) once its textures changed. */
struct OnSetBadgeColor {};

/** Which super emblem badge tints the model: none, the L emblem, the W emblem or both. */
enum Color : s32 {
    COLOR_NONE = 0,
    COLOR_L = 1,
    COLOR_W = 2,
    COLOR_LW = 3,
};

void SetBadgeColor(ChrHandle handle);
void SetBadgeColor(ChrHandle handle, Color color);
Color GetBadgeColor();
/**
 * Asks for the texture `texture` of the "character/pera" directory for render object `index` when its file
 * exists.
 */
void RequestMarioTexture(ModelCtrl& loads, s32 index, const char* texture);
/**
 * Gives the paper model's plane, ship and transform objects the "_gold" textures while the gold emblem badge
 * is equipped.
 */
void SetGoldTexture(ChrHandle handle);

}  // namespace color
}  // namespace chr
}  // namespace wld
