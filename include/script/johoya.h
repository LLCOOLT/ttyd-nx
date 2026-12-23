#pragma once

// The news sellers' data (the GameCube release's evt_johoya.c): the news a seller can tell for
// the current story progress, built from one of the news tables by DataAlloc, and the read flags
// of each table (PouchData::johoyaSaveData).

#include "as/string.h"
#include "types.h"

namespace johoya {

// One piece of news the news seller can tell (0x18 bytes; the GameCube release's InformantInfo).
struct Entry {
    u16 m_Flags;         // ENTRY_READ
    s16 m_EventNo;       // 0x02: the number of the story event the news needs
    const char* m_Title; // 0x08: the label of its title
    // FIXME: always 9; the GameCube release's tagEndPos, its meaning is not known.
    s16 m_Kind;          // 0x10
    s16 m_Cost;          // 0x12: the coins it costs (always 5)
    s16 m_No;            // 0x14: its index in the table, its bit in the read flags
    u8 pad_16[0x18 - 0x16];
};
static_assert(sizeof(Entry) == 0x18, "Entry layout");
static_assert(offsetof(Entry, m_No) == 0x14, "Entry layout");
const u16 ENTRY_READ = 0x1;

// Eight read flags (a byte of Data::m_ReadFlags).
struct Flags {
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

// The read flags of Keti's, the perfect and Luigi's news, at these byte offsets of m_ReadFlags.
const s32 FLAGS_KETI = 0x0;
const s32 FLAGS_PERFECT = 0xd;
const s32 FLAGS_LUIGI = 0x1a;

// The length of the label prefix DataAlloc keeps.
const s32 PREFIX_LENGTH = 0x40;

// The news of the current visit (0x7102607e70; filled by DataAlloc).
struct Data {
    Entry* m_Entries;
    s32 m_Count;  // 0x08
    // The table's label prefix ("jketi_code", ...), as DataAlloc was given it. DataFree clears its
    // first character.
    char m_Prefix[PREFIX_LENGTH];  // 0x0c
    u8 pad_4c[0x50 - 0x4c];
    // A buffer of 0x40 characters after the entries, for the labels the lookups make.
    char* m_Label;  // 0x50
    s32 m_Index;    // 0x58: the news being told
    u8 pad_5c[0x60 - 0x5c];
    Flags* m_ReadFlags;  // 0x60
};
static_assert(sizeof(Data) == 0x68, "Data layout");
static_assert(offsetof(Data, m_ReadFlags) == 0x60, "Data layout");

extern Data g_Data;

// One news of a news table (0x20 bytes): its label, title, list label and the story event it
// needs. A table ends with an entry of nulls.
struct NewsEntry {
    const char* code;   // "jketi_code_0000"
    const char* title;  // "jketi_title_0000"
    const char* list;   // "jketi_list_0000"
    const char* event;  // the story event, "STG0_00"
};
static_assert(sizeof(NewsEntry) == 0x20, "NewsEntry layout");

// Keti's news table (0x7100ef5ea0).
extern NewsEntry g_KetiNews[];

// The table of the perfect news (0x7100ef5c80).
extern NewsEntry g_PerfectNews[];

// Loads the news (0x71009b6820), makes the label, title and price of the `labelIndex`th new one
// (0x71009b6be0) and the label of the `labelIndex`th old one (0x71009b6d90).
void DataAlloc(as::string& meshead);
bool MakeKetiNewjohoLabel(s32 labelIndex, as::string& retLabel, as::string& retTitle, s32& retCostCoin);
as::string GetKetiOldjohoLabel(s32 labelIndex);

// Flag `no` of `flags` (0x71009b6b40).
s32 GetFlag(const Flags* flags, s16 no);

}  // namespace johoya
