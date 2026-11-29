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

#include <cstring>
#include "as/manager.h"
#include "fs/elf_file.h"
#include "pouch/gsw_event.h"
#include "wld/fld/data/ui_data.h"
#include "wld/manager.h"
#include "wld/res/res.h"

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

// The GSWF flags of the star pieces (0x7100f02d58) and the shine sprites (0x7100f03080) the
// fortune teller can tell of.
const s32 STARPIECE_FLAG_NUM = 100;
const s32 SHINE_FLAG_NUM = 42;
extern const char* const g_StarpieceFlags[STARPIECE_FLAG_NUM];
extern const char* const g_ShineFlags[SHINE_FLAG_NUM];

// The index of `flag` in `flags`, or -1.
inline s32 FindFlag(const char* flag, const char* const* flags, s32 num) {
    for (s32 i = 0; i < num; i++) {
        if (std::strcmp(flag, flags[i]) == 0) {
            return i;
        }
    }
    return -1;
}

// A table of data_ui.elf, or null.
inline const void* GetUiTable(const char* name) {
    fs::ElfFile* file = ::g_Wld->m_UiData.getAs<wld::res::ResElf>()->m_File;
    if (file == nullptr) {
        return nullptr;
    }
    return file->getSymbol(name);
}
inline const wld::fld::data::UIUranaisiNextData* GetNextTable() {
    return static_cast<const wld::fld::data::UIUranaisiNextData*>(
        GetUiTable("wld::fld::data::s_UIUranaisiNextData"));
}
inline const wld::fld::data::UICollectData* GetStarpieceTable() {
    return static_cast<const wld::fld::data::UICollectData*>(
        GetUiTable("wld::fld::data::s_UIStarpieceData"));
}
inline const wld::fld::data::UICollectData* GetShineTable() {
    return static_cast<const wld::fld::data::UICollectData*>(GetUiTable("wld::fld::data::s_UIShineData"));
}

// The star pieces (MakeStarpieceTable) or shine sprites (MakeSupercoinTable) not found yet whose
// story event is reached and whose flag is one the current mode tells of; with `fill`, also
// writes them to g_Data.m_Entries. Returns their number.
s32 MakeStarpieceTable(bool fill);
s32 MakeSupercoinTable(bool fill);

// 0x7100a77360
void DataAlloc(s32 mode, as::string& meshead) {
    Data& data = g_Data;
    data.m_Mode = mode;
    data.m_Prefix = meshead.c_str();

    s32 count = 0;
    if (data.m_Mode == MODE_SUPERCOIN) {
        count = MakeSupercoinTable(false);
    } else if (data.m_Mode == MODE_STARPIECE) {
        count = MakeStarpieceTable(false);
    } else if (data.m_Mode == MODE_NEXT) {
        // The fortunes of the latest story event reached that has any.
        pouch::GswEvent event;
        s32 now = event.get_no();
        data.m_NextEvent = -1;
        const wld::fld::data::UIUranaisiNextData* table = GetNextTable();
        if (table != nullptr && table->event != nullptr) {
            s64 num = 0;
            while (table[num].event != nullptr) {
                num++;
            }
            for (s64 i = 0; i < num; i++) {
                s32 no = pouch::GetGswEventNo(GetNextTable()[i].event, 0);
                if (no != -1 && no <= now && data.m_NextEvent <= no) {
                    if (data.m_NextEvent < no) {
                        count = 0;
                        data.m_NextEvent = no;
                    }
                    count++;
                }
            }
        }
    }

    data.m_Count = count;
    data.m_Entries = static_cast<Entry*>(g_ScriptAllocator.Allocate(count * sizeof(Entry) + 0x40, 0x20));
    std::memset(data.m_Entries, 0, data.m_Count * sizeof(Entry) + 0x40);
    data.m_Label = reinterpret_cast<char*>(data.m_Entries + data.m_Count);

    if (data.m_Mode == MODE_SUPERCOIN) {
        MakeSupercoinTable(true);
    } else if (data.m_Mode == MODE_STARPIECE) {
        MakeStarpieceTable(true);
    } else if (data.m_Mode == MODE_NEXT) {
        pouch::GswEvent event;
        event.get_no();
        if (data.m_NextEvent == -1) {
            return;
        }
        const wld::fld::data::UIUranaisiNextData* table = GetNextTable();
        if (table == nullptr || table->event == nullptr) {
            return;
        }
        s64 num = 0;
        while (table[num].event != nullptr) {
            num++;
        }
        s32 n = 0;
        for (s64 i = 0; i < num; i++) {
            const wld::fld::data::UIUranaisiNextData& next = GetNextTable()[i];
            s32 no = pouch::GetGswEventNo(next.event, 0);
            if (no != -1 && no == data.m_NextEvent) {
                data.m_Entries[n].m_EventNo = no;
                data.m_Entries[n].m_No = next.no;
                n++;
            }
        }
    }
}

// 0x7100a776b0
s32 GetNextCountRemain() {
    pouch::GswEvent event;
    s32 now = event.get_no();
    const wld::fld::data::UIUranaisiNextData* table = GetNextTable();
    if (table == nullptr || table->event == nullptr) {
        return 0;
    }
    s64 num = 0;
    while (table[num].event != nullptr) {
        num++;
    }
    s32 count = 0;
    for (s64 i = 0; i < num; i++) {
        const wld::fld::data::UIUranaisiNextData& next = GetNextTable()[i];
        s32 no = pouch::GetGswEventNo(next.event, 0);
        if (no == now) {
            // Told at the current event: left while its message is unread.
            char label[128];
            sprintf(label, "%s_%04d", g_Data.m_Prefix, next.no);
            count += !msg::GetReadFlag(label);
        } else {
            // A later event's: still to come.
            count += now < no;
        }
    }
    return count;
}

