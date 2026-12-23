// The script namespace `chr`: a character's model (textures, locators, shadows, lights, clipping and
// fades).

#include <algorithm>
#include <functional>
#include <string>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "fake.h"
#include "gfx/darkness_event_component.h"
#include "gfx/decal_component.h"
#include "gfx/darkness_filter.h"
#include "gfx/darkness_hand_component.h"
#include "gfx/hologram_component.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/model_translucent_renderer.h"
#include "gfx/models/default_obj.h"
#include "gfx/shape.h"
#include "gfx/two_pass_transparent_component.h"
#include "gfx/virtual_render_component.h"
#include "math/quat.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "pouch/pouch.h"
#include "math/matrix.h"
#include "gfx/util/model.h"
#include "math/vector.h"
#include "wld/chr/chr.h"
#include "wld/chr/color.h"
#include "wld/chr/handle.h"
#include "wld/chr/pera_model.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;
using gfx::models::DefaultObj;
using gfx::models::ModelMaterial;
using gfx::models::StencilShadow;

// Script constants (registered by address).
static const s32 UpdateOptimizeMode_Disable = 0;
static const s32 UpdateOptimizeMode_Enable_MdlSrt_BV = 1;
static const s32 UpdateOptimizeMode_Enable_MdlSrt_BV_Lct_WldSrt = 2;

// The object a handle points at, or null once it is gone.
// FAKE: wld::Handle::get() and util::HandleBase::get() with the handle's serial read into a local:
// the natives of this file load it before the slot's.
template <class T>
static T* GetObject(const util::Handle<T>& handle) {
    if (handle.m_Index == util::HANDLE_INDEX_NONE) {
        return nullptr;
    }
    util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
    if (slot.object == nullptr) {
        return nullptr;
    }
    u64 serial = handle.m_Serial;
    return slot.serial == serial ? static_cast<T*>(slot.object) : nullptr;
}

// The object a handle points at, for a handle that is known to be set.
// FAKE: wld::Handle::operator->() with the handle's serial read first, as the translucent blend
// colour natives load it.
template <class T>
static T* GetObjectUnchecked(const util::Handle<T>& handle) {
    u64 serial = handle.m_Serial;
    util::HandleSlot& slot = util::g_HandleSlots[handle.m_Type][handle.m_Index];
    T* object = static_cast<T*>(slot.object);
    return slot.serial == serial ? object : nullptr;
}

// The resource model of a render object.
static const nn::g3d::ResModel* GetResModel(DefaultObj* model) {
    return static_cast<const nn::g3d::ResModel*>(model->getResFile());
}

// Whether bone `bone` is bone `ancestor` or one of its descendants.
static bool IsBoneUnder(const nn::g3d::ResSkeleton* skeleton, s32 bone, s32 ancestor) {
    while (bone != nn::g3d::ResBone::InvalidIndex) {
        if (bone == ancestor) {
            return true;
        }
        const nn::g3d::ResBone* bones = skeleton->GetBoneArray();
        if (bones == nullptr) {
            return false;
        }
        bone = bones[bone].GetParentIndex();
    }
    return false;
}

// Calls `func` with each of the character's render objects.
static void ForEachModel(ChrHandle handle, const std::function<void(DefaultObj*)>& func) {
    wld::chr::ForEachModel(GetObject(handle), func);
}

// Sets the colour drawn over the character's current render object, or over all of them.
// 0x71005c9840 (main keeps the copy for the current object; the one for all of them is inlined
// into SetAllModel_AlbedoAndEmission).
static void ForCurrentModel(ChrHandle handle, const std::function<void(DefaultObj*)>& func) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            func(model);
        }
    }
}

namespace wld {
namespace chr {
bool IsAlbedoPrelinkGuard();
}  // namespace chr
}  // namespace wld

// Draws a character in a plain colour: `alpha` is how strongly, `emission` how bright. With
// `all_model` this also covers the models that are not shown now.
void SetAlbedoAndEmission_Internal(ChrHandle handle, bool all_model, math::Vec3& albedo, f32 alpha, f32 emission,
                                   f32 emission_alpha) {
    u64 serial = handle.m_Serial;
    u64 index = handle.m_Index;
    u64 type = handle.m_Type;
    // The lambda
    // 0x71005d14bc
    auto func = [&albedo, &alpha, &emission, &emission_alpha](DefaultObj* model) {
        gfx::OverWriteColorComponent* color = model->getComponent<gfx::OverWriteColorComponent>();
        color->m_Enable = true;
        color->m_Albedo = math::Vec3(albedo.get_x(), albedo.get_y(), albedo.get_z());
        color->m_Alpha = alpha;
        if (emission >= 0.0f) {
            color->m_Emission = emission;
            color->m_EmissionAlpha = emission_alpha;
        } else {
            color->m_EmissionAlpha = 0.0f;
        }
    };
    std::function<void(DefaultObj*)> each = func;
    if (all_model) {
        wld::chr::ForEachModel(GetObject(handle), each);
    } else {
        if (static_cast<u32>(index) != util::HANDLE_INDEX_NONE) {
            // FAKE: split GetObject's handle lookup so each's null check is folded before GVN while
            // keeping the handle-slot branches separate.
            FAKE_VALUE(serial);
            FAKE_VALUE2(index, type);
            util::HandleSlot& slot = util::g_HandleSlots[type][index];
            if (slot.object != nullptr && slot.serial == serial) {
                Chr* chr = static_cast<Chr*>(slot.object);
                if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
                    // FAKE: opaque pre-link clobber guard (pera_calculator_no_flip_for_pera_dir_check.cpp);
                    // prevents pre-link GVN from devirtualizing each(model) while ThinLTO removes the guard
                    // before post-link GVN and PostGenericScheduler.
                    if (wld::chr::IsAlbedoPrelinkGuard()) {
                        FAKE_CLOBBER();
                    }
                    each(model);
                }
            }
        }
    }
}

// Removes that colour again.
void SetDisableAlbedoAndEmission_Internal(ChrHandle handle, bool all_model) {
    // The lambda
    // 0x71005d1800
    std::function<void(DefaultObj*)> func = [](DefaultObj* model) {
        gfx::OverWriteColorComponent* color = model->getComponent<gfx::OverWriteColorComponent>();
        color->m_Enable = false;
        color->m_EnableToTargetNode = false;
    };
    if (all_model) {
        wld::chr::ForEachModel(GetObject(handle), func);
    } else if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            func(model);
        }
    }
}

// Changes the picture on the main surface of a character's model.
static void SetMainAlbedoTexture(ChrHandle handle, const as::string& color) {
    GetObject(GetObject(handle)->m_ModelLoads.m_Model)->replaceTexture("Main_Albedo", color.c_str());
    as::Context::current()->done();
}

// Exchanges one picture of a character's model for another.
static void ReplaceTexture(ChrHandle handle, as::string base_name, as::string sub_name) {
    as::Context::current()->done();
    GetObject(GetObject(handle)->m_ModelLoads.m_Model)->replaceTexture(base_name.c_str(), sub_name.c_str());
}

// Whether a locator sits on `bone` (a function object, not a lambda: the file's lambdas keep
// their numbers).
struct OnBone {
    s32 bone;
    bool operator()(const gfx::lct::Locator& locator) const { return locator.m_BoneIndex == bone; }
};

// The locator on the bone called `name` of the character's current render object, created if
// there is none yet, and enabled; null without a render object or such a bone.
// 0x71005cd9d0
static gfx::lct::Locator* FindLocator(const ChrHandle& handle, const as::string& name) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::lct::Manager* locators = model->m_Locators;
            s32 boneIndex = locators->findBoneIndex(name.c_str());
            if (boneIndex < 0) {
                return nullptr;
            }
            gfx::lct::LocatorList& list = locators->m_Locators;
            gfx::lct::LocatorList::iterator it = std::find_if(list.begin(), list.end(), OnBone{boneIndex});
            gfx::lct::Locator* locator = it == list.end() ? nullptr : &*it;
            if (locator == nullptr) {
                locator = locators->find(boneIndex);
            }
            locator->m_IsEnabled = true;
            return locator;
        }
    }
    return nullptr;
}

// Tells the character's current render object that one of its locators changed.
static void NotifyLocatorChanged(const ChrHandle& handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_LocatorChanged = true;
        }
    }
}

// Shows or hides the bone of `locator` and the locator.
// 0x71005cdd10
static void SetLocatorVisible(const ChrHandle& handle, gfx::lct::Locator* locator, bool visible) {
    if (locator == nullptr) {
        return;
    }
    handle->m_StyleFlags |= wld::chr::STYLE_LOCATOR_VISIBILITY;
    DefaultObj* model = nullptr;
    if (Chr* chr = GetObject(handle)) {
        model = chr->m_ModelLoads.m_Model->getCurrentObj();
    }
    if (model != nullptr) {
        static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->SetBoneVisibility(locator->m_BoneIndex, visible);
    }
    if (visible) {
        // The visible test outside the model test: main reuses this read when nothing was stored.
        if (!locator->m_IsVisible) {
            if (model != nullptr) {
                model->m_LocatorChanged = true;
            }
        }
        if (!locator->m_IsVisible) {
            if (!locator->m_IsEnabled) {
                locator->m_IsEnabled = true;
            }
            locator->m_IsVisible = true;
        }
    } else {
        if (!locator->m_IsEnabled) {
            locator->m_IsEnabled = true;
        }
        locator->m_IsVisible = false;
    }
}

// Where the point `lct_name` of a character's model is, or zero when it has none.
static math::Vec3 GetLctPos(ChrHandle handle, const as::string& lct_name) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::lct::Manager* locators = model->m_Locators;
            s32 boneIndex = locators->findBoneIndex(lct_name.c_str());
            if (boneIndex >= 0) {
                as::Context::current()->done();
                return math::Vec3(locators->m_Skeleton->GetWorldMtxArray()[boneIndex]._m.val[3]);
            }
        }
    }
    as::Context::current()->done();
    return math::Vec3Static::Zero();
}

// The origin returned when a locator is missing.
static const math::Vec3& ZeroVec() {
    return math::Vec3Static::Zero();
}

// The rotation of the locator's bone in the world, as Euler angles.
// 0x71005bee60
static math::Vec3 GetLctRot(ChrHandle handle, const as::string& lct_name) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::lct::Manager* locators = model->m_Locators;
            s32 boneIndex = locators->findBoneIndex(lct_name.c_str());
            if (boneIndex >= 0) {
                math::Mtx43 mtx;
                static_cast<nn::util::MatrixRowMajor4x3fType&>(mtx) = locators->m_Skeleton->GetWorldMtxArray()[boneIndex];
                math::Quat rot = math::Quat::FromRotationMatrix(mtx);
                math::Vec3 euler = rot.ToEulerianAngle() * static_cast<f32>(180.0 / 3.14159265358979323846);
                as::Context::current()->done();
                return euler;
            }
        }
    }
    as::Context::current()->done();
    return ZeroVec();
}

// The position, rotation and size of the point `lct_name` of a character's model, as a matrix.
static math::Mtx43 GetLctMtx(ChrHandle handle, const as::string& lct_name) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::lct::Manager* locators = model->m_Locators;
            s32 boneIndex = locators->findBoneIndex(lct_name.c_str());
            if (boneIndex >= 0) {
                as::Context::current()->done();
                math::Mtx43 mtx;
                static_cast<nn::util::MatrixRowMajor4x3fType&>(mtx) = locators->m_Skeleton->GetWorldMtxArray()[boneIndex];
                return mtx;
            }
        }
    }
    as::Context::current()->done();
    return math::Mtx43::Zero();
}

// Changes the position, rotation and size of the point `lct_name` within a character's model.
static void EditLctLocal(ChrHandle handle, const as::string& lct_name, const math::Mtx43& local) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            s32 boneIndex = model->m_Locators->findBoneIndex(lct_name.c_str());
            if (boneIndex >= 0) {
                nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
                nn::g3d::LocalMtx& mtx = g3d->GetSkeleton()->GetLocalMtxArray()[boneIndex];
                mtx.mtx = local;
                mtx.flag &= ~nn::g3d::LocalMtx::FLAG_IDENTITY_MASK;
                model->m_LocatorChanged = true;
                as::Context::current()->done();
            }
        }
    }
    as::Context::current()->done();
}

// The name of point number `index` of a character's model.
// 0x71005bf7d0
static as::string GetLctName(ChrHandle handle, s32 index) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            const nn::g3d::ResDic* dic = GetResModel(model)->GetSkeleton()->GetBoneDic();
            return as::string(dic != nullptr ? dic->GetKeyString(index) : nullptr);
        }
    }
    as::Context::current()->done();
    return as::string("");
}

// Whether a character's model has the point `lct_name`.
// 0x71005bf940
static bool IsValidLct(ChrHandle handle, const as::string& lct_name) {
    bool valid;
    Chr* chr = GetObject(handle);
    DefaultObj* model;
    if (chr != nullptr && (model = chr->m_ModelLoads.m_Model->getCurrentObj()) != nullptr &&
        model->m_Locators->findBoneIndex(lct_name.c_str()) >= 0) {
        valid = true;
    } else {
        valid = false;
    }
    as::Context::current()->done();
    return valid;
}

// Whether the part `bone_name` of a character's model is shown. With `recursive` the parts it hangs
// on count too.
static bool IsLctVisible(ChrHandle handle, const as::string& bone_name, bool recursive) {
    as::Context::current()->done();
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::lct::Manager* locators = model->m_Locators;
            s32 boneIndex = locators->findBoneIndex(bone_name.c_str());
            if (boneIndex >= 0) {
                return locators->isBoneVisible(boneIndex, recursive);
            }
        }
    }
    return false;
}

// Shows or hides the part `bone_name` of a character's model, if it has one.
static void TrySetLctVisible(ChrHandle handle, const as::string& bone_name, bool visible) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name.c_str())) {
        SetLocatorVisible(handle, locator, visible);
    }
    as::Context::current()->done();
}

