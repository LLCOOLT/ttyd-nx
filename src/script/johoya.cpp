// The script namespace `johoya`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "script/johoya.h"

namespace johoya {

// FIXME: main inlines GetFlag (0x71009b6b40) in this file.
// Sets flag `no`: the bit's mask and position per case (as GetFlag), then the bit cleared and
// added back (main's `and` with the inverted mask, then `add` of 1 << shift).
static void SetFlag(Flags* flags, s16 no) {
    u32 shift;
    u32 mask;
    switch (no & 7) {
    case 0:
        mask = 0x01;
        shift = 0;
        break;
    case 1:
        mask = 0x02;
        shift = 1;
        break;
    case 2:
        mask = 0x04;
        shift = 2;
        break;
    case 3:
        mask = 0x08;
        shift = 3;
        break;
    case 4:
        mask = 0x10;
        shift = 4;
        break;
    case 5:
        mask = 0x20;
        shift = 5;
        break;
    case 6:
        mask = 0x40;
        shift = 6;
        break;
    case 7:
        mask = 0x80;
        shift = 7;
        break;
    }
    u8& byte = reinterpret_cast<u8&>(flags[no / 8]);
    byte = (byte & ~mask) + (1 << shift);
}

// Whether flag `no` is set.
// FAKE: main inlines johoya::GetFlag (muj_10.cpp) here; this copy differs from it only in the
// result's type. The u16 cast makes InstCombine do the tail in 16 bits after the last Reassociate
// pass, so the byte stays a zext (lower complexity) and the mask phi keeps the left operand of the
// `and`, and the 16-bit shift phi is never forwarded from the i32 switch condition (main's `and
// w16` index, constants per case).
static s32 GetFlagLocal(const Flags* flags, s16 no) {
    u32 shift;
    u32 mask;
    switch (no & 7) {
    case 0:
        mask = 0x01;
        shift = 0;
        break;
    case 1:
        mask = 0x02;
        shift = 1;
        break;
    case 2:
        mask = 0x04;
        shift = 2;
        break;
    case 3:
        mask = 0x08;
        shift = 3;
        break;
    case 4:
        mask = 0x10;
        shift = 4;
        break;
    case 5:
        mask = 0x20;
        shift = 5;
        break;
    case 6:
        mask = 0x40;
        shift = 6;
        break;
    case 7:
        mask = 0x80;
        shift = 7;
        break;
    }
    return static_cast<u16>((mask & reinterpret_cast<const u8*>(flags)[no / 8]) >> shift);
}

}  // namespace johoya

static void DataAlloc(as::string& meshead) {
    as::Context::current()->done();
    johoya::DataAlloc(meshead);
}

// Frees the list of news.
static void DataFree() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    if (data.m_Entries != nullptr) {
        g_ScriptAllocator.Free(data.m_Entries);
        data.m_Entries = nullptr;
        data.m_Count = 0;
        data.m_Prefix[0] = '\0';
    }
}

// How many of the news Mario has not bought yet.
// 0x7100a768c0
static s32 GetKetiNewjohoCount() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    s32 count = 0;
    for (s32 i = 0; i < data.m_Count; i++) {
        if (johoya::GetFlagLocal(data.m_ReadFlags + johoya::FLAGS_KETI, data.m_Entries[i].m_No) == 0) {
            count++;
        }
    }
    return count;
}

// How many of the news Mario has bought before.
// 0x7100a76a40
static s32 GetKetiOldspeakCount() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    s32 count = 0;
    for (s32 i = 0; i < data.m_Count; i++) {
        if (johoya::GetFlagLocal(data.m_ReadFlags + johoya::FLAGS_KETI, data.m_Entries[i].m_No) != 0) {
            count++;
        }
    }
    return count;
}

// The label, title and price of the news number `labelIndex` among those not bought yet. Returns
// whether there is one.
static bool MakeKetiNewjohoLabel(s32 labelIndex, as::string& retLabel, as::string& retTitle, s32& retCostCoin) {
    as::Context::current()->done();
    return johoya::MakeKetiNewjohoLabel(labelIndex, retLabel, retTitle, retCostCoin);
}

// Notes that the news chosen last has been bought.
// 0x7100a76ca0
static void SetKetiNewjohoReadFlag() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    johoya::Flags* flags = data.m_ReadFlags + johoya::FLAGS_KETI;
    s32 index = data.m_Index;
    johoya::SetFlag(flags, data.m_Entries[index].m_No);
    data.m_Entries[index].m_Flags |= johoya::ENTRY_READ;
}

// The label of the news number `labelIndex` among those bought before, for telling it once more.
static as::string GetKetiOldjohoLabel(s32 labelIndex) {
    as::Context::current()->done();
    return johoya::GetKetiOldjohoLabel(labelIndex);
}

// Notes that the old news chosen last has been told, so that it is not offered again on this visit.
// 0x7100a76e90
static void SetKetiOldjohoReadFlag() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    s32 index = data.m_Index;
    data.m_Entries[index].m_Flags |= johoya::ENTRY_READ;
}

// Notes that the complete news chosen last has been told. It costs nothing from then on.
// 0x7100a76f60
static void SetPerfectNewjohoReadFlag() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    johoya::Flags* flags = data.m_ReadFlags + johoya::FLAGS_PERFECT;
    s32 index = data.m_Index;
    johoya::SetFlag(flags, data.m_Entries[index].m_No);
}

// Notes that Luigi has told the story chosen last.
// 0x7100a77070
static void SetLuigiNewjohoReadFlag() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    johoya::Flags* flags = data.m_ReadFlags + johoya::FLAGS_LUIGI;
    s32 index = data.m_Index;
    johoya::SetFlag(flags, data.m_Entries[index].m_No);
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
