#pragma once

// The boss units' battle events behind the btl::unit::boss natives. The names are invented after
// the natives that call them (docs/NAME_PROVENANCE.md). A step takes whether the native is called for the first time and returns non-zero when it is finished.

#include "types.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

void QueenKankyakuDeleteEvt();
s32 QueenHandSmallEntryEvt(bool isFirstCall);
s32 QueenHandSmallRecoveryEvt(bool isFirstCall);
s32 QueenHandSmallDeadEvt(bool isFirstCall);
s32 QueenHpDrain1Evt(bool isFirstCall);
/** Moves every hand of the swarm by (x, y, z). */
void QueenHandSmallSetOffset(f32 x, f32 y, f32 z);
/** `count` is the native's context counter: cleared on the first call, raised as the swarm comes up. */
s32 QueenHpDrain2Evt(bool isFirstCall, s32* count);
/** The init and main hooks shadow_queen_1000 sets the large crowd up with for the swarm of small hands. */
void QueenHandInit();
void QueenHandMain();
s32 QueenHpDrain3Evt(bool isFirstCall);
s32 QueenHpDrain5Evt(bool isFirstCall);
s32 QueenHandSmallDrag1Evt(bool isFirstCall);
s32 QueenHandSmallDrag2Evt(bool isFirstCall);
s32 QueenHandSmallDrag3Evt(bool isFirstCall);
s32 QueenHandSmall1000hand1Evt(bool isFirstCall);
s32 QueenHandSmall1000hand2Evt(bool isFirstCall);
s32 PeachHand1000DarkDrag1Evt(bool isFirstCall);
void MoamoaGuruguru();
s32 MoamoaBomb(bool isFirstCall);
void Moamoa1On();
void Moamoa2On();
void ZakogunExtInit1();
void ZakogunExtInit2();
void ZakogunExtInit3();
s32 UpCeil(bool isFirstCall);
s32 DownCeil(bool isFirstCall);
s32 ZakogunEscape1(bool isFirstCall);
s32 ZakogunEscape2(bool isFirstCall);
void ZakogunStartSukima(s32 arg);
s32 ZakogunAttack2(bool isFirstCall);
s32 ZakogunAttack2Yusuri(bool isFirstCall);
s32 ZakogunAttack32(bool isFirstCall);
/**
 * The satellites of Magnus von Grapple 2.0 (battenSatelliteToInside, ...ToOutside): move the
 * unit `unitId`'s satellites in, or `num` of them out; non-zero when done.
 */
s32 BattenSatelliteToInside(bool isFirstCall, s32 unitId, s32 num);
s32 BattenSatelliteToOutside(bool isFirstCall, s32 unitId, s32 num);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
