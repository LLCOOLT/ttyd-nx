// A battle map object (wld::btl::mobj::Mobj).

#include "wld/btl/mobj/mobj.h"
#include "wld/manager.h"
#include "fake.h"

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "collision/hit/shape_obj_manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/util/model.h"
#include "math/matrix.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ResFile.h"
#include "nn/gfx/gfx_Texture.h"
#include "snd/data/data.h"
#include "snd/fade.h"
#include "snd/manager.h"
#include "snd/voice.h"
#include "wld/base/model.h"
#include "wld/res/manager.h"
#include "gfx/lct/locator.h"

// Kept (possibly original): instantiated here, the file that has the code in main.
template class wld::base::StateManager<wld::btl::mobj::Mobj, wld::btl::mobj::MobjStateId>;

namespace wld {
namespace chr {
gfx::models::DefaultObj* ForEachModelGetObj(base::Model* model);
}  // namespace chr

namespace btl {
namespace mobj {

namespace {

// The open sounds of the map objects (addOpenSound).
std::vector<snd::Handle> s_OpenSounds;

// The current render object of the object's model, or null.
inline gfx::models::DefaultObj* GetObj(Mobj* mobj) {
    base::Model* model = mobj->m_ModelLoads.m_Model.get();
    return model->getCurrentObj();
}

}  // namespace

// 0x710079e6dc
// FAKE: noinline keeps the deleting destructor calling this one, as in the original.
__attribute__((noinline)) Mobj::~Mobj() {
    if (m_Ride != nullptr) {
        chr::Ride* ride = m_Ride;
        m_Ride = nullptr;
        delete ride;
    }
}

// 0x710079e854
void Mobj::updateVisibility() {
    if (m_UpdateEnabled) {
        Chr::updateVisibility();
    }
    m_StateManager.update();
}

// 0x710079e8a4
void Mobj::updateBefore() {
    // On a ride, the object's position follows the matrix of what it rides, turned by
    // m_RideRotate and moved by m_RideOffset.
    if (m_Ride != nullptr) {
        if (chr::Chr* target = m_Ride->chr.get()) {
            auto* model = target->m_ModelLoads.m_Model.get();
            gfx::models::DefaultObj* obj = model->m_Objs.data()[model->m_CurrentObj]->obj;
            obj->calcAnim();
            obj->m_SkipsAnim = true;
            math::Mtx43 idMtx = math::Mtx43::Identity();
            math::Vec3 offset = m_RideOffset;
            math::Mtx43 rotation = math::Mtx43::MakeRotation(math::Vec3(
                m_RideRotate.get_x() * 0.017453292f,
                m_RideRotate.get_y() * 0.017453292f,
                m_RideRotate.get_z() * 0.017453292f));
            // FAKE: the inner test reads m_Ride as a void*. Main's merge passes the tested m_Ride
            // itself to getMtx on the null path: GVN coerces the test's load to the merge's type
            // with a bitcast, which CVP cannot see through, so no null constant reaches the phi
            // (tested as Ride*, CVP puts null there and SimplifyCFG drops the null path).
            if (*reinterpret_cast<void**>(&m_Ride) != nullptr) {
                // The four axes are read before any of the products (the order of the pre-RA schedule).
                math::Vec3 ax = rotation.get_axis_x();
                math::Vec3 ay = rotation.get_axis_y();
                math::Vec3 az = rotation.get_axis_z();
                math::Vec3 aw = rotation.get_axis_w();
                math::Mtx43 mtx;
                mtx.set_axis_w(idMtx.TransformNormal(aw) + offset);
                mtx.set_axis_z(idMtx.TransformNormal(az));
                mtx.set_axis_y(idMtx.TransformNormal(ay));
                mtx.set_axis_x(idMtx.TransformNormal(ax));
                m_Ride->relativeMtx = mtx;
            }
            const math::Mtx43& mtx = m_Ride->getMtx();
            m_Position = mtx.get_axis_w();
        }
    }
    m_Visible = isVisible();
    if (m_UpdateEnabled) {
        Chr::updateBefore();
    }
}

// 0x710079ea9c
void Mobj::init(const char* name, const char* modelId) {
    strcpy(m_Name, name);
    // The load runs in the resource category 1.
    res::PushCategory(1);
    m_ModelData = fld::data::FindModelMobj(modelId, false);
    // The first file's texture is left out of the load and put back after it.
    fld::data::ModelFile* files = const_cast<fld::data::ModelFile*>(m_ModelData->m_Files);
    const char* texture = files->m_Texture;
    files->m_Texture = nullptr;
    // FIXME: ModelCtrl::setup takes the chr view of the record (chr::ModelData).
    m_ModelLoads.setup(reinterpret_cast<const chr::ModelData*>(m_ModelData), false, nullptr, false,
                       nullptr);
    files->m_Texture = texture;
    res::g_ResManager->popCategory();
    m_Direction.setPeraType(0);
    // The hit box and the render box of the record.
    m_HitWidth = m_ModelData->m_HitWidth;
    m_HitHeight = m_ModelData->m_HitHeight;
    m_HitDepth = m_ModelData->m_HitDepth;
    m_RenderWidth = m_ModelData->m_RenderWidth;
    m_RenderHeight = m_ModelData->m_RenderHeight;
    m_RenderDepth = m_ModelData->m_RenderDepth;
    // FIXME: the shape is handed to the collision's shape manager as an object root.
    if (m_HitShape != nullptr) {
        g_Wld->m_ShapeObjManager->removeObj(reinterpret_cast<collision::object::ObjRoot*>(m_HitShape));
    }
    m_HitShape = nullptr;
    m_HitObject = nullptr;
    hide();
    m_UpdateEnabled = true;
    m_StateManager.change(MOBJ_STATE_INIT);
}

// 0x710079eccc
void Mobj::setup() {
    if (m_ModelData == nullptr) {
        m_ModelLoads.m_ModelKind = 0;
        const char* name = m_Name;
        m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), name, 0);
    } else {
        // A model whose first file is a paper model (kind 0) can have a back face.
        m_ModelLoads.m_ModelKind = m_ModelData->m_Files->m_Kind == 0;
        const char* name = m_Name;
        m_ModelLoads.m_Set->build(m_ModelLoads.m_Model.get(), name, m_ModelLoads.m_ModelKind);
        if (const char* texture = m_ModelData->m_Files->m_Texture) {
            GetObj(this)->replaceTexture("Main_Albedo", texture);
        }
    }
    chr::ModelCtrl& loads = m_ModelLoads;
    GetObj(this)->m_PlayerSilhouette = 0;
    GetObj(this)->m_CollectEnabled = false;
    if (!m_SoundActor.isValid()) {
        m_SoundActor = snd::g_Manager->GetActorHandle(m_Name, 0, -1);
    }
    GetObj(this)->m_BoundingType = 1;
    loads.changeAnime("静止", 0, false, 0);
    loads.resizeCh(8);
    m_BlendCh = 7;
    gfx::util::SetupBattleStageTextures(m_ModelLoads.m_Model->getCurrentObj(), false);
    // The model's sound signal reports to this object (addOpenSound).
    m_ModelLoads.m_Model.get()->m_SoundSignalTarget->m_Owner = this;
}

// 0x710079ef9c
math::Vec3 Mobj::getLocatorWorldPos(const char* node) {
    if (gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj()) {
        gfx::lct::Manager* locators = obj->m_Locators;
        if (gfx::lct::Locator* locator = locators->findLocator(node)) {
            return locator->m_WorldPos;
        }
    }
    return math::Vec3::Zero();
}

// 0x710079f1c8
void Mobj::setModelFadeModeToOriginalOpacity() {
    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
    if (obj == nullptr) {
        return;
    }
    // The fade component (component id 6) is made the first time, bound to the model looked up again.
    auto it = obj->m_Components.find(gfx::ModelFadeComponent::KIND);
    if (it == obj->m_Components.end() || it->second == nullptr) {
        // FAKE: the model looked up again through chr.cpp's out-of-line getter: inlined only at the
        // link, it keeps the empty-list test that main has.
        obj->addComponent<gfx::ModelFadeComponent>()->attach(chr::ForEachModelGetObj(m_ModelLoads.m_Model.operator->()));
    }
    GetObj(this)->m_FadeMode = 4;
}

// 0x710079f494
void Mobj::setBakeFade(const char* material, f32 rate) {
    if (gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj()) {
        obj->setBakeFade(material, rate);
    }
}

// Sets the speed of the animation on channel `index` of `mobj`'s render object (name invented; declared in
// work.cpp). No copy in main: StageWork::init gets it inlined at link time.
// FAKE: out of line here so that the inlining happens at link time.
void SetAnimeSpeedOf(Mobj* mobj, f32 speed, s32 index) {
    gfx::ModelAnim* anim = mobj->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr) {
        anim->m_Speed = speed;
    }
}

