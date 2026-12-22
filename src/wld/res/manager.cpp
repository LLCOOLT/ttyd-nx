// wld::res::Manager, the world's resources (0x71003f8850-0x71003f98e4), and its pool's members.

#include "wld/res/manager.h"

#include <string.h>

#include <algorithm>

#include "fake.h"

// DRAFT: the field's map loading, 0x71003ebcc4-0x71003f2404. These are
// wld::fld::Manager methods that main keeps between the field's loaders and this file's code;
// the unit boundary is not proven. The std::regex, regex_token_iterator, deque<std::string> and
// unordered_map<std::string, std::string> code after them (0x71003f2404-0x71003f7ccc) is libc++'s,
// instantiated by these functions (listed in data/compiler_generated.txt).

#include <stdio.h>

#include <deque>
#include <regex>
#include <string>
#include <vector>

#include "angelscript.h"
#include "as/manager.h"
#include "dbg/debug_window.h"
#include "eft/resource.h"
#include "fade/fade.h"
#include "font/manager.h"
#include "mem/manager.h"
#include "mov/manager.h"
#include "msg/message.h"
#include "snd/gobj.h"
#include "snd/gogo_s.h"
#include "snd/manager.h"
#include "sys/proc/proc.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "ui/manager.h"
#include "ui/hud/item.h"
#include "ui/hud/items.h"
#include "ui/hud/message_window.h"
#include "gfx/camera.h"
#include "gfx/combine_albedo_scene.h"
#include "gfx/ldr_correction_filter.h"
#include "gfx/scene_obj.h"
#include "wld/cam/manager.h"
#include "wld/cam/road_data.h"
#include "wld/map/map_base.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/map/mri.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/nannpc.h"
#include "eft/manager.h"
#include "msg/manager.h"
#include "fs/manager.h"
#include "gfx/manager.h"
#include "hid/joy_vibration.h"
#include "nn/util/util_MathEst.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "ui/hud/hud.h"
#include "ui/hud/win_model.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/chr/handle.h"
#include "wld/fld/cases/manager.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/data.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/gmap/state.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/player.h"
#include "wld/fld/system_event.h"
#include "fs/memory.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "gfx/grass/grass_model.h"
#include "gfx/models/batch_obj.h"
#include "math/matrix.h"
#include "nn/gfx/gfx_Texture.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/system.h"
#include "wld/res/res_file.h"
#include "wld/res/res_light.h"
#include "wld/res/res_model.h"
#include "wld/res/res_script.h"
#include "wld/res/res_texture.h"

namespace ui {
namespace hud {
// Hidden: main reaches it directly from releaseMap (as selector.cpp's natives do).
extern __attribute__((visibility("hidden"))) bool g_CounterReady;
}  // namespace hud
}  // namespace ui

