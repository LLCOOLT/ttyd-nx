#pragma once

// The special moves (star powers) behind the script natives of namespace btl::sac. The
// functions are not decompiled yet; they keep the GameCube battle code's shape (a step returns
// non-zero when it is finished, 0 to be called again). The names are invented after the
// natives that call them (NAME_PROVENANCE.md).

#include "math/vector.h"
#include "types.h"

namespace wld {
namespace btl {
namespace sac {

// Hide and show the bomzou and tankobu units during a move (0x71004c1120,
// 0x71004c1240, 0x71004c1360, 0x71004c1460).
void BomzouHide();
void BomzouShow();
void TankobuHide();
void TankobuShow();

// The bakugame (0x71004c1a60, 0x71004c1560, 0x71004c1ce0).
void BakuGameInit();
s32 MainStar();
void BakuGameEnd();

// The scissor game (0x71004d6230, 0x71004d3b90, 0x71004d44e0, 0x71004d5d70, 0x71004d5390,
// 0x71004d6700): ScissorDamage returns the damage, before the hit when `pre` is set.
void ScissorInit();
s32 StarControlScissor();
s32 ScissorTimerMain();
void ScissorOffscreen(math::Vec3& min, math::Vec3& max);
s32 ScissorDamage(bool pre);
void ScissorEnd();

// The zubastar (0x71004dad00, 0x71004d8700, 0x71004daf10).
void ZubaStarInit();
s32 MainStarZubaStar();
void ZubaStarEnd();

}  // namespace sac
}  // namespace btl
}  // namespace wld
