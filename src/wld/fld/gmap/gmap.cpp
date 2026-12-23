// The field's map as a character: wld::fld::gmap::Gmap.

#include "wld/fld/gmap/gmap.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>

#include "as/manager.h"
#include "as/string.h"
#include "collision/hit/check_c_tree.h"
#include "fs/manager.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "global/c_collision_scene.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "pouch/gsw_event.h"
#include "wld/base/model.h"
#include "wld/cam/target.h"
#include "wld/chr/hit_part.h"
#include "wld/fld/chr_views.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/gmap/state.h"
#include "wld/fld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res_script.h"

namespace wld {
namespace fld {
namespace gmap {

namespace {

/** The shared data of the map's "mesh" part: the map's collision scene. */
struct MeshPartData {
    u8 pad_0[0x8];
    CCollisionScene* m_Scene;  // 0x08
};

/** The collision scene of the map's "mesh" part, or null. */
CCollisionScene* GetMeshScene(collision::object::ObjRoot* shape) {
    collision::hit::ShapeObj* part = chr::FindPart(shape, "mesh");
    if (part->m_Owner != nullptr) {
        part->m_Owner->m_Changed = true;
    }
    const collision::object::ObjRoot::MeshDesc& desc = part->GetShape<collision::object::ObjRoot::MeshDesc>();
    // FAKE: main wrote `if (std::shared_ptr<void> data = desc.data.lock()) return ...;` with no
    // fallback return, which Nintendo's LLVM jump-threaded through ~shared_ptr before pruning the
    // null-control and non-zero-count paths to unreachable. Clang 13 folds the cleanup switch to
    // llvm.assume (or skips inlining ~shared_ptr on an unreachable branch), so spell out the
    // threaded weak-lock + shared-release CFG here.
    struct WeakPtrLayout {
        void* ptr;
        std::__shared_weak_count* cntrl;
    };
    // The counts of the shared pointer, as libc++ lays them out.
    struct SharedWeakCountLayout {
        void (**vptr)(void*);
        long shared_owners;
        long shared_weak_owners;
    };
    const WeakPtrLayout& raw = *reinterpret_cast<const WeakPtrLayout*>(&desc.data);
    std::__shared_weak_count* locked = raw.cntrl->lock();
    SharedWeakCountLayout* sc = reinterpret_cast<SharedWeakCountLayout*>(locked);
    void* ptr = raw.ptr;
    CCollisionScene* scene;
    if (ptr != nullptr) {
        scene = static_cast<MeshPartData*>(ptr)->m_Scene;
        if (__atomic_fetch_add(&sc->shared_owners, -1, __ATOMIC_ACQ_REL) == 0) {
            goto on_zero;
        }
        return scene;
    }
    if (__atomic_fetch_add(&sc->shared_owners, -1, __ATOMIC_ACQ_REL) != 0) {
        __builtin_unreachable();
    }
on_zero:
    sc->vptr[2](sc);
    locked->__release_weak();
    return scene;
}

/** The g3d model of the render object shown now. */
nn::g3d::ModelObj* GetG3dModel(gfx::models::DefaultObj* obj) {
    return static_cast<nn::g3d::ModelObj*>(obj->getG3dModel());
}

/** The bone of `obj`'s skeleton called `name`, or -1. */
s32 FindNodeBone(gfx::models::DefaultObj* obj, const char* name) {
    return gfx::lct::FindBoneIndex(obj->m_Locators->m_Skeleton, name);
}

/** The locator on bone `bone` of `obj`, or null. */
gfx::lct::Locator* FindBoneLocator(gfx::models::DefaultObj* obj, s32 bone) {
    gfx::lct::LocatorList& list = obj->m_Locators->m_Locators;
    gfx::lct::LocatorList::iterator it =
        std::find_if(list.begin(), list.end(), [bone](const gfx::lct::Locator& l) { return l.m_BoneIndex == bone; });
    return it == list.end() ? nullptr : &*it;
}

/** The locator on bone `bone` (called `name`) of `obj`, made when there is none. */
gfx::lct::Locator* GetBoneLocator(gfx::models::DefaultObj* obj, s32 bone, const char* name) {
    gfx::lct::Locator* locator = FindBoneLocator(obj, bone);
    if (locator == nullptr) {
        locator = obj->m_Locators->find(name);
    }
    return locator;
}

}  // namespace

// FAKE: m_StateManager starts out as StaticTarget::getChr()'s null, a call that ThinLTO inlines
// only at link time. At compile time it keeps MemCpyOpt from merging m_Data and m_StateManager into
// a memset before the out-of-line ResHandle(); after inlining the memset forms past m_ScriptRes's
// serial, as in main (whose ResHandle() was inline).
Gmap::Gmap(Manager* manager)
    : MapBase(GetOwner(manager)),
      m_StateManager(reinterpret_cast<GmapStateManager*>(
          reinterpret_cast<cam::StaticTarget*>(this)->cam::StaticTarget::getChr())) {
    m_Preparing = false;
    m_ExitActionRun = false;
    setWorkCount(0x10);
    m_StateManager = new GmapStateManager(this);
}

Gmap::~Gmap() {
    if (m_StateManager != nullptr) {
        delete m_StateManager;
        m_StateManager = nullptr;
    }
    if (m_ScriptRes.get() != nullptr) {
        res::g_ResManager->release(res::ResHandle(m_ScriptRes.get()));
    }
    // m_ActionFuncs, m_ScriptRes and m_NodeLinks are destroyed here, then MapBase.
}

/** Updates what is seen of the map, then its ended scripts and its state. */
void Gmap::updateVisibility() {
    if (m_UpdateEnabled) {
        Chr::updateVisibility();
    }
    m_ActionScripts.releaseEnded(1);
    m_StateManager->update();
}

void Gmap::init(const char* name, const MapData* data) {
    if (m_UpdateEnabled) {
        return;
    }
    std::strcpy(m_Name, name);
    m_Data = data;
    // The Glitzville map has two variants, picked by the story's progress.
    const char* variant = nullptr;
    if (std::strcmp(data->m_MapId, "tou_03") == 0) {
        // FAKE: CompareNo reads the global pouch and ignores its object; main passes none (x0
        // keeps the string's pointer), which an object that is never set gives.
        const pouch::GswEvent* gsw;
        bool passed;
        {
            as::string event("STG3_31");
            passed = gsw->CompareNo(event.c_str()) != 0;
        }
        variant = passed ? "01" : "02";
    }
    load(name, data->m_Directory, data->m_ModelName, variant, nullptr);
    if (m_Data->m_Anime != nullptr) {
        changeAnime(m_Data->m_Anime, 0, 0.0f, false, false);
    }
    m_SystemFlag = 0x10;

    // The map's script, or the dummy map script when it has none, and the action table of its
    // functions (the viewer loads none).
    if (!fld::g_Manager->m_ViewerMode) {
        char path[0x80];
        std::sprintf(path, "contents:/script/wld/fld/map/%s.bin", m_Data->m_ScriptName);
        if (!fs::g_Manager->exists(path)) {
            std::memset(path, 0, sizeof(path));
            std::strcpy(path, "contents:/script/wld/fld/map/fld_map_dummy.bin");
        }
        m_ScriptRes = res::g_ResManager->loadNow<res::ResScript>(path);
        [this](const as::ScriptHandle& script) {
        chr::ScriptFunc* funcs = m_ActionFuncs;
        // FAKE: adds JumpThreading cost so prepare's get() is not threaded into a flag.
        FAKE_CLOBBER();
        // Each function takes its own copy of the script's handle; "exit" only when the script
        // has it (looked up even without a script).
        as::ScriptHandle prepare(script.get());
        funcs[GMAP_ACTION_PREPARE].set("prepare", "prepare", prepare, true, false, nullptr);
        chr::ScriptFunc& startFunc = m_ActionFuncs[GMAP_ACTION_START];
        as::ScriptHandle start(script.get());
        startFunc.set("start", "start", start, true, false, nullptr);
        if (as::g_Manager->findFunction(script.get(), "void exit(void)", nullptr, false) != nullptr) {
            as::Script* exitScript = script.get();
            chr::ScriptFunc& exitFunc = m_ActionFuncs[GMAP_ACTION_EXIT];
            as::ScriptHandle exit(exitScript);
            exitFunc.set("exit", "exit", exit, true, false, nullptr);
        }

        // The action table is the map's three functions, none running.
        m_ActionScripts.m_Owner.assign(this);
        m_ActionScripts.m_Funcs = funcs;
        m_ActionScripts.m_Num = GMAP_ACTION_NUM;
        m_ActionScripts.m_Last = nullptr;
        m_ActionScripts.m_LastType = 0;
        m_ActionScripts.m_Stopped.reset();
        m_ActionScripts.m_Current.reset();
        for (u32 i = 0; i < m_ActionScripts.m_Num; i++) {
            m_ActionScripts.m_Funcs[i].m_Context.reset();
            m_ActionScripts.m_Funcs[i].m_Started = false;
        }
        for (u32& word : m_ActionScripts.m_RunWords) {
            word = 0;
        }
        }(m_ScriptRes.getAs<res::ResScript>()->getScript());
    }

    // The links of the model's nodes: each bone's parent, its first child and the next child of
    // its parent, in the order of the skeleton.
    const nn::g3d::ResSkeleton* skeleton =
        static_cast<const nn::g3d::ResModel*>(m_ModelLoads.m_Model.get()->getObj()->getResFile())->GetSkeleton();
    u32 count = skeleton->GetBoneCount();
    m_NodeLinks.resize(count);
    for (u32 i = 0; i < count; i++) {
        m_NodeLinks[i].parent = -1;
        m_NodeLinks[i].next = -1;
        m_NodeLinks[i].child = -1;
    }
    for (u32 i = 0; i < count; i++) {
        const nn::g3d::ResBone* bone = skeleton->GetBone(i);
        NodeLink& node = m_NodeLinks[bone->GetIndex()];
        if (bone->GetParentIndex() == nn::g3d::ResBone::InvalidIndex) {
            continue;
        }
        node.parent = bone->GetParentIndex();
        s32* link = &m_NodeLinks[bone->GetParentIndex()].child;
        while (*link >= 0) {
            link = &m_NodeLinks[*link].next;
        }
        *link = bone->GetIndex();
    }
    m_StateReady = true;
    m_UpdateEnabled = true;
}

as::ScriptHandle Gmap::getScript() {
    return m_ScriptRes.getAs<res::ResScript>()->getScript();
}

void Gmap::hideNode(const char* name, bool copyToChildren) {
    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model.get()->getObj();
    s32 bone = FindNodeBone(obj, name);
    if (bone >= 0) {
        GetG3dModel(obj)->SetBoneVisibility(bone, false);
        if (copyToChildren && m_NodeLinks[bone].child >= 0) {
            hideNodeTree(m_NodeLinks[bone].child, true);
        }
    }
    m_StyleFlags |= chr::STYLE_LOCATOR_VISIBILITY;
}

void Gmap::hideNodeTree(s32 index, bool withSiblings) {
    GetG3dModel(m_ModelLoads.m_Model.get()->getObj())->SetBoneVisibility(index, false);
    if (!withSiblings) {
        return;
    }
    if (m_NodeLinks[index].child >= 0) {
        hideNodeTree(m_NodeLinks[index].child, true);
    }
    if (m_NodeLinks[index].next >= 0) {
        hideNodeTree(m_NodeLinks[index].next, true);
    }
}

/** Shows the bone `name` of the map's model, with `copyToChildren` also everything below it. */
void Gmap::showNode(const char* name, bool copyToChildren) {
    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model.get()->getObj();
    s32 bone = FindNodeBone(obj, name);
    if (bone >= 0) {
        GetG3dModel(obj)->SetBoneVisibility(bone, true);
        if (copyToChildren && m_NodeLinks[bone].child >= 0) {
            showNodeTree(m_NodeLinks[bone].child, true);
        }
    }
    m_StyleFlags |= chr::STYLE_LOCATOR_VISIBILITY;
}

/** Shows the bone `index`, with `withSiblings` also everything below it and beside it. */
void Gmap::showNodeTree(s32 index, bool withSiblings) {
    GetG3dModel(m_ModelLoads.m_Model.get()->getObj())->SetBoneVisibility(index, true);
    if (!withSiblings) {
        return;
    }
    if (m_NodeLinks[index].child >= 0) {
        showNodeTree(m_NodeLinks[index].child, true);
    }
    if (m_NodeLinks[index].next >= 0) {
        showNodeTree(m_NodeLinks[index].next, true);
    }
}

/** Whether the bone `name` is hidden (also when the map has none). */
bool Gmap::isHideNode(const char* name) {
    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
    s32 bone = FindNodeBone(obj, name);
    if (bone < 0) {
        return true;
    }
    gfx::lct::Locator* locator = GetBoneLocator(obj, bone, name);
    nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(
        static_cast<gfx::models::DefaultObj*>(locator->m_Manager->m_Model)->getG3dModel());
    bool visible = model->IsBoneVisible(locator->m_BoneIndex);
    bool shownByScale = locator->m_IsShownByScale;
    return !visible || !shownByScale;
}

/** Whether the bone `name` is shown. */
bool Gmap::isShowNode(const char* name) {
    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
    s32 bone = FindNodeBone(obj, name);
    if (bone < 0) {
        return false;
    }
    gfx::lct::Locator* locator = GetBoneLocator(obj, bone, name);
    nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(
        static_cast<gfx::models::DefaultObj*>(locator->m_Manager->m_Model)->getG3dModel());
    bool visible = model->IsBoneVisible(locator->m_BoneIndex);
    bool shownByScale = locator->m_IsShownByScale;
    return visible && shownByScale;
}

math::Vec3 Gmap::getNodeWorldPos(const char* name) {
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
    s32 bone = FindNodeBone(obj, name);
    if (bone < 0) {
        return pos;
    }
    // A locator made now has no world position yet: the animation part is run again.
    gfx::lct::Locator* locator = FindBoneLocator(obj, bone);
    if (locator == nullptr) {
        locator = obj->m_Locators->find(name);
        obj->calcAnim();
        obj->m_SkipsAnim = true;
    }
    math::Vec3 worldPos = locator->m_WorldPos;
    pos = worldPos;
    return pos;
}

// FAKE: noinline: a noinline function is not imported at the link, so its sret argument is not nocapture
// in script/gmap.cpp and GetWorldMtxNode's last call is not a tail call (main).
__attribute__((noinline)) math::Mtx43 Gmap::getNodeWorldMtx(const char* name) {
    math::Mtx43 mtx = math::Mtx43::Zero();
    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
    s32 bone = FindNodeBone(obj, name);
    if (bone < 0) {
        return mtx;
    }
    gfx::lct::Locator* locator = GetBoneLocator(obj, bone, name);
    const nn::util::MatrixRowMajor4x3fType& world = locator->m_Skeleton->GetWorldMtxArray()[locator->m_BoneIndex];
    mtx._m.val[0] = world._m.val[0];
    mtx._m.val[1] = world._m.val[1];
    mtx._m.val[2] = world._m.val[2];
    mtx._m.val[3] = world._m.val[3];
    return mtx;
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Gmap::setDisableMeshCollision(const char* mesh, bool ignore, bool copyToChildren) {
    SetDisableMeshCollision(mesh, GetMeshScene(m_HitShape), ignore, copyToChildren);
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Gmap::enableMeshCollision(const char* mesh, bool copyToChildren) {
    SetDisableMeshCollision(mesh, GetMeshScene(m_HitShape), false, copyToChildren);
}

// FAKE: noinline: the game calls it; its callers would inline it otherwise.
__attribute__((noinline)) void Gmap::disableMeshCollision(const char* mesh, bool copyToChildren) {
    SetDisableMeshCollision(mesh, GetMeshScene(m_HitShape), true, copyToChildren);
}

chr::ChrHandle GmapHandle::toChrHandle() const {
    return chr::ChrHandle(get());
}

/** The character's steps while the map is updated. */
void Gmap::updateBefore() {
    if (m_UpdateEnabled) {
        Chr::updateBefore();
    }
}

/** The character's steps while the map is updated. */
void Gmap::updateChildren() {
    if (m_UpdateEnabled) {
        Chr::updateChildren();
    }
}

/** The character's steps while the map is updated. */
void Gmap::updateMove() {
    if (m_UpdateEnabled) {
        Chr::updateMove();
    }
}

/** The character's collision step, then the state's, while the map is updated. */
void Gmap::updateHit() {
    if (m_UpdateEnabled) {
        Chr::updateHit();
        m_StateManager->postCollision();
    }
}

void* Gmap::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

}  // namespace gmap
}  // namespace fld
}  // namespace wld