namespace wld {
namespace fld {

// The category the map's resources are loaded in (the map cache's is 10).
static const u32 RES_CATEGORY_MAP = 5;
static const u32 RES_CATEGORY_CACHE = 10;
// The category of the field's scripts (loadScripts).
static const u32 RES_CATEGORY_SCRIPT = 6;
// Where setupMap puts the sound listener until the camera places it: far below the map.
static const f32 LISTENER_AWAY_Y = -100000.0f;
// The height disposMap places its two hidden NPCs at.
static const f32 HIDDEN_NPC_Y = -1000.0f;
static const f32 DEG_TO_RAD = 0.017453292f;

// A silence of the sound ends at once: every volume back to normal (inline in enterMap).
static inline void EndSilent(snd::GogoS::Silent& silent) {
    silent.SetTargets(1.0f);
    silent.Start(0.0f);
}
// FAKE: the same as EndSilent with the stores in another order (docs/FAKES.md): main merges and
// schedules the cinema's stores in a way no use of SetTargets and Start gives.
static inline void EndSilentCinema(snd::GogoS::Silent& silent) {
    silent.m_BGM.m_Target = 1.0f;
    silent.m_SE.m_Target = 1.0f;
    silent.m_BGM.m_Value = 1.0f;
    silent.m_Amb.m_Target = 1.0f;
    silent.m_Amb.m_Value = 1.0f;
    silent.m_SE.m_Value = 1.0f;
    silent.m_BGM.m_Step = 0.0f;
    silent.m_Amb.m_Step = 0.0f;
    silent.m_SE.m_Step = 0.0f;
    silent.m_Active = true;
}

// The map's stage and course names in the pouch (empty without one; inline in enterMap).
static inline void SetStageName(pouch::PouchData& pouch, const char* name) {
    pouch.stageName = name != nullptr ? name : "";
}
static inline void SetCourseName(pouch::PouchData& pouch, const char* name) {
    pouch.courseName = name != nullptr ? name : "";
}

// The music change badge's sequence starts or ends (as in the natives snd::ChangeBadgeBGMtoPM2 and
// ChangeBadgeBGMtoGogoS; inline in enterMap).
static inline void ChangeBadgeBGMtoPM2() {
    if (!snd::g_GogoS->m_BadgeBGMPM2) {
        snd::g_GogoS->RefreshBGMChannels();
        snd::GogoS* gogo = snd::g_GogoS;
        if (!gogo->m_BadgeBGMPM2) {
            snd::g_Manager->m_BadgeBGMMode = 1;
            gogo->ChangeBadgeBGM();
            if (snd::fx::FxMSEQ* fx = snd::GogoS::GetFxMSEQ(gogo->m_FxMSEQ)) {
                fx->SetData("FXMSEQ_PM2");
            }
            gogo->m_BadgeBGMPM2 = true;
        }
    }
}

static inline void ChangeBadgeBGMtoGogoS() {
    if (snd::g_GogoS->m_BadgeBGMPM2) {
        snd::g_GogoS->RefreshBGMChannels();
        snd::GogoS* gogo = snd::g_GogoS;
        if (gogo->m_BadgeBGMPM2) {
            snd::g_Manager->m_BadgeBGMMode = 0;
            gogo->ChangeBadgeBGM();
            if (snd::fx::FxMSEQ* fx = snd::GogoS::GetFxMSEQ(gogo->m_FxMSEQ)) {
                fx->SetData("FXMSEQ");
            }
            gogo->m_BadgeBGMPM2 = false;
        }
    }
}

// 0x71003e3d3c
void Manager::enterMap(const char* mapId, const char* linkId) {
    if (m_InMap) {
        return;
    }
    m_InMap = true;
    // Every system flag set now has no effect.
    if ((sys::g_SystemFlags & ~sys::g_SystemFlagsIgnored) != 0) {
        sys::g_SystemFlagsIgnored |= sys::g_SystemFlags;
    }
    // The map's category, popped by releaseMap.
    res::PushCategory(5);

    // The map's entry of the field's map table, and the pouch's names of it.
    m_MapData = gmap::FindMapDataByName(mapId);
    pouch::g_PouchData->mapName.assign(m_MapData->m_Name);
    SetStageName(*pouch::g_PouchData, m_MapData->m_StageId);
    SetCourseName(*pouch::g_PouchData, m_MapData->m_CourseId);

    // The room's data modules, the battles of its course and the link Mario arrives by.
    loadMapData(m_MapData->m_MapId);
    loadBattleSetup(m_MapData->m_MapId, m_MapData->m_CourseId);
    m_MaplinkManager->setEnterLink(m_MapData->m_MapId, linkId);
    if (!m_SceneMap) {
        // The grass programs, the room's messages, the partners' hints, then the field enters
        // the map (STATE_ENTER_FIELD loads the models and scripts and calls setupMap).
        gfx::g_Manager->m_GobjManager->enterMap();
        loadMapMessage();
        party::LoadHintData();
        m_StateManager->change(STATE_ENTER_FIELD);
        ui::g_Manager->loadFiles();
        ui::hud::Initialize();
    }
    m_PrevSkip = false;
    m_RequestGameOver = false;
    m_BattleStarting = false;
    pad_1cd[0] = 0;
    m_CinemaIn = false;
    m_CinemaOut = false;
    m_CinemaQuick = false;
    m_CinemaIsOut = false;
    m_CinemaSaved = false;
    m_HouseIn = false;
    m_HouseOut = false;
    m_HouseQuick = false;
    m_HouseIsOut = false;
    m_HouseSaved = false;
    m_HouseChanged = false;
    m_DisableNoAutoCinema = false;
    m_DisablePushDeathGroupLog = false;

    // The sound comes back at full volume.
    snd::slot::SetVolumeAll(1.0f, 0.0f);
    snd::slot::SetLPFAll(0.0f, 0.0f);
    snd::slot::SetSendAuxAAll(0.0f, 0.0f);
    if (m_SceneMap) {
        snd::slot::SetVolume("SE_Group", 0.0f, 0.0f);
    }
    snd::g_GogoS->ResumeMenuOut(0.0f);
    // The talk, cinema (unless its end is disabled) and house silences end at once.
    snd::GogoS* sound = snd::g_GogoS;
    EndSilent(sound->m_SilentTalkField);
    EndSilent(sound->m_SilentTalkBattle);
    if (!sound->m_DisableSilentCinemaOut) {
        EndSilentCinema(sound->m_SilentCinema);
    }
    EndSilent(sound->m_SilentHouse);

    // The music change badge: with one equipped the music plays through the PM2 sequence.
    if (pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_MUSIC_CHANGE") > 0) {
        ChangeBadgeBGMtoPM2();
    } else {
        ChangeBadgeBGMtoGogoS();
    }

    // The settings: the brightness goes to the LDR correction filter (-4 to 4), the vibration
    // level to the controller's vibration.
    if (gfx::LdrCorrectionFilter* filter =
            gfx::g_Manager->m_Renderer->find<gfx::LdrCorrectionFilter>("LdrCorrectionFilter")) {
        s32 level = pouch::g_PouchData->config.configBright;
        filter->m_Level = std::min(std::max(level, -4), 4);
    }
    hid::JoyVibration* vibration = hid::g_Manager->m_JoyVibration;
    s32 vibe = pouch::g_PouchData->config.configVibe;
    // FAKE: always true (docs/FAKES.md): the gains' addresses are formed before setStrength's index.
    FAKE_ASSUME_NONNEG(vibration->m_Modulation.gainHigh);
    vibration->setStrength(vibe);

    m_InBattle = false;
    m_NpcManager->m_BattleEntries.clear();
    g_BattleEntryPending = false;
}

// Makes a data module and loads `path` into it at once, when the file exists; replaces `module`.
static void LoadModuleNow(std::unique_ptr<res::ResElf>& module, const char* path) {
    if (fs::g_Manager->exists(path)) {
        module.reset(new res::ResElf());
        module->loadNow(path);
    }
}

// Loads the data modules of the map `map` (contents:/data/map/<map>/): its NPCs, map objects,
// animated objects, object resources, objects, effects, items, battle shapes and links, the
// links every map shares (once), the map's parameters (MapParam.elf, which lists more modules
// to load by name). The current map's data table entry can name a variant that replaces the id
// in some of the paths.
// 0x71003e42e0
void Manager::loadMapData(const char* map) {
    char path[0x100] = {};
    const gmap::MapData* entry = nullptr;
    fs::ElfFile* mapIds = g_Wld->m_MapIdData.getAs<res::ResElf>()->m_File;
    const char* current = pouch::g_PouchData->mapName.c_str();
    const gmap::MapData* table = static_cast<const gmap::MapData*>(mapIds->getSymbol("wld::fld::data::s_data"));
    for (const gmap::MapData* it = table; it != nullptr && it->m_Name != nullptr; it++) {
        if (strcmp(it->m_Name, current) == 0) {
            entry = it;
            break;
        }
    }

    {
        std::string id = map;
        if (entry->m_Variant != nullptr) {
            id = entry->m_Variant;
        }
        snprintf(path, sizeof(path), "contents:/data/map/%s/data_Npc.elf", id.c_str());
        LoadModuleNow(m_NpcElf, path);
    }

    {
        std::string id = map;
        if (entry->m_ObjVariant != nullptr) {
            id = entry->m_ObjVariant;
        }
        snprintf(path, sizeof(path), "contents:/data/map/%s/data_Mobj.elf", id.c_str());
        if (fs::g_Manager->exists(path)) {
            res::ResElf* mobj = new res::ResElf();
            mobj->loadNow(path);
            m_MobjElfs.emplace_back(mobj);
        }
    }

    {
        std::string id = map;
        if (entry->m_ObjVariant != nullptr) {
            id = entry->m_ObjVariant;
        }
        snprintf(path, sizeof(path), "contents:/data/map/%s/data_Aobj.elf", id.c_str());
        LoadModuleNow(m_AobjElf, path);
    }
    {
        std::string id = map;
        if (entry->m_ObjVariant != nullptr) {
            id = entry->m_ObjVariant;
        }
        snprintf(path, sizeof(path), "contents:/data/map/%s/data_GobjRes.elf", id.c_str());
        LoadModuleNow(m_GobjResElf, path);
    }
    snprintf(path, sizeof(path), "contents:/data/map/%s/data_Gobj.elf", map);
    LoadModuleNow(m_GobjElf, path);
    snprintf(path, sizeof(path), "contents:/data/map/%s/data_Effect.elf", map);
    LoadModuleNow(m_EffectElf, path);
    {
        std::string id = map;
        if (entry->m_ItemVariant != nullptr) {
            id = entry->m_ItemVariant;
        }
        snprintf(path, sizeof(path), "contents:/data/map/%s/data_Item.elf", id.c_str());
        LoadModuleNow(m_ItemElf, path);
    }
    snprintf(path, sizeof(path), "contents:/data/map/%s/data_Bshape.elf", map);
    LoadModuleNow(m_BshapeElf, path);
    snprintf(path, sizeof(path), "contents:/data/map/%s/data_MapLink.elf", map);
    LoadModuleNow(m_MapElf, path);
    if (m_CommonElf == nullptr) {
        strcpy(path, "contents:/data/map/cmn/data_MapLink.elf");
        LoadModuleNow(m_CommonElf, path);
    }
    snprintf(path, sizeof(path), "contents:/data/map/%s/MapParam.elf", map);
    if (!fs::g_Manager->exists(path)) {
        return;
    }
    m_FieldDataElf.reset(new res::ResElf());
    m_FieldDataElf->loadNow(path);

    // The modules the parameters list, kept by name.
    const s32* count = static_cast<const s32*>(m_FieldDataElf->getSymbol("wld::fld::data::kNum"));
    if (count == nullptr) {
        return;
    }
    s32 num = *count;
    for (s32 i = 0; i < num; i++) {
        const data::DataFile* files =
            static_cast<const data::DataFile*>(m_FieldDataElf->getSymbol("wld::fld::data::s_data"));
        const data::DataFile* file = files != nullptr ? &files[i] : nullptr;
        snprintf(path, sizeof(path), "contents:%s", file->m_Path);
        if (!fs::g_Manager->exists(path)) {
            continue;
        }
        res::ResElf* elf = new res::ResElf();
        elf->loadNow(path);
        m_ExtraElfs[file->m_Name].reset(elf);
    }
}

// 0x71003e64a0
void Manager::loadBattleSetup(const char*, const char* course) {
    char table[0x100];
    char path[0x100];
    // The test map brings its own map objects' data and models.
    if (m_MapData != nullptr && strcmp(m_MapData->m_Group, "test") == 0) {
        if (m_TestMobjElf == nullptr) {
            strcpy(path, "contents:/data/data_character_mobj_test.elf");
            if (fs::g_Manager->exists(path)) {
                m_TestMobjElf.reset(new res::ResElf());
                m_TestMobjElf->loadNow(path);
            }
        }
        if (m_TestModelElf == nullptr) {
            strcpy(path, "contents:/data/data_model_mobj_test.elf");
            if (fs::g_Manager->exists(path)) {
                m_TestModelElf.reset(new res::ResElf());
                m_TestModelElf->loadNow(path);
            }
        }
        course = "test";
    }
    btl::data::LoadMapDispos(course);
    sprintf(table, "btlsetup_%s_tbl", course);
    btl::data::LoadDisposForSetupTable(table);
    fs::ElfFile* file =
        btl::data::g_DisposRes.get() != nullptr ? btl::data::g_DisposRes.getAs<res::ResElf>()->m_File : nullptr;
    *reinterpret_cast<void**>(reinterpret_cast<u8*>(this) + 0x210) =
        file->getSymbol("wld::btl::data::btlsetup_tbl");
}

// 0x71003e68f0
void Manager::loadMapMessage() {
    std::string slots(m_MapData->m_CourseId);
    if (m_MapData->m_MessageSlot != nullptr) {
        slots = slots + "," + m_MapData->m_MessageSlot;
    }
    msg::g_Manager->loadMapSlot(slots.c_str());
}

// Empties a map link id of `manager` (the manager is read before the empty string is made).
static inline void ClearId(maplink::Manager* manager, as::string maplink::Manager::*id) {
    manager->*id = as::string("");
}

// 0x71003e6b78
void Manager::exitMap() {
    if (!m_InMap) {
        return;
    }
    releaseMap();
    m_MapModelElfs[1].reset();
    m_MapModelElfs[0].reset();
    m_TestMobjElf.reset();
    m_TestModelElf.reset();
    releaseMapData();
    res::g_ResManager->unloadCategory(RES_CATEGORY_MAP, false);
    res::g_ResManager->unloadCategory(RES_CATEGORY_SCRIPT, false);
    if (m_ScriptGroupOpen) {
        as::g_Manager->endConfigGroup();
        as::g_Manager->removeConfigGroup("field");
        m_ScriptGroupOpen = false;
    }

    GfxObj* gfxObj = g_Wld->m_GfxObj;
    gfxObj->m_MemoryPoolSets[GfxObj::CATEGORY_FLD].reset();
    gfxObj->m_Scenes[0].m_SceneObj->m_MemoryPoolSet = nullptr;
    gfxObj->m_Scenes[0].m_Scene2dAfter->m_MemoryPoolSet = nullptr;
    gfxObj->m_Scenes[0].m_SceneObj2d->m_MemoryPoolSet = nullptr;
    gfxObj->m_Scenes[0].m_Scene2dEarly->m_MemoryPoolSet = nullptr;
    gfxObj->m_CombineAlbedoScene->m_MemoryPoolSet = nullptr;

    std::vector<gfx::TextureLibrary::Entry>& mapTextures = gfx::g_Manager->m_TextureLibrary->m_MapEntries;
    for (gfx::TextureLibrary::Entry& entry : mapTextures) {
        entry.m_File->m_Manager->release(entry.m_File);
    }
    mapTextures.clear();

    gfx::g_Manager->m_GobjManager->exitMap();
    if (!m_SceneMap) {
        ui::g_Manager->reset();
    }

    std::vector<msg::MessageFile*>& slotFiles = msg::g_Manager->m_SlotFiles;
    for (msg::MessageFile* file : slotFiles) {
        file->m_Manager->release(file);
    }
    slotFiles.clear();
    slotFiles.shrink_to_fit();
    msg::g_Manager->releaseMapSlot();

    m_MaplinkManager->reset();
    ClearId(m_MaplinkManager, &maplink::Manager::m_LastCourseId);
    ClearId(m_MaplinkManager, &maplink::Manager::m_LastStageId);
    ClearId(m_MaplinkManager, &maplink::Manager::m_LastMapId);

    if (!m_GameOverEnd && !m_ReturnTitle && !m_ReturnStaffCredit && !m_SceneMap) {
        snd::Reset();
    }
    snd::GroupCtrlPop("course");
    snd::g_GogoS->Reset();

    changeState(STATE_IDLE);
    m_MapData = nullptr;

    const bool skip = m_GameOverEnd || m_SceneMap;
    if (!skip && !m_ReturnTitle && !m_ReturnStaffCredit) {
        fade::g_Manager->clear(fade::CH_System);
    }
    fade::g_Manager->clear(fade::CH_Skip);
    fade::g_Manager->clear(fade::CH_Cinema);

    m_InMap = false;
}

// Empties the event cases' active list and puts every case back on the free list (inline in
// releaseMap, setupMap and setupViewerMap).
static void ResetCases(cases::Manager* manager) {
    memset(manager->m_Active, 0, sizeof(manager->m_Active));
    manager->m_FreeCount = 0;
    for (u32 i = 0; i < cases::Manager::OBJ_NUM; i++) {
        cases::Obj* obj = manager->m_Objs[i];
        if (obj != nullptr) {
            manager->m_Free[manager->m_FreeCount] = obj;
            manager->m_Free[manager->m_FreeCount]->reset();
            manager->m_FreeCount++;
        }
    }
    for (u32 i = manager->m_FreeCount; i < cases::Manager::OBJ_NUM; i++) {
        manager->m_Free[i] = nullptr;
    }
    manager->m_Current = nullptr;
    manager->m_KeepsSystemBusy = false;
}

// The font manager's extra file is released and pair font 1 goes back to the message font's two
// files (inline in releaseMap).
static inline void ReleaseExtraFont(font::Manager* font) {
    if (font->m_ExtraFile == nullptr) {
        return;
    }
    font->m_ExtraFile->m_Manager->release(font->m_ExtraFile);
    font->m_ExtraFile = nullptr;
    if (font->m_ExtraMode == 0) {
        font->pairFont(1).SetFont(font->m_Files[7]->getFont(), font->m_Files[0]->getFont());
    }
    font->m_IsExtraReady = false;
    font->m_ExtraMode = -1;
}

// The effect resources loaded for good are let go: unless some are still loading, what uses
// each is killed and the resource marked releasable; every resident slot is freed (inline in
// releaseMap).
static inline void ReleaseResidentEffects(eft::ResourceManager* resources) {
    for (s32 i = 0; i < eft::ResourceManager::RESIDENT_MAX; i++) {
        s32 index = resources->m_ResidentIndices[i];
        if (index < 0) {
            continue;
        }
        if (resources->m_Pending.empty()) {
            for (std::unique_ptr<eft::Category>& category : resources->m_Manager->m_Categories) {
                category->killResource(index);
            }
            if (eft::Resource* resource = resources->find(index)) {
                resource->m_IsReleasable = true;
            }
        }
        resources->m_ResidentIndices[i] = -1;
    }
}

// Removes every character of a sub-manager.
static inline void RemoveAll(chr::Manager* manager) {
    while (!manager->m_ChrList.empty()) {
        manager->remove(&manager->m_ChrList.front());
    }
}

// Starts the function `decl` of the shared field script as the context `name`.
// FAKE: not a function of main by this name (no symbol; always inlined). Main's frame has the
// script handle and the context handle of this call in front of releaseMap's own SceneDrawEvent
// (the event's slot lowest, shared with the script handle), i.e. the call sat in an inlined
// function of its own (docs/FAKES.md).
static inline void StartMapDefault(res::ResHandle& script, const char* name, const char* decl) {
    as::g_Manager->createNamedContext(name, script.getAs<res::ResScript>()->getScript(), decl, 0, 0x10, 2);
}

// Leaves the loaded map, in this order: the renderer's event, a battle still running ends, the
// map's exit action, the skip fade's process, the next cut scene, the shared "map_default_exit"
// script and the scripts' stop, the map's names kept for the next one's links, the staff
// credits' process, the font's extra file, the effects (category, resident resources), the
// message windows, the HUD's items, the camera's listener and road, the collision and event
// cases, every character of the sub-managers, the gobj and the placed objects' textures, the
// data modules, the collision world, the HUD's windows, the puni, the map's resource
// categories, the field's GPU memory, the system flags, the movies, the sound, the script group
// and the field timers.
// 0x71003e7120
void Manager::releaseMap() {
    if (!m_MapLoaded) {
        return;
    }
    {
        gfx::Manager* gfxManager = gfx::g_Manager;
        gfx::SceneDrawEvent event;
        gfxManager->m_Renderer->sendEvent(gfx::Renderer::EVENT_STARTUP, &event);
    }

    m_InBattle = false;
    m_NpcManager->m_BattleEntries.clear();
    g_BattleEntryPending = false;
    if (m_InBattle || pouch::g_PouchData->gameoverNoCheck) {
        EndBattle();
        pouch::g_PouchData->battleEntryFlag = false;
    } else {
        btl::g_BattleWork->end();
    }

    // The map's exit action, unless leaving by a link has run it.
    gmap::Gmap* gmap = gmap::g_Manager->getGmap();
    if (!gmap->m_ExitActionRun) {
        gmap->m_ActionScripts.run(gmap::GMAP_ACTION_EXIT, 0x10);
        gmap->m_ActionScripts.releaseEnded(1);
        gmap->m_ExitActionRun = true;
    }
    btl::g_BattleWork->onExitField();
    fade::g_Manager->clear(fade::CH_Skip);

    // The next map's cut scene bars come in quickly, unless a script asked for none.
    if (!m_DisableNoAutoCinema) {
        m_CinemaIn = true;
        m_CinemaQuick = true;
    }
    m_DisableNoAutoCinema = false;

    // The shared field script's exit function.
    if (m_MapDefaultScript.get() != nullptr) {
        StartMapDefault(m_MapDefaultScript, "map_default_exit", "void map_default_exit()");
    }
    dbg::ClearEntries();
    if (!m_SceneMap) {
        as::g_Manager->stopScripts(false);
    }
    as::g_ScriptEngine->GarbageCollect(asGC_FULL_CYCLE, 1);
    as::g_Manager->m_FullGarbageCollect = false;

    // The map left, for the next map's links.
    // Both pointers are read before each string is built, the member's address taken after it.
    {
        auto* data = m_MapData;
        auto* maplink = m_MaplinkManager;
        maplink->m_LastStageId = as::string(data->m_StageId != nullptr ? data->m_StageId : "");
    }
    {
        auto* data = m_MapData;
        auto* maplink = m_MaplinkManager;
        maplink->m_LastCourseId = as::string(data->m_CourseId != nullptr ? data->m_CourseId : "");
    }
    {
        auto* data = m_MapData;
        auto* maplink = m_MaplinkManager;
        maplink->m_LastMapId = as::string(data->m_MapId != nullptr ? data->m_MapId : "");
    }

    g_Wld->m_GfxObj->m_MapObj->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    if (sys::proc::Proc* credits = sys::proc::g_Manager->find("StaffCreditsMgr")) {
        sys::proc::g_Manager->release(credits);
    }
    ReleaseExtraFont(font::g_Manager);

    // The field's effects.
    eft::g_Manager->popCategory();
    for (std::unique_ptr<eft::Category>& category : eft::g_Manager->m_Categories) {
        category->clear();
    }
    ReleaseResidentEffects(eft::g_Manager->m_Resources);

    // The message windows still open are deleted.
    msg::MessageList& messages = msg::g_Manager->m_Messages;
    while (!messages.empty()) {
        msg::Message* message = &messages.back();
        if (message->IsLinked()) {
            messages.erase(*message);
        }
        delete message;
    }

    // The HUD's busy items close, the chapter banner hides, and so do the items that close with
    // the map.
    for (ui::hud::Item& item : ui::g_Manager->m_Items) {
        if (item.isBusy() != 0) {
            item.close();
        }
    }
    if (ui::hud::Telop* telop = ui::g_Manager->m_Telop; telop != nullptr && !telop->m_Layer.m_Parts.empty()) {
        telop->m_Layer.refresh();
    }
    for (ui::hud::Item& item : ui::g_Manager->m_Items) {
        if (item.m_CloseOnMapChange) {
            item.close();
        }
    }

    // The bottom camera state's listener, and the field camera's road.
    cam::Listener& listener = g_Wld->m_CamManager->m_States[0]->m_Listener;
    listener.m_Disable = true;
    listener.m_SmoothMove = false;
    gfx::SceneObj* scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj;
    if (scene != nullptr) {
        cam::Manager* camera = static_cast<cam::Manager*>(scene->m_Camera->m_Controller->m_State);
        if (camera != nullptr) {
            camera->m_RoadData = nullptr;
        }
    }

    m_ColManager->clear();
    ResetCases(m_CasesManager);

    // Every character of the sub-managers.
    RemoveAll(m_GmapManager);
    m_PartyManager->removeAll();
    m_PartyManager->m_ScriptEntry = false;
    RemoveAll(m_PlayerManager);
    RemoveAll(m_NpcManager);
    m_NpcManager->m_BattleEntries.clear();
    m_MobjManager->runExit();
    RemoveAll(m_MobjManager);
    RemoveAll(m_ItemManager);
    m_ItemManager->clearUseEvents();
    auto* maplink = m_MaplinkManager;
    maplink->m_Started = false;
    maplink->m_Ready = false;

    // The map's gobj and the textures of the placed objects.
    gfx::g_Manager->m_GobjManager->releaseMap();
    gfx::g_Manager->m_GobjManager->m_DrawsModel = true;
    std::vector<gfx::TextureLibrary::Entry>& textures = gfx::g_Manager->m_TextureLibrary->m_DisposEntries;
    for (gfx::TextureLibrary::Entry& entry : textures) {
        entry.m_File->m_Manager->release(entry.m_File);
    }
    textures.clear();

    releaseMapData();
    g_CollisionScene->unload();
    if (m_MapDefaultScript.get() != nullptr) {
        m_MapDefaultScript.reset();
    }
    nannpc::ReleaseWithCount();

    // The HUD's icon archives, windows, counters and status bar.
    if (g_BattleIconFile != nullptr) {
        g_BattleIconFile->m_Manager->release(g_BattleIconFile);
        g_BattleIconFile = nullptr;
    }
    if (g_Icon3dFile != nullptr) {
        g_Icon3dFile->m_Manager->release(g_Icon3dFile);
        g_Icon3dFile = nullptr;
    }
    ui::hud::winModelFinalize();
    ui::hud::winReInit(&ui::hud::g_WinWork);
    // FAKE: the flag read as a 1-bit integer. In main it is a count (104 or 0) that GlobalOpt shrank
    // to a boolean in its own unit, so the load is an i1 and the select keeps its `ne` (a bool's
    // `icmp ne` select is turned around by InstCombine: `csel x2, xzr, x8, eq`).
    memset(ui::hud::g_CounterEntries, 0,
           *reinterpret_cast<const unsigned _ExtInt(1)*>(&ui::hud::g_CounterReady)
               ? sizeof(ui::hud::CounterEntry) * ui::hud::COUNTER_ENTRY_COUNT
               : 0);
    ui::hud::ReInitMessageWindows();
    ui::hud::StatusMapChange();
    mri::ReleasePuniSystem();

    // The map scripts' allocator starts again empty over its buffer, and the work blocks the
    // map's natives took are given back.
    g_ScriptAllocator.Finalize();
    g_ScriptAllocator.Initialize(g_ScriptHeap, NODE_HEAP_SIZE);
    for (WorkBlock& block : g_WorkBlocks) {
        if (block.ptr != nullptr && block.lifetime == WORK_BLOCK_MAP) {
            mem::g_Manager->Free(block.ptr);
            block.ptr = nullptr;
            block.lifetime = WORK_BLOCK_FREE;
        }
    }

    // The map's resources, and the category enterMap pushed.
    res::g_ResManager->unloadCategory(RES_CATEGORY_MAP, false);
    res::g_ResManager->unloadCategory(RES_CATEGORY_SCRIPT, false);
    res::g_ResManager->popCategory();

    // The field's GPU memory, which its scenes stop using.
    GfxObj* gfxObj = g_Wld->m_GfxObj;
    gfxObj->m_MemoryPoolSets[GfxObj::CATEGORY_FLD].reset();
    gfxObj->m_Scenes[0].m_SceneObj->m_MemoryPoolSet = nullptr;
    gfxObj->m_Scenes[0].m_Scene2dAfter->m_MemoryPoolSet = nullptr;
    gfxObj->m_Scenes[0].m_SceneObj2d->m_MemoryPoolSet = nullptr;
    gfxObj->m_Scenes[0].m_Scene2dEarly->m_MemoryPoolSet = nullptr;
    gfxObj->m_CombineAlbedoScene->m_MemoryPoolSet = nullptr;

    // Every system flag set now has no effect.
    if ((sys::g_SystemFlags & ~sys::g_SystemFlagsIgnored) != 0) {
        sys::g_SystemFlagsIgnored |= sys::g_SystemFlags;
    }
    if (!m_SceneMap) {
        mov::g_Manager->stopForExit();
    }
    snd::g_GogoS->ReleaseMap();
    as::g_Manager->endConfigGroup();
    as::g_Manager->removeConfigGroup("field");
    m_ScriptGroupOpen = false;
    sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Scale = 1.0f;
    sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Scale = 1.0f;
    mem::g_Manager->Finalize();
    m_MapLoaded = false;
}

// 0x71003e7e0c
// FAKE: noinline (docs/FAKES.md): main keeps it out of line from StateExitField::update.
__attribute__((noinline)) void Manager::releaseMapModels(bool all) {
    m_MapModelElfs[1].reset();
    m_MapModelElfs[0].reset();
    if (all) {
        m_TestMobjElf.reset();
        m_TestModelElf.reset();
    }
}

// 0x71003e7e98
void Manager::releaseMapData() {
    m_NpcElf.reset();
    m_MobjElfs.clear();
    m_AobjElf.reset();
    m_GobjResElf.reset();
    m_GobjElf.reset();
    m_EffectElf.reset();
    m_ItemElf.reset();
    m_BshapeElf.reset();
    m_MapElf.reset();
    m_FieldDataElf.reset();
    m_ExtraElfs.clear();
}

// Loads the script of the NPC kind `id`, if it has one.
static void LoadNpcScript(const char* id) {
    const npc::NpcData* kind = data::FindNpcData(id);
    if (kind != nullptr && kind->script != nullptr) {
        char path[0x80];
        sprintf(path, "contents:/script/wld/fld/npc/%s.bin", kind->script);
        res::g_ResManager->load<res::ResScript>(path);
    }
}

// Loads the field's scripts in the map's resource category (6): the common modules of the map,
// the partners and the NPCs, the partners' hints (not for a scene's own map), each partner's
// script, the map's own (fld_map_dummy.bin when it has none), the script of each NPC kind the
// map places and of the NPC each such kind brings along (Kamek's magic, the Bill Blaster's
// Bills, ...), then the scripts of the placed map objects and animated objects.
// 0x71003e80d8
void Manager::loadScripts() {
    if (m_MapLoaded) {
        return;
    }
    as::g_Manager->beginConfigGroup("field");
    m_ScriptGroupOpen = true;
    res::PushCategory(6);
    m_MapDefaultScript = res::g_ResManager->load<res::ResScript>("contents:/script/wld/fld/map/fld_map_default.bin");
    m_ScriptRes = res::g_ResManager->load<res::ResScript>("contents:/script/wld/fld/party/party_util.bin");
    m_NpcDefaultScript = res::g_ResManager->load<res::ResScript>("contents:/script/wld/fld/npc/npc_default.bin");
    if (!m_SceneMap) {
        party::LoadHintScript();

        const s32* party_num =
            static_cast<const s32*>(g_Wld->m_PartyData.getAs<res::ResElf>()->getSymbol("wld::fld::data::party_num"));
        if (party_num != nullptr) {
            s32 count = *party_num;
            for (s32 i = 0; i < count; i++) {
                const data::PartyData* parties = static_cast<const data::PartyData*>(
                    g_Wld->m_PartyData.getAs<res::ResElf>()->getSymbol("wld::fld::data::s_partyData"));
                if (parties == nullptr || parties[i].script == nullptr) {
                    continue;
                }
                char path[0x80];
                sprintf(path, "contents:/script/wld/fld/party/%s.bin", parties[i].script);
                res::g_ResManager->load<res::ResScript>(path);
            }
        }

        if (m_MapData != nullptr) {
            char path[0x80];
            sprintf(path, "contents:/script/wld/fld/map/%s.bin", m_MapData->m_ScriptName);
            if (!fs::g_Manager->exists(path)) {
                std::memset(path, 0, sizeof(path));
                strcpy(path, "contents:/script/wld/fld/map/fld_map_dummy.bin");
            }
            res::g_ResManager->load<res::ResScript>(path);
        }

        if (m_NpcElf != nullptr) {
            const s32* npc_num = static_cast<const s32*>(m_NpcElf->getSymbol("wld::fld::data::disposNpc_num"));
            s32 count = npc_num != nullptr ? *npc_num : 0;
            for (s32 i = 0; i < count; i++) {
                const npc::DisposNpc* records =
                    static_cast<const npc::DisposNpc*>(m_NpcElf->getSymbol("wld::fld::data::s_disposNpc"));
                if (records == nullptr) {
                    continue;
                }
                const npc::DisposNpc& record = records[i];
                // A record that is not placed ends the list.
                if (record.notPlaced) {
                    break;
                }
                LoadNpcScript(record.npcId);
                // The NPC kinds that bring another NPC with them, and that NPC.
                std::unordered_map<std::string, std::string> companions = {
                    {"２Ｄ軍団ザコ研究員", "２Ｄ軍団ザコ研究員の瓶"},
                    {"軍団ザコ敵研究員", "軍団ザコ敵研究員の瓶"},
                    {"カメック（飛行）", "カメックの魔法"},
                    {"カメック（地上）", "カメックの魔法"},
                    {"カロン", "カロンのホネ"},
                    {"ハンマーブロス", "ハンマーブロスのハンマー"},
                    {"キラー大砲", "キラー"},
                    {"スーパーキラー大砲", "スーパーキラー"},
                    {"パックンフラワー", "パックンのかみつき攻撃"},
                    {"パックンフラワー（灰）", "パックンのかみつき攻撃"},
                    {"ポイズンパックン", "パックンのかみつき攻撃"},
                    {"アイスパックン", "パックンのかみつき攻撃"},
                };
                auto companion = companions.find(std::string(record.npcId));
                if (companion != companions.end()) {
                    LoadNpcScript(companion->second.c_str());
                }
            }
        }

        if (!m_MobjElfs.empty()) {
            const s32* mobj_num =
                static_cast<const s32*>(m_MobjElfs.at(0)->getSymbol("wld::fld::data::disposMobj_num"));
            if (mobj_num != nullptr) {
                s32 count = *mobj_num;
                for (s32 i = 0; i < count; i++) {
                    const data::DisposMobj* records = static_cast<const data::DisposMobj*>(
                        m_MobjElfs.at(0)->getSymbol("wld::fld::data::s_disposMobj"));
                    if (records == nullptr) {
                        continue;
                    }
                    const data::ObjData* kind = data::FindMobjData(records[i].kind);
                    if (kind == nullptr || kind->script == nullptr) {
                        continue;
                    }
                    char path[0x80];
                    sprintf(path, "contents:/script/wld/fld/mobj/%s.bin", kind->script);
                    res::g_ResManager->load<res::ResScript>(path);
                }
            }
        }

        if (m_AobjElf != nullptr) {
            const s32* aobj_num = static_cast<const s32*>(m_AobjElf->getSymbol("wld::fld::data::disposMobj_num"));
            if (aobj_num != nullptr) {
                s32 count = *aobj_num;
                for (s32 i = 0; i < count; i++) {
                    const data::DisposMobj* records =
                        static_cast<const data::DisposMobj*>(m_AobjElf->getSymbol("wld::fld::data::s_disposMobj"));
                    if (records == nullptr) {
                        continue;
                    }
                    const data::ObjData* kind = data::FindAobjData(records[i].kind);
                    if (kind == nullptr || kind->script == nullptr) {
                        continue;
                    }
                    char path[0x80];
                    sprintf(path, "contents:/script/wld/fld/mobj/%s.bin", kind->script);
                    res::g_ResManager->load<res::ResScript>(path);
                }
            }
        }
    }
    res::g_ResManager->popCategory();
}

// The first chapter's "muj" course up to story event STG0_02, where the map places no NPCs and
// shows the ships, the cloud and the sun and moon as the NOK-T marker (inline in disposMap;
// loadModels writes the test in its if conditions).
// FAKE: always_inline (docs/FAKES.md): main has it inline at both calls.
__attribute__((always_inline)) static inline bool IsMujBeforeStg0_02() {
    // FAKE: CompareNo works on the global pouch and never reads its object; main passes none (as in
    // src/ui/hud.cpp).
    const pouch::GswEvent* progress;
    if (static_cast<u32>(progress->CompareNo(as::string("STG0_02").c_str()) + 1) <= 1 &&
        strcmp(pouch::g_PouchData->courseName.c_str(), "muj") == 0) {
        return true;
    }
    return false;
}

// The map object kinds shown as "Mobj_NOKTMarker" there.
static inline bool IsNoktMarkerMobj(const char* kind) {
    return strcmp(kind, "Mobj_ShipMRK") == 0 || strcmp(kind, "Mobj_ShipCRTZ") == 0 ||
           strcmp(kind, "Mobj_CloudF") == 0 || strcmp(kind, "Mobj_SunAndMoon") == 0;
}

// The model of the partner in pouch slot `id` (none when negative; an unknown one above the
// eight partners).
static inline const data::ModelData* FindPartyModel(s32 id) {
    if (id < 0) {
        return nullptr;
    }
    const data::PartyData* party =
        data::FindPartyData(static_cast<u32>(id) > 7 ? "不明" : party::g_PartyNames[id]);
    if (party == nullptr) {
        return nullptr;
    }
    return data::FindModelNpc(party->model);
}

// A model file's .bfres and its collision mesh when it exists, the paths built in `path`
// (inline in loadModels' map object loop, which loads the light set itself).
static inline void LoadModelFileWithCollision(char* path, const data::ModelFile& file) {
    sprintf(path, "contents:/%s/%s.bfres", file.m_Directory, file.m_Name);
    res::g_ResManager->load<res::ResModel>(path);
    sprintf(path, "contents:/%s/%s.csb", file.m_Directory, file.m_Name);
    if (fs::g_Manager->exists(path)) {
        res::g_ResManager->load<res::ResFile>(path);
    }
}

// The files of an item's model: each file's .bfres and its collision mesh when it exists (inline
// in loadModels).
static inline void LoadItemModelFiles(const data::ModelData* model) {
    if (model == nullptr) {
        return;
    }
    for (u32 i = 0; i < model->m_FileCount; i++) {
        const data::ModelFile& file = model->m_Files[i];
        char path[0x100];
        sprintf(path, "contents:/%s/%s.bfres", file.m_Directory, file.m_Name);
        res::g_ResManager->load<res::ResModel>(path);
        sprintf(path, "contents:/%s/%s.csb", file.m_Directory, file.m_Name);
        if (fs::g_Manager->exists(path)) {
            res::g_ResManager->load<res::ResFile>(path);
        }
    }
}

// FAKE: a copy of res::Manager::load<T> (include/wld/res/manager.h), which is noinline there: main
// inlines it at link time at the gobj model files and at the item lots' model files of loadModels,
// and keeps it out of line everywhere else.
template <class T>
static inline __attribute__((always_inline)) res::ResHandle LoadInline(res::Manager* manager, const char* path) {
    res::Manager::List& list = manager->m_Lists[manager->m_Category];
    res::Manager::List::iterator it =
        std::find_if(list.begin(), list.end(), [path](res::Res& r) { return strcmp(path, r.m_Name) == 0; });
    if (it != list.end()) {
        it->m_RefCount++;
        return res::ResHandle(&*it, util::Handle<res::Res>::DeferredTag{});
    }
    T* res = new (manager->m_Alloc.Alloc()) T;
    res->load(path);
    res->m_RefCount++;
    res->m_Category = manager->m_Category;
    manager->m_Lists[manager->m_Category].push_back(*res);
    return res::ResHandle(res);
}

// The files of an item's model as the item lots load them: as LoadItemModelFiles, with the
// resource loads inlined (see LoadInline).
static inline void LoadLotItemModelFiles(const data::ModelData* model) {
    if (model == nullptr) {
        return;
    }
    for (u32 i = 0; i < model->m_FileCount; i++) {
        const data::ModelFile& file = model->m_Files[i];
        char path[0x100];
        sprintf(path, "contents:/%s/%s.bfres", file.m_Directory, file.m_Name);
        LoadInline<res::ResModel>(res::g_ResManager, path);
        sprintf(path, "contents:/%s/%s.csb", file.m_Directory, file.m_Name);
        if (fs::g_Manager->exists(path)) {
            LoadInline<res::ResFile>(res::g_ResManager, path);
        }
    }
}

// The models of the items of the item lots `lots` names (up to three, by name in the field's lot
// table "wld::fld::data::s_data"; inline in loadModels).
static inline void LoadItemLotModels(const data::ItemLotRef* lots) {
    if (lots == nullptr) {
        return;
    }
    // FAKE: main keeps the loop over the three lots (docs/FAKES.md).
#pragma clang loop unroll(disable)
    for (s32 i = 0; i < data::OBJ_ITEM_LOT_NUM; i++) {
        const char* name = lots[i].lot;
        if (name == nullptr) {
            continue;
        }
        const data::ItemLot* lot =
            static_cast<const data::ItemLot*>(g_Wld->m_FldData.getAs<res::ResElf>()->getSymbol("wld::fld::data::s_data"));
        if (lot == nullptr) {
            continue;
        }
        for (; lot->id != nullptr; lot++) {
            if (strcmp(lot->id, name) == 0) {
                break;
            }
        }
        if (lot->id == nullptr) {
            continue;
        }
        for (s32 j = 0; j < lot->count; j++) {
            const char* item = lot->items[j].item;
            if (item == nullptr) {
                continue;
            }
            const item::ItemData* data = item::GetData(item);
            if (data == nullptr || data->model == nullptr) {
                continue;
            }
            LoadLotItemModelFiles(data::FindModelItem(data->model));
        }
    }
}

// The models of the room, queued in the map's resource category: Mario's, the two partners' in
// the pouch's slots, the room's own files, then the models of what the room's data modules
// place: the gobj resources (with their texture archives), the items, the NPCs (with the NPCs
// some kinds bring along), the map objects (on the first chapter's "muj" map before STG0_02 the
// ships, the cloud and the sun and moon are the NOK-T marker) and the animated objects, with the
// items of their item lots.
// 0x71003e9d80
void Manager::loadModels() {
    if (m_MapLoaded) {
        return;
    }
    res::PushCategory(RES_CATEGORY_MAP);
    g_Wld->m_GfxObj->resetScene(GfxObj::CATEGORY_FLD, 0);
    g_Wld->m_GfxObj->createMemoryPoolSet(GfxObj::CATEGORY_FLD);

    // Mario's and the partners' models: each file's .bfres and, when it names one, its texture
    // variant. The loads are written out here, so each discarded handle keeps a stack slot of its
    // own as in main.
    if (const data::ModelData* model = data::FindModelPlayer("P_MAR")) {
        for (u32 i = 0; i < model->m_FileCount; i++) {
            const data::ModelFile& file = model->m_Files[i];
            char path[0x100];
            sprintf(path, "contents:/%s/%s.bfres", file.m_Directory, file.m_Name);
            res::g_ResManager->load<res::ResModel>(path);
            if (file.m_Texture != nullptr) {
                char texture[0x80];
                sprintf(texture, "contents:/%s/%s.%s.bntx", file.m_Directory, file.m_Name, file.m_Texture);
                res::g_ResManager->load<res::ResTexture>(texture);
            }
        }
    }
    if (const data::ModelData* model = FindPartyModel(pouch::g_PouchData->followingParty)) {
        for (u32 i = 0; i < model->m_FileCount; i++) {
            const data::ModelFile& file = model->m_Files[i];
            char path[0x100];
            sprintf(path, "contents:/%s/%s.bfres", file.m_Directory, file.m_Name);
            res::g_ResManager->load<res::ResModel>(path);
            if (file.m_Texture != nullptr) {
                char texture[0x80];
                sprintf(texture, "contents:/%s/%s.%s.bntx", file.m_Directory, file.m_Name, file.m_Texture);
                res::g_ResManager->load<res::ResTexture>(texture);
            }
        }
    }
    if (const data::ModelData* model = FindPartyModel(pouch::g_PouchData->exParty)) {
        for (u32 i = 0; i < model->m_FileCount; i++) {
            const data::ModelFile& file = model->m_Files[i];
            char path[0x100];
            sprintf(path, "contents:/%s/%s.bfres", file.m_Directory, file.m_Name);
            res::g_ResManager->load<res::ResModel>(path);
            if (file.m_Texture != nullptr) {
                char texture[0x80];
                sprintf(texture, "contents:/%s/%s.%s.bntx", file.m_Directory, file.m_Name, file.m_Texture);
                res::g_ResManager->load<res::ResTexture>(texture);
            }
        }
    }

    // The room's own files: its model, collision mesh and tree, road camera and light set by the
    // map entry's model directory and name, its light probes by the map id.
    if (m_MapData != nullptr) {
        char path[0x100];
        const gmap::MapData* map = nullptr;
        res::ResElf* elf = g_Wld->m_MapIdData.getAs<res::ResElf>();
        fs::ElfFile* file = elf->m_File;
        const char* name = m_MapData->m_Name;
        const gmap::MapData* table = static_cast<const gmap::MapData*>(file->getSymbol("wld::fld::data::s_data"));
        for (const gmap::MapData* entry = table; entry != nullptr && entry->m_Name != nullptr; entry++) {
            if (strcmp(entry->m_Name, name) == 0) {
                map = entry;
                break;
            }
        }
        sprintf(path, "contents:/%s/%s.bfres", map->m_Directory, map->m_ModelName);
        res::g_ResManager->load<res::ResModel>(path);
        sprintf(path, "contents:/%s/%s.csb", map->m_Directory, map->m_ModelName);
        if (fs::g_Manager->exists(path)) {
            res::g_ResManager->load<res::ResFile>(path);
        }
        sprintf(path, "contents:/%s/%s.ctb", map->m_Directory, map->m_ModelName);
        if (fs::g_Manager->exists(path)) {
            res::g_ResManager->load<res::ResFile>(path);
        }
        sprintf(path, "contents:/%s/%s.cam", map->m_Directory, map->m_ModelName);
        if (fs::g_Manager->exists(path)) {
            res::g_ResManager->load<res::ResElf>(path);
        }
        sprintf(path, "contents:/%s/%s.probe.header", map->m_Directory, m_MapData->m_MapId);
        if (fs::g_Manager->exists(path)) {
            res::g_ResManager->load<res::ResFile>(path);
        }
        sprintf(path, "contents:/%s/%s.probe.bntx", map->m_Directory, m_MapData->m_MapId);
        if (fs::g_Manager->exists(path)) {
            res::g_ResManager->load<res::ResTexture>(path);
        }
        sprintf(path, "contents:/%s/%s.light.bfres", map->m_Directory, map->m_ModelName);
        if (fs::g_Manager->exists(path)) {
            res::g_ResManager->load<res::ResLight>(path);
        }
    }

    // The gobj resources: each file of the record's model, and its texture archive if any.
    if (m_GobjResElf != nullptr) {
        const s32* count = static_cast<const s32*>(m_GobjResElf->getSymbol("wld::fld::data::resourceGobj_num"));
        if (count != nullptr) {
            s32 num = *count;
            for (s32 i = 0; i < num; i++) {
                const data::ResourceGobj* records =
                    static_cast<const data::ResourceGobj*>(m_GobjResElf->getSymbol("wld::fld::data::s_resourceGobj"));
                if (records == nullptr) {
                    continue;
                }
                const data::ModelData* model = data::FindModelGobj(records[i].model);
                if (model == nullptr) {
                    continue;
                }
                for (u32 j = 0; j < model->m_FileCount; j++) {
                    const data::ModelFile& file = model->m_Files[j];
                    char path[0x100];
                    sprintf(path, "contents:/%s/%s.bfres", file.m_Directory, file.m_Name);
                    LoadInline<res::ResModel>(res::g_ResManager, path);
                    sprintf(path, "contents:/%s/%s.bntx", file.m_Directory, file.m_Name);
                    if (fs::g_Manager->exists(path)) {
                        res::g_ResManager->load<res::ResTexture>(path);
                    }
                }
            }
        }
    }

    // The placed items.
    if (m_ItemElf != nullptr) {
        const s32* count = static_cast<const s32*>(m_ItemElf->getSymbol("wld::fld::data::disposItem_num"));
        if (count != nullptr) {
            s32 num = *count;
            for (s32 i = 0; i < num; i++) {
                const data::DisposItem* records =
                    static_cast<const data::DisposItem*>(m_ItemElf->getSymbol("wld::fld::data::s_disposItem"));
                if (records == nullptr) {
                    continue;
                }
                const item::ItemData* item = item::GetData(records[i].item);
                if (item == nullptr) {
                    continue;
                }
                LoadItemModelFiles(data::FindModelItem(item->model));
            }
        }
    }

    // The placed NPCs (none on "muj" up to STG0_02), and the NPC each kind brings along.
    if (m_NpcElf != nullptr) {
        const s32* npc_num = static_cast<const s32*>(m_NpcElf->getSymbol("wld::fld::data::disposNpc_num"));
        s32 count = npc_num != nullptr ? *npc_num : 0;
        // FAKE: CompareNo never reads its object (see IsMujBeforeStg0_02).
        const pouch::GswEvent* progress;
        if (static_cast<u32>(progress->CompareNo(as::string("STG0_02").c_str()) + 1) <= 1 &&
            strcmp(pouch::g_PouchData->courseName.c_str(), "muj") == 0) {
            count = 0;
        }
        for (s32 i = 0; i < count; i++) {
            const npc::DisposNpc* records =
                static_cast<const npc::DisposNpc*>(m_NpcElf->getSymbol("wld::fld::data::s_disposNpc"));
            if (records == nullptr) {
                continue;
            }
            const npc::DisposNpc& record = records[i];
            // A record that is not placed ends the list.
            if (record.notPlaced) {
                break;
            }
            LoadNpcModel(data::FindNpcData(record.npcId));
            std::unordered_map<std::string, std::string> companions = {
                {"２Ｄ軍団ザコ研究員", "２Ｄ軍団ザコ研究員の瓶"},
                {"軍団ザコ敵研究員", "軍団ザコ敵研究員の瓶"},
                {"カメック（飛行）", "カメックの魔法"},
                {"カメック（地上）", "カメックの魔法"},
                {"カロン", "カロンのホネ"},
                {"ハンマーブロス", "ハンマーブロスのハンマー"},
                {"キラー大砲", "キラー"},
                {"スーパーキラー大砲", "スーパーキラー"},
                {"パックンフラワー", "パックンのかみつき攻撃"},
                {"パックンフラワー（灰）", "パックンのかみつき攻撃"},
                {"ポイズンパックン", "パックンのかみつき攻撃"},
                {"アイスパックン", "パックンのかみつき攻撃"},
            };
            auto companion = companions.find(std::string(record.npcId));
            if (companion != companions.end()) {
                LoadNpcModel(data::FindNpcData(companion->second.c_str()));
            }
        }
    }

    // The map objects of the first data_Mobj module.
    if (!m_MobjElfs.empty()) {
        const s32* count =
            static_cast<const s32*>(m_MobjElfs.at(0)->getSymbol("wld::fld::data::disposMobj_num"));
        if (count != nullptr) {
            s32 num = *count;
            for (s32 i = 0; i < num; i++) {
                const data::DisposMobj* records =
                    static_cast<const data::DisposMobj*>(m_MobjElfs.at(0)->getSymbol("wld::fld::data::s_disposMobj"));
                if (records == nullptr) {
                    continue;
                }
                const data::DisposMobj& record = records[i];
                const data::ObjData* kind = data::FindMobjData(record.kind);
                // FAKE: CompareNo never reads its object (see IsMujBeforeStg0_02).
                const pouch::GswEvent* progress;
                if (static_cast<u32>(progress->CompareNo(as::string("STG0_02").c_str()) + 1) <= 1 &&
                    strcmp(pouch::g_PouchData->courseName.c_str(), "muj") == 0) {
                    if (IsNoktMarkerMobj(record.kind)) {
                        kind = data::FindMobjData("Mobj_NOKTMarker");
                    }
                }
                if (kind == nullptr) {
                    continue;
                }
                // Each file of the kind's model: its .bfres, collision mesh and light set. The light
                // set's load is written here: its discarded handle keeps a stack slot of its own.
                if (const data::ModelData* model = data::FindModelMobj(kind->model, false)) {
                    for (u32 j = 0; j < model->m_FileCount; j++) {
                        const data::ModelFile& file = model->m_Files[j];
                        char path[0x100];
                        LoadModelFileWithCollision(path, file);
                        sprintf(path, "contents:/%s/%s.light.bfres", file.m_Directory, file.m_Name);
                        if (fs::g_Manager->exists(path)) {
                            res::g_ResManager->load<res::ResLight>(path);
                        }
                    }
                }
            }
        }
    }

    // The animated objects, and the items of their item lots (the kind's, else the placement's).
    if (m_AobjElf != nullptr) {
        const s32* count = static_cast<const s32*>(m_AobjElf->getSymbol("wld::fld::data::disposMobj_num"));
        if (count != nullptr) {
            s32 num = *count;
            for (s32 i = 0; i < num; i++) {
                const data::DisposMobj* records =
                    static_cast<const data::DisposMobj*>(m_AobjElf->getSymbol("wld::fld::data::s_disposMobj"));
                if (records == nullptr) {
                    continue;
                }
                const data::DisposMobj& record = records[i];
                const data::ObjData* kind = data::FindAobjData(record.kind);
                if (kind == nullptr) {
                    continue;
                }
                LoadItemModelFiles(data::FindModelMobj(kind->model, true));
                const data::ItemLotRef* lots = nullptr;
                if (record.lots[0].lot != nullptr) {
                    lots = record.lots;
                }
                if (kind->lots[0].lot != nullptr) {
                    lots = kind->lots;
                }
                LoadItemLotModels(lots);
            }
        }
    }
    res::g_ResManager->popCategory();
}

// 0x71003ecae8
void LoadNpcModel(const npc::NpcData* npc) {
    const data::ModelData* model = data::FindModelNpc(npc->model);
    if (model == nullptr) {
        return;
    }
    for (u32 i = 0; i < model->m_FileCount; i++) {
        const data::ModelFile& file = model->m_Files[i];
        char path[0x80];
        sprintf(path, "contents:/%s/%s.bfres", file.m_Directory, file.m_Name);
        res::g_ResManager->load<res::ResModel>(path);
        if (file.m_Texture != nullptr) {
            char texture[0x80];
            sprintf(texture, "contents:/%s/%s.%s.bntx", file.m_Directory, file.m_Name, file.m_Texture);
            res::g_ResManager->load<res::ResTexture>(texture);
        }
        if (npc->texture != nullptr && npc->texture[0] != '\0') {
            char texture[0x80];
            sprintf(texture, "contents:/%s/%s.%s.bntx", file.m_Directory, file.m_Name, npc->texture);
            res::g_ResManager->load<res::ResTexture>(texture);
        }
    }
}

// Sets up the loaded map: the listener out of the way, the map's category, the shared field
// script's "map_default_init", the 3D camera back to a perspective, the collision and event
// cases cleared, the field camera back to its bottom state following Mario, the map character
// (its "prepare" script starts outside the viewer), the map's road camera table for the field
// camera, the render parameters, the image-based lighting cubes and the effects' scenes.
// 0x71003ecc08
void Manager::setupMap() {
    if (m_MapLoaded) {
        return;
    }
    // Declared first: its stack slot (shared by StackColoring with the later temporaries) comes
    // before the script context's in the frame, as in main.
    char path[0x80];
    snd::SetListenerPos(0.0f, LISTENER_AWAY_Y, 0.0f);
    res::PushCategory(RES_CATEGORY_MAP);
    if (!m_SceneMap && m_MapDefaultScript.get() != nullptr) {
        as::ContextHandle context = as::g_Manager->createNamedContext(
            "map_default_init", m_MapDefaultScript.getAs<res::ResScript>()->getScript(), "void map_default_init()", 0,
            0x10, 2);
        as::g_Manager->executeContext(context);
    }

    // The 3D camera's controller goes to mode 2, and its current state's projection back to a
    // perspective.
    g_Wld->m_GfxObj->getCamera3d()->m_Controller->setMode(2);
    gfx::cam::Projection* projection = cam::GetManager()->current()->m_Projection;
    projection->m_FovyRad = projection->m_FovyDeg * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
    projection->setTypeToPerspective(false);

    m_ColManager->clear();
    if (!m_SceneMap) {
        ResetCases(m_CasesManager);
        m_NpcManager->m_BattleEntries.clear();
    }

    // The field camera goes back to its bottom state, which follows Mario again with its
    // defaults: target distance 25 at a 10 degree pitch, no zoom, the listener on the view.
    player::Player* mario = g_Manager->m_PlayerManager->entry().get();
    cam::Manager* camera = g_Wld->m_CamManager;
    if (camera->m_Level >= 1) {
        camera->revertState(0, 0.0f, 1.0f, 0xb);
    }
    // The camera first, then the timer (main reads m_Timer after the scene pick).
    auto* camera3d = g_Wld->m_GfxObj->getCamera3d();
    camera3d->m_Clock.m_ParentTimer = m_Timer;
    cam::MainCamera* bottom = g_Wld->m_CamManager->m_States[0];
    bottom->m_Target.assign(mario->m_CamTarget.get());
    g_Wld->m_CamManager->m_States[0]->m_RoadProjectionNear = 1.0f;
    g_Wld->m_CamManager->m_States[0]->m_View->m_TargetDistance = 25.0f;
    g_Wld->m_CamManager->m_States[0]->m_View->m_TargetRotDeg._v = nn::util::neon::VectorSet(10.0f, 0.0f, 0.0f);
    g_Wld->m_CamManager->m_States[0]->m_UseAnim = false;
    g_Wld->m_CamManager->m_States[0]->m_Projection->clearZoom();
    {
        auto& listener = g_Wld->m_CamManager->m_States[0]->m_Listener;
        listener.m_Mode = 0;
        listener.m_Param[0] = 0.0f;
        listener.m_Param[1] = 0.0f;
        listener.m_Param[2] = 0.0f;
        listener.m_AlwaysHomingPlayer = false;
        listener.m_SmoothMove = false;
    }
    {
        auto& listener = g_Wld->m_CamManager->m_States[0]->m_Listener;
        listener.m_Disable = true;
        listener.m_SmoothMove = false;
    }
    {
        auto& listener = g_Wld->m_CamManager->m_States[0]->m_Listener;
        listener.m_SmoothMove = false;
        listener.m_Pos._v = nn::util::neon::VectorSet(0.0f, LISTENER_AWAY_Y, 0.0f);
    }

    // The map character: made from the map's entry and named after its map id; it loads the
    // map's model, collision, road camera and script (Gmap::init).
    gmap::Manager* gmaps = g_Manager->m_GmapManager;
    // init's arguments are read before the allocation (main keeps them across operator new).
    const gmap::MapData* data = m_MapData;
    const char* mapId = data->m_MapId;
    gmap::Gmap* gmap = new gmap::Gmap(gmaps);
    gmap->init(mapId, data);
    gmaps->m_ChrList.push_back(*gmap);
    // Outside the viewer the map's "prepare" script starts at once (the Prepare state).
    gmap = g_Manager->m_GmapManager->getGmap();
    if (!g_Manager->m_ViewerMode) {
        gmap->m_StateManager->change(gmap::GMAP_STATE_PREPARE);
    }

    // The field scene's camera follows the road camera table the map copied; with a table and
    // the bottom state current, the previous state is the bottom one too.
    gfx::SceneObj* scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj;
    if (scene != nullptr && scene->m_Camera->m_Controller->m_State != nullptr) {
        // FIXME: map::RoadCameraData is the same 0x140-byte table as cam::RoadData.
        cam::RoadData* road = reinterpret_cast<cam::RoadData*>(m_GmapManager->getGmap()->m_RoadCamera->m_Copy);
        cam::Manager* sceneCamera = static_cast<cam::Manager*>(scene->m_Camera->m_Controller->m_State);
        sceneCamera->m_RoadData = road;
        if (road != nullptr && sceneCamera->m_Level == 0) {
            sceneCamera->m_PrevLevel = 0;
        }
    }

    // The room's render parameters: the set the map's entry names, else the one named after the
    // map id ("fld_default" when the renderer has neither, in loadSettings). Then the room's
    // character, item and effect parameters and offscreen settings, by map id.
    const char* params = m_MapData->m_RenderParamsId != nullptr ? m_MapData->m_RenderParamsId : m_MapData->m_MapId;
    g_Wld->m_GfxObj->loadSettings(0, params, m_MapData->m_Group, true);
    g_Wld->m_GfxObj->setupMapGfx(GfxObj::CATEGORY_FLD, m_MapData->m_MapId, nullptr, nullptr);
    GfxObj* gfxObj = g_Wld->m_GfxObj;
    gfxObj->m_MapOption = m_MapData->m_MapOption > 0;

    // The image-based lighting cubes: the course's ("map" slot) and the room's ("dispos" slot).
    // Both ids are read once, before the first path (main: one ldp, the room id kept across loadMap).
    const char* courseId = m_MapData->m_CourseId;
    const char* roomId = m_MapData->m_MapId;
    snprintf(path, sizeof(path), "contents:/graphics/textures/ibl/%s.bntx", courseId);
    gfx::g_Manager->m_TextureLibrary->loadMap(1, path);
    snprintf(path, sizeof(path), "contents:/graphics/textures/ibl/%s.bntx", roomId);
    gfx::g_Manager->m_TextureLibrary->loadDispos(1, path);

    eft::g_Manager->pushCategory(g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d,
                                 g_Wld->m_GfxObj->m_Scenes[0].m_Scene2dEarly);
}

// Whether the map, its model and the queued loads are done (0x71003ed384). The map in viewer
// mode waits for the loads only.
// 0x71003ed384
bool Manager::isMapReady() {
    gmap::Gmap* gmap = g_Manager->m_GmapManager->getGmap();
    auto isQueueReady = [](const std::vector<gfx::TextureLibrary::Entry>& entries) {
        return std::all_of(entries.begin(), entries.end(), [](const gfx::TextureLibrary::Entry& entry) {
            return entry.m_Group != 1 || entry.m_IsLoaded;
        });
    };
    if (g_Manager->m_ViewerMode) {
        gfx::TextureLibrary* texLib = gfx::g_Manager->m_TextureLibrary;
        bool mapReady = isQueueReady(texLib->m_MapEntries);
        bool disposReady = isQueueReady(texLib->m_DisposEntries);
        return !(mapReady & disposReady);
    }
    bool busy = gmap->m_Preparing || gmap->m_ActionScripts.isRunning(gmap::GMAP_ACTION_PREPARE);
    gfx::TextureLibrary* texLib = gfx::g_Manager->m_TextureLibrary;
    bool mapReady = isQueueReady(texLib->m_MapEntries);
    bool disposReady = isQueueReady(texLib->m_DisposEntries);
    return !(mapReady & disposReady) || busy;
}

// tou_13 before story event STG3_30_02, where the map places neither hidden NPC (inline in
// disposMap).
// FAKE: always_inline, and the step's text released by hand on each path (docs/FAKES.md), as main
// does.
__attribute__((always_inline)) static inline bool IsTou13BeforeStg3_30_02() {
    // FAKE: no object, as in IsMujBeforeStg0_02.
    const pouch::GswEvent* progress;
    alignas(as::string) u8 storage[sizeof(as::string)];
    as::string* step = new (storage) as::string("STG3_30_02");
    bool result;
    if (progress->CompareNo(step->c_str()) == -1) {
        result = strcmp(pouch::g_PouchData->mapName.c_str(), "tou_13") == 0;
        step->~string();
    } else {
        step->~string();
        FAKE_BARRIER();
        result = false;
    }
    return result;
}

// IsMujBeforeStg0_02 as disposMap's start has it, the same way.
__attribute__((always_inline)) static inline bool IsMujBeforeStg0_02AtStart() {
    const pouch::GswEvent* progress;
    alignas(as::string) u8 storage[sizeof(as::string)];
    as::string* step = new (storage) as::string("STG0_02");
    bool result;
    if (static_cast<u32>(progress->CompareNo(step->c_str()) + 1) <= 1) {
        result = strcmp(pouch::g_PouchData->courseName.c_str(), "muj") == 0;
        step->~string();
    } else {
        step->~string();
        FAKE_BARRIER();
        result = false;
    }
    return result;
}

// An empty NPC entry, its gaps left as they are (inline in disposMap). Then a hidden NPC every
// map places, out of sight below it: its record (named `name`, of the NPC kind `name`, invisible
// at (0, -1000, 0)) and the entry made from it (inline in disposMap).
static inline void InitNpcEntryData(npc::EntryData& data) {
    data.name = nullptr;
    data.script = nullptr;
    data.forcePos = false;
    data.forceDir = false;
    data.forceInvisible = false;
    data.fromDispos = false;
    data.defeated = false;
}
static inline void MakeHiddenNpcEntry(npc::DisposNpc& record, npc::EntryData& data, gmap::Manager* const& gmap,
                                      const char* name) {
    memset(&record, 0, sizeof(record));
    record.dataName = gmap->getGmap()->m_Data->m_MapId;
    record.name = name;
    record.npcId = name;
    record.pos.x = 0.0f;
    record.pos.y = HIDDEN_NPC_Y;
    record.pos.z = 0.0f;
    record.rot = 0.0f;
    record.invisible = true;
    record.enemy = false;
    InitNpcEntryData(data);
    data.dispos = &record;
    data.script = gmap->getGmap();
    data.fromDispos = false;
    data.name = record.name;
}

// The setup of a map object placed by `record` (inline in disposMap).
static inline void MakeMobjEntryParam(mobj::EntryParam& param, const data::DisposMobj& record, bool isAobj) {
    // FAKE: a test of the record before the clears (docs/FAKES.md); it leaves no code, but main has the record's
    // address before the entry's clears. init() measures the kind's string, so it is never null.
    __builtin_assume(record.kind != nullptr);
    param.name = nullptr;
    param.kind = nullptr;
    param.pos[0] = 0.0f;
    param.pos[1] = 0.0f;
    param.pos[2] = 0.0f;
    param.rot[0] = 0.0f;
    param.rot[1] = 0.0f;
    param.rot[2] = 0.0f;
    param.words[0] = 0xffffffff;
    param.words[1] = 0xffffffff;
    param.index = -1;
    param.extra = 0;
    param.pad_40 = false;
    param.dispos = nullptr;
    param.isAobj = false;
    param.name = record.name;
    param.kind = record.kind;
    param.pos[0] = record.pos[0];
    param.pos[1] = record.pos[1];
    param.pos[2] = record.pos[2];
    param.rot[0] = record.rot[0];
    param.rot[1] = record.rot[1];
    param.rot[2] = record.rot[2];
    param.words[0] = 0;
    param.words[1] = 0;
    param.extra = record.extra;
    param.dispos = &record;
    if (isAobj) {
        param.isAobj = true;
    }
}

// The map object in slot `index` of the handle table `type`, or null when it is not `serial`.
static inline mobj::Mobj* GetMobj(u32 type, u32 index, u64 serial) {
    const util::HandleSlot& slot = util::g_HandleSlots[type][index];
    util::HandlePtr* object = slot.object;
    return static_cast<mobj::Mobj*>(slot.serial == serial ? object : nullptr);
}

// Makes the map object of `param` in `manager`'s pool (as mobj::Entry does) and puts it at the
// record's place and turn (inline in disposMap).
static inline void EntryDisposMobj(mobj::Manager* manager, const mobj::EntryParam& param,
                                   const data::DisposMobj& record) {
    mobj::Mobj* mobj = new (manager->m_MobjAlloc.Alloc()) mobj::Mobj(manager);
    mobj->init(param);
    manager->m_ChrList.push_back(*mobj);
    // FAKE: the handle written out; main takes the slot's serial number and object without
    // MobjHandle's checks (docs/FAKES.md).
    u32 index = mobj->m_Index;
    u32 type = mobj->m_Type;
    const util::HandleSlot* slots = util::g_HandleSlots[type];
    u64 serial = slots[index].serial;
    mobj::Mobj* placed = static_cast<mobj::Mobj*>(slots[index].object);
    placed->m_Position = math::Vec3(record.pos[0], record.pos[1], record.pos[2]);
    mobj::Mobj* turned = GetMobj(type, index, serial);
    turned->m_Rot = math::Vec3(record.rot[0], record.rot[1], record.rot[2]);
}

// The position the save keeps for the bounding shape `name` of the map `map`, or the entries' end
// (inline in disposMap), and that position (zero when there is none).
static inline const pouch::BoundingShapePositions::Entry* FindSavedShape(const pouch::BoundingShapePositions& saved,
                                                                        const char* map, const char* name) {
    const pouch::BoundingShapePositions::Entry* entry = &*saved.m_Entries.begin();
    const pouch::BoundingShapePositions::Entry* end = &*saved.m_Entries.end();
    for (; entry != end; entry++) {
        if (strcmp(entry->mapName, map) == 0 && strcmp(entry->shapeName, name) == 0) {
            break;
        }
    }
    return entry;
}
static inline math::Vec3 GetSavedShapePos(const pouch::BoundingShapePositions& saved, const char* map,
                                          const char* name) {
    const pouch::BoundingShapePositions::Entry* entry = FindSavedShape(saved, map, name);
    if (entry == &*saved.m_Entries.end()) {
        return math::Vec3();
    }
    return math::Vec3(entry->pos[0], entry->pos[1], entry->pos[2]);
}

// The batched model of a gobj group entry.
// FIXME: gfx::GobjManager::ModelEntry types it as a DefaultObj.
static inline gfx::models::BatchObj* GetBatch(gfx::GobjManager::ModelEntry* entry) {
    return reinterpret_cast<gfx::models::BatchObj*>(entry->m_Model);
}

static inline void SetBatchCull(gfx::GobjManager::ModelEntry* entry, const char* prefix, f32 distance) {
    GetBatch(entry)->setCullDistance(prefix, distance, true);
}
static inline void SetBatchFlag(gfx::GobjManager::ModelEntry* entry, const char* prefix, bool flag) {
    GetBatch(entry)->setGroupFlag(prefix, flag);
}

// Gives `param` the first course group ("wld::fld::data::s_gobjItemGroup" of `file`) that lists
// the pouch's course, unless it has one already (inline in disposMap).
static inline void FindGobjItemGroup(data::GobjItemParam* param, fs::ElfFile* file) {
    if (param->group != nullptr) {
        return;
    }
    const data::GobjItemGroup* const* groups =
        static_cast<const data::GobjItemGroup* const*>(file->getSymbol("wld::fld::data::s_gobjItemGroup"));
    const char* course = pouch::g_PouchData->courseName.c_str();
    for (const data::GobjItemGroup* const* group = groups; *group != nullptr; group++) {
        for (s32 i = 0; i < data::GobjItemGroup::COURSE_NUM; i++) {
            const char* name = (*group)->courses[i];
            if (name != nullptr && strcmp(name, course) == 0) {
                param->group = *group;
                return;
            }
        }
        if (param->group != nullptr) {
            return;
        }
    }
}

// FAKE: the parts of disposMap below are helpers of ours, all inline there (docs/FAKES.md): main's
// stack slots are laid out by part, the last one's first.
// Two hidden NPCs every map has, out of sight below it: "ガジガジ" (which cannot be talked to
// and does not flip its paper model) and "カゲ隠れの影".
static inline void DisposHiddenNpcs(Manager* manager, u8* handleStorage, bool mujBeforeStg0_02, bool tou13BeforeStg3_30_02) {
    if (!(manager->m_SceneMap || mujBeforeStg0_02 || tou13BeforeStg3_30_02)) {
        npc::DisposNpc record;
        npc::EntryData data;
        MakeHiddenNpcEntry(record, data, manager->m_GmapManager, "ガジガジ");
        npc::NpcHandle& gajigaji = *new (handleStorage) npc::NpcHandle(manager->m_NpcManager->entry(&data));
        if (gajigaji.get() != nullptr) {
            gajigaji.get()->m_HitCheckFlags &= ~chr::CHECK_FLG_PLAYER_ACCESS;
            gajigaji.get()->m_Direction.setPeraType(chr::PeraType_NoFlip);
            npc::Npc* npc = gajigaji.operator->();
            npc->m_ModelDir = 0.0f;
            npc->m_Dir = 0.0f;
        }
        MakeHiddenNpcEntry(record, data, manager->m_GmapManager, "カゲ隠れの影");
        new (handleStorage) npc::NpcHandle(manager->m_NpcManager->entry(&data));
    }
}

// The map's NPCs (none on "muj" up to STG0_02) but those whose record is not placed; each
// one learns whether it was defeated.
static inline void DisposNpcs(Manager* manager, bool mujBeforeStg0_02) {
    if (manager->m_NpcElf != nullptr && !mujBeforeStg0_02) {
        fs::ElfFile* file = manager->m_NpcElf->m_File;
        const s32* count = static_cast<const s32*>(file->getSymbol("wld::fld::data::disposNpc_num"));
        s32 num = count != nullptr ? *count : 0;
        for (s32 i = 0; i < num; i++) {
            npc::DisposNpc* records = static_cast<npc::DisposNpc*>(file->getSymbol("wld::fld::data::s_disposNpc"));
            if (records == nullptr || records[i].notPlaced) {
                continue;
            }
            npc::DisposNpc& record = records[i];
            npc::EntryData data;
            InitNpcEntryData(data);
            data.dispos = &record;
            data.script = g_Manager->m_GmapManager->getGmap();
            data.name = record.name;
            // FIXME: NpcEntry is the start of the dispos record (as in npc::EntryNoChild).
            data.defeated = reinterpret_cast<npc::NpcEntry*>(&record)->isDefeated();
            manager->m_NpcManager->entry(&data);
        }
    }
}

// The map objects of the first data_Mobj module, at their places. On "muj" up to STG0_02 the
// ships, the cloud and the sun and moon are the NOK-T marker; main tests the placement's name
// here, where loadModels tests its kind.
static inline void DisposMobjs(Manager* manager) {
    if (!manager->m_MobjElfs.empty()) {
        fs::ElfFile* file = manager->m_MobjElfs.front()->m_File;
        const s32* count = static_cast<const s32*>(file->getSymbol("wld::fld::data::disposMobj_num"));
        s32 num = count != nullptr ? *count : 0;
        for (s32 i = 0; i < num; i++) {
            const data::DisposMobj* records =
                static_cast<const data::DisposMobj*>(file->getSymbol("wld::fld::data::s_disposMobj"));
            if (records == nullptr) {
                continue;
            }
            const data::DisposMobj& record = records[i];
            mobj::EntryParam param;
            MakeMobjEntryParam(param, record, false);
            if (IsMujBeforeStg0_02() && IsNoktMarkerMobj(param.name)) {
                param.kind = "Mobj_NOKTMarker";
            }
            EntryDisposMobj(manager->m_MobjManager, param, record);
        }
    }
}

// The animated objects (data_Aobj), the same way.
static inline void DisposAobjs(Manager* manager) {
    if (manager->m_AobjElf != nullptr) {
        fs::ElfFile* file = manager->m_AobjElf->m_File;
        const s32* count = static_cast<const s32*>(file->getSymbol("wld::fld::data::disposMobj_num"));
        s32 num = count != nullptr ? *count : 0;
        for (s32 i = 0; i < num; i++) {
            const data::DisposMobj* records =
                static_cast<const data::DisposMobj*>(file->getSymbol("wld::fld::data::s_disposMobj"));
            if (records == nullptr) {
                continue;
            }
            const data::DisposMobj& record = records[i];
            mobj::EntryParam param;
            MakeMobjEntryParam(param, record, true);
            EntryDisposMobj(manager->m_MobjManager, param, record);
        }
    }
}

// The map's items that were not got yet.
static inline void DisposItems(Manager* manager) {
    if (manager->m_ItemElf != nullptr) {
        fs::ElfFile* file = manager->m_ItemElf->m_File;
        const s32* count = static_cast<const s32*>(file->getSymbol("wld::fld::data::disposItem_num"));
        s32 num = count != nullptr ? *count : 0;
        for (s32 i = 0; i < num; i++) {
            const item::DisposData* records =
                static_cast<const item::DisposData*>(file->getSymbol("wld::fld::data::s_disposItem"));
            if (records == nullptr) {
                continue;
            }
            const item::DisposData& record = records[i];
            if (manager->m_ItemManager->isDisposGot(&record)) {
                continue;
            }
            item::SetupParam param;
            param.speed = 1.0f;
            param.entryCount = 1;
            param.name = record.name;
            param.itemId = record.item;
            param.dispos = const_cast<item::DisposData*>(&record);
            param.pos.set_x(record.pos[0]);
            param.pos.set_y(record.pos[1]);
            param.pos.set_z(record.pos[2]);
            param.dir = record.dir;
            param.vanishState = 0;
            param.dropKind = 0;
            param.noTypeSetup = true;
            param.getFlag = record.entryFlag;
            manager->m_ItemManager->entry(&param);
        }
    }
}

// The map's bounding shapes. An "EXBB_" shape stands where the save last put it, if it did.
static inline void DisposBshapes(Manager* manager) {
    if (manager->m_BshapeElf != nullptr) {
        fs::ElfFile* file = manager->m_BshapeElf->m_File;
        s32 num = data::GetDataNum(file);
        for (s32 i = 0; i < num; i++) {
            const data::DisposBshape* record = data::GetDisposBshape(file, i);
            if (record == nullptr) {
                continue;
            }
            const data::DisposBshape& shape = *record;
            math::Vec3 pos(shape.pos[0], shape.pos[1], shape.pos[2]);
            const pouch::BoundingShapePositions& saved = pouch::g_PouchData->boundingShapes;
            const char* map = shape.map;
            const char* name = shape.name;
            if (strncmp(name, "EXBB_", 4) == 0 && FindSavedShape(saved, map, name) != &*saved.m_Entries.end()) {
                pos = GetSavedShapePos(saved, map, name);
            }
            if (shape.type == data::BSHAPE_TYPE_SPHERE) {
                g_Manager->m_ColManager->addBoundingSphere(std::string(shape.name), pos, shape.radius,
                                                           std::string(shape.group != nullptr ? shape.group : ""),
                                                           std::string(shape.attribute != nullptr ? shape.attribute : ""));
            } else {
                math::Mtx43 rotation = math::Mtx43::Identity();
                rotation.SetRotate(
                    math::Vec3(shape.rot[0] * DEG_TO_RAD, shape.rot[1] * DEG_TO_RAD, shape.rot[2] * DEG_TO_RAD));
                g_Manager->m_ColManager->addBoundingBox(
                    std::string(shape.name), pos,
                    math::Vec3(shape.size[0] * 0.5f, shape.size[1] * 0.5f, shape.size[2] * 0.5f), rotation,
                    std::string(shape.group != nullptr ? shape.group : ""),
                    std::string(shape.attribute != nullptr ? shape.attribute : ""));
            }
        }
    }
}

// The batched objects (grass and the like), when the map has gobj resources.
static inline void DisposGobjs(Manager* manager) {
    if (manager->m_GobjResElf != nullptr) {
        fs::ElfFile* file = manager->m_GobjElf != nullptr ? manager->m_GobjElf->m_File : nullptr;
        fs::ElfFile* resources = manager->m_GobjResElf->m_File;
        // Each group of data_Gobj sets its cull distance and flag on the bones of every batched
        // model whose names start with its prefix.
        if (file != nullptr) {
            const s32* count = static_cast<const s32*>(file->getSymbol("wld::fld::data::disposGobj_num"));
            s32 num = count != nullptr ? *count : 0;
            for (s32 i = 0; i < num; i++) {
                const data::DisposGobj* records =
                    static_cast<const data::DisposGobj*>(file->getSymbol("wld::fld::data::s_disposGobj"));
                if (records == nullptr) {
                    continue;
                }
                for (gfx::GobjManager::ModelEntry& entry : gfx::g_Manager->m_GobjManager->m_Models) {
                    SetBatchCull(&entry, records[i].bonePrefix, records[i].cullDistance);
                    SetBatchFlag(&entry, records[i].bonePrefix, records[i].groupFlag);
                }
            }
        }

        // Each gobj resource's grass model goes in the gobj group the record names, with its
        // texture archive when there is one: "contents:/<dir>/<name>.bfres" and ".bntx" of the
        // model record's first file.
        const s32* resourceCount =
            static_cast<const s32*>(resources->getSymbol("wld::fld::data::resourceGobj_num"));
        s32 resourceNum = resourceCount != nullptr ? *resourceCount : 0;
        auto* memoryPoolSet =
            dynamic_cast<gfx::SceneObj*>(gfx::g_Manager->m_Renderer->findObj("fldScene3d"))->m_MemoryPoolSet;
        for (s32 i = 0; i < resourceNum; i++) {
            const data::ResourceGobj* records =
                static_cast<const data::ResourceGobj*>(resources->getSymbol("wld::fld::data::s_resourceGobj"));
            const data::ResourceGobj* record = records != nullptr ? &records[i] : nullptr;
            const data::ModelData* model = data::FindModelGobj(record->model);
            if (record == nullptr || model == nullptr) {
                continue;
            }
            gfx::GobjManager::Group& group = gfx::g_Manager->m_GobjManager->m_Groups[record->group];
            char path[0x80];
            snprintf(path, sizeof(path), "contents:/%s/%s.bfres", model->m_Files->m_Directory, model->m_Files->m_Name);
            if (!fs::g_Manager->exists(path)) {
                continue;
            }
            fs::ResFile* file = fs::g_Manager->openNow<fs::ResFile>(path, &fs::g_Memory);
            {
                const char* modelName = record->model;
                const char* name = strncpy(group.m_Name, modelName, sizeof(group.m_Name));
                group.m_Name[sizeof(group.m_Name) - 1] = '\0';
                group.m_ModelFile = file;
                gfx::models::DefaultObj::CreateArg arg;
                // FAKE: m_Option and m_Flags cleared as one block, as main does (docs/FAKES.md).
                memset(&arg.m_Option, 0, sizeof(arg.m_Option) + sizeof(arg.m_Flags));
                arg.m_Name = name;
                arg.m_File = file;
                arg.m_MemoryPoolSet = memoryPoolSet;
                // FIXME: the group's data is this grass model (GobjGroup maps its members).
                gfx::Manager& gfxManager = *gfx::g_Manager;
                gfx::grass::GrassModel* grass = new gfx::grass::GrassModel(gfxManager, nullptr, arg);
                group.m_Data.reset(reinterpret_cast<gfx::GobjGroup*>(grass));
            }
            char texturePath[0x80];
            snprintf(texturePath, sizeof(texturePath), "contents:/%s/%s.bntx", model->m_Files->m_Directory,
                     model->m_Files->m_Name);
            if (fs::g_Manager->exists(texturePath)) {
                fs::BntxFile* textures = fs::g_Manager->openNow<fs::BntxFile>(texturePath, &fs::g_Memory);
                group.m_DataFile = textures;
                reinterpret_cast<gfx::grass::GrassModel*>(group.m_Data.get())
                    ->setMaterialTextures(nn::gfx::ResTextureFile::ResCast(textures->getData()));
            }
        }

        // The batched object settings: the defaults, then the map's own.
        fs::ElfFile* params = g_Wld->m_GobjData.getAs<res::ResElf>()->m_File;
        const s32* paramCount = static_cast<const s32*>(params->getSymbol("wld::fld::data::s_data_num"));
        const data::GobjParam* param =
            static_cast<const data::GobjParam*>(params->getSymbol("wld::fld::data::s_gobjParam"));
        gfx::GobjManager* gobj = gfx::g_Manager->m_GobjManager;
        gobj->m_InfluenceFill[0] = 0.9f;
        gobj->m_InfluenceFill[1] = 0.7f;
        for (s32 i = 0; i < 9; i++) {
            gobj->m_MapParams[i] = 1.5f;
        }
        gobj->m_InfluenceReach = -1.25f;
        s32 paramNum = *paramCount;
        if (paramNum <= 0) {
            return;
        }
        for (s32 i = 0; i < paramNum; i++, param++) {
            if (strcmp(param->mapId, manager->m_MapData->m_MapId) != 0) {
                continue;
            }
            gobj->m_MapParams[0] = param->params[0];
            for (s32 j = 1; j < 8; j++) {
                gobj->m_MapParams[j + 1] = param->params[j];
            }
            gobj->m_InfluenceFill[0] = param->influenceFill[0];
            gobj->m_InfluenceFill[1] = param->influenceFill[1];
            gobj->m_InfluenceReach = param->influenceReach;
            break;
        }
    }
}

static inline void EntryParties(Manager* manager) {
    if (!manager->m_SceneMap) {
        // On Mario's side the partner to bring out is settled first when none follows: the one
        // out last while it is joined and not away, else Goombella when she has joined. Then the
        // pouch's partners come out and are placed at the link.
        pouch::PouchData* pouchData = pouch::g_PouchData;
        if (pouchData->side == 0) {
            if (pouchData->followingParty <= 0) {
                s32 party = pouchData->followerPartyId;
                u32 found = 0;
                if (party > 0 && pouchData->party[party].joined && !pouchData->party[party].away) {
                    found = 1;
                } else {
                    party = 1;
                    found = pouchData->party[1].joined;
                }
                // FAKE: main tests it again where it is known (docs/FAKES.md).
                FAKE_VALUE(found);
                if (found && pouchData->followingParty == 0) {
                    pouchData->followingParty = party;
                    pouchData->followerPartyId = party;
                }
            }
            manager->m_PartyManager->entryPouchParty();
            manager->m_MaplinkManager->disposPlayer();
        }
        btl::g_BattleWork->onEnterField();
    }
}

static inline void SetupGobjItemParam(Manager* manager) {
    if (!manager->m_SceneMap) {
        // The gobj item settings: the map's own, else "default"; their course group is
        // looked up by the course once and kept in the record.
        manager->m_GobjItemParam = nullptr;
        fs::ElfFile* file = g_Wld->m_GobjItemData.getAs<res::ResElf>()->m_File;
        s32 num = *static_cast<const s32*>(file->getSymbol("wld::fld::data::s_data_num"));
        data::GobjItemParam* param =
            static_cast<data::GobjItemParam*>(file->getSymbol("wld::fld::data::s_gobjItemParam"));
        const char* map = pouch::g_PouchData->mapName.c_str();
        // FAKE: the end is taken before each loop and the record found kept by one block after both,
        // as main's registers are (docs/FAKES.md).
        data::GobjItemParam* record;
        if (num > 0) {
            record = param;
            param = &param[static_cast<u32>(num - 1)] + 1;
            for (s32 i = 0; i < num; i++, record++) {
                if (strcmp(map, record->map) == 0) {
                    goto found;
                }
            }
        }
        if (manager->m_GobjItemParam == nullptr) {
            param = static_cast<data::GobjItemParam*>(file->getSymbol("wld::fld::data::s_gobjItemParam"));
            // FAKE: main tests the count again (docs/FAKES.md).
            FAKE_VALUE(num);
            if (num > 0) {
                record = param;
                param = &param[static_cast<u32>(num - 1)] + 1;
                for (s32 i = 0; i < num; i++, record++) {
                    if (strcmp("default", record->map) == 0) {
                        goto found;
                    }
                }
            }
            if (manager->m_GobjItemParam == nullptr) {
                return;
            }
        }
        goto group;
    found:
        param = record;
        manager->m_GobjItemParam = record;
    group:
        FindGobjItemGroup(param, file);
        if (param->group != nullptr) {
            // The group's courses joined by "," (main builds the text and drops it).
            std::string courses;
            for (s32 i = 0; i < data::GobjItemGroup::COURSE_NUM; i++) {
                if (param->group->courses[i] != nullptr) {
                    courses.append(param->group->courses[i]);
                    courses.append(",");
                }
            }
        }
    }
}

// Places the map's characters and objects from its data modules after the loads, in this order:
// Mario's move work; the renderer's event 8; the field's system events forgotten; the HUD's icon
// archives opened again and the HUD set up (not for a scene's own map); two hidden NPCs; the
// NPCs (data_Npc); the map objects (data_Mobj, data_Aobj); the items not got yet (data_Item);
// the bounding shapes (data_Bshape); the batched objects' cull settings (data_Gobj), grass
// models (data_GobjRes) and settings (data_param_gobj); the collision's height limit; the map
// links and Mario's place; the partners; the battle's field entry; the gobj item settings; the
// renderer's event 6; then the map counts as loaded (0x71003ed570, 7264 bytes).
// 0x71003ed570
void Manager::disposMap() {
    player::InitMoveWork();
    {
        gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
        gfx::SceneDrawEvent event;
        renderer->sendEvent(gfx::Renderer::EVENT_TO_TARGET, &event);
    }
    m_SystemEvent->m_Entries.clear();

    // The HUD's icon archives, opened again.
    g_BattleIconFile = nullptr;
    g_Icon3dFile = nullptr;
    g_BattleIconFile = fs::g_Manager->openNow<fs::BntxFile>("contents:/ui/icon/icon.bntx", &fs::g_Memory);
    if (g_Icon3dFile == nullptr) {
        g_Icon3dFile = fs::g_Manager->openNow<fs::BntxFile>("contents:/ui/icon/icon_3d.bntx", &fs::g_Memory);
    }
    if (!m_SceneMap) {
        ui::hud::Initialize();
        ui::hud::winModelInit();
    }

    bool mujBeforeStg0_02 = IsMujBeforeStg0_02AtStart();
    bool tou13BeforeStg3_30_02 = IsTou13BeforeStg3_30_02();

    // FAKE: one storage for both NPCs' handles, kept to the end (docs/FAKES.md): main's slot is
    // shared by the two and by nothing after them.
    alignas(npc::NpcHandle) u8 handleStorage[sizeof(npc::NpcHandle)];
    DisposHiddenNpcs(this, handleStorage, mujBeforeStg0_02, tou13BeforeStg3_30_02);
    DisposNpcs(this, mujBeforeStg0_02);
    DisposMobjs(this);
    DisposAobjs(this);
    DisposItems(this);
    DisposBshapes(this);
    DisposGobjs(this);

    // The collision's height limit.
    g_CollisionScene->m_Scene->createYLimit();

    // The map links start (the map's and the common ones) and Mario is put at the one he enters
    // by, without a partner yet.
    if (m_MapElf != nullptr) {
        fs::ElfFile* mapFile = m_MapElf->m_File;
        fs::ElfFile* commonFile = m_CommonElf->m_File;
        m_MaplinkManager->start(mapFile, commonFile, "", false);
    } else {
        m_MaplinkManager->start(nullptr, nullptr, "", false);
    }
    m_MaplinkManager->placePlayer();
    g_Manager->m_PlayerManager->find("mario")->m_Party = nullptr;
    EntryParties(this);
    SetupGobjItemParam(this);
    {
        gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
        gfx::SceneDrawEvent disposed;
        renderer->sendEvent(gfx::Renderer::EVENT_MAP_READY, &disposed);
    }
    m_MapLoaded = true;
}

// 0x71003ef1d0
void Manager::loadNextMap() {
    maplink::Manager* maplink = m_MaplinkManager;
    const char* map = nullptr;
    switch (maplink->m_ArriveSide) {
    case 1:
    case 4:
    case 5:
        if (maplink->m_EnterName.c_str_or_null() != nullptr) {
            map = maplink->m_EnterName.c_str_or_null();
            break;
        }
        // fall through
    case 2:
    case 3:
        map = maplink->m_ExitLink.nextMapOrNull();
        break;
    default:
        break;
    }
    const char* link = m_MaplinkManager->m_ExitLink.nextNameOrNull();
    const gmap::MapData* mapData = gmap::FindMapData(map, g_Manager->m_MapData->m_Group);
    m_MapData = mapData;
    pouch::PouchData& pouchData = *pouch::g_PouchData;
    pouchData.mapName = mapData->m_Name;
    pouch::g_PouchData->beroName = link;
    loadMapMessage();
    loadMapData(map);
    loadBattleSetup(map, m_MapData->m_CourseId);
    m_MaplinkManager->setEnterLink(map, link);
}

// 0x71003ef308
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Manager::cacheLoad(const char* name) {
    const gmap::MapData* map = gmap::FindMapData(name, g_Manager->m_MapData->m_Group);
    cacheLoadMapData(name);
    const char* course = map->m_CourseId;
    res::PushCategory(RES_CATEGORY_CACHE);
    LoadBattleDispos(course);  // 0x71004e2480
    res::g_ResManager->popCategory();
}

// Loads the data modules of the map `name` in the cache's category, as loadMapData does: the
// NPC module with the entry's variant, the object modules with its object variant, the item
// module with its item variant, the others by the map's name; the common link table while the
// field has none; the map's parameters and the files the data table
// "wld::fld::data::s_data" lists ("wld::fld::data::kNum" of them).
// 0x71003ef408
void Manager::cacheLoadMapData(const char* name) {
    char path[0x100] = {};
    res::PushCategory(RES_CATEGORY_CACHE);
    const gmap::MapData* map = nullptr;
    const gmap::MapData* table =
        static_cast<const gmap::MapData*>(g_Wld->m_MapIdData.getAs<res::ResElf>()->getSymbol("wld::fld::data::s_data"));
    for (const gmap::MapData* entry = table; entry != nullptr && entry->m_Name != nullptr; entry++) {
        if (strcmp(entry->m_Name, name) == 0) {
            map = entry;
            break;
        }
    }

    {
        std::string id = name;
        if (map->m_Variant != nullptr) {
            id = map->m_Variant;
        }
        snprintf(path, sizeof(path), "contents:/data/map/%s/data_Npc.elf", id.c_str());
        if (fs::g_Manager->exists(path)) {
            res::g_ResManager->load<res::ResElf>(path);
        }
    }
    {
        std::string id = name;
        if (map->m_ObjVariant != nullptr) {
            id = map->m_ObjVariant;
        }
        snprintf(path, sizeof(path), "contents:/data/map/%s/data_Mobj.elf", id.c_str());
        if (fs::g_Manager->exists(path)) {
            res::g_ResManager->load<res::ResElf>(path);
        }
    }
    {
        std::string id = name;
        if (map->m_ObjVariant != nullptr) {
            id = map->m_ObjVariant;
        }
        snprintf(path, sizeof(path), "contents:/data/map/%s/data_Aobj.elf", id.c_str());
        if (fs::g_Manager->exists(path)) {
            res::g_ResManager->load<res::ResElf>(path);
        }
    }
    {
        std::string id = name;
        if (map->m_ObjVariant != nullptr) {
            id = map->m_ObjVariant;
        }
        snprintf(path, sizeof(path), "contents:/data/map/%s/data_GobjRes.elf", id.c_str());
        if (fs::g_Manager->exists(path)) {
            res::g_ResManager->load<res::ResElf>(path);
        }
    }
    snprintf(path, sizeof(path), "contents:/data/map/%s/data_Gobj.elf", name);
    if (fs::g_Manager->exists(path)) {
        res::g_ResManager->load<res::ResElf>(path);
    }
    snprintf(path, sizeof(path), "contents:/data/map/%s/data_Effect.elf", name);
    if (fs::g_Manager->exists(path)) {
        res::g_ResManager->load<res::ResElf>(path);
    }
    {
        std::string id = name;
        if (map->m_ItemVariant != nullptr) {
            id = map->m_ItemVariant;
        }
        snprintf(path, sizeof(path), "contents:/data/map/%s/data_Item.elf", id.c_str());
        if (fs::g_Manager->exists(path)) {
            res::g_ResManager->load<res::ResElf>(path);
        }
    }
    snprintf(path, sizeof(path), "contents:/data/map/%s/data_Bshape.elf", name);
    if (fs::g_Manager->exists(path)) {
        res::g_ResManager->load<res::ResElf>(path);
    }
    snprintf(path, sizeof(path), "contents:/data/map/%s/data_MapLink.elf", name);
    if (fs::g_Manager->exists(path)) {
        res::g_ResManager->load<res::ResElf>(path);
    }
    if (m_CommonElf == nullptr) {
        strcpy(path, "contents:/data/map/cmn/data_MapLink.elf");
        if (fs::g_Manager->exists(path)) {
            res::g_ResManager->load<res::ResElf>(path);
        }
    }
    snprintf(path, sizeof(path), "contents:/data/map/%s/MapParam.elf", name);
    if (fs::g_Manager->exists(path)) {
        res::g_ResManager->load<res::ResElf>(path);
        const s32* count = static_cast<const s32*>(m_FieldDataElf->getSymbol("wld::fld::data::kNum"));
        if (count != nullptr) {
            s32 num = *count;
            for (s32 i = 0; i < num; i++) {
                const data::DataFile* files =
                    static_cast<const data::DataFile*>(m_FieldDataElf->getSymbol("wld::fld::data::s_data"));
                const data::DataFile* file = files != nullptr ? &files[i] : nullptr;
                snprintf(path, sizeof(path), "contents:%s", file->m_Path);
                if (fs::g_Manager->exists(path)) {
                    res::g_ResManager->load<res::ResElf>(path);
                }
            }
        }
    }
    res::g_ResManager->popCategory();
}

// The field viewer's map set-up (StateEnterFieldViewer), where no map is loaded: the start of
// setupMap's resets (the 3D camera follows the field's timer in its first mode, the collision,
// the event cases and the NPCs' battle entries), the map's resource and effect categories that
// releaseMap pops, the sound's field preparation, then the map counts as loaded (0x71003efc84).
// 0x71003efc84
void Manager::setupViewerMap() {
    if (m_MapLoaded) {
        return;
    }
    gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d();
    camera->m_Clock.m_ParentTimer = m_Timer;
    g_Wld->m_GfxObj->getCamera3d()->m_Controller->setMode(0);
    m_ColManager->clear();
    ResetCases(m_CasesManager);
    // The NPC manager's battle entries are emptied.
    m_NpcManager->m_BattleEntries.clear();
    res::PushCategory(RES_CATEGORY_MAP);
    eft::g_Manager->pushCategory(g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj,
                                 g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d,
                                 g_Wld->m_GfxObj->m_Scenes[0].m_Scene2dEarly);
    snd::g_GogoS->PrepareField();
    m_MapLoaded = true;
}

// Clears the switches of the map left behind: the groups named, comma-separated, by the exit
// link's sub-direction ("ALL" every local switch, "" the course's), or the course's group when
// the next map is in another course.
static inline std::vector<std::string> SplitSwitchGroups(const std::string& text, const std::string& sep) {
    std::regex separator(sep);
    std::sregex_token_iterator it(text.begin(), text.end(), separator, -1);
    std::sregex_token_iterator end;
    return std::vector<std::string>(it, end);
}

// 0x71003efe84
void Manager::clearSwitchGroups() {
    const gmap::MapData* next =
        gmap::FindMapData(m_MaplinkManager->getExitLink()->nextMapOrNull(), g_Manager->m_MapData->m_Group);
    bool sameCourse = strcmp(pouch::g_PouchData->courseName.c_str(), next->m_CourseId) == 0;
    const char* groups = g_Manager->m_MaplinkManager->getExitLink()->m_DirSub.c_str();
    if (groups == nullptr) {
        if (!sameCourse) {
            pouch::g_Switch->clearGroup("COURCE");
        }
        return;
    }

    std::vector<std::string> names = SplitSwitchGroups(groups, ",");
    if (!names.empty()) {
        if (sameCourse) {
            for (const std::string& group : names) {
                if (group == "ALL") {
                    pouch::Switch* sw = pouch::g_Switch;
                    sw->m_Lsw.clear();
                    sw->m_Lswf.clear();
                } else if (group == "") {
                } else {
                    pouch::g_Switch->clearGroup(group.c_str());
                }
            }
        } else {
            for (const std::string& group : names) {
                if (group == "ALL") {
                    pouch::Switch* sw = pouch::g_Switch;
                    sw->m_Lsw.clear();
                    sw->m_Lswf.clear();
                } else if (group == "") {
                    pouch::g_Switch->clearGroup("COURCE");
                } else {
                    pouch::g_Switch->clearGroup(group.c_str());
                }
            }
        }
    }
}

// The log of the three maps whose defeated NPCs stay defeated, the newest first: DeathInfo's
// three strings. FIXME: the third is mapped as clearMapId.
static std::string& DeathGroupLog(pouch::DeathInfo& info, s32 index) {
    return index == 0 ? info.mapIdLog[0] : index == 1 ? info.mapIdLog[1] : info.clearMapId;
}

// 0x71003f0e14
void Manager::clearNpcGroups() {
    // The flag is dropped on every way out, so it only ever skips one map change.
    if (!m_DisablePushDeathGroupLog) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        const char* nextMap = g_Manager->m_MaplinkManager->getExitLink()->nextMapOrNull();
        const gmap::MapData* next = gmap::FindMapData(nextMap, g_Manager->m_MapData->m_Group);
        if (next == nullptr || g_Manager->m_MapData->m_NpcGroup == next->m_NpcGroup) {
            // Within one NPC group: only the log of the map two changes ago goes, when it is not the
            // next map and its map has no group of its own.
            std::string& log = DeathGroupLog(pouch->deathInfo, 2);
            if (!log.empty() && log.compare(nextMap) != 0) {
                const gmap::MapData* old = gmap::FindMapData(log.c_str(), g_Manager->m_MapData->m_Group);
                if (old != nullptr && old->m_GroupName != nullptr && strcmp(old->m_GroupName, "2マップ") == 0) {
                    ClearNpcGroup(log);
                }
            }
            log.clear();
        } else {
            std::string group = "NPC_MapGroup_";
            group += std::to_string(g_Manager->m_MapData->m_NpcGroup);
            pouch::g_Switch->clearGroup(group.c_str());
            std::string& clearLog = DeathGroupLog(pouch->deathInfo, 2);
            ClearNpcGroup(clearLog);
            std::string& log0 = DeathGroupLog(pouch->deathInfo, 0);
            if (!log0.empty()) {
                {
                    const char* p = log0.c_str();
                    std::string tmp = "NPC_";
                    tmp.append(p);
                    group = tmp;
                }
                pouch::g_Switch->clearGroup(group.c_str());
            }
            std::string& log1 = DeathGroupLog(pouch->deathInfo, 1);
            if (!log1.empty()) {
                {
                    const char* p = log1.c_str();
                    std::string tmp = "NPC_";
                    tmp.append(p);
                    group = tmp;
                }
                pouch::g_Switch->clearGroup(group.c_str());
            }
            log0 = "";
            log1 = "";
            clearLog = "";
        }
    }
    m_DisablePushDeathGroupLog = false;
}

// Clears the NPC switches of the map `name` ("NPC_<name>") and empties it.
// 0x71003f1480
void ClearNpcGroup(std::string& name) {
    if (!name.empty()) {
        const char* p = name.c_str();
        std::string group = "NPC_";
        group.append(p);
        pouch::g_Switch->clearGroup(group.c_str());
        name.clear();
    }
}

// Logs the map being left as the latest of the three maps whose defeated NPCs stay defeated.
// 0x71003f1354
void Manager::pushDeathGroupLog() {
    if (m_DisablePushDeathGroupLog) {
        return;
    }
    pouch::DeathInfo& info = pouch::g_PouchData->deathInfo;
    std::deque<std::string> maps;
    for (s32 i = 0; i < 2; i++) {
        if (info.mapIdLog[i] != pouch::g_PouchData->mapName.c_str() && !info.mapIdLog[i].empty()) {
            maps.emplace_front(info.mapIdLog[i]);
        }
    }
    maps.emplace_front(pouch::g_PouchData->mapName.c_str());
    // The newest three are kept, the newest first.
    if (maps.size() > 1) {
        info.clearMapId = maps.back();
        maps.pop_back();
    }
    for (s32 i = 0; i < 2; i++) {
        if (i < maps.size()) {
            info.mapIdLog[i] = maps[i];
        } else {
            info.mapIdLog[i] = "";
        }
    }
}

// Notes the map being left as the last stage and course, clears its switch groups and keeps the
// pouch's names of the next map.
// 0x71003f19c0
void Manager::recordMapChange() {
    clearSwitchGroups();
    const gmap::MapData* next =
        gmap::FindMapData(g_Manager->m_MaplinkManager->getExitLink()->nextMapOrNull(), g_Manager->m_MapData->m_Group);
    {
        const gmap::MapData* current = m_MapData;
        maplink::Manager* maplink = m_MaplinkManager;
        as::string stage(current->m_StageId != nullptr ? current->m_StageId : "");
        maplink->m_LastStageId = stage;
    }
    {
        const gmap::MapData* current = m_MapData;
        maplink::Manager* maplink = m_MaplinkManager;
        as::string course(current->m_CourseId != nullptr ? current->m_CourseId : "");
        maplink->m_LastCourseId = course;
    }
    // The pouch is read before each name and the string assigned (the name chosen first).
    {
        pouch::PouchData* pouchData = pouch::g_PouchData;
        pouchData->stageName = next->m_StageId != nullptr ? next->m_StageId : "";
    }
    {
        pouch::PouchData* pouchData = pouch::g_PouchData;
        pouchData->courseName = next->m_CourseId != nullptr ? next->m_CourseId : "";
    }
    if (m_GobjItemParam != nullptr && m_GobjItemParam->group != nullptr) {
        bool match = false;
        for (s32 i = 0; i < 8; i++) {
            const char* name = m_GobjItemParam->group->courses[i];
            if (name != nullptr && std::strcmp(name, pouch::g_PouchData->courseName.c_str()) == 0) {
                match = true;
            }
        }
        if (!match) {
            pouch::g_PouchData->gobjItemCount = 0;
        }
    }
}

// FAKE: taking chr::ChrHandle by value makes Clang pass the temporary as an unmarked call argument
// instead of a lifetime-bounded temporary, preventing StackColoring from merging chr1/chr2/chr3.
static inline void EntryEffectWithChr(eft::Handle& outHandle, const char* label, eft::Manager* mgr,
                                        wld::chr::ChrHandle chr, const char* joint,
                                        const nn::util::Vector3fType& pos, f32 scale) {
    new (&outHandle) eft::Handle(mgr->entry(label, chr, joint, pos, scale));
}

// The effects the map's data module places ("wld::fld::data::s_disposEffect",
// "wld::fld::data::disposEffect_num" of them): at a position, on a character's bone or on the
// map's model.
// 0x71003f1d04
void Manager::disposEffects(fs::ElfFile* elf) {
    const s32* count = static_cast<const s32*>(elf->getSymbol("wld::fld::data::disposEffect_num"));
    s32 num = count != nullptr ? *count : 0;
    for (s32 i = 0; i < num; i++) {
        const data::DisposEffect* entries =
            static_cast<const data::DisposEffect*>(elf->getSymbol("wld::fld::data::s_disposEffect"));
        if (entries == nullptr) {
            continue;
        }
        const data::DisposEffect& entry = entries[i];
        auto setEffectInfo = [&](const eft::Handle& handle, bool pinX28) {
            eft::Effect* effect;
            if (pinX28) {
                // FAKE: pin Arm 3's effect to x28 so umull takes x27 instead of x28 (docs/FAKES.md).
                register eft::Effect* p asm("x28") = handle.m_Effect;
                FAKE_VALUE(p);
                effect = p;
            } else {
                effect = handle.m_Effect;
            }
            if (effect != nullptr) {
                u32 effectId = effect->m_Id;
                // FAKE: keep effect->m_Id (w26) loaded before handle.m_Id (w21) so BranchFolding
                // tail-merges Arm 3's setEffectInfo with the main path (docs/FAKES.md).
                FAKE_VALUE_VOLATILE(effectId);
                u32 id = handle.m_Id;
                // FAKE: opaque bool keeps effectId == id && effectId != 0 separate from effectId == id.
                if (__builtin_annotation(effectId == id, "fake") && effectId != 0) {
                    if (entry.m_Name != nullptr && entry.m_Name[0] != '\0') {
                        size_t length = strlen(entry.m_Name);
                        if (length > sizeof(effect->m_Name) - 1) {
                            length = sizeof(effect->m_Name) - 1;
                        }
                        memcpy(effect->m_Name, entry.m_Name, length);
                        effect->m_Name[length] = '\0';
                    }
                }
                if (effectId == id) {
                    if (entry.m_Group != nullptr && entry.m_Group[0] != '\0') {
                        effect->m_GroupId.assign(entry.m_Group);
                    }
                }
            }
        };
        f32 scale;
        eft::Handle handle{eft::Handle::NoInit()};
        auto makeVec = [](const nn::util::Float3& v) {
            nn::util::Vector3f res;
            nn::util::VectorSet(&res, v.x, v.y, v.z);
            return res;
        };
        if (entry.m_Chr != nullptr) {
            if (entry.m_Joint != nullptr) {
                // FAKE: keep entry.m_Chr in x0 and prevent SimplifyCFG from hoisting entry.m_Label
                // above the entry.m_Joint check (docs/FAKES.md).
                const char* chr = entry.m_Chr;
                FAKE_VALUE(chr);
                const char* label = entry.m_Label;
                EntryEffectWithChr(
                    handle, label, eft::g_Manager,
                    chr::GetHandle(chr, chr::ChrHandle()),
                    entry.m_Joint,
                    (scale = entry.m_Scale, makeVec(entry.m_Pos)),
                    scale);
            } else {
                EntryEffectWithChr(
                    handle, entry.m_Label, eft::g_Manager,
                    chr::GetHandle(entry.m_Chr, chr::ChrHandle()),
                    nullptr,
                    (scale = entry.m_Scale, makeVec(entry.m_Pos)),
                    scale);
            }
        } else {
            if (entry.m_Joint != nullptr) {
                eft::Handle handle2{eft::Handle::NoInit()};
                const char* label = entry.m_Label;
                const char* mapId = m_MapData->m_MapId;
                // FAKE: lift `this` spill weight above 0x500004000 so umull evicts 0x500004000 into
                // x27 instead of `this` into x19 (docs/FAKES.md).
                FAKE_USE_VOLATILE(this);
                EntryEffectWithChr(
                    handle2, label, eft::g_Manager,
                    chr::ChrHandle(gmap::GetHandle(mapId, gmap::GmapHandle())),
                    entry.m_Joint,
                    (scale = entry.m_Scale, makeVec(entry.m_Pos)),
                    scale);
                setEffectInfo(handle2, true);
                continue;
            } else {
                nn::util::Vector3f pos1;
                nn::util::Vector3f rot;
                const char* label = entry.m_Label;
                nn::util::VectorSet(&pos1, entry.m_Pos.x, entry.m_Pos.y, entry.m_Pos.z);
                eft::Manager* mgr = eft::g_Manager;
                scale = entry.m_Scale;
                nn::util::VectorSet(&rot, entry.m_Rot.x, entry.m_Rot.y, entry.m_Rot.z);
                new (&handle) eft::Handle(mgr->entry(label, pos1, rot, scale, false));
            }
        }
        setEffectInfo(handle, false);
    }
}

}  // namespace fld

