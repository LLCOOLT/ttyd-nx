// The base of the maps as characters: wld::map::MapBase (0x710054387c-0x7100544930).

#include "wld/map/map_base.h"

#include <cstdio>
#include <cstring>
#include <limits>
#include <string>

#include "collision/hit/check_c_tree.h"
#include "collision/mesh/mesh_data.h"
#include "fs/elf_file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "mem/manager.h"
#include "script/game.h"
#include "wld/cam/road_data.h"
#include "wld/chr/sync_bones.h"
#include "wld/fld/manager.h"

namespace wld {
namespace map {

inline void RoadCamera::setup() {
    const cam::RoadData* data = static_cast<const cam::RoadData*>(m_File->getSymbol("data::fld::roadcam::data"));
    m_Data = data;
    m_Loaded = true;
    cam::RoadData* copy = static_cast<cam::RoadData*>(mem::g_Manager->Alloc(sizeof(cam::RoadData), 0x10, 0));
    std::memset(copy, 0, sizeof(cam::RoadData));
    m_Copy = copy;
    std::memcpy(copy, data, sizeof(cam::RoadData));
}

inline RoadCamera::~RoadCamera() {
    if (m_Copy != nullptr) {
        mem::g_Manager->GetAllocator(0)->Free(m_Copy);
    }
    m_Data = nullptr;
    m_Copy = nullptr;
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
        m_File = nullptr;
    }
    m_Loaded = false;
}

// 0x710054387c
// 0x7100543920 (the deleting destructor)
MapBase::~MapBase() {
    delete m_RoadCamera;
}

// 0x71005439e4
void MapBase::updateVisibility() {
    if (m_UpdateEnabled) {
        Chr::updateVisibility();
    }
}

// 0x71005439f4
void MapBase::updateBefore() {
    if (m_UpdateEnabled) {
        Chr::updateBefore();
    }
}

// 0x7100543a04
void MapBase::updateChildren() {
    if (m_UpdateEnabled) {
        Chr::updateChildren();
    }
}

// 0x7100543a14
void MapBase::updateMove() {
    if (m_UpdateEnabled) {
        Chr::updateMove();
    }
}

// 0x7100543a24
void MapBase::updateHit() {
    if (m_UpdateEnabled) {
        Chr::updateHit();
    }
}

// 0x7100543a34
void MapBase::load(const char* name, const char* dir, const char* model, const char* variant, const char* extra) {
    char path[0x100];
    std::strcpy(m_Name, name);
    m_ModelLoads.request(dir, model, true, fld::g_Manager->m_ViewerMode, variant, extra);
    m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), m_Name, 0);
    updateAttached();
    if (!fld::g_Manager->m_ViewerMode) {
        {
            std::string csbPath = std::string("contents:/") + dir + "/" + model + ".csb";
            std::string ctbPath = std::string("contents:/") + dir + "/" + model + ".ctb";
            fs::File* csb = fs::g_Manager->openNow<fs::File>(csbPath.c_str(), &fs::g_Memory);
            fs::File* ctb = fs::g_Manager->openNow<fs::File>(ctbPath.c_str(), &fs::g_Memory);
            std::shared_ptr<collision::mesh::MeshData> mesh = collision::mesh::MeshData::Create(*csb, *ctb, nullptr);
            fs::g_Manager->release(ctb);
            fs::g_Manager->release(csb);
            m_MapMesh = std::move(mesh);
        }
        // A map without a collision mesh (other than the battle stages) gets an empty one and no synced bones.
        bool isEmpty = false;
        if (m_MapMesh == nullptr) {
            if (std::string("map/battle") != dir) {
                m_MapMesh = collision::mesh::MeshData::CreateEmpty();
                isEmpty = true;
            }
        }
        g_CollisionScene->setMesh(m_MapMesh);
        collision::object::ObjRoot::MeshDesc desc(m_MapMesh);
        m_HitShape->addMesh("mesh", desc, 0x100, 0x21);
        m_HitShape->m_Name = std::string_view("map");
        g_CollisionScene->m_MapHitShape = m_HitShape;
        if (!isEmpty) {
            gfx::models::DefaultObj* syncModelObj = m_ModelLoads.m_Model->getCurrentObj();
            chr::SyncBones* sync = new chr::SyncBones();
            sync->setup(&m_MapMesh, syncModelObj);
            m_SyncBones.reset(sync);
            nn::util::MatrixRowMajor4x3fType mtx = m_ModelLoads.m_Model.get()->getSrt().m_WorldMatrix;
            mtx._m.val[3] = m_Position._v;
            m_SyncBones->update(&mtx, (m_AttributeFlags >> 29) & 1, true);
        }
    }
    m_ModelLoads.m_Model.get()->getObj()->m_IsScenery = true;
    RoadCamera* camera = m_RoadCamera;
    std::sprintf(path, "contents:/%s/%s.cam", dir, model);
    camera->m_File = fs::g_Manager->openNow<fs::ElfFile>(path, &fs::g_Memory);
    if (camera->m_File->getData() != nullptr) {
        camera->setup();
    }
    m_Direction.setPeraType(0);
    m_UpdateEnabled = true;
}

