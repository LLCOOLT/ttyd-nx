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

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
