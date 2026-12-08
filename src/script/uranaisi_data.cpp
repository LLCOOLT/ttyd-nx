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
    if (file != nullptr) {
        if (const void* table = file->getSymbol(name)) {
            return table;
        }
    }
    return nullptr;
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
            // Told at the current event: left while its message is unread.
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

// Whether the fortune message <prefix>_<index> has been read.
inline bool IsFortuneRead(const char* prefix, u32 index) {
    char label[128];
    sprintf(label, "%s_%04d", prefix, index);
    return msg::GetReadFlag(label);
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
        if (no > now) {
            count++;
        } else {
            count += !IsFortuneRead(prefix, index);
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
    s64 i = 0;
    s32 n = 0;
    const char* text = "";
    bool found = false;
    for (; i < data.m_Count; i++) {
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