// Shows or hides the part `bone_name` of a character's model.
static void SetLctVisible(ChrHandle handle, const as::string& bone_name, bool visible) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name.c_str())) {
        SetLocatorVisible(handle, locator, visible);
    }
    as::Context::current()->done();
}

// Sets the position of the part `bone_name` of a character's model.
static void SetLctPosition(ChrHandle handle, const as::string& bone_name, math::Vec3 pos) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name)) {
        gfx::SrtOrderVec3* order = locator->m_Translate;
        order->set(pos);
        NotifyLocatorChanged(handle);
    }
    as::Context::current()->done();
}

// Sets the x position of the part `bone_name` of a character's model.
static void SetLctPositionX(ChrHandle handle, const as::string& bone_name, f32 x) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name)) {
        locator->m_Translate->setX(x);
        NotifyLocatorChanged(handle);
    }
    as::Context::current()->done();
}

// Sets the y position of the part `bone_name` of a character's model.
static void SetLctPositionY(ChrHandle handle, const as::string& bone_name, f32 y) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name)) {
        locator->m_Translate->setY(y);
        NotifyLocatorChanged(handle);
    }
    as::Context::current()->done();
}

// Sets the z position of the part `bone_name` of a character's model.
static void SetLctPositionZ(ChrHandle handle, const as::string& bone_name, f32 z) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name)) {
        locator->m_Translate->setZ(z);
        NotifyLocatorChanged(handle);
    }
    as::Context::current()->done();
}

// Sets the size of the part `bone_name` of a character's model.
static void SetLctScale(ChrHandle handle, const as::string& bone_name, math::Vec3 scale) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name)) {
        gfx::SrtOrderVec3* order = locator->m_Scale;
        order->set(scale);
        NotifyLocatorChanged(handle);
    }
    as::Context::current()->done();
}

// Sets the size of the part `bone_name` along the x axis.
static void SetLctScaleX(ChrHandle handle, const as::string& bone_name, f32 x) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name)) {
        locator->m_Scale->setX(x);
        NotifyLocatorChanged(handle);
    }
    as::Context::current()->done();
}

// Sets the size of the part `bone_name` along the y axis.
static void SetLctScaleY(ChrHandle handle, const as::string& bone_name, f32 y) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name)) {
        locator->m_Scale->setY(y);
        NotifyLocatorChanged(handle);
    }
    as::Context::current()->done();
}

// Sets the size of the part `bone_name` along the z axis.
static void SetLctScaleZ(ChrHandle handle, const as::string& bone_name, f32 z) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name)) {
        locator->m_Scale->setZ(z);
        NotifyLocatorChanged(handle);
    }
    as::Context::current()->done();
}

// Sets the rotation of the part `bone_name` of a character's model, in degrees.
static void SetLctRot(ChrHandle handle, const as::string& bone_name, math::Vec3 deg) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name)) {
        gfx::SrtOrderVec3* order = locator->m_Rotate;
        order->set(deg);
        NotifyLocatorChanged(handle);
    }
    as::Context::current()->done();
}

// Sets the rotation of the part `bone_name` about the x axis, in degrees.
static void SetLctRotX(ChrHandle handle, const as::string& bone_name, f32 x) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name)) {
        locator->m_Rotate->setX(x);
        NotifyLocatorChanged(handle);
    }
    as::Context::current()->done();
}

// Sets the rotation of the part `bone_name` about the y axis, in degrees.
static void SetLctRotY(ChrHandle handle, const as::string& bone_name, f32 y) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name)) {
        locator->m_Rotate->setY(y);
        NotifyLocatorChanged(handle);
    }
    as::Context::current()->done();
}

// Sets the rotation of the part `bone_name` about the z axis, in degrees.
static void SetLctRotZ(ChrHandle handle, const as::string& bone_name, f32 z) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name)) {
        locator->m_Rotate->setZ(z);
        NotifyLocatorChanged(handle);
    }
    as::Context::current()->done();
}

// Sets the place of the part `bone_name` of a character's model in the world, by a matrix.
// 0x71005c1140
static void SetLctMatrix(ChrHandle handle, const as::string& bone_name, const math::Mtx43& mtx) {
    if (gfx::lct::Locator* locator = FindLocator(handle, bone_name)) {
        locator->setWorldMatrix(mtx);
        NotifyLocatorChanged(handle);
    }
    as::Context::current()->done();
}

// Chooses whether a character casts a shadow.
static void SetCastShadowEnable(ChrHandle handle, bool enable) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_CastShadow = enable;
        }
    }
    as::Context::current()->done();
}

// Sets the length of the simple shadow (a box, circle or ellipse) under a character.
static void SetStencilShadowLength(ChrHandle handle, f32 length) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            for (StencilShadow& shadow : model->m_StencilShadows) {
                shadow.m_Length = std::min(std::max(length, 0.5f), 1000.0f);
            }
        }
    }
    as::Context::current()->done();
}

// Sets how dark the simple shadow under a character is.
static void SetStencilShadowDarkness(ChrHandle handle, f32 darkness) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            for (StencilShadow& shadow : model->m_StencilShadows) {
                shadow.m_Darkness = std::min(std::max(darkness, 0.0f), 1.0f);
            }
        }
    }
    as::Context::current()->done();
}

// Sets how blurred the edge of the simple shadow under a character is.
static void SetStencilShadowBlur(ChrHandle handle, f32 blur) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            for (StencilShadow& shadow : model->m_StencilShadows) {
                shadow.m_Blur = std::min(std::max(blur, 0.0f), 1.0f);
            }
        }
    }
    as::Context::current()->done();
}

// Sets the radius of the simple shadow under a character. Only the box shape with a radius uses it.
static void SetStencilShadowRadius(ChrHandle handle, f32 radius) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            for (StencilShadow& shadow : model->m_StencilShadows) {
                shadow.m_Radius = std::max(radius, 0.0f);
            }
        }
    }
    as::Context::current()->done();
}

// Chooses whether a character casts a shadow from the sun.
static void SetCastSunShadowEnable(ChrHandle handle, bool enable) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_CastShadow = enable;
        }
    }
    as::Context::current()->done();
}

// Chooses whether a character casts a shadow from lamps.
static void SetCastOmniShadowEnable(ChrHandle handle, bool enable) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_CastOmniShadow = enable;
        }
    }
    as::Context::current()->done();
}

// Chooses whether a character has a simple shadow under it.
static void SetCastStencilShadowEnable(ChrHandle handle, bool enable) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_CastStencilShadow = enable;
        }
    }
    as::Context::current()->done();
}

// Chooses whether the simple shadows of others fall on a character.
static void SetReceiveStencilShadowEnable(ChrHandle handle, bool enable) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_ReceiveStencilShadow = enable;
        }
    }
    as::Context::current()->done();
}

// Does nothing in this version.
static void SetForceCalcBounding(ChrHandle handle) {
    as::Context::current()->done();
}

// Draws a character in the layer pass, apart from the other models.
static void ChangeLayer(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_DisplayType = DefaultObj::DISPLAY_TYPE_LAYER;
        }
    }
    as::Context::current()->done();
}

// Draws a character together with the other models again.
static void ResetChangeLayer(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_DisplayType = DefaultObj::DISPLAY_TYPE_DEFAULT;
        }
    }
    as::Context::current()->done();
}

// Draws a character over the flat pictures of the screen.
static void RenderPassAfter2D(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_RenderPass = DefaultObj::RENDER_PASS_AFTER_2D;
        }
    }
    as::Context::current()->done();
}

// Sets how the materials of a character that belong to the layer pass are drawn: solid, translucent
// and so on.
static void SetDrawType(ChrHandle handle, s32 drawType) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            s32 count = model->m_G3dModel.GetMaterialCount();
            for (s32 i = 0; i < count; i++) {
                ModelMaterial* material = model->m_Materials[i];
                if (material->m_DisplayType == DefaultObj::DISPLAY_TYPE_LAYER ||
                    (model->m_DisplayType == DefaultObj::DISPLAY_TYPE_LAYER &&
                     model->m_RenderPass == DefaultObj::RENDER_PASS_LAYER)) {
                    material->m_DrawType = drawType;
                }
            }
        }
    }
    as::Context::current()->done();
}

// Ends SetDrawType: the same materials are drawn as the model file says again.
static void SetDefaultDrawType(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            s32 count = model->m_G3dModel.GetMaterialCount();
            for (s32 i = 0; i < count; i++) {
                ModelMaterial* material = model->m_Materials[i];
                if (material->m_DisplayType == DefaultObj::DISPLAY_TYPE_LAYER ||
                    (model->m_DisplayType == DefaultObj::DISPLAY_TYPE_LAYER &&
                     model->m_RenderPass == DefaultObj::RENDER_PASS_LAYER)) {
                    material->m_DrawType = -1;
                }
            }
        }
    }
    as::Context::current()->done();
}

// Draws a character as a silhouette where something hides it, as is done for Mario.
static void UsePlayerSilhouette(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_PlayerSilhouette = 0xff;
        }
    }
    as::Context::current()->done();
}

// Draws no silhouette of a character where something hides it.
static void NoUsePlayerSilhouette(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_PlayerSilhouette = 0;
        }
    }
    as::Context::current()->done();
}

// Chooses whether a light that belongs to a character casts shadows.
static void SetLightCastShadowEnable(ChrHandle handle, const as::string& light_name, bool enable_cast_shadow) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            std::string name = light_name.c_str();
            model->forEachLight([name, enable_cast_shadow](const std::string& light, gfx::LightInfo& info) {
                if (light == name) {
                    info.m_CastShadow = enable_cast_shadow;
                }
            });
        }
    }
    as::Context::current()->done();
}

// Chooses whether a light that belongs to a character also lights surfaces from behind.
static void SetLightApplyBackSurface(ChrHandle handle, const as::string& light_name, bool apply_back_surface) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            std::string name = light_name.c_str();
            model->forEachLight([name, apply_back_surface](const std::string& light, gfx::LightInfo& info) {
                if (light == name) {
                    info.m_ApplyBackSurface = apply_back_surface;
                }
            });
        }
    }
    as::Context::current()->done();
}

// Fades in a light that belongs to a character over `frame` frames.
static void FadeInLight(ChrHandle handle, const as::string& light_name, s32 frame) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            const char* name = light_name.c_str();
            if (model->m_LightAnim == nullptr) {
                for (gfx::models::ModelLight& light : model->m_Lights) {
                    if (light.m_Name == name) {
        if (frame <= 0) {
                            light.m_Fade = 1.0f;
                        } else {
                            light.m_Fade = 0.0f;
                            light.m_FadeStep = 1.0f / frame;
                        }
                        break;
                    }
                }
            }
        }
    }
    as::Context::current()->done();
}

// Fades out a light that belongs to a character over `frame` frames.
static void FadeOutLight(ChrHandle handle, const as::string& light_name, s32 frame) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            const char* name = light_name.c_str();
            if (model->m_LightAnim == nullptr) {
                for (gfx::models::ModelLight& light : model->m_Lights) {
                    if (light.m_Name == name) {
                        if (frame <= 0) {
                            light.m_Fade = 0.0f;
                        } else {
                            light.m_Fade = 1.0f;
                            light.m_FadeStep = -1.0f / frame;
                        }
                        break;
                    }
                }
            }
        }
    }
    as::Context::current()->done();
}

// Turns a light that belongs to a character on or off.
static void SetLightVisible(ChrHandle handle, const as::string& light_name, bool visible) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            std::string name = light_name.c_str();
            model->forEachLight([name, visible](const std::string& light, gfx::LightInfo& info) {
                if (light == name) {
                    info.m_Visible = visible;
                }
            });
        }
    }
    as::Context::current()->done();
}

// Turns all lights that belong to a character on or off.
static void SetLightVisibleAll(ChrHandle handle, bool visible) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            // The lambda
            // 0x71005ce5e0
            // FAKE: main converts the captured flag to bool again inside the lambda; a byte capture
            // gives the conversion.
            model->forEachLight([shown = static_cast<u8>(visible)](const std::string& light, gfx::LightInfo& info) {
                info.m_Visible = shown;
            });
        }
    }
    as::Context::current()->done();
}

// Sets the factor for the brightness of a light that belongs to a character.
static void SetLightIntensitySubMul(ChrHandle handle, const as::string& light_name, f32 intensity) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            std::string name = light_name.c_str();
            model->forEachLight([name, intensity](const std::string& light, gfx::LightInfo& info) {
                if (light == name) {
                    info.m_IntensitySubMul = intensity;
                }
            });
        }
    }
    as::Context::current()->done();
}

// Sets the factor for the brightness of all lights that belong to a character.
static void SetLightIntensitySubMulAll(ChrHandle handle, f32 intensity) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->forEachLight(
                [intensity](const std::string& light, gfx::LightInfo& info) { info.m_IntensitySubMul = intensity; });
        }
    }
    as::Context::current()->done();
}

// Lets the reach of a character's lights grow and shrink with its size.
static void EnableLightRadiusScale(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->forEachLight([](const std::string& light, gfx::LightInfo& info) { info.m_RadiusScale = true; });
        }
    }
    as::Context::current()->done();
}

// Keeps picture filters from changing a character.
static void MaskFromGfxFilter(ChrHandle handle) {
    ForEachModel(handle, [](DefaultObj* model) { model->m_MaskFromGfxFilter = true; });
    as::Context::current()->done();
}

// Lets picture filters change a character again.
static void UnmaskFromGfxFilter(ChrHandle handle) {
    ForEachModel(handle, [](DefaultObj* model) { model->m_MaskFromGfxFilter = false; });
    as::Context::current()->done();
}

// Keeps picture filters from changing the part `node_name` of a character's model.
static void MaskFromGfxFilter_Node(ChrHandle handle, const as::string& node_name) {
    ForEachModel(handle, [&node_name](DefaultObj* model) {
        const as::basic_string& name = node_name;
        gfx::util::SetNodeCategory(model, std::string(name.data(), name.size()), gfx::models::NODE_CATEGORY_GFX_FILTER_MASK);
    });
    as::Context::current()->done();
}

