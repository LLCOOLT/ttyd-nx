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
#include "script/uranaisi.h"

namespace uranaisi {

Data g_Data;

// The GSWF flags of the star pieces and the shine sprites the
// fortune teller can tell of.
const s32 STARPIECE_FLAG_NUM = 100;
const s32 SHINE_FLAG_NUM = 42;
const char* const g_StarpieceFlags[STARPIECE_FLAG_NUM] = {
    "GSWF_STARPIECE_00",
    "GSWF_STARPIECE_01",
    "GSWF_STARPIECE_02",
    "GSWF_STARPIECE_03",
    "GSWF_STARPIECE_04",
    "GSWF_STARPIECE_05",
    "GSWF_STARPIECE_06",
    "GSWF_STARPIECE_07",
    "GSWF_STARPIECE_08",
    "GSWF_STARPIECE_09",
    "GSWF_STARPIECE_10",
    "GSWF_STARPIECE_11",
    "GSWF_STARPIECE_12",
    "GSWF_STARPIECE_13",
    "GSWF_STARPIECE_14",
    "GSWF_STARPIECE_15",
    "GSWF_STARPIECE_16",
    "GSWF_STARPIECE_17",
    "GSWF_STARPIECE_18",
    "GSWF_STARPIECE_19",
    "GSWF_STARPIECE_20",
    "GSWF_STARPIECE_21",
    "GSWF_STARPIECE_22",
    "GSWF_STARPIECE_23",
    "GSWF_STARPIECE_24",
    "GSWF_STARPIECE_25",
    "GSWF_STARPIECE_26",
    "GSWF_STARPIECE_27",
    "GSWF_STARPIECE_28",
    "GSWF_STARPIECE_29",
    "GSWF_STARPIECE_30",
    "GSWF_STARPIECE_31",
    "GSWF_STARPIECE_32",
    "GSWF_STARPIECE_33",
    "GSWF_STARPIECE_34",
    "GSWF_STARPIECE_35",
    "GSWF_STARPIECE_36",
    "GSWF_STARPIECE_37",
    "GSWF_STARPIECE_38",
    "GSWF_STARPIECE_39",
    "GSWF_STARPIECE_40",
    "GSWF_STARPIECE_41",
    "GSWF_STARPIECE_42",
    "GSWF_STARPIECE_43",
    "GSWF_STARPIECE_44",
    "GSWF_STARPIECE_45",
    "GSWF_STARPIECE_46",
    "GSWF_STARPIECE_47",
    "GSWF_STARPIECE_48",
    "GSWF_STARPIECE_49",
    "GSWF_STARPIECE_50",
    "GSWF_STARPIECE_51",
    "GSWF_STARPIECE_52",
    "GSWF_STARPIECE_53",
    "GSWF_STARPIECE_54",
    "GSWF_STARPIECE_55",
    "GSWF_STARPIECE_56",
    "GSWF_STARPIECE_57",
    "GSWF_STARPIECE_58",
    "GSWF_STARPIECE_59",
    "GSWF_STARPIECE_60",
    "GSWF_STARPIECE_61",
    "GSWF_STARPIECE_62",
    "GSWF_STARPIECE_63",
    "GSWF_STARPIECE_64",
    "GSWF_STARPIECE_65",
    "GSWF_STARPIECE_66",
    "GSWF_STARPIECE_67",
    "GSWF_STARPIECE_68",
    "GSWF_STARPIECE_69",
    "GSWF_STARPIECE_70",
    "GSWF_STARPIECE_71",
    "GSWF_STARPIECE_72",
    "GSWF_STARPIECE_73",
    "GSWF_STARPIECE_74",
    "GSWF_STARPIECE_75",
    "GSWF_STARPIECE_76",
    "GSWF_STARPIECE_77",
    "GSWF_STARPIECE_78",
    "GSWF_STARPIECE_79",
    "GSWF_STARPIECE_80",
    "GSWF_STARPIECE_81",
    "GSWF_STARPIECE_82",
    "GSWF_STARPIECE_83",
    "GSWF_STARPIECE_84",
    "GSWF_STARPIECE_85",
    "GSWF_STARPIECE_86",
    "GSWF_STARPIECE_87",
    "GSWF_STARPIECE_88",
    "GSWF_STARPIECE_89",
    "GSWF_STARPIECE_90",
    "GSWF_STARPIECE_91",
    "GSWF_STARPIECE_92",
    "GSWF_STARPIECE_93",
    "GSWF_STARPIECE_94",
    "GSWF_STARPIECE_95",
    "GSWF_STARPIECE_96",
    "GSWF_STARPIECE_97",
    "GSWF_STARPIECE_98",
    "GSWF_STARPIECE_99",
};
const char* const g_ShineFlags[SHINE_FLAG_NUM] = {
    "GSWF_SHINE_00",
    "GSWF_SHINE_01",
    "GSWF_SHINE_02",
    "GSWF_SHINE_03",
    "GSWF_SHINE_04",
    "GSWF_SHINE_05",
    "GSWF_SHINE_06",
    "GSWF_SHINE_07",
    "GSWF_SHINE_08",
    "GSWF_SHINE_09",
    "GSWF_SHINE_10",
    "GSWF_SHINE_11",
    "GSWF_SHINE_12",
    "GSWF_SHINE_13",
    "GSWF_SHINE_14",
    "GSWF_SHINE_15",
    "GSWF_SHINE_16",
    "GSWF_SHINE_17",
    "GSWF_SHINE_18",
    "GSWF_SHINE_19",
    "GSWF_SHINE_20",
    "GSWF_SHINE_21",
    "GSWF_SHINE_22",
    "GSWF_SHINE_23",
    "GSWF_SHINE_24",
    "GSWF_SHINE_25",
    "GSWF_SHINE_26",
    "GSWF_SHINE_27",
    "GSWF_SHINE_28",
    "GSWF_SHINE_29",
    "GSWF_SHINE_30",
    "GSWF_SHINE_31",
    "GSWF_SHINE_32",
    "GSWF_SHINE_33",
    "GSWF_SHINE_34",
    "GSWF_SHINE_35",
    "GSWF_SHINE_36",
    "GSWF_SHINE_37",
    "GSWF_SHINE_38",
    "GSWF_SHINE_39",
    "GSWF_SHINE_40",
    "GSWF_SHINE_41",
};

/** The index of `flag` in `flags`, or -1. */
inline s32 FindFlag(const char* flag, const char* const* flags, s32 num) {
    s32 i = 0;
    const char* f = flags[0];
    while (std::strcmp(flag, f) != 0) {
        // The entry after the last is read once, before the bound test.
        f = flags[++i];
        // FAKE: no code; the next name is read at the end of each pass, so that the first one stays a
        // constant.
        FAKE_VALUE(f);
        if (i >= num) {
            return -1;
        }
    }
    return i;
}

/** A table of data_ui.elf, or null. */
inline const void* GetUiTable(const char* name) {
    fs::ElfFile* file = ::g_Wld->m_UiData.getAs<wld::res::ResElf>()->m_File;
    if (file != nullptr) {
        if (const void* table = file->getSymbol(name)) {
            return table;
        }
    }
    return nullptr;
}

/** The table of hints on where to go next. */
inline const wld::fld::data::UIUranaisiNextData* GetNextTable() {
    return static_cast<const wld::fld::data::UIUranaisiNextData*>(
        GetUiTable("wld::fld::data::s_UIUranaisiNextData"));
}

/** The table of star piece hints. */
inline const wld::fld::data::UICollectData* GetStarpieceTable() {
    return static_cast<const wld::fld::data::UICollectData*>(
        GetUiTable("wld::fld::data::s_UIStarpieceData"));
}

/** The table of shine sprite hints. */
inline const wld::fld::data::UICollectData* GetShineTable() {
    return static_cast<const wld::fld::data::UICollectData*>(GetUiTable("wld::fld::data::s_UIShineData"));
}

/**
 * The star pieces (MakeStarpieceTable) or shine sprites (MakeSupercoinTable) not found yet whose story event
 * is reached and whose flag is one the current mode tells of; with `fill`, also writes them to
 * g_Data.m_Entries. Returns their number.
 */
s32 MakeStarpieceTable(bool fill);
s32 MakeSupercoinTable(bool fill);

/** Collects what the fortune teller can tell in `mode`; `meshead` starts the message labels. */
void DataAlloc(s32 mode, as::string& meshead) {
    Data& data = g_Data;
    data.m_Mode = mode;
    data.m_Prefix = meshead.c_str();

    s32 count = 0;
    if (data.m_Mode == MODE_NEXT) {
        // The fortunes of the latest story event reached that has any.
        pouch::GswEvent event;
        s32 now = event.get_no();
        data.m_NextEvent = -1;
        const wld::fld::data::UIUranaisiNextData* table = GetNextTable();
        if (table != nullptr && table->event != nullptr) {
            s64 num = 0;
            do {
                num++;
            } while (table[num].event != nullptr);
            for (s64 i = 0; i < num; i++) {
                s32 no = pouch::GetGswEventNo(GetNextTable()[i].event, 0);
                if (no != -1 && no <= now && no >= data.m_NextEvent) {
                    if (no > data.m_NextEvent) {
                        count = 0;
                        data.m_NextEvent = no;
                    }
                    count++;
                }
            }
        }
    } else if (data.m_Mode == MODE_STARPIECE) {
        count = MakeStarpieceTable(false);
    } else if (data.m_Mode == MODE_SUPERCOIN) {
        count = MakeSupercoinTable(false);
    }

    data.m_Count = count;
    data.m_Entries = static_cast<Entry*>(g_ScriptAllocator.Allocate(count * sizeof(Entry) + 0x40, 0x20));
    std::memset(data.m_Entries, 0, data.m_Count * sizeof(Entry) + 0x40);
    data.m_Label = reinterpret_cast<char*>(data.m_Entries + data.m_Count);

    if (data.m_Mode == MODE_NEXT) {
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
        do {
            num++;
        } while (table[num].event != nullptr);
        s32 n = 0;
        for (s64 i = 0; i < num; i++) {
            // The table again, without the tests (as GetNextCountRemain).
            const wld::fld::data::UIUranaisiNextData& next = static_cast<const wld::fld::data::UIUranaisiNextData*>(
                ::g_Wld->m_UiData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_UIUranaisiNextData"))[i];
            s32 no = pouch::GetGswEventNo(next.event, 0);
            if (no != -1 && no == data.m_NextEvent) {
                data.m_Entries[n].m_EventNo = no;
                data.m_Entries[n].m_No = next.no;
                n++;
            }
        }
    } else if (data.m_Mode == MODE_STARPIECE) {
        MakeStarpieceTable(true);
    } else if (data.m_Mode == MODE_SUPERCOIN) {
        MakeSupercoinTable(true);
    }
}

/** How many hints on where to go next are left. */
s32 GetNextCountRemain() {
    pouch::GswEvent event;
    s32 now = event.get_no();
    const wld::fld::data::UIUranaisiNextData* table = GetNextTable();
    if (table == nullptr || table->event == nullptr) {
        return 0;
    }
    s64 num = 0;
    do {
        num++;
    } while (table[num].event != nullptr);
    s32 count = 0;
    for (s64 i = 0; i < num; i++) {
        // The table again, without the tests (it was there before the loop).
        const wld::fld::data::UIUranaisiNextData& next = static_cast<const wld::fld::data::UIUranaisiNextData*>(
            ::g_Wld->m_UiData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_UIUranaisiNextData"))[i];
        s32 no = pouch::GetGswEventNo(next.event, 0);
        if (no == now) {
            /** Told at the current event: left while its message is unread. */
            char label[128];
            sprintf(label, "%s_%04d", g_Data.m_Prefix, next.no);
            count += !msg::GetReadFlag(label);
        } else {
            // A later event's: still to come.
            count += no > now;
        }
    }
    return count;
}

/** Whether the fortune message <prefix>_<index> has been read. */
inline bool IsFortuneRead(const char* prefix, u32 index) {
    char label[128];
    sprintf(label, "%s_%04d", prefix, index);
    return msg::GetReadFlag(label);
}

/**
 * The fortunes of a collection table left to tell: those not found yet whose story event is still to come or
 * whose message (<prefix>_<index>) is unread.
 */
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
    // The loop counts up to zero (`left`) beside the entry index `i`.
    s64 i = 0;
    for (s64 left = -num; left != 0; left++, i++) {
        u32 index = static_cast<u32>(i);
        const wld::fld::data::UICollectData* entries = getTable();
        const wld::fld::data::UICollectData* entry = entries != nullptr ? &entries[i] : nullptr;
        if (pouch::g_Switch->getGswf(entry->flag)) {
            continue;
        }
        s32 no = pouch::GetGswEventNo(entry->event, 0);
        if (no > now) {
            count++;
        } else {
            count += !IsFortuneRead(prefix, index);
        }
    }
    return count;
}

/** How many fortunes about star pieces are left to tell. */
s32 GetStarpieceCountRemain() {
    return GetCollectCountRemain(GetStarpieceTable, "un_starpiece");
}

/** How many fortunes about shine sprites are left to tell. */
s32 GetSupercoinCountRemain() {
    return GetCollectCountRemain(GetShineTable, "un_supercoin");
}

/**
 * The label of the `speakNo`th fortune of the visit whose message (<prefix>_<no>) is unread (`read` false;
 * it becomes the one being told) or read (`read` true), or "".
 */
inline as::string GetCollectLabel(s32 speakNo, bool read, const char* prefix,
                                  const wld::fld::data::UICollectData* (*getTable)()) {
    Data& data = g_Data;
    s64 i = 0;
    s32 n = 0;
    const char* text = "";
    bool found = false;
    char label[128];
    for (; i < data.m_Count; i++) {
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
            if (table != nullptr) {
                text = table[no].label;
            }
            found = true;
            break;
        }
        n++;
    }
    if (!found && !read) {
        data.m_Label[0] = '\0';
        text = data.m_Label;
    }
    return as::string(text);
}

/** The message of star piece hint `speakNo`. */
as::string GetStarpieceLabel(s32 speakNo) {
    return GetCollectLabel(speakNo, false, "un_starpiece", GetStarpieceTable);
}

/** The label of the `speakNo`th star piece fortune already told (not registered). */
as::string GetStarpieceReadLabel(s32 speakNo) {
    return GetCollectLabel(speakNo, true, "un_starpiece", GetStarpieceTable);
}

/** The message of shine sprite hint `speakNo`. */
as::string GetSupercoinLabel(s32 speakNo) {
    return GetCollectLabel(speakNo, false, "un_supercoin", GetShineTable);
}

/** The message of the shine sprite hint `speakNo` among those already told (not registered). */
as::string GetSupercoinReadLabel(s32 speakNo) {
    return GetCollectLabel(speakNo, true, "un_supercoin", GetShineTable);
}

/**
 * Counts the hints of a table that fit the story and were not collected; `fill` also writes them to the
 * list.
 */
inline s32 MakeCollectTable(bool fill, const wld::fld::data::UICollectData* (*getTable)()) {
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
    s64 last = num - 1;
    s32 count = 0;
    for (s64 i = 0;; i++) {
        const wld::fld::data::UICollectData* entries = getTable();
        const wld::fld::data::UICollectData* entry = entries != nullptr ? &entries[i] : nullptr;
        if (!pouch::g_Switch->getGswf(entry->flag)) {
            s32 no = pouch::GetGswEventNo(entry->event, 0);
            if (no != -1 && no <= now) {
                const char* flag = entry->flag;
                s32 found = -1;
                if (g_Data.m_Mode == MODE_STARPIECE) {
                    found = FindFlag(flag, g_StarpieceFlags, STARPIECE_FLAG_NUM);
                } else if (g_Data.m_Mode == MODE_SUPERCOIN) {
                    found = FindFlag(flag, g_ShineFlags, SHINE_FLAG_NUM);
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

/** MakeCollectTable for the star pieces. */
s32 MakeStarpieceTable(bool fill) {
    return MakeCollectTable(fill, GetStarpieceTable);
}

/** MakeCollectTable for the shine sprites. */
s32 MakeSupercoinTable(bool fill) {
    return MakeCollectTable(fill, GetShineTable);
}

}  // namespace uranaisi
