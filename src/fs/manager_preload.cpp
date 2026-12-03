// fs::Manager's map preloads. main has them in the manager's unit, between getAlignment and the
// memory callbacks; they are in a file of their own here so that clang numbers the closures of
// the constructor and resetCache first ($_0, $_1), as in main.

#include "fs/manager.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <mutex>
#include <string>
#include <vector>
#include <new>

#include "fs/cache_file.h"
#include "fs/crc32.h"
#include "mem/manager.h"
#include "nn/diag/diag_Abort.h"
#include "nn/fs/fs_Mount.h"
#include "nn/fs/fs_Priority.h"
#include "nn/fs/fs_Directory.h"
#include "fs/elf_file.h"
#include "fs/memory.h"
#include "gfx/manager.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/fld/data.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/res/res.h"

namespace fs {

namespace {

// The files of a map's model, by extension, under "contents:/<directory>/<model name>.".
const char* s_ModelExtensions[] = {
    "bfres", "cam", "csb", "ctb", "light.bfres", "probe.bntx", "probe.data", "probe.header",
};

// The data modules of a map ("contents:/data/map/<map>/<module>.elf"); the last two are under
// "contents:/data/dbg/". The second word of each entry is not read here.
struct DataModule {
    const char* name;
    const void* reserved;
};

const DataModule s_DataModules[] = {
    {"data_Aobj", nullptr},    {"data_Bshape", nullptr}, {"data_Effect", nullptr},
    {"data_GobjRes", nullptr}, {"data_Item", nullptr},   {"data_MapLink", nullptr},
    {"data_Mobj", nullptr},    {"data_Npc", nullptr},    {"data_NpcDebug", nullptr},
    {"data_MobjDebug", nullptr},
};

const size_t DEBUG_MODULE_START = 8;

}  // namespace

// 0x7100304a78
void Manager::preLoad(const char* name, bool dispos, bool script, bool decomped) {
    const wld::fld::gmap::MapData* map = wld::fld::gmap::FindMapData(name, "");
    if (map == nullptr) {
        return;
    }

    // Formats the path and preloads the file.
    // 0x71003050e4
    auto load = [decomped, this](const char* format, ...) {
        char path[0x100];
        va_list args;
        va_start(args, format);
        vsnprintf(path, sizeof(path), format, args);
        va_end(args);
        if (!decomped) {
            preLoadFile(path, std::function<void(CacheFile*)>(), &g_Memory);
        } else {
            preLoadFileDecomped(path, std::function<void(CacheFile*)>(), &g_Memory);
        }
    };
    // The same, with `callback` run once the file is loaded. LTO drops the format, which is
    // constant for each instance.
    // 0x7100304fac ($_3)
    // 0x71003051e8 ($_4)
    // 0x7100305318 ($_5)
    auto loadThen = [decomped, this](auto callback, const char* format, ...) {
        char path[0x100];
        va_list args;
        va_start(args, format);
        vsnprintf(path, sizeof(path), format, args);
        va_end(args);
        if (!decomped) {
            preLoadFile(path, callback, &g_Memory);
        } else {
            preLoadFileDecomped(path, callback, &g_Memory);
        }
    };

    for (size_t i = 0; i < sizeof(s_ModelExtensions) / sizeof(s_ModelExtensions[0]); i++) {
        if (script && i == 0) {
            // Once the model is in, the map's scripts follow.
            // 0x71003064b0
            loadThen(
                [map, load](CacheFile*) {
                    std::string directory = "contents:/script/wld/fld/map/";
                    directory.append(map->m_CourseId);
                    directory.append("/");
                    nn::fs::DirectoryHandle handle;
                    if (nn::fs::OpenDirectory(&handle, directory.c_str(), nn::fs::OpenDirectoryMode_File).IsFailure()) {
                        return;
                    }
                    int64_t count = 0;
                    nn::fs::GetDirectoryEntryCount(&count, handle);
                    nn::fs::DirectoryEntry* entries = new nn::fs::DirectoryEntry[count]();
                    int64_t read = 0;
                    nn::fs::ReadDirectory(&read, entries, handle, count);
                    std::vector<std::string> paths;
                    for (int64_t j = 0; j < read; j++) {
                        std::string path = directory;
                        path.append(entries[j].name);
                        size_t zst = path.find(".zst");
                        if (zst != std::string::npos) {
                            path.erase(zst);
                        }
                        paths.push_back(path);
                    }
                    nn::fs::CloseDirectory(handle);
                    delete[] entries;
                    for (std::vector<std::string>::iterator it = paths.begin(); it != paths.end(); ++it) {
                        load(it->c_str());
                    }
                },
                "contents:/%s/%s.%s", map->m_Directory, map->m_ModelName, s_ModelExtensions[i]);
        } else {
            load("contents:/%s/%s.%s", map->m_Directory, map->m_ModelName, s_ModelExtensions[i]);
        }
    }

    {
        // The textures common to the area: the model name up to its '_'.
        std::string area = map->m_ModelName;
        size_t underscore = area.find('_');
        if (underscore != std::string::npos) {
            area.erase(underscore);
        }
        load("contents:/graphics/textures/common/%s.bntx", area.c_str());
        load("contents:/graphics/textures/dispos/%s.bntx", map->m_ModelName);
        load("contents:/graphics/textures/dispos/%s.detail.bntx", map->m_ModelName);
        load("contents:/graphics/textures/dispos/%s_btl.bntx", map->m_CourseId);
        load("contents:/graphics/textures/dispos/%s_btl.detail.bntx", map->m_CourseId);
    }
    load("contents:/graphics/textures/ibl/%s.bntx", map->m_CourseId);
    load("contents:/graphics/textures/ibl/%s.bntx", map->m_ModelName);
    load("contents:/effect/particle/%s.ptcl", map->m_CourseId);
    load("contents:/effect/particle/%s.bfres", map->m_CourseId);

    const size_t moduleCount = sizeof(s_DataModules) / sizeof(s_DataModules[0]);
    if (!dispos) {
        for (size_t i = 0; i < moduleCount; i++) {
            load(i >= DEBUG_MODULE_START ? "contents:/data/dbg/%s/%s.elf" : "contents:/data/map/%s/%s.elf",
                 map->m_MapId, s_DataModules[i].name);
        }
        return;
    }
    for (size_t i = 0; i < moduleCount; i++) {
        const char* module = s_DataModules[i].name;
        if (strcmp(module, "data_Mobj") == 0) {
            // The models the map's objects use.
            // 0x7100306ab0
            loadThen(
                [load](CacheFile* file) {
                    ElfFile* elf = g_Manager->openNow<ElfFile>(file->m_Path.getName(), &g_Memory);
                    const s32* numPtr =
                        static_cast<const s32*>(elf->getSymbol("wld::fld::data::disposMobj_num"));
                    s32 num = numPtr != nullptr ? *numPtr : 0;
                    std::vector<std::string> paths;
                    for (s32 i = 0; i < num; i++) {
                        const wld::fld::data::DisposMobj* dispos =
                            static_cast<const wld::fld::data::DisposMobj*>(
                                elf->getSymbol("wld::fld::data::s_disposMobj"));
                        const wld::fld::data::DisposMobj* entry = dispos != nullptr ? &dispos[i] : nullptr;
                        const wld::fld::data::ObjData* obj = wld::fld::data::FindMobjData(entry->kind);
                        bool replace = false;
                        {
                            as::string stg("STG0_02");
                            const char* s = stg.c_str();
                            if (static_cast<u32>(reinterpret_cast<const pouch::GswEvent*>(s)->CompareNo(s) + 1) <= 1 &&
                                strcmp(pouch::g_PouchData->courseName.c_str(), "aaa") == 0) {
                                replace = true;
                            }
                        }
                        if (replace) {
                            const char* kind = entry->kind;
                            if (strcmp(kind, "Mobj_ShipMRK") == 0 || strcmp(kind, "Mobj_ShipCRTZ") == 0 ||
                                strcmp(kind, "Mobj_CloudF") == 0 || strcmp(kind, "Mobj_SunAndMoon") == 0) {
                                obj = wld::fld::data::FindMobjData("Mobj_NOKTMarker");
                            }
                        }
                        if (obj == nullptr) {
                            continue;
                        }
                        const wld::fld::data::ModelData* model = wld::fld::data::FindModelMobj(obj->model);
                        if (model == nullptr) {
                            continue;
                        }
                        for (u32 j = 0; j < model->m_FileCount; j++) {
                            const wld::fld::data::ModelFile& modelFile = model->m_Files[j];
                            paths.push_back(std::string("contents:/") + modelFile.m_Directory + "/" +
                                            modelFile.m_Name + ".bfres");
                            paths.push_back(std::string("contents:/") + modelFile.m_Directory + "/" +
                                            modelFile.m_Name + ".csb");
                            paths.push_back(std::string("contents:/") + modelFile.m_Directory + "/" +
                                            modelFile.m_Name + ".light.bfres");
                        }
                    }
                    elf->m_Manager->release(elf);
                    std::sort(paths.begin(), paths.end());
                    paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
                    for (std::vector<std::string>::iterator it = paths.begin(); it != paths.end(); ++it) {
                        load(it->c_str());
                    }
                },
                "contents:/data/map/%s/%s.elf", map->m_MapId, module);
        } else if (strcmp(module, "data_Npc") == 0) {
            // The models the map's NPCs use.
            // 0x7100307b14
            loadThen(
                [load](CacheFile* file) {
                    bool skip = false;
                    {
                        as::string stg("STG0_02");
                        const char* s = stg.c_str();
                        if (static_cast<u32>(reinterpret_cast<const pouch::GswEvent*>(s)->CompareNo(s) + 1) <= 1 &&
                            strcmp(pouch::g_PouchData->courseName.c_str(), "aaa") == 0) {
                            skip = true;
                        }
                    }
                    if (skip) {
                        return;
                    }
                    ElfFile* elf = g_Manager->openNow<ElfFile>(file->m_Path.getName(), &g_Memory);
                    const s32* numPtr =
                        static_cast<const s32*>(elf->getSymbol("wld::fld::data::disposNpc_num"));
                    s32 num = numPtr != nullptr ? *numPtr : 0;
                    std::vector<std::string> paths;
                    for (s32 i = 0; i < num; i++) {
                        const wld::fld::npc::DisposNpc* dispos =
                            static_cast<const wld::fld::npc::DisposNpc*>(
                                elf->getSymbol("wld::fld::data::s_disposNpc"));
                        const wld::fld::npc::DisposNpc* entry = dispos != nullptr ? &dispos[i] : nullptr;
                        const wld::fld::npc::NpcData* npc = wld::fld::data::FindNpcData(entry->npcId);
                        if (npc == nullptr) {
                            continue;
                        }
                        const wld::fld::data::ModelData* model = wld::fld::data::FindModelNpc(npc->model);
                        if (model == nullptr) {
                            continue;
                        }
                        for (u32 j = 0; j < model->m_FileCount; j++) {
                            const wld::fld::data::ModelFile& modelFile = model->m_Files[j];
                            paths.push_back(std::string("contents:/") + modelFile.m_Directory + "/" +
                                            modelFile.m_Name + ".bfres");
                        }
                    }
                    elf->m_Manager->release(elf);
                    std::sort(paths.begin(), paths.end());
                    paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
                    for (std::vector<std::string>::iterator it = paths.begin(); it != paths.end(); ++it) {
                        load(it->c_str());
                    }
                },
                "contents:/data/map/%s/%s.elf", map->m_MapId, module);
        } else {
            load(i >= DEBUG_MODULE_START ? "contents:/data/dbg/%s/%s.elf" : "contents:/data/map/%s/%s.elf",
                 map->m_MapId, module);
        }
    }
}

// 0x7100305448
void Manager::autoPreLoad() {
    if (!m_AutoPreLoad) {
        return;
    }
    wld::fld::Manager* field = wld::fld::g_Manager;
    if (field->m_MapElf == nullptr || field->m_MapElf->m_File == nullptr) {
        return;
    }
    const wld::fld::maplink::MapLinkData* links = static_cast<const wld::fld::maplink::MapLinkData*>(
        field->m_MapElf->m_File->getSymbol("wld::fld::data::maplink::s_mapLink"));
    if (links == nullptr || links->m_Map == nullptr) {
        return;
    }

    std::vector<std::string> maps;
    for (u32 i = 0; i < links->m_Count; i++) {
        if (links->m_Links == nullptr) {
            continue;
        }
        const wld::fld::maplink::LinkData& link = links->m_Links[i];
        if (link.m_NextMap == nullptr) {
            continue;
        }
        const wld::fld::gmap::MapData* next = wld::fld::gmap::FindMapData(link.m_NextMap, "");
        if (next == nullptr) {
            continue;
        }
        const wld::fld::gmap::MapData* current = field->m_MapData;
        if (strcmp(current->m_ModelName, next->m_ModelName) == 0) {
            continue;
        }
        // The links of the event group ("イベント").
        if (m_AutoPreLoadSkipEvent && strcmp(link.m_Kind, "イベント") == 0) {
            continue;
        }
        if (m_AutoPreLoadSameArea && strcmp(current->m_CourseId, next->m_CourseId) != 0) {
            continue;
        }
        maps.push_back(link.m_NextMap);
    }
    maps.erase(std::unique(maps.begin(), maps.end()), maps.end());
    std::sort(maps.begin(), maps.end());

    // The map the player came from goes first.
    as::string last = field->m_MaplinkManager->m_LastMapId;
    size_t count = maps.size();
    for (size_t i = 1; i < count; i++) {
        if (maps[i] == last.c_str()) {
            std::swap(maps[0], maps[i]);
            break;
        }
    }
    for (size_t i = 0; i < count; i++) {
        if (!m_AutoPreLoadLimit || count - m_AutoPreLoadLimitCount <= i) {
            g_Manager->preLoad(maps[i].c_str(), g_Manager->m_AutoPreLoadDispos, false, false);
        }
    }
}

}  // namespace fs