// Lets picture filters change the part `node_name` of a character's model again.
static void UnmaskFromGfxFilter_Node(ChrHandle handle, const as::string& node_name) {
    ForEachModel(handle, [&node_name](DefaultObj* model) {
        const as::basic_string& name = node_name;
        gfx::util::SetNodeCategory(model, std::string(name.data(), name.size()), gfx::models::NODE_CATEGORY_NONE);
    });
    as::Context::current()->done();
}

// Keeps the part `node_name` of a character's model out of what is drawn after the user interface.
// Guess: from the name.
static void MaskFromAfterUI_Node(ChrHandle handle, const as::string& node_name) {
    ForEachModel(handle, [&node_name](DefaultObj* model) {
        const as::basic_string& name = node_name;
        gfx::util::SetNodeCategory(model, std::string(name.data(), name.size()), gfx::models::NODE_CATEGORY_AFTER_UI);
    });
    as::Context::current()->done();
}

// Chooses whether the long reflection rays can meet the part `node_name` of a character's model, so
// that reflections show it from further away.
// 0x71005c41b0
static void SetLongSsrTarget(ChrHandle handle, const as::string& node_name, bool enable) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            const nn::g3d::ResSkeleton* skeleton = GetResModel(model)->GetSkeleton();
            s32 boneIndex = node_name.empty() ? 0 : skeleton->FindBoneIndex(node_name.c_str());
            if (boneIndex != -1) {
                s32 count = GetResModel(model)->GetShapeCount();
                s32 reflectionCount = enable ? 10 : 0;
                for (s32 i = 0; i < count; i++) {
                    const nn::g3d::ResShape* resShape = GetResModel(model)->GetShape(i);
                    if (boneIndex > 0 && !IsBoneUnder(skeleton, resShape->GetBoneIndex(), boneIndex)) {
                        continue;
                    }
                    model->m_Shapes[i]->m_PlaneReflectionCount = reflectionCount;
                }
            }
        }
    }
    as::Context::current()->done();
}
// The current render object of the character, or null.
static DefaultObj* GetCurrentObj(ChrHandle handle) {
    Chr* chr = GetObject(handle);
    return chr != nullptr ? chr->m_ModelLoads.m_Model->getCurrentObj() : nullptr;
}

// The component of type T of the character's current render object, or null. The natives look
// it up on a model they have not tested for null.
template <class T>
static T* FindCurrentComponent(ChrHandle handle) {
    DefaultObj* model = GetCurrentObj(handle);
    auto it = model->m_Components.find(T::KIND);
    return it != model->m_Components.end() ? static_cast<T*>(it->second) : nullptr;
}

// The component of type T of a render object that may be null (main does not test it).
template <class T>
static T* FindComponentIn(DefaultObj* model) {
    auto it = model->m_Components.find(T::KIND);
    return it != model->m_Components.end() ? static_cast<T*>(it->second) : nullptr;
}

// Moves the character into the virtual scene of a monitor, once: the model gets a
// VirtualRenderComponent, loses its shadow and reflection and keeps its front to the view.
// 0x71005c4420
static void EntryVirtualScene(ChrHandle handle, bool isDisableHit, f32 fixFrontDit, bool isVisibleFldScene) {
    DefaultObj* model = GetCurrentObj(handle);
    auto it = model->m_Components.find(gfx::VirtualRenderComponent::KIND);
    if (it == model->m_Components.end() || it->second == nullptr) {
        gfx::VirtualRenderComponent* monitor = new gfx::VirtualRenderComponent();
        model->m_Components.emplace(gfx::VirtualRenderComponent::KIND, monitor);
        Chr* chr = handle.operator->();
        wld::chr::HitShape* hit = chr->m_HitShape;
        if (hit->isEnabled() && isDisableHit) {
            hit->enabled = false;
            chr->setCheckToHitMap(false);
        }
        model->m_CastShadow = false;
        // The reflection is looked up through the handle unchecked (operator->). Through a helper
        // the current object's null path stays (inline, `current->m_Components.find` let clang
        // fold getCurrentObj's empty test away).
        if (gfx::AfterReflectionComponent* reflection = FindComponentIn<gfx::AfterReflectionComponent>(
                handle->m_ModelLoads.m_Model->getCurrentObj())) {
            gfx::AfterReflectionSetting* setting = reflection->m_Setting.get();
            setting->m_Enable = false;
            if (setting->m_Link != nullptr) {
                setting->m_Link->m_Target->m_Enable = false;
            }
        }
        if (Chr* fixed = GetObject(handle)) {
            fixed->m_Direction.setFixFront(fixFrontDit);
        }
        if (isVisibleFldScene) {
            monitor->m_VisibleFldScene = true;
        }
        std::string name("");
        monitor->m_Model = model;
        monitor->m_Name = name;
    }
    as::Context::current()->done();
}

// Sets the monitor in which a character is shown.
// 0x71005c48b0
static void SetTargetMonitorID(ChrHandle handle, s32 targetMonitorId) {
    if (gfx::VirtualRenderComponent* monitor = FindCurrentComponent<gfx::VirtualRenderComponent>(handle)) {
        monitor->m_TargetMonitorId = targetMonitorId;
    }
    as::Context::current()->done();
}

// Sets which monitor picture the screen on a character shows.
// 0x71005c4a40
static void SetMonitorId(ChrHandle handle, s32 monitorId) {
    if (gfx::MonitorScreenComponent* screen = FindCurrentComponent<gfx::MonitorScreenComponent>(handle)) {
        screen->m_MonitorId = monitorId;
    }
    as::Context::current()->done();
}

// Turns on the colour filter of the monitor screen on a character.
// 0x71005c4bd0
static void EnableMonitorFilter(ChrHandle handle) {
    if (gfx::MonitorScreenComponent* screen = FindCurrentComponent<gfx::MonitorScreenComponent>(handle)) {
        screen->m_FilterEnable = true;
    }
    as::Context::current()->done();
}

// Turns off the colour filter of the monitor screen on a character.
// 0x71005c4d60
static void DisableMonitorFilter(ChrHandle handle) {
    if (gfx::MonitorScreenComponent* screen = FindCurrentComponent<gfx::MonitorScreenComponent>(handle)) {
        screen->m_FilterEnable = false;
    }
    as::Context::current()->done();
}

// Sets the colour, its strength and the brightness of the filter on a character's monitor screen.
// 0x71005c4ef0
static void SetMonitorFilterParams(ChrHandle handle, math::Vec3 color, f32 blend, f32 brightness) {
    if (gfx::MonitorScreenComponent* screen = FindCurrentComponent<gfx::MonitorScreenComponent>(handle)) {
        std::memcpy(&screen->m_FilterColor, &color, sizeof(color));
        screen->m_FilterBlend = blend;
        screen->m_FilterBrightness = brightness;
    }
    as::Context::current()->done();
}

// Draws a character only in photo pictures. Guess: from the name of the display type.
static void ChangeDisplayTypeToPhoto(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_DisplayType = DefaultObj::DISPLAY_TYPE_PHOTO;
        }
    }
    as::Context::current()->done();
}

// Uses a character as a shape that cuts the sea away, so that no water is seen inside it.
static void ChangeDisplayTypeToOceanClip(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::OceanClipComponent* clip = model->getComponent<gfx::OceanClipComponent>();
            clip->m_Mode = 1;
            clip->m_Model->m_DisplayType = DefaultObj::DISPLAY_TYPE_OCEAN_CLIP;
            s32 count = static_cast<nn::g3d::ModelObj*>(clip->m_Model->getG3dModel())->GetShapeCount();
            for (s32 i = 0; i < count; i++) {
                clip->m_Model->setShapeClipParams(i, 1.0f, 1.0f, 1.0f, 0.0f);
            }
        }
    }
    as::Context::current()->done();
}

// Uses a character as a shape that cuts the sea away and is filled with `color`.
// 0x71005c54c0
static void ChangeDisplayTypeToOceanClipAsFillColor(ChrHandle handle, math::Vec3 color) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::OceanClipComponent* clip = model->getComponent<gfx::OceanClipComponent>();
            clip->m_FillColor = color;
            clip->m_Mode = 2;
            clip->m_Model->m_DisplayType = DefaultObj::DISPLAY_TYPE_OCEAN_CLIP;
            nn::util::Vector3fType fill = color;
            f32 blue = fill._v[2];
            f32 green = fill._v[1];
            s32 count = static_cast<nn::g3d::ModelObj*>(clip->m_Model->getG3dModel())->GetShapeCount();
            for (s32 i = 0; i < count; i++) {
                clip->m_Model->setShapeClipParams(i, fill._v[0], green, blue, 1.0f);
            }
        }
    }
    as::Context::current()->done();
}

// Ends the cutting of the sea, so that a character is drawn normally again.
static void ChangeDisplayTypeToDefault(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::OceanClipComponent* clip = model->getComponent<gfx::OceanClipComponent>();
            clip->m_Mode = 0;
            clip->m_Model->m_DisplayType = DefaultObj::DISPLAY_TYPE_DEFAULT;
        }
    }
    as::Context::current()->done();
}
// Sets how much of a character's update is left out while it is hidden (UpdateOptimizeMode_*).
static void SetUpdateOptimizedMode(ChrHandle handle, s32 mode) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_UpdateOptimizeMode = mode;
        }
    }
    as::Context::current()->done();
}

// Cuts a character off at the height `worldY`, so that only one side is drawn. Guess: from the
// name, the part below stays.
static void SetPlaneClipLessThan(ChrHandle handle, f32 worldY) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::PlaneClipComponent* clip = model->getComponent<gfx::PlaneClipComponent>();
            clip->m_Model->m_DisplayType = DefaultObj::DISPLAY_TYPE_PLANE_CLIP;
            s32 count = static_cast<nn::g3d::ModelObj*>(clip->m_Model->getG3dModel())->GetShapeCount();
            for (s32 i = 0; i < count; i++) {
                clip->m_Model->setShapeClipParams(i, 0.0f, worldY, 0.0f, 1.0f);
            }
        }
    }
    as::Context::current()->done();
}

// Cuts a character off at the height `worldY`, so that only the other side than with
// SetPlaneClipLessThan is drawn.
static void SetPlaneClipGreaterThan(ChrHandle handle, f32 worldY) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::PlaneClipComponent* clip = model->getComponent<gfx::PlaneClipComponent>();
            clip->m_Model->m_DisplayType = DefaultObj::DISPLAY_TYPE_PLANE_CLIP;
            s32 count = static_cast<nn::g3d::ModelObj*>(clip->m_Model->getG3dModel())->GetShapeCount();
            for (s32 i = 0; i < count; i++) {
                clip->m_Model->setShapeClipParams(i, 0.0f, worldY, 0.0f, -1.0f);
            }
        }
    }
    as::Context::current()->done();
}

// Draws the whole character again after SetPlaneClipLessThan or SetPlaneClipGreaterThan.
static void DisablePlaneClip(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            if (gfx::PlaneClipComponent* clip = gfx::FindComponent<gfx::PlaneClipComponent>(model)) {
                clip->m_Model->m_DisplayType = DefaultObj::DISPLAY_TYPE_DEFAULT;
            }
        }
    }
    as::Context::current()->done();
}
// The component of type `T` of a model, added if it has none.
// FAKE: ModelObj::getComponent<T>() with the model passed by reference. Main finds and emplaces
// through the model it loaded, but re-reads `unit->obj` for the attach after the map's insert (`ldr
// x8, [x19]`).
template <class T>
static inline T* UnitComponent(gfx::models::DefaultObj*& ref) {
    gfx::models::DefaultObj* obj = ref;
    auto it = obj->m_Components.find(T::KIND);
    if (it != obj->m_Components.end() && it->second != nullptr) {
        return static_cast<T*>(it->second);
    }
    T* component = new (::operator new(sizeof(T))) T;
    obj->m_Components.emplace(T::KIND, component);
    component->attach(ref);
    return component;
}

// Puts every render object of the character in fade type 4 (the fade keeps the
// model's own opacity), each with its fade component.
// 0x71005c6570
static void EnableModelFade_OriginalOpacity(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        u32 current = chr->m_ModelLoads.m_Model->m_CurrentObj;
        s32 i = 0;
        wld::base::Model* model;
        while (true) {
            // FAKE: operator-> by hand, with the slot's object word read as a u64 (no serial test:
            // main loads it once per pass and tests index then value) through a
            // __builtin_annotation of the index, so GVN does not share the index zext with the body
            // through a phi (main zero-extends it in the latch: `uxtw`).
            const gfx::Handle<wld::base::Model>& h = chr->m_ModelLoads.m_Model;
            u32 index = h.m_Index;
            ::util::HandleSlot* slots = ::util::g_HandleSlots[h.m_Type];
            u64 raw = *reinterpret_cast<const u64*>(&slots[__builtin_annotation(index, "fake")].object);
            wld::base::Model* cur =
                slots[index].serial == h.m_Serial ? reinterpret_cast<wld::base::Model*>(raw) : nullptr;
            s32 count = static_cast<s32>(cur->m_Objs.size());
            model = (chr->m_ModelLoads.m_Model.m_Index == ::util::HANDLE_INDEX_NONE || raw == 0)
                        ? nullptr
                        : reinterpret_cast<wld::base::Model*>(raw);
            if (i >= count) {
                break;
            }
            model->m_CurrentObj = i;
            wld::base::Model* base = chr->m_ModelLoads.m_Model.operator->();
            wld::base::ModelUnit* unit = base->m_Objs.empty() ? nullptr : base->m_Objs[base->m_CurrentObj];
            if (unit != nullptr) {
                UnitComponent<gfx::ModelFadeComponent>(unit->obj);
                unit->obj->m_FadeType = 4;
            }
            i++;
        }
        model->m_CurrentObj = current;
    }
    as::Context::current()->done();
}
// Ends a character's fade, so that it is fully there.
static void SetModelFadeToDefault(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->setModelFadeToDefault();
    }
    as::Context::current()->done();
}

