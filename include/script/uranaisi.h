// The script namespace `uranaisi`: the fortunes of the current visit, shared by the helpers the fortune
// teller's script functions are built from (src/script/uranaisi_data.cpp) and the functions themselves
// (src/script/uranaisi.cpp).
#pragma once

#include "as/string.h"
#include "types.h"

const s32 MODE_NEXT = 0;  // 0x7100d507c0
const s32 MODE_STARPIECE = 1;  // 0x7100d507c4
const s32 MODE_SUPERCOIN = 2;  // 0x7100d507c8

namespace uranaisi {

// One fortune the fortune teller can tell (6 bytes).
struct Entry {
    u8 pad_0[0x2];
    s16 m_EventNo;  // the number of the story event it is told from
    s16 m_No;       // the number in its message labels (<prefix>_%04d)
};
static_assert(sizeof(Entry) == 0x6, "Entry layout");

// The fortunes of the current visit (0x71026110d0; filled by DataAlloc).
struct Data {
    Entry* m_Entries;
    s32 m_Count;  // GetNextCount
    u8 pad_c[0x10 - 0xc];
    const char* m_Prefix;  // the message label prefix
    char* m_Label;         // the label last made
    s32 m_Index;           // the fortune being told
    s32 m_Mode;            // the mode of DataAlloc (MODE_*)
    u8 pad_28[0x30 - 0x28];
    s32 m_NextEvent;       // MODE_NEXT: the latest story event reached that has fortunes, or -1
};

extern Data g_Data;
// The price of each kind of fortune (0x7100f031d8); kind 0 costs twice Mario's level.
extern const s32 g_Prices[];

// Loads the fortunes of `mode` (0x7100a77360).
void DataAlloc(s32 mode, as::string& meshead);
// The fortunes left to tell, by kind (0x7100a776b0, 0x7100a77820, 0x7100a779c0), and the label
// of the `speakNo`th star piece and shine sprite one (0x7100a77b60, 0x7100a77dc0).
s32 GetNextCountRemain();
s32 GetStarpieceCountRemain();
s32 GetSupercoinCountRemain();
as::string GetStarpieceLabel(s32 speakNo);
as::string GetSupercoinLabel(s32 speakNo);
// The label of the `speakNo`th star piece and shine sprite fortune already told (0x7100a77ca0, 0x7100a77f00).
as::string GetStarpieceReadLabel(s32 speakNo);
as::string GetSupercoinReadLabel(s32 speakNo);

// Loads the fortunes of `mode` (0x7100a77360).
void DataAlloc(s32 mode, as::string& meshead);
// The fortunes left to tell, by kind (0x7100a776b0, 0x7100a77820, 0x7100a779c0), and the label
// of the `speakNo`th star piece and shine sprite one (0x7100a77b60, 0x7100a77dc0).
s32 GetNextCountRemain();
s32 GetStarpieceCountRemain();
s32 GetSupercoinCountRemain();
as::string GetStarpieceLabel(s32 speakNo);
as::string GetSupercoinLabel(s32 speakNo);

}  // namespace uranaisi