namespace chr {

// 0x71003f2050
// Each manager is reached through the field manager's global again after every lookup. A
// character of the gmap, player or NPC managers is named with the link-time setLink(); the others
// with the out-of-line set() (FAKE: util::Handle<T>::SetTag, docs/FAKES.md).
ChrHandle GetHandle(const char* name, ChrHandle owner) {
    if (name == nullptr || name[0] == '\0') {
        return ChrHandle();
    }
    if (strcmp(name, "me") == 0) {
        return owner;
    }
    if (Chr* chr = fld::g_Manager->m_GmapManager->find(name)) {
        return ChrHandle(chr, util::Handle<Chr>::DeferredTag{});
    }
    if (Chr* chr = fld::g_Manager->m_PlayerManager->find(name)) {
        return ChrHandle(chr, util::Handle<Chr>::DeferredTag{});
    }
    if (Chr* chr = fld::g_Manager->m_NpcManager->find(name)) {
        return ChrHandle(chr, util::Handle<Chr>::DeferredTag{});
    }
    if (Chr* chr = fld::g_Manager->m_PartyManager->find(name)) {
        return ChrHandle(chr, util::Handle<Chr>::SetTag{});
    }
    if (Chr* chr = fld::item::Find(name)) {
        return ChrHandle(chr, util::Handle<Chr>::SetTag{});
    }
    if (Chr* chr = fld::mobj::Find(name)) {
        return ChrHandle(chr, util::Handle<Chr>::SetTag{});
    }
    return ChrHandle();
}

}  // namespace chr
}  // namespace wld