// Starts to fade a character in.
static void StartModelFadeIn(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->startModelFadeIn();
    }
    as::Context::current()->done();
}

// Starts to fade a character out.
static void StartModelFadeOut(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->startModelFadeOut();
    }
    as::Context::current()->done();
}

// Whether one of the character's render objects is fading out.
// 0x71005c6a50
static inline wld::base::Model* GetModelDup(const gfx::Handle<wld::base::Model>& h) {
    ::util::HandleSlot& slot = ::util::g_HandleSlots[h.m_Type][h.m_Index];
    u64 serial = h.m_Serial;
    // FAKE: an empty asm hides `serial` from the optimiser.
    FAKE_VALUE(serial);
    wld::base::Model* ptr = slot.serial == serial ? static_cast<wld::base::Model*>(slot.object) : nullptr;
    FAKE_VALUE(ptr);
    return ptr;
}

// The model a handle points at, without a test whether it is still there.
static inline wld::base::Model* GetModelSlotObj(const gfx::Handle<wld::base::Model>& h) {
    return static_cast<wld::base::Model*>(::util::g_HandleSlots[h.m_Type][h.m_Index].object);
}

// Whether a character is being faded out.
static bool IsModelFadeOut(ChrHandle handle) {
    s32 fading = 0;
    if (Chr* chr = handle.get()) {
        // FAKE: `loopModel` is bound to x13, the register it has in main.
        register wld::base::Model* loopModel asm("x13") = chr->m_ModelLoads.m_Model.operator->();
        FAKE_VALUE(loopModel);
        wld::base::Model* restoreModel = GetModelSlotObj(chr->m_ModelLoads.m_Model);
        wld::base::Node* const* const* vec = reinterpret_cast<wld::base::Node* const* const*>(&loopModel->m_Objs);
        register wld::base::Node* const* objsBegin asm("x12") = vec[0];
        register wld::base::Node* const* objsEnd asm("x14") = vec[1];
        asm volatile("" : "+r"(objsBegin), "+r"(objsEnd) : : "memory");
        // FAKE: `current` is bound to w10, the register it has in main.
        register u32 current asm("w10") = loopModel->m_CurrentObj;
        asm volatile("" : "+r"(objsBegin), "+r"(objsEnd), "+r"(current));
        s32 size = static_cast<s32>(objsEnd - objsBegin);
        fading = __builtin_annotation(0 < size, "fake");
        if (size >= 1) {
            register s32 i asm("w12") = 0;
            FAKE_VALUE(i);
            while (true) {
                loopModel->m_CurrentObj = i;
                wld::base::Model* base = chr->m_ModelLoads.m_Model.operator->();
                wld::base::ModelUnit* unit = base->m_Objs.empty() ? nullptr : base->m_Objs[base->m_CurrentObj];
                if (unit != nullptr && gfx::FindComponent<gfx::ModelFadeComponent>(unit->obj) != nullptr &&
                    unit->obj->m_FadeType == 2) {
                    restoreModel = GetModelDup(chr->m_ModelLoads.m_Model);
                    break;
                }
                i++;
                loopModel = GetModelDup(chr->m_ModelLoads.m_Model);
                // FAKE: an empty asm hides `loopModel` from the optimiser.
                FAKE_VALUE(loopModel);
                bool cond = i < static_cast<s32>(loopModel->m_Objs.size());
                fading = __builtin_annotation(cond, "fake");
                if (!cond) {
                    restoreModel = GetModelSlotObj(chr->m_ModelLoads.m_Model);
                    break;
                }
            }
        }
        // FAKE: an empty asm hides `current` from the optimiser.
        FAKE_VALUE(current);
        restoreModel->m_CurrentObj = current;
    }
    as::Context::current()->done();
    return fading & 1;
}

// Gives the model its fade component and blocks the fades (type 3), keeping the
// type it had.
// 0x71005c6c50
static void LockModelFade(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->getComponent<gfx::ModelFadeComponent>();
            if (model->m_FadeType != 3) {
                model->m_PrevFadeType = model->m_FadeType;
                model->m_FadeType = 3;
            }
        }
    }
    as::Context::current()->done();
}

// Lets the fades run again, from the type the lock kept.
// 0x71005c6f80
static void UnlockModelFadeOut(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->getComponent<gfx::ModelFadeComponent>();
            if (model->m_FadeType == 3) {
                model->m_FadeType = model->m_PrevFadeType;
                model->m_PrevFadeType = 3;
            }
        }
    }
    as::Context::current()->done();
}

// Takes away a character's shadow while it fades.
// 0x71005c72b0
static void ShadowOffOnModelFade(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            if (gfx::ModelFadeComponent* fade = gfx::FindComponent<gfx::ModelFadeComponent>(model)) {
                {
                    std::function<void(DefaultObj*)> shadowOff = [](DefaultObj* obj) {
                        if (obj != nullptr) {
                            obj->m_CastShadow = false;
                        }
                    };
                    fade->m_OnFadeOutStart = shadowOff;
                }
                {
                    std::function<void(DefaultObj*)> shadowOn = [](DefaultObj* obj) {
                        if (obj != nullptr) {
                            obj->m_CastShadow = true;
                        }
                    };
                    fade->m_OnFadeInEnd = shadowOn;
                }
                {
                    std::function<void(DefaultObj*)> shadowOffEnd = [](DefaultObj* obj) {
                        if (obj != nullptr && obj->m_CastShadow) {
                            obj->m_CastShadow = false;
                        }
                    };
                    fade->m_OnFadeOutEnd = shadowOffEnd;
                }
            }
        }
    }
    as::Context::current()->done();
}

// Does nothing in this version.
static void SetRealIceModelMaskEnable(ChrHandle handle, bool enable) {
    as::Context::current()->done();
}

// Does nothing in this version.
static void SetRealIceDistortionOnMask(ChrHandle handle, f32 distortion) {
    as::Context::current()->done();
}

// The locator `name` of `model`, or null (the model is read before the name's c_str()).
static inline gfx::lct::Locator* FindLct(DefaultObj* model, const char* name) {
    return model->m_Locators->findLocator(name);
}

// The locator `name` of `model`, made when it has none.
static inline gfx::lct::Locator* MakeLct(DefaultObj* model, const char* name) {
    return model->m_Locators->find(name);
}

// Samples the model's light probe at the locator `lct_name`.
// 0x71005c7700
static void SetLctForProbe(ChrHandle handle, const as::string& lct_name) {
    if (gfx::ProbeTranslateComponent* probe = FindCurrentComponent<gfx::ProbeTranslateComponent>(handle)) {
        std::string name(lct_name.c_str());
        gfx::lct::Locator* existing = FindLct(probe->m_Model, name.c_str());
        if (existing != nullptr) {
            probe->m_Locator = existing;
        } else {
            probe->m_Locator = nullptr;
            probe->m_Locator = MakeLct(probe->m_Model, name.c_str());
        }
    } else {
        DefaultObj* model = GetCurrentObj(handle);
        gfx::ProbeTranslateComponent* component = new (::operator new(sizeof(gfx::ProbeTranslateComponent))) gfx::ProbeTranslateComponent;
        model->m_Components.emplace(gfx::ProbeTranslateComponent::KIND, component);
        component->attach(GetCurrentObj(handle));
        std::string name(lct_name.c_str());
        gfx::lct::Locator* existing = FindLct(component->m_Model, name.c_str());
        if (existing != nullptr) {
            component->m_Locator = existing;
        } else {
            component->m_Locator = nullptr;
            component->m_Locator = MakeLct(component->m_Model, name.c_str());
        }
    }
    as::Context::current()->done();
}

// Shows or hides the bones of the shapes the reflection map is drawn on.
// 0x71005c7d00
static void SetEnableReflectionMap(ChrHandle handle, bool enable) {
    if (gfx::ReflectionMapComponent* map = FindCurrentComponent<gfx::ReflectionMapComponent>(handle)) {
        for (const gfx::ReflectionMapComponent::Entry& entry : map->m_Shapes) {
            nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(map->m_Model->getG3dModel());
            s32 bone = g3d->GetShape(entry.m_ShapeIndex)->GetResource()->GetBoneIndex();
            static_cast<nn::g3d::ModelObj*>(map->m_Model->getG3dModel())->SetBoneVisibility(bone, enable);
        }
    }
    as::Context::current()->done();
}

// The box around the character's current render object, from the submesh boxes
// of its rigid shapes; `pos` gets the box's maximum and `size` its minimum.
// 0x71005c7f60
static void GetBoudingBox(ChrHandle handle, math::Vec3& pos, math::Vec3& size) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
            u32 count = g3d->GetShapeCount();
            nn::g3d::Aabb total;
            {
                std::vector<nn::g3d::Aabb> boxes;
                if (count != 0) {
                    boxes.resize(count);
                    for (u32 i = 0; i < count; i++) {
                        const nn::g3d::ShapeObj* shape = g3d->GetShape(i);
                        if (shape->IsRigidBody()) {
                            const nn::g3d::Aabb* subs = shape->GetSubMeshBoundingArray();
                            const nn::util::Vector3fType& offset = model->m_Shapes[i]->m_BoundsOffset;
                            // Each write goes through boxes[i] again (the vector's data is reloaded
                            // after every store); only the last offset add goes through a reference.
                            boxes[i].min = subs[0].min;
                            boxes[i].max = subs[0].max;
                            boxes[i].min._v = vaddq_f32(offset._v, boxes[i].min._v);
                            nn::g3d::Aabb& box = boxes[i];
                            box.max._v = vaddq_f32(offset._v, box.max._v);
                            for (s32 j = 1; j < shape->GetResource()->GetSubMeshCount(); j++) {
                                boxes[i].Merge(boxes[i], subs[j]);
                            }
                        }
                        if (i != 0) {
                            total.Merge(total, boxes[i]);
                        } else {
                            total = boxes[0];
                        }
                    }
                }
            }
            pos = math::Vec3(total.max._v);
            size = math::Vec3(total.min._v);
        }
    }
    as::Context::current()->done();
}
// Sets how solid a character is as a whole, for drawing it translucent.
static void SetTranslucentOpacity(ChrHandle handle, f32 opacity) {
    handle->m_ModelLoads.m_Model->getObj()->setTranslucentOpacity(opacity);
    as::Context::current()->done();
}

// Sets the colour that a character drawn translucent is tinted with.
static void SetTranslucentBlendColor(ChrHandle handle, const math::Vec3& color) {
    DefaultObj* model = GetObjectUnchecked(handle)->m_ModelLoads.m_Model->getObj();
    if (gfx::ModelTranslucentComponent* translucent = gfx::FindComponent<gfx::ModelTranslucentComponent>(model)) {
        translucent->m_Ctrl->m_BlendColor = color;
    }
    as::Context::current()->done();
}

// Sets the colour mixed into a character drawn translucent, and how strongly.
static void SetTranslucentBlendColor(ChrHandle handle, const math::Vec3& color, f32 a) {
    DefaultObj* model = GetObjectUnchecked(handle)->m_ModelLoads.m_Model->getObj();
    if (gfx::ModelTranslucentComponent* translucent = gfx::FindComponent<gfx::ModelTranslucentComponent>(model)) {
        gfx::ModelTranslucentCtrl* ctrl = translucent->m_Ctrl.get();
        ctrl->m_AlphaBlendColor = color;
        ctrl->m_BlendAlpha = a;
    }
    as::Context::current()->done();
}
// Sets how brightly the material `name` of a character glows.
static void SetEmission(ChrHandle handle, const as::string& name, f32 emission) {
    Chr* chr = GetObject(handle);
    DefaultObj* model = chr != nullptr ? chr->m_ModelLoads.m_Model->getCurrentObj() : nullptr;
    model->setEmission(name.c_str(), emission);
    as::Context::current()->done();
}

// Sets how solid the material `name` of a character is.
static void SetOpacity(ChrHandle handle, const as::string& name, f32 opacity) {
    Chr* chr = GetObject(handle);
    DefaultObj* model = chr != nullptr ? chr->m_ModelLoads.m_Model->getCurrentObj() : nullptr;
    model->setOpacity(name.c_str(), opacity);
    as::Context::current()->done();
}

// Fades the baked lighting of a material of a character to its second picture, by a rate from 0 to
// 1.
static void SetBakeFade(ChrHandle handle, const as::string& name, f32 bake_fade) {
    Chr* chr = GetObject(handle);
    DefaultObj* model = chr != nullptr ? chr->m_ModelLoads.m_Model->getCurrentObj() : nullptr;
    model->setBakeFade(name.c_str(), bake_fade);
    as::Context::current()->done();
}

// Sets how brightly all materials of all models of a character glow.
static void SetEmission_AllModel_AllMaterial(ChrHandle handle, f32 emission) {
    ForEachModel(handle, [&emission](DefaultObj* model) { model->setEmissionAllMaterial(emission); });
    as::Context::current()->done();
}

// Sets how far the brushed-metal highlight of the material `name` of a character has turned.
static void SetFakeHighlight_AnisoSpin(ChrHandle handle, const as::string& name, f32 fake_highlight_rate) {
    Chr* chr = GetObject(handle);
    DefaultObj* model = chr != nullptr ? chr->m_ModelLoads.m_Model->getCurrentObj() : nullptr;
    model->setFakeHighlightAnisoSpin(name.c_str(), fake_highlight_rate);
    as::Context::current()->done();
}

