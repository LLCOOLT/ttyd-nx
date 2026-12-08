#pragma once

// The boss units' battle events behind the btl::unit::boss natives. Not decompiled yet; the names
// are invented after the natives that call them (NAME_PROVENANCE.md). A step takes whether the
// native is called for the first time and returns non-zero when it is finished.

#include "types.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

void QueenKankyakuDeleteEvt();  // 0x71006f50f0
s32 QueenHandSmallEntryEvt(bool isFirstCall);  // 0x71006f5d00
s32 QueenHandSmallRecoveryEvt(bool isFirstCall);  // 0x71006f6270
s32 QueenHandSmallDeadEvt(bool isFirstCall);  // 0x71006f6100
s32 QueenHpDrain1Evt(bool isFirstCall);  // 0x71006f5200
// Moves every hand of the swarm by (x, y, z) (inlined into its native).
void QueenHandSmallSetOffset(f32 x, f32 y, f32 z);
// `count` is the native's context counter: cleared on the first call, raised as the swarm comes up.
s32 QueenHpDrain2Evt(bool isFirstCall, s32* count);  // 0x71006f5370
// The init and main hooks shadow_queen_1000 sets the large crowd up with for the swarm of small hands.
void QueenHandInit();  // 0x71006f4720
void QueenHandMain();  // 0x71006f49e0
s32 QueenHpDrain3Evt(bool isFirstCall);  // 0x71006f5780
s32 QueenHpDrain5Evt(bool isFirstCall);  // 0x71006f5900
s32 QueenHandSmallDrag1Evt(bool isFirstCall);  // 0x71006f69b0
s32 QueenHandSmallDrag2Evt(bool isFirstCall);  // 0x71006f6840
s32 QueenHandSmallDrag3Evt(bool isFirstCall);  // 0x71006f6440
s32 QueenHandSmall1000hand1Evt(bool isFirstCall);  // 0x71006f6eb0
s32 QueenHandSmall1000hand2Evt(bool isFirstCall);  // 0x71006f7140
s32 PeachHand1000DarkDrag1Evt(bool isFirstCall);  // 0x71006f4bf0
void MoamoaGuruguru();  // 0x7100702460
s32 MoamoaBomb(bool isFirstCall);  // 0x7100702750
void Moamoa1On();  // 0x7100702c10
void Moamoa2On();  // 0x7100703090
void ZakogunExtInit1();  // 0x71006fb330
void ZakogunExtInit2();  // 0x71006fc1b0
void ZakogunExtInit3();  // 0x71006ff740
s32 UpCeil(bool isFirstCall);  // 0x71006fc030
s32 DownCeil(bool isFirstCall);  // 0x71006fbe10
s32 ZakogunEscape1(bool isFirstCall);  // 0x71006fba10
s32 ZakogunEscape2(bool isFirstCall);  // 0x71006ff3f0
void ZakogunStartSukima(s32 arg);  // 0x71006fbbf0
s32 ZakogunAttack2(bool isFirstCall);  // 0x71006fee90
s32 ZakogunAttack2Yusuri(bool isFirstCall);  // 0x71006ff150
s32 ZakogunAttack32(bool isFirstCall);  // 0x7100700f70
// The satellites of Magnus von Grapple 2.0 (battenSatelliteToInside, ...ToOutside): move the
// unit `unitId`'s satellites in, or `num` of them out; non-zero when done.
s32 BattenSatelliteToInside(bool isFirstCall, s32 unitId, s32 num);  // 0x71006f3230
s32 BattenSatelliteToOutside(bool isFirstCall, s32 unitId, s32 num);  // 0x71006f39e0

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