namespace wld {
namespace res {

Manager::~Manager() {
    stop();
    m_Alloc.Finalize();
}

bool Manager::isLoaded() {
    for (u32 i = 0; i < CATEGORY_COUNT; i++) {
        for (Res& res : m_Lists[i]) {
            if (!res.isLoaded()) {
                return false;
            }
        }
    }
    return true;
}

// The name test reads the resource through the handle (the lambda takes the handle by
// reference): the handle is then not known to stay inside release, so the callers keep both
// vtable stores of the temporary handles they pass.
void Manager::release(const ResHandle& handle) {
    Res* res = handle.operator->();
    u32 category = res->m_Category == 0 ? m_Category : res->m_Category;
    List& list = m_Lists[category];
    List::iterator it =
        std::find_if(list.begin(), list.end(), [&](Res& r) { return strcmp(handle->m_Name, r.m_Name) == 0; });
    if (it == list.end()) {
        return;
    }
    if (--it->m_RefCount == 0) {
        Res* found = &*it;
        m_Lists[m_Category].erase(*found);
        found->~Res();
        m_Alloc.Free(found);
    }
}

void Manager::releasePath(const char* path) {
    List& list = m_Lists[m_Category];
    List::iterator it = std::find_if(list.begin(), list.end(), [path](Res& r) { return strcmp(path, r.m_Name) == 0; });
    if (it != list.end() && --it->m_RefCount == 0) {
        Res* found = &*it;
        m_Lists[m_Category].erase(*found);
        found->~Res();
        m_Alloc.Free(found);
    }
}

void Manager::popCategory() {
    m_Category = m_CategoryStack.front();
    m_CategoryStack.pop_front();
}

void Manager::unloadCategory(u32 category, bool) {
    pushCategory(category);
    List& list = m_Lists[category];
    while (!list.empty()) {
        release(ResHandle(&list.front()));
    }
    popCategory();
}

void Manager::unloadCommon() {
    if (m_CommonLoaded) {
        pushCategory(8);
        unloadCategory(8, false);
        unloadCategory(3, false);
        unloadCategory(4, false);
        popCategory();
        m_CommonLoaded = false;
    }
}

Manager::Manager() : m_Enabled(false), m_Category(0), m_CommonLoaded(false) {}

}  // namespace res
}  // namespace wld

// FAKE: wld::Manager's initialisation (0x71002f179c, not written yet) constructs the pool and
// calls Pool::Initialize; until it is written, explicit instantiations emit the pool's members
// here, where main has them.
template class util::FastAllocLite<wld::res::Res, 64>;
template class util::FastAllocBase<wld::res::Res, 64, u16>;


namespace wld {
namespace res {
class ResFile;
class ResLight;
class ResModel;
class ResScript;
class ResTexture;
}  // namespace res
}  // namespace wld

// The resources' type nodes (main keeps them here, after g_Manager; every user reaches them
// through the GOT).
template const wld::res::ResType* wld::res::GetResType<wld::res::Res>();
template const wld::res::ResType* wld::res::GetResType<wld::res::ResScript>();
template const wld::res::ResType* wld::res::GetResType<wld::res::ResFile>();
template const wld::res::ResType* wld::res::GetResType<wld::res::ResModel>();
template const wld::res::ResType* wld::res::GetResType<wld::res::ResTexture>();
template const wld::res::ResType* wld::res::GetResType<wld::res::ResElf>();
template const wld::res::ResType* wld::res::GetResType<wld::res::ResLight>();