// Sets how solid the pictures laid on the part `name` of a character's model are.
static void SetOpacityToDecal(ChrHandle handle, const as::string& name, f32 opacity) {
    // The lambda
    // 0x71005cf8e4
    ForEachModel(handle, [&name, &handle, &opacity](DefaultObj* model) {
        const nn::g3d::ResSkeleton* skeleton = GetResModel(model)->GetSkeleton();
        s32 boneIndex = 0;
        if (!name.empty()) {
            boneIndex = skeleton->FindBoneIndex(name.c_str());
            if (boneIndex == -1) {
                return;
            }
        }
        s32 count = GetResModel(model)->GetShapeCount();
        for (s32 i = 0; i < count; i++) {
            gfx::Shape* shape = model->m_Shapes[i];
            const nn::g3d::ResShape* resShape = GetResModel(model)->GetShape(i);
            if (boneIndex > 0 && !IsBoneUnder(skeleton, resShape->GetBoneIndex(), boneIndex)) {
                continue;
            }
            if (shape->m_RenderCategory != gfx::Shape::RENDER_CATEGORY_DECAL) {
                continue;
            }
            s32 materialIndex = resShape->GetMaterialIndex();
            const nn::g3d::ResMaterial* material = GetResModel(model)->GetMaterial(materialIndex);
            handle.unchecked()->m_ModelLoads.m_Model->getObj()->setOpacity(material->GetName(), opacity);
        }
    });
    as::Context::current()->done();
}

// Sets the free value 0 of the material `name` of a character. What it does depends on the
// material.
static void SetParam0f(ChrHandle handle, const as::string& name, f32 param_0f) {
    Chr* chr = GetObject(handle);
    DefaultObj* model = chr != nullptr ? chr->m_ModelLoads.m_Model->getCurrentObj() : nullptr;
    model->setParam0f(name.c_str(), param_0f);
    as::Context::current()->done();
}

// Sets the distance from which a character's first simpler model is used.
static void SetLOD1(ChrHandle handle, f32 dist) {
    handle->m_LOD1Dist = dist;
    as::Context::current()->done();
}

// Sets the distance from which a character's second simpler model is used.
static void SetLOD2(ChrHandle handle, f32 dist) {
    handle->m_LOD2Dist = dist;
    as::Context::current()->done();
}

// Does nothing in this version.
static void SetStainEffectWrinkleAlpha(ChrHandle handle, f32 alpha) {
    as::Context::current()->done();
}

// Does nothing in this version.
static void SetStainEffectWhiteAlpha(ChrHandle handle, f32 alpha) {
    as::Context::current()->done();
}

// Does nothing in this version.
static void SetStainEffectDirtAlpha(ChrHandle handle, f32 alpha) {
    as::Context::current()->done();
}

// Draws a character as a hologram with the given strength, with or without noise.
static void SetHologramEffectLevel(ChrHandle handle, s32 level, bool noise) {
    // The lambda
    // 0x71005cfb78
    ForEachModel(handle, [level, noise](DefaultObj* model) {
        gfx::HologramComponent* hologram = model->getComponent<gfx::HologramComponent>();
        hologram->m_LevelIndex = level << 1 | noise;
    });
    as::Context::current()->done();
}

// Lets a hologram appear over `msec` milliseconds.
static void SetHologramEffectShow(ChrHandle handle, s32 msec) {
    ForEachModel(handle, [msec](DefaultObj* model) {
        // FAKE: the duration read before the lookup, as main loads it.
        s32 duration = msec;
        if (gfx::HologramComponent* hologram = gfx::FindComponent<gfx::HologramComponent>(model)) {
            hologram->m_FadeElapsed = 0.0f;
            hologram->m_IsHiding = false;
            hologram->m_FadeDuration = duration;
            if (duration == 0) {
                hologram->m_HideRate = 0.0f;
            }
        }
    });
    as::Context::current()->done();
}

// Lets a hologram vanish over `msec` milliseconds.
static void SetHologramEffectHide(ChrHandle handle, s32 msec) {
    ForEachModel(handle, [msec](DefaultObj* model) {
        // FAKE: the duration read before the lookup, as main loads it.
        s32 duration = msec;
        if (gfx::HologramComponent* hologram = gfx::FindComponent<gfx::HologramComponent>(model)) {
            hologram->m_FadeElapsed = 0.0f;
            hologram->m_IsHiding = true;
            hologram->m_FadeDuration = duration;
            if (duration == 0) {
                hologram->m_HideRate = 1.0f;
            }
        }
    });
    as::Context::current()->done();
}

// Draws a character even when it seems to be outside the picture.
static void SkipFrustumCulling(ChrHandle handle, bool skip) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_SkipFrustumCulling = skip;
        }
    }
    as::Context::current()->done();
}

// Draws a character in a plain colour: `alpha` is how strongly, `emission` how bright.
static void SetAlbedoAndEmission(ChrHandle handle, math::Vec3& albedo, f32 alpha, f32 emission) {
    SetAlbedoAndEmission_Internal(handle, false, albedo, alpha, emission, 1.0f);
    as::Context::current()->done();
}

// Draws a character in a plain colour: `alpha` is how strongly, `emission` how bright and
// `emission_alpha` how strongly it glows.
static void SetAlbedoAndEmission(ChrHandle handle, math::Vec3& albedo, f32 alpha, f32 emission, f32 emission_alpha) {
    SetAlbedoAndEmission_Internal(handle, false, albedo, alpha, emission, emission_alpha);
    as::Context::current()->done();
}

// Draws all models of a character in a plain colour; otherwise as SetAlbedoAndEmission.
// 0x71005c9b50
static void SetAllModel_AlbedoAndEmission(ChrHandle handle, math::Vec3& albedo, f32 alpha, f32 emission,
                                          f32 emission_alpha) {
    // FAKE: inlined here: main keeps only the copy for the current object out of line, which the
    // other two natives call without the `all_model` argument.
    [[clang::always_inline]] SetAlbedoAndEmission_Internal(handle, true, albedo, alpha, emission, emission_alpha);
    as::Context::current()->done();
}

// Ends the plain colour over the model of a character that is shown now.
// FAKE: external wrapper taking `const ChrHandle&` so SetDisableAlbedoAndEmission does not copy
// `handle` or inline the `std::function` before `done()` at compile time; ThinLTO internalises and
// inlines it at link time, keeping the tail call on `done()`'s `m_AbortHandler = nullptr`.
void SetDisableAlbedoAndEmission_Wrap(const ChrHandle& handle) {
    SetDisableAlbedoAndEmission_Internal(handle, false);
}

// Ends the plain colour that SetAlbedoAndEmission laid over a character.
// 0x71005c9cd0
static void SetDisableAlbedoAndEmission(ChrHandle handle) {
    SetDisableAlbedoAndEmission_Wrap(handle);
    as::Context::current()->done();
}

// Ends the plain colour that SetAllModel_AlbedoAndEmission laid over a character.
static void SetDisableAllModel_AlbedoAndEmission(ChrHandle handle) {
    SetDisableAlbedoAndEmission_Internal(handle, true);
    as::Context::current()->done();
}

// The component T of `model`, or null (a call when the natives are simplified, so they keep
// getCurrentObj's empty test).
template <class T>
static T* FindModelComponent(DefaultObj* model) {
    return gfx::FindComponent<T>(model);
}

// Limits the plain colour over a character to the part `node_name` of its model.
// 0x71005c9fc0
static void AlbedoAndEmissionToTargetNode(ChrHandle handle, const as::string& node_name) {
    ForEachModel(handle, [&node_name](DefaultObj* model) {
        const as::basic_string& name = node_name;
        gfx::util::SetNodeCategory(model, std::string(name.data(), name.size()), gfx::models::NODE_CATEGORY_ALBEDO_AND_EMISSION);
    });
    Chr* chr = GetObject(handle);
    DefaultObj* model = chr != nullptr ? chr->m_ModelLoads.m_Model->getCurrentObj() : nullptr;
    if (gfx::OverWriteColorComponent* color = FindModelComponent<gfx::OverWriteColorComponent>(model)) {
        color->m_EnableToTargetNode = true;
    }
    as::Context::current()->done();
}

// Sets how the plain colour over a character is mixed with what is there.
// 0x71005ca1e0
static void SetBlendType_OverWriteColor(ChrHandle handle, s32 blend_type) {
    Chr* chr = GetObject(handle);
    DefaultObj* model = chr != nullptr ? chr->m_ModelLoads.m_Model->getCurrentObj() : nullptr;
    if (gfx::OverWriteColorComponent* color = FindModelComponent<gfx::OverWriteColorComponent>(model)) {
        color->m_BlendType = static_cast<gfx::OverWriteColorComponent::BlendType>(blend_type);
    }
    as::Context::current()->done();
}

// Chooses whether the part `node_name` of a character's model marks the area for a picture that is
// drawn apart. With `useInverse` everything outside it counts.
static void SetMaskedOffscreenEnable(ChrHandle handle, const as::string& node_name, bool enable, bool useInverse) {
    // The lambda
    // 0x71005d02e8
    ForEachModel(handle, [&node_name, &enable, &useInverse](DefaultObj* model) {
        const nn::g3d::ResSkeleton* skeleton = GetResModel(model)->GetSkeleton();
        s32 boneIndex = node_name.empty() ? 0 : skeleton->FindBoneIndex(node_name.c_str());
        s32 count = GetResModel(model)->GetShapeCount();
        for (s32 i = 0; i < count; i++) {
            const nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
            // FAKE: FAKE_VALUE: keeps SimpleLoopUnswitch from splitting the loop on boneIndex > 0.
            FAKE_VALUE(boneIndex);
            if (boneIndex > 0 && !IsBoneUnder(skeleton, g3d->GetShape(i)->GetResource()->GetBoneIndex(), boneIndex)) {
                continue;
            }
            gfx::Shape* shape = model->m_Shapes[i];
            if (enable) {
                if (shape->m_RenderCategory == gfx::Shape::RENDER_CATEGORY_NONE) {
                    shape->m_RenderCategory = gfx::Shape::RENDER_CATEGORY_MASKED_OFFSCREEN;
                    if (useInverse) {
                        shape->m_SpecialMask |= gfx::Shape::SPECIAL_MASK_MASKED_OFFSCREEN_INVERSE;
                    }
                }
            } else if (shape->m_RenderCategory == gfx::Shape::RENDER_CATEGORY_MASKED_OFFSCREEN) {
                shape->m_RenderCategory = gfx::Shape::RENDER_CATEGORY_NONE;
                if (useInverse) {
                    shape->m_SpecialMask &= ~gfx::Shape::SPECIAL_MASK_MASKED_OFFSCREEN_INVERSE;
                }
            }
        }
    });
    as::Context::current()->done();
}

// Chooses whether all parts of a paper character are drawn at one depth.
// 0x71005ca4c0
static void SetFixZEnable(ChrHandle handle, bool enable) {
    if (Chr* chr = handle.get()) {
        wld::chr::pera_model::SetEffectEnable(&chr->m_ModelLoads, gfx::models::PeraChara::EFFECT_TYPE_FIX_Z, enable);
    }
    as::Context::current()->done();
}

// The grey effect of the paper models, with its brightness when switched on.
// 0x71005ca620
static void SetEffectGray(ChrHandle handle, bool enable, f32 bright) {
    if (Chr* chr = handle.get()) {
        wld::chr::pera_model::SetEffectEnable(&chr->m_ModelLoads, gfx::models::PeraChara::EFFECT_TYPE_GRAY, enable);
        if (enable) {
            wld::chr::pera_model::SetEffectParam(&handle.get()->m_ModelLoads, bright);
        }
    }
    as::Context::current()->done();
}
// Draws a character into the picture that reflecting faces show, even while it is outside the view,
// or not.
static void SetReflectionFaceTarget(ChrHandle handle, bool enable) {
    // The lambda
    // 0x71005d053c
    ForEachModel(handle, [enable](DefaultObj* model) {
        model->m_ReflectionFlags = enable << 4 | (model->m_ReflectionFlags & ~DefaultObj::REFLECTION_FLAG_FACE_TARGET);
        model->m_SkipFrustumCulling = enable;
    });
    as::Context::current()->done();
}

// The settings' enable setter, inline in the original: the bool is converted where it is stored.
template <class T>
static inline void SetEnableFlag(T* setting, bool enable) {
    setting->m_Enable = enable;
}

// Shows or hides a character in the reflections around it.
// 0x71005ca970
static void SetAfterReflectionEnable(ChrHandle handle, bool enable) {
    DefaultObj* model = handle.get()->m_ModelLoads.m_Model->getCurrentObj();
    if (gfx::AfterReflectionComponent* reflection = FindModelComponent<gfx::AfterReflectionComponent>(model)) {
        gfx::AfterReflectionSetting* setting = reflection->m_Setting.get();
        SetEnableFlag(setting, enable);
        if (setting->m_Link != nullptr) {
            SetEnableFlag(setting->m_Link->m_Target, enable);
        }
    }
    as::Context::current()->done();
}
// Shows a character in reflections even while its kind (player, npc or item) is left out of them.
// `ignore` makes no difference.
// 0x71005caaf0
static void SetAfterReflectionIgnoreCategoryFlag(ChrHandle handle, bool ignore) {
    if (Chr* chr = handle.get()) {
        DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj();
        if (gfx::AfterReflectionComponent* reflection = FindModelComponent<gfx::AfterReflectionComponent>(model)) {
            reflection->m_Setting->m_IgnoreCategoryFlag = true;
        }
    }
    as::Context::current()->done();
}

// Forgets which parts of a character's model its reflection shows, so that it shows all of them.
static void ClearAfterReflectionShapeList(ChrHandle handle) {
    if (DefaultObj* model = handle->m_ModelLoads.m_Model->getCurrentObj()) {
        if (gfx::AfterReflectionComponent* reflection = gfx::FindComponent<gfx::AfterReflectionComponent>(model)) {
            reflection->m_Shapes.clear();
            reflection->m_AlternateShapes.clear();
        }
    }
    as::Context::current()->done();
}

