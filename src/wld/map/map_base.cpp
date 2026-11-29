// The base of the maps as characters: wld::map::MapBase (0x710054387c-0x7100544930).

#include "wld/map/map_base.h"

#include <cstdio>
#include <cstring>

#include "collision/mesh/mesh_data.h"
#include "fs/elf_file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "mem/manager.h"
#include "wld/fld/manager.h"

namespace wld {
namespace map {

inline void RoadCamera::setup() {
    m_Data = static_cast<const RoadCameraData*>(m_File->getSymbol("data::fld::roadcam::data"));
    m_Loaded = true;
    m_Copy = static_cast<RoadCameraData*>(mem::g_Manager->Alloc(sizeof(RoadCameraData), 0x10, 0));
    std::memset(m_Copy, 0, sizeof(RoadCameraData));
    std::memcpy(m_Copy, m_Data, sizeof(RoadCameraData));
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
    std::strcpy(m_Name, name);
    m_ModelLoads.request(dir, model, true, fld::g_Manager->m_ViewerMode, variant, extra);
    m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), m_Name, 0);
    updateAttached();
    if (!fld::g_Manager->m_ViewerMode) {
        // TODO: about 1.6 KB: builds "contents:/" + dir + "/" + model + ".csb"/".ctb", opens both
        // at once (fs::Manager::openNow<fs::File>), makes m_MapMesh from them
        // (collision::mesh::MeshData::Create) and releases them; sets the map's collision tree
        // (CollisionMap::setTree, 0x71002122bc) from a new 0x28-byte check tree, adds the map's
        // hit part to m_HitShape (HitShape::addPart, 0x710043fb04) and sets up its sync bones
        // (SyncBones::setup / update, 0x71003d7ec4 / 0x71003d83b8).
    }
    char path[0x100];
    std::sprintf(path, "contents:/%s/%s.cam", dir, model);
    RoadCamera* camera = m_RoadCamera;
    camera->m_File = fs::g_Manager->openNow<fs::ElfFile>(path, &fs::g_Memory);
    if (camera->m_File->getData() != nullptr) {
        camera->setup();
    }
    m_Direction.setPeraType(0);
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
    std::sprintf(path, "contents:/%s/%s.cam", dir, model);
    RoadCamera* camera = m_RoadCamera;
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
        camera->setup();
    }
    m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), m_Name, 0);
    if (m_CsbFile->getSize() != 0) {
        m_MapMesh = collision::mesh::MeshData::Create(*m_CsbFile, *m_CtbFile, nullptr);
    }
    fs::g_Manager->release(m_CsbFile);
    m_CsbFile = nullptr;
    fs::g_Manager->release(m_CtbFile);
    m_CtbFile = nullptr;
    // TODO: sets a flag of the model's current model object (+0x8f9 of the object the model's
    // table at +0x100, index +0xf8, points at); base::Model is not mapped that far.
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
