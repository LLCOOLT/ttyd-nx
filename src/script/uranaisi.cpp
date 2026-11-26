// The script namespace `uranaisi`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "msg/manager.h"
#include "script/game.h"
#include "pouch/switch.h"
#include "pouch/pouch.h"
#include <cstdio>

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace uranaisi_native {
HIDDEN void TableClear();
}  // namespace uranaisi_native

using namespace uranaisi_native;


namespace uranaisi {

// One fortune the fortune teller can tell (6 bytes).
struct Entry {
    u8 pad_0[0x4];
    s16 m_No;  // the number in its message labels (<prefix>_%04d)
};

// The fortunes of the current visit (0x71026110d0; filled by DataAlloc).
struct Data {
    Entry* m_Entries;
    s32 m_Count;  // GetNextCount
    u8 pad_c[0x10 - 0xc];
    const char* m_Prefix;  // the message label prefix
    char* m_Label;         // the label last made
    s32 m_Index;           // the fortune being told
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

}  // namespace uranaisi

static void DataAlloc(s32 mode, as::string& meshead) {
    as::Context::current()->done();
    uranaisi::DataAlloc(mode, meshead);
}

static void DataFree() {
    as::Context::current()->done();
    uranaisi::Data& data = uranaisi::g_Data;
    if (data.m_Entries != nullptr) {
        g_ScriptAllocator.Free(data.m_Entries);
        data.m_Entries = nullptr;
        data.m_Count = 0;
        data.m_Prefix = nullptr;
        data.m_Label = nullptr;
        data.m_Index = 0;
    }
}


static s32 GetNextCountRemain() {
    as::Context::current()->done();
    return uranaisi::GetNextCountRemain();
}

static s32 GetNextCount() {
    as::Context::current()->done();
    return uranaisi::g_Data.m_Count;
}

static as::string GetNextLabel(s32 speakNo) {
    as::Context::current()->done();
    uranaisi::Data& data = uranaisi::g_Data;
    pouch::g_Switch->setGsw("GSW_URANAI_NEXT_NUM", data.m_Entries[speakNo].m_No);
    sprintf(data.m_Label, "%s_%04d", data.m_Prefix, data.m_Entries[speakNo].m_No);
    return data.m_Label;
}

static s32 GetStarpieceCount() {
    as::Context::current()->done();
    uranaisi::Data& data = uranaisi::g_Data;
    s32 count = 0;
    for (s64 i = 0; i < data.m_Count; i++) {
        char label[128];
        sprintf(label, "%s_%04d", "un_starpiece", data.m_Entries[i].m_No);
        if (!msg::GetReadFlag(label)) {
            count++;
        }
    }
    return count;
}

static s32 GetStarpieceCountRemain() {
    as::Context::current()->done();
    return uranaisi::GetStarpieceCountRemain();
}

static as::string GetStarpieceLabel(s32 speakNo) {
    as::Context::current()->done();
    return uranaisi::GetStarpieceLabel(speakNo);
}

static void SetStarpieceReadFlag() {
    as::Context::current()->done();
    s32 index = uranaisi::g_Data.m_Index;
    char label[128];
    sprintf(label, "%s_%04d", "un_starpiece", uranaisi::g_Data.m_Entries[index].m_No);
    msg::SetReadFlag(label);
}

static s32 GetSupercoinCountRemain() {
    as::Context::current()->done();
    return uranaisi::GetSupercoinCountRemain();
}

static s32 GetSupercoinCount() {
    as::Context::current()->done();
    uranaisi::Data& data = uranaisi::g_Data;
    s32 count = 0;
    for (s64 i = 0; i < data.m_Count; i++) {
        char label[128];
        sprintf(label, "%s_%04d", "un_supercoin", data.m_Entries[i].m_No);
        if (!msg::GetReadFlag(label)) {
            count++;
        }
    }
    return count;
}

static as::string GetSupercoinLabel(s32 speakNo) {
    as::Context::current()->done();
    return uranaisi::GetSupercoinLabel(speakNo);
}

static void SetSupercoinReadFlag() {
    as::Context::current()->done();
    s32 index = uranaisi::g_Data.m_Index;
    char label[128];
    sprintf(label, "%s_%04d", "un_supercoin", uranaisi::g_Data.m_Entries[index].m_No);
    msg::SetReadFlag(label);
}

static s32 GetPrice(s32 mode) {
    as::Context::current()->done();
    if (mode == 0) {
        return pouch::g_PouchData->level * 2;
    }
    return uranaisi::g_Prices[mode];
}

const s32 MODE_NEXT = 0;  // 0x7100d507c0
const s32 MODE_STARPIECE = 1;  // 0x7100d507c4
const s32 MODE_SUPERCOIN = 2;  // 0x7100d507c8

// The script API of namespace `uranaisi`.
static as::RegisterGlobalProperty s_MODE_NEXT("uranaisi", "const as_s32 MODE_NEXT", &MODE_NEXT);
static as::RegisterGlobalProperty s_MODE_STARPIECE("uranaisi", "const as_s32 MODE_STARPIECE", &MODE_STARPIECE);
static as::RegisterGlobalProperty s_MODE_SUPERCOIN("uranaisi", "const as_s32 MODE_SUPERCOIN", &MODE_SUPERCOIN);
static as::RegisterGlobalFunction s_DataAlloc("uranaisi", asFUNCTION(DataAlloc), "void DataAlloc(int mode, as::string& meshead)");
static as::RegisterGlobalFunction s_DataFree("uranaisi", asFUNCTION(DataFree), "void DataFree()");
static as::RegisterGlobalFunction s_TableClear("uranaisi", asFUNCTION(TableClear), "void TableClear()");
static as::RegisterGlobalFunction s_GetNextCountRemain("uranaisi", asFUNCTION(GetNextCountRemain), "int GetNextCountRemain()");
static as::RegisterGlobalFunction s_GetNextCount("uranaisi", asFUNCTION(GetNextCount), "int GetNextCount()");
static as::RegisterGlobalFunction s_GetNextLabel("uranaisi", asFUNCTION(GetNextLabel), "as::string GetNextLabel(int speakNo)");
static as::RegisterGlobalFunction s_GetStarpieceCount("uranaisi", asFUNCTION(GetStarpieceCount), "int GetStarpieceCount()");
static as::RegisterGlobalFunction s_GetStarpieceCountRemain("uranaisi", asFUNCTION(GetStarpieceCountRemain), "int GetStarpieceCountRemain()");
static as::RegisterGlobalFunction s_GetStarpieceLabel("uranaisi", asFUNCTION(GetStarpieceLabel), "as::string GetStarpieceLabel(int speakNo)");
static as::RegisterGlobalFunction s_SetStarpieceReadFlag("uranaisi", asFUNCTION(SetStarpieceReadFlag), "void SetStarpieceReadFlag()");
static as::RegisterGlobalFunction s_GetSupercoinCountRemain("uranaisi", asFUNCTION(GetSupercoinCountRemain), "int GetSupercoinCountRemain()");
static as::RegisterGlobalFunction s_GetSupercoinCount("uranaisi", asFUNCTION(GetSupercoinCount), "int GetSupercoinCount()");
static as::RegisterGlobalFunction s_GetSupercoinLabel("uranaisi", asFUNCTION(GetSupercoinLabel), "as::string GetSupercoinLabel(int speakNo)");
static as::RegisterGlobalFunction s_SetSupercoinReadFlag("uranaisi", asFUNCTION(SetSupercoinReadFlag), "void SetSupercoinReadFlag()");
static as::RegisterGlobalFunction s_GetPrice("uranaisi", asFUNCTION(GetPrice), "int GetPrice(int mode)");
