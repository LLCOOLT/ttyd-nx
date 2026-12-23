// wld::Manager, the world (from its constructor to the pools' destructors): its managers and
// their globals.

#include "wld/manager.h"

#include <cstring>

#include "collision/hit/shape_obj_manager.h"
#include "fs/elf_file.h"
#include "gfx/camera.h"
#include "wld/cam/manager.h"
#include "wld/fld/data.h"
#include "wld/fld/item/data.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/manager.h"
#include "wld/gfx_obj.h"
#include "wld/res/manager.h"

// The globals the initialisation fills are defined with it in a unit not decompiled yet;
// data/lto_symbols.txt gives them hidden definitions, so that nothing here assumes them null.

namespace wld {

Manager::~Manager() {
    if (m_Initialized) {
        delete collision::hit::g_ShapeObjManager;
        collision::hit::g_ShapeObjManager = nullptr;
        m_ShapeObjManager = nullptr;
        m_FldManager->finalize();
        delete fld::g_Instance;
        m_FldManager = nullptr;
        fld::g_Instance = nullptr;
        if (m_ResManager->m_Enabled) {
            m_ResManager->m_Enabled = false;
        }
        delete res::g_Manager;
        res::g_Manager = nullptr;
        m_ResManager = nullptr;
        delete g_GfxObj;
        g_GfxObj = nullptr;
        m_GfxObj = nullptr;
        m_Initialized = false;
    }
    m_NodeAlloc.Finalize();
}

// Called here, in units not decompiled yet; the names are placeholders until those units are
// named.
namespace base {
// Allocates the two 2 MB buffers of the node heaps (0x71003ffa90).
void InitializeNodeHeaps();
}  // namespace base
namespace fld {
namespace data {
// Reads the tables of "wld::fld::data::s_Data" after loadData (0x71003ffe70).
void SetupData();
}  // namespace data
}  // namespace fld
// Reads the "wld::fld::data::kNum" counts (0x7100659928).
void SetupDataCounts();

// The battle's resources, loaded by startStaffCredit (0x7102573a68).
static res::ResHandle g_BattleResource;

// 0x71002f12fc
Manager::Manager()
    : m_GfxObj(nullptr), m_ResManager(nullptr), m_FldManager(nullptr), m_Unk28(nullptr), m_CamManager(nullptr),
      m_ShapeObjManager(nullptr), m_DataLoaded(false), m_Initialized(false), m_InGame(false) {
    m_NodeAlloc.Initialize(0xa80, 0x20);
    base::InitializeNodeHeaps();
}

// 0x71002f179c
void Manager::initialize() {
    if (m_Initialized) {
        return;
    }
    // TODO: GfxObj's constructor (0x550 bytes) is inline here and not declared yet.
    GfxObj* gfxObj = new GfxObj();
    g_GfxObj = gfxObj;
    m_GfxObj = gfxObj;

    res::Manager* resManager = new res::Manager();
    resManager->m_Alloc.Initialize(0x400, 0x20);
    m_ResManager = resManager;
    res::g_Manager = resManager;
    resManager->start();

    // TODO: fld::Manager's constructor (0x238 bytes, with its StateManager of 14 states) is
    // inline here and not declared yet; 0x71003e2b4c is its set-up.
    fld::Manager* field = new fld::Manager();
    fld::g_Instance = field;
    m_FldManager = field;
    field->setup();

    collision::hit::ShapeObjManager* shapes = new collision::hit::ShapeObjManager();
    m_ShapeObjManager = shapes;
    collision::hit::g_ShapeObjManager = shapes;

    loadData();
    m_Initialized = true;
}

// 0x71002f1ac4
void Manager::loadData() {
    if (m_DataLoaded) {
        res::g_ResManager->unloadCategory(9, false);
        m_DataLoaded = false;
    }
    m_ResManager->m_CategoryStack.push_front(m_ResManager->m_Category);
    m_ResManager->m_Category = 9;
    m_MapIdData = m_ResManager->loadNow<res::ResElf>("contents:/data/map/MapId.elf");
    m_NpcData = m_ResManager->loadNow<res::ResElf>("contents:/data/character/data_character_npc.elf");
    m_PartyData = m_ResManager->loadNow<res::ResElf>("contents:/data/character/data_character_party.elf");
    m_MobjData = m_ResManager->loadNow<res::ResElf>("contents:/data/character/data_character_mobj.elf");
    m_AobjData = m_ResManager->loadNow<res::ResElf>("contents:/data/character/data_character_aobj.elf");
    m_ItemData = m_ResManager->loadNow<res::ResElf>("contents:/data/character/data_character_item.elf");
    m_ModelNpcData = m_ResManager->loadNow<res::ResElf>("contents:/data/model/data_model_npc.elf");
    m_ModelPlayerData = m_ResManager->loadNow<res::ResElf>("contents:/data/model/data_model_player.elf");
    m_ModelMobjData = m_ResManager->loadNow<res::ResElf>("contents:/data/model/data_model_mobj.elf");
    m_ModelGobjData = m_ResManager->loadNow<res::ResElf>("contents:/data/model/data_model_gobj.elf");
    m_ModelItemData = m_ResManager->loadNow<res::ResElf>("contents:/data/model/data_model_item.elf");
    m_ModelBattleData = m_ResManager->loadNow<res::ResElf>("contents:/data/model/data_model_battle.elf");
    m_FldData = m_ResManager->loadNow<res::ResElf>("contents:/data/map/data_map_itemlottable.elf");
    m_UiData = m_ResManager->loadNow<res::ResElf>("contents:/data/data_ui.elf");
    m_ActionBalloonData =
        m_ResManager->loadNow<res::ResElf>("contents:/data/param/data_param_actionballoon.elf");
    m_PlayerData = m_ResManager->loadNow<res::ResElf>("contents:/data/param/data_param_player.elf");
    m_ChrData = m_ResManager->loadNow<res::ResElf>("contents:/data/param/data_param_jump.elf");
    m_EventFlagData = m_ResManager->loadNow<res::ResElf>("contents:/data/event/EventFlg.elf");
    m_PartyHintData = m_ResManager->loadNow<res::ResElf>("contents:/data/param/data_param_partyhint.elf");
    m_FieldData = m_ResManager->loadNow<res::ResElf>("contents:/data/param/data_param_field.elf");
    m_GobjData = m_ResManager->loadNow<res::ResElf>("contents:/data/param/data_param_gobj.elf");
    m_GobjItemData = m_ResManager->loadNow<res::ResElf>("contents:/data/param/data_param_gobj_item.elf");
    m_HouseDoorData = m_ResManager->loadNow<res::ResElf>("contents:/data/param/data_param_housedoor.elf");
    SetupDataCounts();

    m_NpcData.getAs<res::ResElf>()->m_File->buildLookup<fld::npc::NpcData>("wld::fld::data::s_npcData");
    m_PartyData.getAs<res::ResElf>()->m_File->buildLookup<fld::data::PartyData>(
        "wld::fld::data::s_partyData");
    m_MobjData.getAs<res::ResElf>()->m_File->buildLookup<fld::mobj::MobjData>(
        "wld::fld::data::s_mobjData");
    m_AobjData.getAs<res::ResElf>()->m_File->buildLookup<fld::mobj::MobjData>(
        "wld::fld::data::s_aobjData");
    m_ItemData.getAs<res::ResElf>()->m_File->buildLookup<fld::item::ItemData>("wld::fld::data::s_Data");
    m_ModelNpcData.getAs<res::ResElf>()->m_File->buildLookup<fld::data::ModelData>(
        "wld::fld::data::s_modelNpc");
    m_ModelPlayerData.getAs<res::ResElf>()->m_File->buildLookup<fld::data::ModelData>(
        "wld::fld::data::s_modelPlayer");
    m_ModelMobjData.getAs<res::ResElf>()->m_File->buildLookup<fld::data::ModelData>(
        "wld::fld::data::s_modelMobj");
    m_ModelGobjData.getAs<res::ResElf>()->m_File->buildLookup<fld::data::ModelData>(
        "wld::fld::data::s_modelGobj");
    m_ModelItemData.getAs<res::ResElf>()->m_File->buildLookup<fld::data::ModelData>(
        "wld::fld::data::s_modelItem");
    m_ModelBattleData.getAs<res::ResElf>()->m_File->buildLookup<fld::data::ModelData>(
        "wld::fld::data::s_modelBattle");
    fld::data::SetupData();
    m_ResManager->popCategory();
    m_DataLoaded = true;
}

// 0x71002f2460
void Manager::main() {
    if (!m_Initialized) {
        return;
    }
    if (m_ResManager->m_Enabled) {
        m_ResManager->isLoaded();
    }
    cam::Manager* camera = m_CamManager;
    if (camera != nullptr && (camera->m_ChangeAtOnce || camera->m_ForceUpdatePera)) {
        camera->m_Controller->update(0.0f);
        camera->current()->update(0.0f);
    }
    m_FldManager->update();
    m_FldManager->updateLate();
}

// 0x71002f24ec
void Manager::debugMain() {}

// The field camera of a game: made on the 3D camera, with its projection (25 degrees, 16:9,
// from 1 to 1000).
inline void Manager::startCamera() {
    m_GfxObj->initialize();
    cam::Manager* camera = new cam::Manager(m_GfxObj->getCamera3d()->m_Controller);
    m_CamManager = camera;
    m_GfxObj->getCamera3d()->m_Controller->m_State = camera;
    m_GfxObj->getCamera3d()->m_Controller->setMode(2);
    // setPerspective(25.0f, 16.0f / 9.0f, 1.0f, 1000.0f) with the angle stored first.
    gfx::cam::Projection* projection = m_CamManager->current()->m_Projection;
    projection->m_FovyDeg = 25.0f;
    projection->m_Aspect = 16.0f / 9.0f;
    projection->m_Near = 1.0f;
    projection->m_Far = 1000.0f;
    projection->m_FovyRad = nn::util::DegreeToRadian(25.0f);
    projection->setTypeToPerspective(false);
}

// 0x71002f24f0
void Manager::startGame() {
    if (m_InGame) {
        return;
    }
    startCamera();
    m_ResManager->loadCommon();
    m_InGame = true;
}

// 0x71002f2624
void Manager::startStaffCredit() {
    if (m_InGame) {
        return;
    }
    startCamera();
    res::PushCategory(3);
    char path[256];
    std::strcpy(path, "contents:/data/battle/data_Resource.elf");
    g_BattleResource = res::g_ResManager->loadNow<res::ResElf>(path);
    res::g_ResManager->popCategory();
    m_InGame = true;
}

// FAKE: out of line, so that the vtable is emitted here (see include/wld/res/res.h).
res::ResHandle::~ResHandle() {}
res::ResHandle::ResHandle(NoInit fields) : Handle<Res>(fields) {}
res::ResHandle::ResHandle() {}
res::ResHandle::ResHandle(Res* res) : Handle<Res>(res) {}
res::ResHandle::ResHandle(Res* res, util::Handle<Res>::DeferredTag tag) : Handle<Res>(res, tag) {}
res::ResHandle::ResHandle(const ResHandle& other) = default;

}  // namespace wld