// The fortunes of a collection table left to tell: those not found yet whose story event is
// still to come or whose message (<prefix>_<index>) is unread.
inline s32 GetCollectCountRemain(const wld::fld::data::UICollectData* (*getTable)(), const char* prefix) {
    pouch::GswEvent event;
    s32 now = event.get_no();
    const wld::fld::data::UICollectData* table = getTable();
    if (table == nullptr || table->flag == nullptr) {
        return 0;
    }
    s64 num = 0;
    while (table[num].flag != nullptr) {
        num++;
    }
    s32 count = 0;
    u32 index = 0;
    for (s64 i = 0; i < num; i++, index++) {
        const wld::fld::data::UICollectData* entries = getTable();
        const wld::fld::data::UICollectData* entry = entries != nullptr ? &entries[i] : nullptr;
        if (pouch::g_Switch->getGswf(entry->flag)) {
            continue;
        }
        s32 no = pouch::GetGswEventNo(entry->event, 0);
        if (now < no) {
            count++;
        } else {
            char label[128];
            sprintf(label, "%s_%04d", prefix, index);
            count += !msg::GetReadFlag(label);
        }
    }
    return count;
}

// 0x7100a77820
s32 GetStarpieceCountRemain() { return GetCollectCountRemain(GetStarpieceTable, "un_starpiece"); }

// 0x7100a779c0
s32 GetSupercoinCountRemain() { return GetCollectCountRemain(GetShineTable, "un_supercoin"); }

// The label of the `speakNo`th fortune of the visit whose message (<prefix>_<no>) is unread
// (`read` false; it becomes the one being told) or read (`read` true), or "".
inline as::string GetCollectLabel(s32 speakNo, bool read, const char* prefix,
                                  const wld::fld::data::UICollectData* (*getTable)()) {
    Data& data = g_Data;
    s32 n = 0;
    for (s64 i = 0; i < data.m_Count; i++) {
        char label[128];
        sprintf(label, "%s_%04d", prefix, data.m_Entries[i].m_No);
        if (msg::GetReadFlag(label) != read) {
            continue;
        }
        if (n == speakNo) {
            if (!read) {
                data.m_Index = i;
            }
            s16 no = data.m_Entries[i].m_No;
            const wld::fld::data::UICollectData* table = getTable();
            if (table == nullptr) {
                return as::string("");
            }
            return as::string(table[no].label);
        }
        n++;
    }
    if (read) {
        return as::string("");
    }
    data.m_Label[0] = '\0';
    return as::string(data.m_Label);
}

// 0x7100a77b60
as::string GetStarpieceLabel(s32 speakNo) {
    return GetCollectLabel(speakNo, false, "un_starpiece", GetStarpieceTable);
}

// The label of the `speakNo`th star piece fortune already told (not registered).
// 0x7100a77ca0
as::string GetStarpieceReadLabel(s32 speakNo) {
    return GetCollectLabel(speakNo, true, "un_starpiece", GetStarpieceTable);
}

// 0x7100a77dc0
as::string GetSupercoinLabel(s32 speakNo) {
    return GetCollectLabel(speakNo, false, "un_supercoin", GetShineTable);
}

// The same for the shine sprites (not registered).
// 0x7100a77f00
as::string GetSupercoinReadLabel(s32 speakNo) {
    return GetCollectLabel(speakNo, true, "un_supercoin", GetShineTable);
}

inline s32 MakeCollectTable(bool fill, const wld::fld::data::UICollectData* (*getTable)()) {
    pouch::GswEvent event;
    s32 now = event.get_no();
    const wld::fld::data::UICollectData* table = getTable();
    if (table == nullptr || table->flag == nullptr) {
        return 0;
    }
    s64 last = -1;
    while (table[last + 1].flag != nullptr) {
        last++;
    }
    s32 count = 0;
    for (s64 i = 0;; i++) {
        const wld::fld::data::UICollectData* entries = getTable();
        const wld::fld::data::UICollectData* entry = entries != nullptr ? &entries[i] : nullptr;
        if (!pouch::g_Switch->getGswf(entry->flag)) {
            s32 no = pouch::GetGswEventNo(entry->event, 0);
            if (no != -1 && no <= now) {
                s32 found = -1;
                if (g_Data.m_Mode == MODE_STARPIECE) {
                    found = FindFlag(entry->flag, g_StarpieceFlags, STARPIECE_FLAG_NUM);
                } else if (g_Data.m_Mode == MODE_SUPERCOIN) {
                    found = FindFlag(entry->flag, g_ShineFlags, SHINE_FLAG_NUM);
                }
                if (found != -1) {
                    if (fill) {
                        g_Data.m_Entries[count].m_EventNo = no;
                        g_Data.m_Entries[count].m_No = i;
                    }
                    count++;
                }
            }
        }
        if (i == last) {
            return count;
        }
    }
}

// 0x7100a78020
s32 MakeStarpieceTable(bool fill) { return MakeCollectTable(fill, GetStarpieceTable); }

// 0x7100a78260
s32 MakeSupercoinTable(bool fill) { return MakeCollectTable(fill, GetShineTable); }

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


// 0x7100a78640
static void TableClear() {
    as::Context::current()->done();
    wld::fld::data::ClearStarpieceFlags();
    wld::fld::data::ClearShineFlags();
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
