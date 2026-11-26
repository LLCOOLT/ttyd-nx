// The script namespace `johoya`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

namespace johoya {

// One piece of news the news seller can tell (0x18 bytes).
struct Entry {
    u16 m_Flags;  // ENTRY_READ
    u8 pad_2[0x14 - 0x2];
    s16 m_No;  // its bit in the read flags
    u8 pad_16[0x18 - 0x16];
};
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

// The news of the current visit (0x7102607e70; filled by DataAlloc).
struct Data {
    Entry* m_Entries;
    s32 m_Count;
    bool m_Loaded;
    u8 pad_d[0x58 - 0xd];
    s32 m_Index;  // the news being told
    u8 pad_5c[0x60 - 0x5c];
    Flags* m_ReadFlags;
};

extern Data g_Data;

// Loads the news (0x71009b6820), makes the label, title and price of the `labelIndex`th new one
// (0x71009b6be0) and the label of the `labelIndex`th old one (0x71009b6d90).
void DataAlloc(as::string& meshead);
bool MakeKetiNewjohoLabel(s32 labelIndex, as::string& retLabel, as::string& retTitle, s32& retCostCoin);
as::string GetKetiOldjohoLabel(s32 labelIndex);

// Flag `no` of `flags`.
static u8 GetFlag(const Flags* flags, s16 no) {
    const Flags& byte = flags[no / 8];
    switch (no & 7) {
    case 0:
        return byte.bit0;
    case 1:
        return byte.bit1;
    case 2:
        return byte.bit2;
    case 3:
        return byte.bit3;
    case 4:
        return byte.bit4;
    case 5:
        return byte.bit5;
    case 6:
        return byte.bit6;
    default:
        return byte.bit7;
    }
}

static void SetFlag(Flags* flags, s16 no) {
    Flags& byte = flags[no / 8];
    switch (no & 7) {
    case 0:
        byte.bit0 = 1;
        break;
    case 1:
        byte.bit1 = 1;
        break;
    case 2:
        byte.bit2 = 1;
        break;
    case 3:
        byte.bit3 = 1;
        break;
    case 4:
        byte.bit4 = 1;
        break;
    case 5:
        byte.bit5 = 1;
        break;
    case 6:
        byte.bit6 = 1;
        break;
    default:
        byte.bit7 = 1;
        break;
    }
}

}  // namespace johoya

static void DataAlloc(as::string& meshead) {
    as::Context::current()->done();
    johoya::DataAlloc(meshead);
}

static void DataFree() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    if (data.m_Entries != nullptr) {
        g_ScriptAllocator.Free(data.m_Entries);
        data.m_Entries = nullptr;
        data.m_Count = 0;
        data.m_Loaded = false;
    }
}

static s32 GetKetiNewjohoCount() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    s32 count = 0;
    for (s32 i = 0; i < data.m_Count; i++) {
        if (johoya::GetFlag(data.m_ReadFlags + johoya::FLAGS_KETI, data.m_Entries[i].m_No) == 0) {
            count++;
        }
    }
    return count;
}

static s32 GetKetiOldspeakCount() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    s32 count = 0;
    for (s32 i = 0; i < data.m_Count; i++) {
        if (johoya::GetFlag(data.m_ReadFlags + johoya::FLAGS_KETI, data.m_Entries[i].m_No) != 0) {
            count++;
        }
    }
    return count;
}

static bool MakeKetiNewjohoLabel(s32 labelIndex, as::string& retLabel, as::string& retTitle, s32& retCostCoin) {
    as::Context::current()->done();
    return johoya::MakeKetiNewjohoLabel(labelIndex, retLabel, retTitle, retCostCoin);
}

static void SetKetiNewjohoReadFlag() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    johoya::SetFlag(data.m_ReadFlags + johoya::FLAGS_KETI, data.m_Entries[data.m_Index].m_No);
    data.m_Entries[data.m_Index].m_Flags |= johoya::ENTRY_READ;
}

static as::string GetKetiOldjohoLabel(s32 labelIndex) {
    as::Context::current()->done();
    return johoya::GetKetiOldjohoLabel(labelIndex);
}

static void SetKetiOldjohoReadFlag() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    data.m_Entries[data.m_Index].m_Flags |= johoya::ENTRY_READ;
}

static void SetPerfectNewjohoReadFlag() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    johoya::SetFlag(data.m_ReadFlags + johoya::FLAGS_PERFECT, data.m_Entries[data.m_Index].m_No);
}

static void SetLuigiNewjohoReadFlag() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    johoya::SetFlag(data.m_ReadFlags + johoya::FLAGS_LUIGI, data.m_Entries[data.m_Index].m_No);
}

// The script API of namespace `johoya`.
static as::RegisterGlobalFunction s_DataAlloc("johoya", asFUNCTION(DataAlloc), "void DataAlloc(as::string& meshead)");
static as::RegisterGlobalFunction s_DataFree("johoya", asFUNCTION(DataFree), "void DataFree()");
static as::RegisterGlobalFunction s_GetKetiNewjohoCount("johoya", asFUNCTION(GetKetiNewjohoCount), "as_s32 GetKetiNewjohoCount()");
static as::RegisterGlobalFunction s_GetKetiOldspeakCount("johoya", asFUNCTION(GetKetiOldspeakCount), "as_s32 GetKetiOldspeakCount()");
static as::RegisterGlobalFunction s_MakeKetiNewjohoLabel("johoya", asFUNCTION(MakeKetiNewjohoLabel), "bool MakeKetiNewjohoLabel(int labelIndex, as::string& retLabel, as::string& retTitle, int& retCostCoin)");
static as::RegisterGlobalFunction s_SetKetiNewjohoReadFlag("johoya", asFUNCTION(SetKetiNewjohoReadFlag), "void SetKetiNewjohoReadFlag()");
static as::RegisterGlobalFunction s_GetKetiOldjohoLabel("johoya", asFUNCTION(GetKetiOldjohoLabel), "as::string GetKetiOldjohoLabel(int labelIndex)");
static as::RegisterGlobalFunction s_SetKetiOldjohoReadFlag("johoya", asFUNCTION(SetKetiOldjohoReadFlag), "void SetKetiOldjohoReadFlag()");
static as::RegisterGlobalFunction s_SetPerfectNewjohoReadFlag("johoya", asFUNCTION(SetPerfectNewjohoReadFlag), "void SetPerfectNewjohoReadFlag()");
static as::RegisterGlobalFunction s_SetLuigiNewjohoReadFlag("johoya", asFUNCTION(SetLuigiNewjohoReadFlag), "void SetLuigiNewjohoReadFlag()");