// Adds the part `node_name` of a character's model to those that its reflection shows.
static void AddAfterReflectionShape(ChrHandle handle, const as::string& node_name) {
    if (DefaultObj* model = handle->m_ModelLoads.m_Model->getCurrentObj()) {
        if (gfx::AfterReflectionComponent* reflection = gfx::FindComponent<gfx::AfterReflectionComponent>(model)) {
            const nn::g3d::ResSkeleton* skeleton = GetResModel(model)->GetSkeleton();
            s32 boneIndex = 0;
            if (!node_name.empty()) {
                boneIndex = skeleton->FindBoneIndex(node_name.c_str());
                if (boneIndex == -1) {
                    return;
                }
            }
            s32 count = GetResModel(model)->GetShapeCount();
            for (s32 i = 0; i < count; i++) {
                const nn::g3d::ResShape* resShape = GetResModel(model)->GetShape(i);
                if (boneIndex > 0 && !IsBoneUnder(skeleton, resShape->GetBoneIndex(), boneIndex)) {
                    continue;
                }
                reflection->addShape(i, false);
            }
        }
    }
    as::Context::current()->done();
}
// Gives a character the colours of the L or W Emblem that Mario wears now.
// 0x71005cb080
static void SetBadgeColor(ChrHandle handle) {
    wld::chr::color::SetBadgeColor(handle);
    as::Context::current()->done();
}

// Gives a character the colours of the L or W Emblem `color`.
static void SetBadgeColor(ChrHandle handle, s32 color) {
    wld::chr::color::SetBadgeColor(handle, static_cast<wld::chr::color::Color>(color));
    as::Context::current()->done();
}

// The colours that Mario's L and W Emblem give him now.
static s32 GetBadgeColor() {
    as::Context::current()->done();
    return wld::chr::color::GetBadgeColor();
}

// The gold colour of the paper models while the gold super emblem is equipped.
// 0x71005cb300
static void SetBadgeGold(ChrHandle handle) {
    Chr* chr = GetObject(handle);
    bool gold = pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_SUPER_EMBLEM_GOLD") > 0;
    wld::chr::pera_model::SetEffectEnable(&chr->m_ModelLoads, gfx::models::PeraChara::EFFECT_TYPE_GOLD, gold);
    as::Context::current()->done();
}
// Sets how strongly the picture `decal_name` laid on a character shows.
// 0x71005cb4f0
static void SetDecalIntensity(ChrHandle handle, const as::string& decal_name, f32 intensity) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            if (gfx::DecalComponent* decal = gfx::FindComponent<gfx::DecalComponent>(model)) {
                std::string name(decal_name.c_str());
                auto it = decal->m_DecalIndices.find(name);
                if (it != decal->m_DecalIndices.end()) {
                    decal->m_Decals[it->second].m_ShaderParams._v[0] = intensity;
                }
            }
        }
    }
    as::Context::current()->done();
}

// How strongly the picture `decal_name` laid on a character shows, or -1 when there is none.
static f32 GetDecalIntensity(ChrHandle handle, const as::string& decal_name) {
    f32 intensity = -1.0f;
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            if (gfx::DecalComponent* decal = gfx::FindComponent<gfx::DecalComponent>(model)) {
                std::string name(decal_name.c_str());
                auto it = decal->m_DecalIndices.find(name);
                intensity = it != decal->m_DecalIndices.end() ? decal->m_Decals[it->second].m_ShaderParams._v[0] : -1.0f;
            }
        }
    }
    as::Context::current()->done();
    return intensity;
}

// Shows or hides the picture `decal_name` laid on a character.
// 0x71005cb9e0
static void SetDecalVisible(ChrHandle handle, const as::string& decal_name, bool visible) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            if (gfx::DecalComponent* decal = gfx::FindComponent<gfx::DecalComponent>(model)) {
                std::string name(decal_name.c_str());
                auto it = decal->m_DecalIndices.find(name);
                if (it != decal->m_DecalIndices.end()) {
                    decal->m_Decals[it->second].m_Hidden = !visible;
                }
            }
        }
    }
    as::Context::current()->done();
}

// Registered as returning void; the native returns the decal's hidden flag.
// 0x71005cbc50
static bool IsDecalVisible(ChrHandle handle, const as::string& decal_name) {
    bool hidden = false;
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            if (gfx::DecalComponent* decal = gfx::FindComponent<gfx::DecalComponent>(model)) {
                std::string name(decal_name.c_str());
                // BUG: the lookup is not checked, so an unknown name reads past the end; and the
                // hidden flag is returned, the opposite of what the native's name says.
                // The map is read through a const reference.
                const std::map<std::string, s32>& indices = decal->m_DecalIndices;
                hidden = decal->m_Decals[indices.find(name)->second].m_Hidden != 0;
            }
        }
    }
    as::Context::current()->done();
    return hidden;
}

// Sets when the pictures laid on a character are drawn.
static void ChangeDecalPass(ChrHandle handle, const as::string& pass_name) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            if (gfx::DecalComponent* decal = gfx::FindComponent<gfx::DecalComponent>(model)) {
                decal->changePass(pass_name.c_str());
            }
        }
    }
    as::Context::current()->done();
}
// Sets the surroundings that the shiny part `node_name` of a character mirrors.
static void SetSpecularIBL(ChrHandle handle, const as::string& node_name, const as::string& spec_ibl) {
    ForEachModel(handle, [&node_name, &spec_ibl](DefaultObj* model) {
        s32 boneIndex = model->m_Locators->findBoneIndex(node_name.c_str());
        if (boneIndex < 0) {
            return;
        }
        s32 count = GetResModel(model)->GetShapeCount();
        for (s32 i = 0; i < count; i++) {
            if (GetResModel(model)->GetShape(i)->GetBoneIndex() == boneIndex) {
                model->setChangeIbl(i, spec_ibl.c_str(), nullptr, nullptr);
                return;
            }
        }
    });
    as::Context::current()->done();
}

// Sets the surroundings that the metal part `node_name` of a character mirrors.
static void SetMetalSpecularIBL(ChrHandle handle, const as::string& node_name, const as::string& spec_ibl) {
    ForEachModel(handle, [&node_name, &spec_ibl](DefaultObj* model) {
        s32 boneIndex = model->m_Locators->findBoneIndex(node_name.c_str());
        if (boneIndex < 0) {
            return;
        }
        s32 count = GetResModel(model)->GetShapeCount();
        for (s32 i = 0; i < count; i++) {
            if (GetResModel(model)->GetShape(i)->GetBoneIndex() == boneIndex) {
                model->setChangeIbl(i, nullptr, nullptr, spec_ibl.c_str());
                return;
            }
        }
    });
    as::Context::current()->done();
}

// Sets the surroundings that the part `node_name` of a character mirrors and takes its light from.
static void SetupChangeIBL(ChrHandle handle, const as::string& node_name, const as::string& spec_ibl, const as::string& diff_ibl) {
    ForEachModel(handle, [&node_name, &spec_ibl, &diff_ibl](DefaultObj* model) {
        s32 boneIndex = model->m_Locators->findBoneIndex(node_name.c_str());
        if (boneIndex < 0) {
            return;
        }
        s32 count = GetResModel(model)->GetShapeCount();
        for (s32 i = 0; i < count; i++) {
            if (GetResModel(model)->GetShape(i)->GetBoneIndex() == boneIndex) {
                model->setChangeIbl(i, spec_ibl.c_str(), diff_ibl.c_str(), nullptr);
                return;
            }
        }
    });
    as::Context::current()->done();
}

// Chooses whether a paper character casts its flat shadow.
static void SetCastPeraShadowEnable(ChrHandle handle, bool enable) {
    ForEachModel(handle, [&enable](DefaultObj* model) {
        if (gfx::PeraShadowComponent* shadow = gfx::FindComponent<gfx::PeraShadowComponent>(model)) {
            shadow->m_CastShadow = enable;
        }
    });
    as::Context::current()->done();
}

// Sets the channel of a paper character's flat shadow. Unknown: what the channels stand for.
static void SetChannelPeraShadow(ChrHandle handle, s32 channel) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            if (gfx::PeraShadowComponent* shadow = gfx::FindComponent<gfx::PeraShadowComponent>(model)) {
                shadow->m_Channel = channel;
            }
        }
    }
    as::Context::current()->done();
}

// Lets the darkness treat the part `node_name` of a character as far away.
// 0x71005cc6c0
static void SetDarknessFilter_ForceFar(ChrHandle handle, const as::string& node_name) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::DarknessEventComponent* event = model->getComponent<gfx::DarknessEventComponent>();
            std::string name(node_name.c_str());
            s32 shapeIndex = gfx::util::FindNodeShapeIndex(model, name);
            if (!event->m_MaskTypes.empty()) {
                event->m_MaskTypes[shapeIndex] = gfx::DarknessEventComponent::MASK_TYPE_FORCE_FAR;
            }
        }
    }
    as::Context::current()->done();
}

// Lets the part `node_name` of a character take part in the near side of the darkness.
// 0x71005cca50
static void SetDarknessFilter_NearFilterReceiver(ChrHandle handle, const as::string& node_name) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            gfx::DarknessEventComponent* event = model->getComponent<gfx::DarknessEventComponent>();
            gfx::util::ForEachNodeShapeIndex(model, std::string(node_name.c_str()), [event](DefaultObj* model, s32 shapeIndex) {
                if (!event->m_MaskTypes.empty()) {
                    event->m_MaskTypes[shapeIndex] = gfx::DarknessEventComponent::MASK_TYPE_NEAR_FILTER_RECEIVER;
                }
            });
        }
    }
    as::Context::current()->done();
}

// Sets the layer in which event filters change a character.
static void SetEventFilterLayer(ChrHandle handle, s32 layer_id) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->getComponent<gfx::EventFilterComponent>()->m_LayerId = layer_id;
        }
    }
    as::Context::current()->done();
}
// Draws a character's coating in front of everything else, or not.
static void SetForemostDrawCoating(ChrHandle handle, bool enable) {
    // The lambda
    // 0x71005d0da8
    ForEachModel(handle, [&enable](DefaultObj* model) {
        s32 count = GetResModel(model)->GetShapeCount();
        for (s32 i = 0; i < count; i++) {
            const std::unique_ptr<gfx::Shape>* shapes = model->m_Shapes.data();
            bool on = enable;
            gfx::Shape* shape = shapes[i].get();
            bool isDecal = shape->m_RenderCategory == gfx::Shape::RENDER_CATEGORY_DECAL;
            if (on) {
                if (!isDecal) {
                    shape->m_SpecialMask |= gfx::Shape::SPECIAL_MASK_FOREMOST_COATING;
                }
            } else if (!isDecal) {
                shape->m_SpecialMask &= ~gfx::Shape::SPECIAL_MASK_FOREMOST_COATING;
            }
        }
    });
    as::Context::current()->done();
}

// Sets how the part `node_name` of a character's model uses the depth of the picture.
static void SetDepthRWType(ChrHandle handle, const as::string& node_name, s32 depthRWType) {
    Chr* chr = GetObject(handle);
    DefaultObj* model = chr != nullptr ? chr->m_ModelLoads.m_Model->getCurrentObj() : nullptr;
    gfx::util::ForEachNodeShape(model, std::string(node_name.c_str()), [depthRWType](gfx::Shape* shape) { shape->m_DepthRWType = depthRWType; });
    as::Context::current()->done();
}

// Draws a character as one of the hands of the darkness.
static void SetupDarknessEvent(ChrHandle handle) {
    // The lambda
    // 0x71005d0ff0
    ForEachModel(handle, [](DefaultObj* model) {
        gfx::util::ForEachNodeShape(model, "", [](gfx::Shape* shape) {
            shape->m_RenderCategory = gfx::Shape::RENDER_CATEGORY_DARKNESS_HAND;
        });
        model->getComponent<gfx::DarknessHandComponent>();
        gfx::g_Manager->m_Renderer->find<gfx::DarknessFilter>("DarknessFilter");
    });
    as::Context::current()->done();
}

// Sets the additional glow of a character: how strongly its colour is mixed in and how bright it
// is.
// 0x71005cd560
static void SetExEmissionParam(ChrHandle handle, f32 colorBlend, f32 emission) {
    DefaultObj* model = handle.get()->m_ModelLoads.m_Model->getCurrentObj();
    if (gfx::ExEmissionComponent* ex = FindModelComponent<gfx::ExEmissionComponent>(model)) {
        ex->m_Emission = emission;
        ex->m_ColorBlend = colorBlend;
        ex->m_Enable = true;
    }
    as::Context::current()->done();
}

// Sets how solid the parts of a character are that are drawn in two passes.
// 0x71005cd6d0
static void SetAlphaToTargetShapes(ChrHandle handle, f32 alpha) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            if (gfx::TwoPassTransparentComponent* two = gfx::FindComponent<gfx::TwoPassTransparentComponent>(model)) {
                two->setOpacity(alpha);
            }
        }
    }
    as::Context::current()->done();
}
// How much of a character can be seen no longer decides how strongly the silhouette shows.
static void ResetSilhouetteVisibilitySource(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            model->m_SilhouetteVisibilitySource = false;
        }
    }
}

// Lets how much of a character can be seen decide how strongly the silhouette shows. Also notes the
// size of its body.
static void SetSilhouetteVisibilitySource(ChrHandle handle) {
    if (Chr* chr = GetObject(handle)) {
        if (DefaultObj* model = chr->m_ModelLoads.m_Model->getCurrentObj()) {
            math::Vec3 size(chr->m_HitWidth, chr->m_HitHeight, chr->m_HitDepth);
            model->m_SilhouetteVisibilitySource = true;
            model->m_SilhouetteSize = size;
            for (size_t i = 0; i < model->m_Shapes.size(); i++) {
                gfx::models::ShapeDraw* draw = model->m_ShapeDraws[i].get();
                if (!draw->m_CountsSamples) {
                    draw->initializeQuery(model->m_BufferMemory);
                }
            }
        }
    }
}

