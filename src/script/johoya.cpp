// The script namespace `johoya`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "script/johoya.h"

namespace johoya {

// FIXME: main inlines GetFlag (0x71009b6b40) in this file.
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
        data.m_Prefix[0] = '\0';
    }
}

// 0x7100a768c0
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

// 0x7100a76a40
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

// 0x7100a76ca0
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

// 0x7100a76e90
static void SetKetiOldjohoReadFlag() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    s32 index = data.m_Index;
    data.m_Entries[index].m_Flags |= johoya::ENTRY_READ;
}

// 0x7100a76f60
static void SetPerfectNewjohoReadFlag() {
    as::Context::current()->done();
    johoya::Data& data = johoya::g_Data;
    johoya::SetFlag(data.m_ReadFlags + johoya::FLAGS_PERFECT, data.m_Entries[data.m_Index].m_No);
}

// 0x7100a77070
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
