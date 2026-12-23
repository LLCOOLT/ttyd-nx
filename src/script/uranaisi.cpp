// The script API of namespace `uranaisi`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "msg/manager.h"
#include "script/game.h"
#include "pouch/switch.h"
#include "pouch/pouch.h"
#include <cstdio>

#include <cstring>
#include "as/manager.h"
#include "fs/elf_file.h"
#include "pouch/gsw_event.h"
#include "wld/fld/data/ui_data.h"
#include "wld/manager.h"
#include "wld/res/res.h"
#include "script/uranaisi.h"

/** Collects what the fortune teller can tell in `mode`; `meshead` starts the message labels. */
static void DataAlloc(s32 mode, as::string& meshead) {
    as::Context::current()->done();
    uranaisi::DataAlloc(mode, meshead);
}

/** Frees what DataAlloc collected. */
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


/** Clears the flags of the star pieces and shine sprites already told. */
static void TableClear() {
    as::Context::current()->done();
    wld::fld::data::ClearStarpieceFlags();
    wld::fld::data::ClearShineFlags();
}

/** How many hints on where to go next are left. */
static s32 GetNextCountRemain() {
    as::Context::current()->done();
    return uranaisi::GetNextCountRemain();
}

/** How many hints on where to go next there are. */
static s32 GetNextCount() {
    as::Context::current()->done();
    return uranaisi::g_Data.m_Count;
}

/** The message of hint `speakNo` on where to go next; the switch GSW_URANAI_NEXT_NUM keeps its number. */
static as::string GetNextLabel(s32 speakNo) {
    as::Context::current()->done();
    uranaisi::Data& data = uranaisi::g_Data;
    pouch::g_Switch->setGsw("GSW_URANAI_NEXT_NUM", data.m_Entries[speakNo].m_No);
    sprintf(data.m_Label, "%s_%04d", data.m_Prefix, data.m_Entries[speakNo].m_No);
    return data.m_Label;
}

/** How many of the collected star piece hints were not read yet. */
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

/** How many star piece hints are left. */
static s32 GetStarpieceCountRemain() {
    as::Context::current()->done();
    return uranaisi::GetStarpieceCountRemain();
}

/** The message of star piece hint `speakNo`. */
static as::string GetStarpieceLabel(s32 speakNo) {
    as::Context::current()->done();
    return uranaisi::GetStarpieceLabel(speakNo);
}

/** Marks the star piece hint just told as read. */
static void SetStarpieceReadFlag() {
    as::Context::current()->done();
    s32 index = uranaisi::g_Data.m_Index;
    char label[128];
    sprintf(label, "%s_%04d", "un_starpiece", uranaisi::g_Data.m_Entries[index].m_No);
    msg::SetReadFlag(label);
}

/** How many shine sprite hints are left. */
static s32 GetSupercoinCountRemain() {
    as::Context::current()->done();
    return uranaisi::GetSupercoinCountRemain();
}

/** How many of the collected shine sprite hints were not read yet. */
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

/** The message of shine sprite hint `speakNo`. */
static as::string GetSupercoinLabel(s32 speakNo) {
    as::Context::current()->done();
    return uranaisi::GetSupercoinLabel(speakNo);
}

/** Marks the shine sprite hint just told as read. */
static void SetSupercoinReadFlag() {
    as::Context::current()->done();
    s32 index = uranaisi::g_Data.m_Index;
    char label[128];
    sprintf(label, "%s_%04d", "un_supercoin", uranaisi::g_Data.m_Entries[index].m_No);
    msg::SetReadFlag(label);
}

/** The price of a reading of kind `mode`; kind 0 costs twice Mario's level. */
static s32 GetPrice(s32 mode) {
    as::Context::current()->done();
    if (mode == 0) {
        return pouch::g_PouchData->level * 2;
    }
    return uranaisi::g_Prices[mode];
}

/** The script API of namespace `uranaisi`. */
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