static as::RegisterGlobalProperty s_UpdateOptimizeMode_Disable("chr", "const as_s32 UpdateOptimizeMode_Disable", &UpdateOptimizeMode_Disable);
static as::RegisterGlobalProperty s_UpdateOptimizeMode_Enable_MdlSrt_BV("chr", "const as_s32 UpdateOptimizeMode_Enable_MdlSrt_BV", &UpdateOptimizeMode_Enable_MdlSrt_BV);
static as::RegisterGlobalProperty s_UpdateOptimizeMode_Enable_MdlSrt_BV_Lct_WldSrt("chr", "const as_s32 UpdateOptimizeMode_Enable_MdlSrt_BV_Lct_WldSrt", &UpdateOptimizeMode_Enable_MdlSrt_BV_Lct_WldSrt);
static as::RegisterGlobalFunction s_SetMainAlbedoTexture("chr", asFUNCTION(SetMainAlbedoTexture), "void SetMainAlbedoTexture(Handle handle, const ::string& color)");
static as::RegisterGlobalFunction s_ReplaceTexture("chr", asFUNCTION(ReplaceTexture), "void ReplaceTexture(Handle handle, string base_name, string sub_name)");
static as::RegisterGlobalFunction s_GetLctPos("chr", asFUNCTION(GetLctPos), "math::Vec3 GetLctPos(Handle handle, const ::string& lct_name)");
static as::RegisterGlobalFunction s_GetLctRot("chr", asFUNCTION(GetLctRot), "math::Vec3 GetLctRot(Handle handle, const ::string& lct_name)");
static as::RegisterGlobalFunction s_GetLctMtx("chr", asFUNCTION(GetLctMtx), "math::Mtx43 GetLctMtx(Handle handle, const ::string& lct_name)");
static as::RegisterGlobalFunction s_EditLctLocal("chr", asFUNCTION(EditLctLocal), "void EditLctLocal(Handle handle, const ::string& lct_name, const math::Mtx43& local)");
static as::RegisterGlobalFunction s_GetLctName("chr", asFUNCTION(GetLctName), "string GetLctName(Handle handle, int index = 0)");
static as::RegisterGlobalFunction s_IsValidLct("chr", asFUNCTION(IsValidLct), "bool IsValidLct(Handle handle, const ::string& lct_name)");
static as::RegisterGlobalFunction s_IsLctVisible("chr", asFUNCTION(IsLctVisible), "bool IsLctVisible(Handle handle, const ::string& bone_name, bool recursive)");
static as::RegisterGlobalFunction s_TrySetLctVisible("chr", asFUNCTION(TrySetLctVisible), "void TrySetLctVisible(Handle handle, const ::string& bone_name, bool visible)");
static as::RegisterGlobalFunction s_SetLctVisible("chr", asFUNCTION(SetLctVisible), "void SetLctVisible(Handle handle, const ::string& bone_name, bool visible)");
static as::RegisterGlobalFunction s_SetLctPosition("chr", asFUNCTION(SetLctPosition), "void SetLctPosition(Handle handle, const ::string& bone_name, math::Vec3 pos)");
static as::RegisterGlobalFunction s_SetLctPositionX("chr", asFUNCTION(SetLctPositionX), "void SetLctPositionX(Handle handle, const ::string& bone_name, float x)");
static as::RegisterGlobalFunction s_SetLctPositionY("chr", asFUNCTION(SetLctPositionY), "void SetLctPositionY(Handle handle, const ::string& bone_name, float y)");
static as::RegisterGlobalFunction s_SetLctPositionZ("chr", asFUNCTION(SetLctPositionZ), "void SetLctPositionZ(Handle handle, const ::string& bone_name, float z)");
static as::RegisterGlobalFunction s_SetLctScale("chr", asFUNCTION(SetLctScale), "void SetLctScale(Handle handle, const ::string& bone_name, math::Vec3 scale)");
static as::RegisterGlobalFunction s_SetLctScaleX("chr", asFUNCTION(SetLctScaleX), "void SetLctScaleX(Handle handle, const ::string& bone_name, float x)");
static as::RegisterGlobalFunction s_SetLctScaleY("chr", asFUNCTION(SetLctScaleY), "void SetLctScaleY(Handle handle, const ::string& bone_name, float y)");
static as::RegisterGlobalFunction s_SetLctScaleZ("chr", asFUNCTION(SetLctScaleZ), "void SetLctScaleZ(Handle handle, const ::string& bone_name, float z)");
static as::RegisterGlobalFunction s_SetLctRot("chr", asFUNCTION(SetLctRot), "void SetLctRot(Handle handle, const ::string& bone_name, math::Vec3 deg)");
static as::RegisterGlobalFunction s_SetLctRotX("chr", asFUNCTION(SetLctRotX), "void SetLctRotX(Handle handle, const ::string& bone_name, float x)");
static as::RegisterGlobalFunction s_SetLctRotY("chr", asFUNCTION(SetLctRotY), "void SetLctRotY(Handle handle, const ::string& bone_name, float y)");
static as::RegisterGlobalFunction s_SetLctRotZ("chr", asFUNCTION(SetLctRotZ), "void SetLctRotZ(Handle handle, const ::string& bone_name, float z)");
static as::RegisterGlobalFunction s_SetLctMatrix("chr", asFUNCTION(SetLctMatrix), "void SetLctMatrix(Handle handle, const ::string& bone_name, const math::Mtx43& mtx)");
static as::RegisterGlobalFunction s_SetCastShadowEnable("chr", asFUNCTION(SetCastShadowEnable), "void SetCastShadowEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetStencilShadowLength("chr", asFUNCTION(SetStencilShadowLength), "void SetStencilShadowLength(Handle handle, f32 length)");
static as::RegisterGlobalFunction s_SetStencilShadowDarkness("chr", asFUNCTION(SetStencilShadowDarkness), "void SetStencilShadowDarkness(Handle handle, f32 darkness)");
static as::RegisterGlobalFunction s_SetStencilShadowBlur("chr", asFUNCTION(SetStencilShadowBlur), "void SetStencilShadowBlur(Handle handle, f32 blur)");
static as::RegisterGlobalFunction s_SetStencilShadowRadius("chr", asFUNCTION(SetStencilShadowRadius), "void SetStencilShadowRadius(Handle handle, f32 radius)");
static as::RegisterGlobalFunction s_SetCastSunShadowEnable("chr", asFUNCTION(SetCastSunShadowEnable), "void SetCastSunShadowEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetCastOmniShadowEnable("chr", asFUNCTION(SetCastOmniShadowEnable), "void SetCastOmniShadowEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetCastStencilShadowEnable("chr", asFUNCTION(SetCastStencilShadowEnable), "void SetCastStencilShadowEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetReceiveStencilShadowEnable("chr", asFUNCTION(SetReceiveStencilShadowEnable), "void SetReceiveStencilShadowEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetForceCalcBounding("chr", asFUNCTION(SetForceCalcBounding), "void SetForceCalcBounding(Handle handle)");
static as::RegisterGlobalFunction s_ChangeLayer("chr", asFUNCTION(ChangeLayer), "void ChangeLayer(Handle handle)");
static as::RegisterGlobalFunction s_ResetChangeLayer("chr", asFUNCTION(ResetChangeLayer), "void ResetChangeLayer(Handle handle)");
static as::RegisterGlobalFunction s_RenderPassAfter2D("chr", asFUNCTION(RenderPassAfter2D), "void RenderPassAfter2D(Handle handle)");
static as::RegisterGlobalFunction s_SetDrawType("chr", asFUNCTION(SetDrawType), "void SetDrawType(Handle handle, int drawType)");
static as::RegisterGlobalFunction s_SetDefaultDrawType("chr", asFUNCTION(SetDefaultDrawType), "void SetDefaultDrawType(Handle handle)");
static as::RegisterGlobalFunction s_UsePlayerSilhouette("chr", asFUNCTION(UsePlayerSilhouette), "void UsePlayerSilhouette(Handle handle)");
static as::RegisterGlobalFunction s_NoUsePlayerSilhouette("chr", asFUNCTION(NoUsePlayerSilhouette), "void NoUsePlayerSilhouette(Handle handle)");
static as::RegisterGlobalFunction s_SetLightCastShadowEnable("chr", asFUNCTION(SetLightCastShadowEnable), "void SetLightCastShadowEnable(Handle handle, const ::string& light_name, bool enable_cast_shadow)");
static as::RegisterGlobalFunction s_SetLightApplyBackSurface("chr", asFUNCTION(SetLightApplyBackSurface), "void SetLightApplyBackSurface(Handle handle, const ::string& light_name, bool apply_back_surface )");
static as::RegisterGlobalFunction s_FadeInLight("chr", asFUNCTION(FadeInLight), "void FadeInLight(Handle handle, const ::string& light_name, int frame)");
static as::RegisterGlobalFunction s_FadeOutLight("chr", asFUNCTION(FadeOutLight), "void FadeOutLight(Handle handle, const ::string& light_name, int frame)");
static as::RegisterGlobalFunction s_SetLightVisible("chr", asFUNCTION(SetLightVisible), "void SetLightVisible(Handle handle, const ::string& light_name, bool visible)");
static as::RegisterGlobalFunction s_SetLightVisibleAll("chr", asFUNCTION(SetLightVisibleAll), "void SetLightVisibleAll(Handle handle, bool visible )");
static as::RegisterGlobalFunction s_SetLightIntensitySubMul("chr", asFUNCTION(SetLightIntensitySubMul), "void SetLightIntensitySubMul(Handle handle, const ::string& light_name, float intensity)");
static as::RegisterGlobalFunction s_SetLightIntensitySubMulAll("chr", asFUNCTION(SetLightIntensitySubMulAll), "void SetLightIntensitySubMulAll(Handle handle, float intensity)");
static as::RegisterGlobalFunction s_EnableLightRadiusScale("chr", asFUNCTION(EnableLightRadiusScale), "void EnableLightRadiusScale(Handle handle)");
static as::RegisterGlobalFunction s_MaskFromGfxFilter("chr", asFUNCTION(MaskFromGfxFilter), "void MaskFromGfxFilter(Handle handle)");
static as::RegisterGlobalFunction s_UnmaskFromGfxFilter("chr", asFUNCTION(UnmaskFromGfxFilter), "void UnmaskFromGfxFilter(Handle handle)");
static as::RegisterGlobalFunction s_MaskFromGfxFilter_Node("chr", asFUNCTION(MaskFromGfxFilter_Node), "void MaskFromGfxFilter_Node(Handle handle, const ::string& node_name)");
static as::RegisterGlobalFunction s_UnmaskFromGfxFilter_Node("chr", asFUNCTION(UnmaskFromGfxFilter_Node), "void UnmaskFromGfxFilter_Node(Handle handle, const ::string& node_name)");
static as::RegisterGlobalFunction s_MaskFromAfterUI_Node("chr", asFUNCTION(MaskFromAfterUI_Node), "void MaskFromAfterUI_Node(Handle handle, const ::string& node_name)");
static as::RegisterGlobalFunction s_SetLongSsrTarget("chr", asFUNCTION(SetLongSsrTarget), "void SetLongSsrTarget(Handle handle, const ::string& node_name, bool enable)");
static as::RegisterGlobalFunction s_EntryVirtualScene("chr", asFUNCTION(EntryVirtualScene), "void EntryVirtualScene(Handle handle, bool isDisableHit=true,float fixFrontDit=1.0, bool isVisibleFldScene=false )");
static as::RegisterGlobalFunction s_SetTargetMonitorID("chr", asFUNCTION(SetTargetMonitorID), "void SetTargetMonitorID(Handle handle, int targetMonitorId )");
static as::RegisterGlobalFunction s_SetMonitorId("chr", asFUNCTION(SetMonitorId), "void SetMonitorId(Handle handle, int monitorId )");
static as::RegisterGlobalFunction s_EnableMonitorFilter("chr", asFUNCTION(EnableMonitorFilter), "void EnableMonitorFilter(Handle handle)");
static as::RegisterGlobalFunction s_DisableMonitorFilter("chr", asFUNCTION(DisableMonitorFilter), "void DisableMonitorFilter(Handle handle)");
static as::RegisterGlobalFunction s_SetMonitorFilterParams("chr", asFUNCTION(SetMonitorFilterParams), "void SetMonitorFilterParams(Handle handle, math::Vec3 color, float blend, float brightness )");
static as::RegisterGlobalFunction s_ChangeDisplayTypeToPhoto("chr", asFUNCTION(ChangeDisplayTypeToPhoto), "void ChangeDisplayTypeToPhoto(Handle handle)");
static as::RegisterGlobalFunction s_ChangeDisplayTypeToOceanClip("chr", asFUNCTION(ChangeDisplayTypeToOceanClip), "void ChangeDisplayTypeToOceanClip(Handle handle)");
static as::RegisterGlobalFunction s_ChangeDisplayTypeToOceanClipAsFillColor("chr", asFUNCTION(ChangeDisplayTypeToOceanClipAsFillColor), "void ChangeDisplayTypeToOceanClipAsFillColor(Handle handle, math::Vec3 color)");
static as::RegisterGlobalFunction s_ChangeDisplayTypeToDefault("chr", asFUNCTION(ChangeDisplayTypeToDefault), "void ChangeDisplayTypeToDefault(Handle handle)");
static as::RegisterGlobalFunction s_SetUpdateOptimizedMode("chr", asFUNCTION(SetUpdateOptimizedMode), "void SetUpdateOptimizedMode(Handle handle, int mode)");
static as::RegisterGlobalFunction s_SetPlaneClipLessThan("chr", asFUNCTION(SetPlaneClipLessThan), "void SetPlaneClipLessThan(Handle handle, f32 worldY)");
static as::RegisterGlobalFunction s_SetPlaneClipGreaterThan("chr", asFUNCTION(SetPlaneClipGreaterThan), "void SetPlaneClipGreaterThan(Handle handle, f32 worldY)");
static as::RegisterGlobalFunction s_DisablePlaneClip("chr", asFUNCTION(DisablePlaneClip), "void DisablePlaneClip(Handle handle)");
static as::RegisterGlobalFunction s_EnableModelFade_OriginalOpacity("chr", asFUNCTION(EnableModelFade_OriginalOpacity), "void EnableModelFade_OriginalOpacity(Handle handle)");
static as::RegisterGlobalFunction s_SetModelFadeToDefault("chr", asFUNCTION(SetModelFadeToDefault), "void SetModelFadeToDefault(Handle handle)");
static as::RegisterGlobalFunction s_StartModelFadeIn("chr", asFUNCTION(StartModelFadeIn), "void StartModelFadeIn(Handle handle)");
static as::RegisterGlobalFunction s_StartModelFadeOut("chr", asFUNCTION(StartModelFadeOut), "void StartModelFadeOut(Handle handle)");
static as::RegisterGlobalFunction s_IsModelFadeOut("chr", asFUNCTION(IsModelFadeOut), "bool IsModelFadeOut(Handle handle)");
static as::RegisterGlobalFunction s_LockModelFade("chr", asFUNCTION(LockModelFade), "void LockModelFade(Handle handle)");
static as::RegisterGlobalFunction s_UnlockModelFadeOut("chr", asFUNCTION(UnlockModelFadeOut), "void UnlockModelFadeOut(Handle handle)");
static as::RegisterGlobalFunction s_ShadowOffOnModelFade("chr", asFUNCTION(ShadowOffOnModelFade), "void ShadowOffOnModelFade(Handle handle)");
static as::RegisterGlobalFunction s_SetRealIceModelMaskEnable("chr", asFUNCTION(SetRealIceModelMaskEnable), "void SetRealIceModelMaskEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetRealIceDistortionOnMask("chr", asFUNCTION(SetRealIceDistortionOnMask), "void SetRealIceDistortionOnMask(Handle handle, float distortion)");
static as::RegisterGlobalFunction s_SetLctForProbe("chr", asFUNCTION(SetLctForProbe), "void SetLctForProbe(Handle handle, const string& lct_name)");
static as::RegisterGlobalFunction s_SetEnableReflectionMap("chr", asFUNCTION(SetEnableReflectionMap), "void SetEnableReflectionMap(Handle handle, bool enable )");
static as::RegisterGlobalFunction s_GetBoudingBox("chr", asFUNCTION(GetBoudingBox), "void GetBoudingBox(Handle handle,  math::Vec3& pos, math::Vec3& size )");
static as::RegisterGlobalFunction s_SetTranslucentOpacity("chr", asFUNCTION(SetTranslucentOpacity), "void SetTranslucentOpacity(Handle handle, f32 opacity)");
static as::RegisterGlobalFunction s_SetTranslucentBlendColor("chr", asFUNCTIONPR(SetTranslucentBlendColor, (ChrHandle, const math::Vec3&), void), "void SetTranslucentBlendColor(Handle handle, const math::Vec3& color)");
static as::RegisterGlobalFunction s_SetTranslucentBlendColor2("chr", asFUNCTIONPR(SetTranslucentBlendColor, (ChrHandle, const math::Vec3&, f32), void), "void SetTranslucentBlendColor(Handle handle, const math::Vec3& color, float a)");
static as::RegisterGlobalFunction s_SetEmission("chr", asFUNCTION(SetEmission), "void SetEmission(Handle handle, const string& name, f32 emission)");
static as::RegisterGlobalFunction s_SetOpacity("chr", asFUNCTION(SetOpacity), "void SetOpacity(Handle handle, const string& name, f32 opacity)");
static as::RegisterGlobalFunction s_SetBakeFade("chr", asFUNCTION(SetBakeFade), "void SetBakeFade(Handle handle, const string& name, f32 bake_fade)");
static as::RegisterGlobalFunction s_SetEmission_AllModel_AllMaterial("chr", asFUNCTION(SetEmission_AllModel_AllMaterial), "void SetEmission_AllModel_AllMaterial(Handle handle, f32 emission)");
static as::RegisterGlobalFunction s_SetFakeHighlight_AnisoSpin("chr", asFUNCTION(SetFakeHighlight_AnisoSpin), "void SetFakeHighlight_AnisoSpin(Handle handle, const string& name, f32 fake_highlight_rate)");
static as::RegisterGlobalFunction s_SetOpacityToDecal("chr", asFUNCTION(SetOpacityToDecal), "void SetOpacityToDecal(Handle handle, const string& name, f32 opacity)");
static as::RegisterGlobalFunction s_SetParam0f("chr", asFUNCTION(SetParam0f), "void SetParam0f(Handle handle, const string& name, f32 param_0f)");
static as::RegisterGlobalFunction s_SetLOD1("chr", asFUNCTION(SetLOD1), "void SetLOD1(Handle handle, f32 dist)");
static as::RegisterGlobalFunction s_SetLOD2("chr", asFUNCTION(SetLOD2), "void SetLOD2(Handle handle, f32 dist)");
static as::RegisterGlobalFunction s_SetStainEffectWrinkleAlpha("chr", asFUNCTION(SetStainEffectWrinkleAlpha), "void SetStainEffectWrinkleAlpha(Handle handle, f32 alpha)");
static as::RegisterGlobalFunction s_SetStainEffectWhiteAlpha("chr", asFUNCTION(SetStainEffectWhiteAlpha), "void SetStainEffectWhiteAlpha(Handle handle, f32 alpha)");
static as::RegisterGlobalFunction s_SetStainEffectDirtAlpha("chr", asFUNCTION(SetStainEffectDirtAlpha), "void SetStainEffectDirtAlpha(Handle handle, f32 alpha)");
static as::RegisterGlobalFunction s_SetHologramEffectLevel("chr", asFUNCTION(SetHologramEffectLevel), "void SetHologramEffectLevel(Handle handle, int level, bool noise = false)");
static as::RegisterGlobalFunction s_SetHologramEffectShow("chr", asFUNCTION(SetHologramEffectShow), "void SetHologramEffectShow(Handle handle, int msec)");
static as::RegisterGlobalFunction s_SetHologramEffectHide("chr", asFUNCTION(SetHologramEffectHide), "void SetHologramEffectHide(Handle handle, int msec)");
static as::RegisterGlobalFunction s_SkipFrustumCulling("chr", asFUNCTION(SkipFrustumCulling), "void SkipFrustumCulling(Handle handle, bool skip)");
static as::RegisterGlobalFunction s_SetAlbedoAndEmission("chr", asFUNCTIONPR(SetAlbedoAndEmission, (ChrHandle, math::Vec3&, f32, f32), void), "void SetAlbedoAndEmission(Handle handle, math::Vec3& albedo, float alpha = 1.0f, float emission = -1.0f )");
static as::RegisterGlobalFunction s_SetAlbedoAndEmission2("chr", asFUNCTIONPR(SetAlbedoAndEmission, (ChrHandle, math::Vec3&, f32, f32, f32), void), "void SetAlbedoAndEmission(Handle handle, math::Vec3& albedo, float alpha, float emission, float emission_alpha )");
static as::RegisterGlobalFunction s_SetAllModel_AlbedoAndEmission("chr", asFUNCTION(SetAllModel_AlbedoAndEmission), "void SetAllModel_AlbedoAndEmission(Handle handle, math::Vec3& albedo, float alpha, float emission, float emission_alpha )");
static as::RegisterGlobalFunction s_SetDisableAlbedoAndEmission("chr", asFUNCTION(SetDisableAlbedoAndEmission), "void SetDisableAlbedoAndEmission(Handle handle )");
static as::RegisterGlobalFunction s_SetDisableAllModel_AlbedoAndEmission("chr", asFUNCTION(SetDisableAllModel_AlbedoAndEmission), "void SetDisableAllModel_AlbedoAndEmission(Handle handle )");
static as::RegisterGlobalFunction s_AlbedoAndEmissionToTargetNode("chr", asFUNCTION(AlbedoAndEmissionToTargetNode), "void AlbedoAndEmissionToTargetNode(Handle handle, const ::string& node_name)");
static as::RegisterGlobalFunction s_SetBlendType_OverWriteColor("chr", asFUNCTION(SetBlendType_OverWriteColor), "void SetBlendType_OverWriteColor(Handle handle, int blend_type)");
static as::RegisterGlobalFunction s_SetMaskedOffscreenEnable("chr", asFUNCTION(SetMaskedOffscreenEnable), "void SetMaskedOffscreenEnable(Handle handle,  const string& node_name, bool enable, bool useInverse )");
static as::RegisterGlobalFunction s_SetFixZEnable("chr", asFUNCTION(SetFixZEnable), "void SetFixZEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetEffectGray("chr", asFUNCTION(SetEffectGray), "void SetEffectGray(Handle handle, bool enable, float bright)");
static as::RegisterGlobalFunction s_SetReflectionFaceTarget("chr", asFUNCTION(SetReflectionFaceTarget), "void SetReflectionFaceTarget(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetAfterReflectionEnable("chr", asFUNCTION(SetAfterReflectionEnable), "void SetAfterReflectionEnable(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetAfterReflectionIgnoreCategoryFlag("chr", asFUNCTION(SetAfterReflectionIgnoreCategoryFlag), "void SetAfterReflectionIgnoreCategoryFlag(Handle handle, bool ignore)");
static as::RegisterGlobalFunction s_ClearAfterReflectionShapeList("chr", asFUNCTION(ClearAfterReflectionShapeList), "void ClearAfterReflectionShapeList(Handle handle)");
static as::RegisterGlobalFunction s_AddAfterReflectionShape("chr", asFUNCTION(AddAfterReflectionShape), "void AddAfterReflectionShape(Handle handle, const ::string& node_name )");
static as::RegisterGlobalFunction s_SetBadgeColor("chr", asFUNCTIONPR(SetBadgeColor, (ChrHandle), void), "void SetBadgeColor(Handle handle)");
static as::RegisterGlobalFunction s_SetBadgeColor2("chr", asFUNCTIONPR(SetBadgeColor, (ChrHandle, s32), void), "void SetBadgeColor(Handle handle, int color)");
static as::RegisterGlobalFunction s_GetBadgeColor("chr", asFUNCTION(GetBadgeColor), "int GetBadgeColor(void)");
static as::RegisterGlobalFunction s_SetBadgeGold("chr", asFUNCTION(SetBadgeGold), "void SetBadgeGold(Handle handle)");
static as::RegisterGlobalFunction s_SetDecalIntensity("chr", asFUNCTION(SetDecalIntensity), "void SetDecalIntensity(Handle handle, const string& decal_name, float intensity )");
static as::RegisterGlobalFunction s_GetDecalIntensity("chr", asFUNCTION(GetDecalIntensity), "float GetDecalIntensity(Handle handle, const string& decal_name )");
static as::RegisterGlobalFunction s_SetDecalVisible("chr", asFUNCTION(SetDecalVisible), "void SetDecalVisible(Handle handle, const string& decal_name, bool visible )");
static as::RegisterGlobalFunction s_IsDecalVisible("chr", asFUNCTION(IsDecalVisible), "void IsDecalVisible(Handle handle, const string& decal_name)");
static as::RegisterGlobalFunction s_ChangeDecalPass("chr", asFUNCTION(ChangeDecalPass), "void ChangeDecalPass(Handle handle, const string& pass_name )");
static as::RegisterGlobalFunction s_SetSpecularIBL("chr", asFUNCTION(SetSpecularIBL), "void SetSpecularIBL(Handle handle, const string& node_name, const string& spec_ibl)");
static as::RegisterGlobalFunction s_SetMetalSpecularIBL("chr", asFUNCTION(SetMetalSpecularIBL), "void SetMetalSpecularIBL(Handle handle, const string& node_name, const string& spec_ibl)");
static as::RegisterGlobalFunction s_SetupChangeIBL("chr", asFUNCTION(SetupChangeIBL), "void SetupChangeIBL(Handle handle, const string& node_name, const string& spec_ibl, const string& diff_ibl )");
static as::RegisterGlobalFunction s_SetCastPeraShadowEnable("chr", asFUNCTION(SetCastPeraShadowEnable), "void SetCastPeraShadowEnable(Handle handle, bool enable )");
static as::RegisterGlobalFunction s_SetChannelPeraShadow("chr", asFUNCTION(SetChannelPeraShadow), "void SetChannelPeraShadow(Handle handle, int channel )");
static as::RegisterGlobalFunction s_SetDarknessFilter_ForceFar("chr", asFUNCTION(SetDarknessFilter_ForceFar), "void SetDarknessFilter_ForceFar(Handle handle, const string& node_name )");
static as::RegisterGlobalFunction s_SetDarknessFilter_NearFilterReceiver("chr", asFUNCTION(SetDarknessFilter_NearFilterReceiver), "void SetDarknessFilter_NearFilterReceiver(Handle handle, const string& node_name )");
static as::RegisterGlobalFunction s_SetEventFilterLayer("chr", asFUNCTION(SetEventFilterLayer), "void SetEventFilterLayer(Handle handle, int layer_id )");
static as::RegisterGlobalFunction s_SetForemostDrawCoating("chr", asFUNCTION(SetForemostDrawCoating), "void SetForemostDrawCoating(Handle handle, bool enable)");
static as::RegisterGlobalFunction s_SetDepthRWType("chr", asFUNCTION(SetDepthRWType), "void SetDepthRWType(Handle handle, const string& node_name, int depthRWType)");
static as::RegisterGlobalFunction s_SetupDarknessEvent("chr", asFUNCTION(SetupDarknessEvent), "void SetupDarknessEvent(Handle handle)");
static as::RegisterGlobalFunction s_SetExEmissionParam("chr", asFUNCTION(SetExEmissionParam), "void SetExEmissionParam(Handle handle, float colorBlend, float emission )");
static as::RegisterGlobalFunction s_SetAlphaToTargetShapes("chr", asFUNCTION(SetAlphaToTargetShapes), "void SetAlphaToTargetShapes(Handle handle, f32 alpha)");
static as::RegisterGlobalFunction s_ResetSilhouetteVisibilitySource("chr", asFUNCTION(ResetSilhouetteVisibilitySource), "void ResetSilhouetteVisibilitySource(Handle handle)");
static as::RegisterGlobalFunction s_SetSilhouetteVisibilitySource("chr", asFUNCTION(SetSilhouetteVisibilitySource), "void SetSilhouetteVisibilitySource(Handle handle)");
