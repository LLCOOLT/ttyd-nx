// The readers of the field's data modules (unit unknown/71005678e0; the file name is not known):
// the records of the setup tables ("wld::fld::data::s_*") by name, through the index
// fs::ElfFile::buildLookup made, and the map table "wld::fld::data::s_data".
// wld::fld::maplink::FindMapLinks of the same unit is in src/wld/fld/maplink/manager.cpp.

#include <string.h>

#include <string>
#include <string_view>

#include "fs/elf_file.h"
#include "wld/fld/data.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace wld {
namespace fld {

namespace {

// The record called `id` of the table `symbol` of `file`: the index first, then the table itself
// (T records, a null id ending them).
template <class T>
inline const T* FindRecord(fs::ElfFile* file, const char* symbol, const char* id) {
    const std::unordered_map<std::string_view, void*>& lookup = file->m_Lookup;
    auto it = lookup.find(std::string_view(id));
    if (it != lookup.end() && it->second != nullptr) {
        return static_cast<const T*>(it->second);
    }
    const T* record = static_cast<const T*>(file->getSymbol(symbol));
    if (record == nullptr) {
        return nullptr;
    }
    for (; record->id != nullptr; record++) {
        if (strcmp(record->id, id) == 0) {
            return record;
        }
    }
    return nullptr;
}

// The same in the data module of `handle`, when it is loaded.
template <class T>
inline const T* FindRecord(const res::ResHandle& handle, const char* symbol, const char* id) {
    fs::ElfFile* file = handle.getAs<res::ResElf>()->m_File;
    if (file == nullptr) {
        return nullptr;
    }
    return FindRecord<T>(file, symbol, id);
}

}  // namespace

namespace data {

// The number of entries of the data table "wld::fld::data::s_data" of `file`, from its
// "_num" symbol (0 without one).
static inline s32 GetNum(const std::string& name, fs::ElfFile* file) {
    const char* symbol = name.c_str();
    const s32* num = static_cast<const s32*>(file->getSymbol(symbol));
    return num != nullptr ? *num : 0;
}

// 0x71005678e0
s32 GetDataNum(fs::ElfFile* file) {
    return GetNum(std::string("wld::fld::data::s_data") + std::string("_num"), file);
}

// The bounding shape `index` of `file`, or null without the table: inlined in fld::Manager::disposMap at the
// link only, where main takes the module's address after the loop's other constants (no copy of its own in
// main).
const DisposBshape* GetDisposBshape(fs::ElfFile* file, s32 index) {
    const DisposBshape* records = static_cast<const DisposBshape*>(file->getSymbol("wld::fld::data::s_data"));
    return records != nullptr ? &records[index] : nullptr;
}

// 0x7100567c60
const ModelData* FindModelGobj(const char* id) {
    return FindRecord<ModelData>(g_Wld->m_ModelGobjData, "wld::fld::data::s_modelGobj", id);
}

// 0x7100567d10
const ModelData* FindModelItem(const char* id) {
    return FindRecord<ModelData>(g_Wld->m_ModelItemData, "wld::fld::data::s_modelItem", id);
}

// The map's own model modules come first (the map model's, then the test model's), then the
// common table.
// 0x7100567dc0
const ModelData* FindModelMobj(const char* id, bool isAobj) {
    (void)isAobj;
    Manager* field = g_Manager;
    res::ResElf* elf = field->m_MapModelElfs[0].get();
    if (elf != nullptr && elf->m_File != nullptr) {
        const ModelData* record = FindRecord<ModelData>(elf->m_File, "wld::fld::data::s_modelMobj", id);
        if (record != nullptr) {
            return record;
        }
        field = g_Manager;
    }
    elf = field->m_TestModelElf.get();
    if (elf != nullptr && elf->m_File != nullptr) {
        const ModelData* record = FindRecord<ModelData>(elf->m_File, "wld::fld::data::s_modelMobj", id);
        if (record != nullptr) {
            return record;
        }
    }
    return FindRecord<ModelData>(g_Wld->m_ModelMobjData, "wld::fld::data::s_modelMobj", id);
}

// 0x7100567f60
const ModelData* FindModelNpc(const char* id) {
    return FindRecord<ModelData>(g_Wld->m_ModelNpcData, "wld::fld::data::s_modelNpc", id);
}

// 0x7100568010
const ModelData* FindModelPlayer(const char* id) {
    return FindRecord<ModelData>(g_Wld->m_ModelPlayerData, "wld::fld::data::s_modelPlayer", id);
}

// 0x71005680c0
const npc::NpcData* FindNpcData(const char* id) {
    return FindRecord<npc::NpcData>(g_Wld->m_NpcData.getAs<res::ResElf>()->m_File, "wld::fld::data::s_npcData", id);
}

// 0x7100568170
const PartyData* FindPartyData(const char* id) {
    return FindRecord<PartyData>(g_Wld->m_PartyData.getAs<res::ResElf>()->m_File, "wld::fld::data::s_partyData", id);
}

}  // namespace data

namespace gmap {

// The entry whose key is `name` (the id with its variant), or null: inlined in fld::Manager::enterMap
// at the link only, which keeps the null result main tests for (no copy of its own in main).
const MapData* FindMapDataByName(const char* name) {
    const MapData* data = static_cast<const MapData*>(
        g_Wld->m_MapIdData.getAs<res::ResElf>()->getSymbol("wld::fld::data::s_data"));
    if (data != nullptr) {
        for (; data->m_Name != nullptr; data++) {
            if (strcmp(data->m_Name, name) == 0) {
                return data;
            }
        }
    }
    return nullptr;
}

// "tofu" and "mofu" (the test maps) are one group; an empty group matches any.
// 0x7100567a50
const MapData* FindMapData(const char* mapId, const char* group) {
    const MapData* data = static_cast<const MapData*>(
        g_Wld->m_MapIdData.getAs<res::ResElf>()->getSymbol("wld::fld::data::s_data"));
    if (data == nullptr) {
        return nullptr;
    }
    if (strcmp(group, "tofu") == 0 || strcmp(group, "mofu") == 0) {
        for (; data->m_Name != nullptr; data++) {
            if ((strcmp(data->m_Group, "tofu") == 0 || strcmp(data->m_Group, "mofu") == 0) &&
                strcmp(data->m_MapId, mapId) == 0) {
                return data;
            }
        }
        return nullptr;
    }
    if (data->m_Name == nullptr) {
        return nullptr;
    }
    if (*group == '\0') {
        do {
            if (strcmp(data->m_MapId, mapId) == 0) {
                return data;
            }
            data++;
        } while (data->m_Name != nullptr);
        return nullptr;
    }
    do {
        if (strcmp(data->m_Group, group) == 0 && strcmp(data->m_MapId, mapId) == 0) {
            return data;
        }
        data++;
    } while (data->m_Name != nullptr);
    return nullptr;
}

}  // namespace gmap

}  // namespace fld
}  // namespace wld