// 0x710079f4e0
void Mobj::setBakeFadeSrcTexture(const char* material, const char* texture) {
    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
    if (obj == nullptr) {
        return;
    }
    gfx::util::SetBakeFadeSrcTexture(obj, std::string(material), std::string(texture));
}

// 0x710079f6d0
void Mobj::setBakeFadeDstTexture(const char* material, const char* texture) {
    gfx::models::DefaultObj* obj = m_ModelLoads.m_Model->getCurrentObj();
    if (obj == nullptr) {
        return;
    }
    gfx::util::SetBakeFadeDstTexture(obj, std::string(material), std::string(texture));
}

namespace {

// Puts `texture` of the model's own "<file>.bntx" on every "_MM" sampler of `material`: the
// source texture (`dst` false) or the destination (true, "_MM2").
// FAKE: always_inline: main inlines it into both setBakeFadeSrcTextureFromRes and
// setBakeFadeDstTextureFromRes.
__attribute__((always_inline)) inline void SetBakeFadeTextureFromRes(Mobj* mobj, const char* material,
                                                                     const char* texture, bool dst) {
    gfx::models::DefaultObj* obj = mobj->m_ModelLoads.m_Model.operator->()->getCurrentObj();
    if (obj == nullptr) {
        return;
    }
    char bntxName[0x40];
    sprintf(bntxName, "%s.bntx", obj->m_G3dFile->GetName());
    nn::g3d::ResExternalFile* extFile = obj->m_G3dFile->FindExternalFile(bntxName);
    if (extFile == nullptr) {
        return;
    }
    nn::gfx::ResTextureFile* texFile = nn::gfx::ResTextureFile::ResCast(extFile->pData);
    int texIdx = texFile->FindTextureIndex(texture);
    if (texIdx == -1) {
        return;
    }
    nn::gfx::ResTexture* resTex = texFile->GetResTexture(texIdx);
    nn::g3d::TextureRef texRef;
    texRef.descriptorSlot = resTex->GetUserDescriptorSlot();
    texRef.pTextureView = resTex->GetTextureView();

    nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(obj->getG3dModel());
    if (g3dModel == nullptr) {
        return;
    }
    nn::g3d::MaterialObj* matObj = g3dModel->FindMaterial(material);
    if (matObj == nullptr) {
        return;
    }
    s32 count = matObj->GetResource()->GetTextureCount();
    for (s32 i = 0; i < count; i++) {
        const char* texName = matObj->GetResource()->GetTextureName(i);
        size_t len = strlen(texName);
        if (dst) {
            if (len < 4 || memcmp(texName + len - 4, "_MM2", 4) != 0) {
                continue;
            }
        } else {
            if (len < 3 || memcmp(texName + len - 3, "_MM", 3) != 0) {
                continue;
            }
        }
        matObj->SetTexture(i, texRef);
    }
}

}  // namespace

