#pragma once

#include "types.h"

namespace gor_Irai {

// The number of requests on the board.
const s32 IRAI_MAX = 30;

// The request (irai) board's work (0x6b4 bytes from the script allocator; irai_init_func).
struct IraiWork {
    s32 m_State;                      // 0x0
    s32 m_Num;                        // 0x4: the requests listed
    s32 m_List[IRAI_MAX];             // 0x8: the numbers (GSW_IRI_NUM) of the requests listed
    s32 m_Cursor;                     // 0x80
    s32 m_Top;                        // 0x84
    s32 m_Select;                     // 0x88
    u8 pad_8c[0x94 - 0x8c];
    s32 m_Result[2];                  // 0x94
    char m_Client[IRAI_MAX][0x15];    // 0x9c: each request's client, as UTF-8
    char m_Contents[IRAI_MAX][0x1f];  // 0x312: each request's contents, as UTF-8
};
static_assert(sizeof(IraiWork) == 0x6b4, "IraiWork layout");

// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) IraiWork* g_Work;  // 0x710260cf10
extern __attribute__((visibility("hidden"))) s32 g_Wrk00;       // 0x710260cf18: the request chosen

// The tip of each request (GSW_IRI_NUM) at each hint level from 1, as the pause menu's log shows it
// (0x7100f005a8).
extern __attribute__((visibility("hidden"))) const char* const g_HintTips[IRAI_MAX + 1][7];

}  // namespace gor_Irai