// 0x71005444a8
void MapBase::loadBattle(const char* name, const char* dir, const char* model, const char* variant) {
    std::strcpy(m_Name, name);
    m_ModelLoads.request(dir, model, false, false, variant, nullptr);
    char path[0x100];
    std::sprintf(path, "contents:/%s/%s.csb", dir, model);
    m_CsbFile = fs::g_Manager->open<fs::File>(path, &fs::g_Memory);
    std::sprintf(path, "contents:/%s/%s.ctb", dir, model);
    m_CtbFile = fs::g_Manager->open<fs::File>(path, &fs::g_Memory);
    RoadCamera* camera = m_RoadCamera;
    // FAKE: empty asm: `dir` is a local range of exactly 2 x 32 instructions, so greedy allocates `variant`
    // before it; one more use makes it global and it takes the register before `variant`.
    FAKE_USE_VOLATILE(dir);
    std::sprintf(path, "contents:/%s/%s.cam", dir, model);
    camera->m_File = fs::g_Manager->openNow<fs::ElfFile>(path, &fs::g_Memory);
    if (camera->m_File->getData() != nullptr) {
        camera->setup();
    }
    m_Direction.setPeraType(0);
}

// 0x7100544628
bool MapBase::updateLoad() {
    if (m_StateReady) {
        return true;
    }
    if (!m_ModelLoads.m_Set->isDone()) {
        return false;
    }
    if (m_CsbFile != nullptr && !m_CsbFile->isFlag(fs::File::FLAG_READY)) {
        return false;
    }
    if (m_CtbFile != nullptr && !m_CtbFile->isFlag(fs::File::FLAG_READY)) {
        return false;
    }
    RoadCamera* camera = m_RoadCamera;
    if (!camera->m_File->isFlag(fs::File::FLAG_READY)) {
        return false;
    }
    if (!camera->m_Loaded && camera->m_File->getData() != nullptr) {
        const cam::RoadData* data =
            static_cast<const cam::RoadData*>(camera->m_File->getSymbol("data::fld::roadcam::data"));
        camera->m_Data = data;
        camera->m_Loaded = true;
        cam::RoadData* copy = static_cast<cam::RoadData*>(mem::g_Manager->Alloc(sizeof(cam::RoadData), 0x10, 0));
        std::memset(copy, 0, sizeof(cam::RoadData));
        camera->m_Copy = copy;
        std::memcpy(copy, data, sizeof(cam::RoadData));
    }
    const char* name = m_Name;
    m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), name, 0);
    if (m_CsbFile->getSize() != 0) {
        m_MapMesh = collision::mesh::MeshData::Create(*m_CsbFile, *m_CtbFile, nullptr);
    }
    fs::g_Manager->release(m_CsbFile);
    m_CsbFile = nullptr;
    fs::g_Manager->release(m_CtbFile);
    m_CtbFile = nullptr;
    m_ModelLoads.m_Model.get()->getObj()->m_IsScenery = true;
    updateAttached();
    m_StateReady = true;
    m_UpdateEnabled = true;
    return true;
}

// 0x7100544898
void* MapBase::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

}  // namespace map
}  // namespace wld