// 0x710079f8c0
void Mobj::setBakeFadeSrcTextureFromRes(const char* material, const char* texture) {
    SetBakeFadeTextureFromRes(this, material, texture, false);
}

// 0x710079fb44
void Mobj::setBakeFadeDstTextureFromRes(const char* material, const char* texture) {
    SetBakeFadeTextureFromRes(this, material, texture, true);
}

// 0x710079fdb0
void Mobj::addOpenSound(snd::Handle& sound) {
    if (strcmp(m_ModelLoads.m_AnimeNames[0].c_str(), "展開") != 0) {
        return;
    }
    f32 rate = snd::data::GetDefineData("SND_MOBJ_OPEN_VOLUME_RATE")->value.f;
    for (size_t i = 0; i < s_OpenSounds.size(); i++) {
        snd::HandlePtr* ptr = s_OpenSounds[i].GetPtr();
        if (ptr == nullptr) {
            // A sound that ended gives its place to the new one.
            if (sound.isValid()) {
                s_OpenSounds[i] = sound;
                sound.Invalidate();
            }
        } else {
            // The voice holds its HandlePtr at +0x878; the volume is its Param's.
            snd::Param* voice = static_cast<snd::Voice*>(ptr);
            voice->SetVolume(rate * voice->GetVolume(), snd::Fade(0.0f));
        }
    }
    if (sound.isValid()) {
        s_OpenSounds.push_back(sound);
    }
}

// 0x71007a0010
void* Mobj::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

}  // namespace mobj
}  // namespace btl
}  // namespace wld
