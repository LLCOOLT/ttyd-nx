#include "eft/emitter.h"

#include <math.h>
#include <stdio.h>

#include <algorithm>

#include <string>

#include "eft/manager.h"
#include "gfx/cam/viewproj.h"
#include "gfx/manager.h"
#include "math/random.h"
#include "math/vector.h"
#include "nn/g3d/g3d_ResFile.h"
#include "gfx/anim/anim_set.h"

#include "nn/g3d/g3d_AnimObj.h"
#include "nn/util/util_MathEst.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace eft {

// 0x710092dec8
Emitter::~Emitter() {
    Effect* effect = m_Effect;
    if (effect != nullptr) {
        effect->removeEmitter(m_Index);
    }
    if (m_Scene != nullptr) {
        for (EmitterLight& light : m_Lights) {
            if (light.m_PointLight.isValid() && m_Scene->m_LightGroup != nullptr) {
                m_Scene->m_LightGroup->destroyLight(light.m_PointLight);
            }
            if (light.m_SpotLight.isValid() && m_Scene->m_LightGroup != nullptr) {
                m_Scene->m_LightGroup->destroyLight(light.m_SpotLight);
            }
        }
    }
}

void Emitter::draw() {}

void Emitter::updateBind() {}

void Emitter::finalize() {}

namespace {

inline void FreeUserData(nn::vfx::Emitter* emitter) {
    if (emitter->m_pUserData != nullptr) {
        operator delete(emitter->m_pUserData);
        emitter->m_pUserData = nullptr;
    }
}

}  // namespace

namespace {

// The work buffer of a vfx emitter: only an emitter of calculation type 7 has one.
inline EmitterWork* NewEmitterWork(nn::vfx::Emitter* emitter) {
    if (emitter->m_pEmitterRes->m_pResEmitter->m_CalcType == 7) {
        return new EmitterWork();
    }
    return nullptr;
}

}  // namespace

// 0x710092eb68
EffectEmitter::EffectEmitter(u32 category, gfx::SceneObj* scene, s32 resourceId,
                             const char* name, const EffectData* data)
    : Emitter(category, scene, name, data), m_Handle(), m_HasCustomShader(false) {
    nn::vfx::System* system = g_Manager->m_System;
    ResourceManager* resources = g_Manager->m_Resources;
    s32 setId;
    for (Resource& resource : resources->m_Resources) {
        if (data->needsResource(resource.m_Index)) {
            if (!resource.m_IsReleasable && resourceId != 0xff) {
                setId = system->SearchEmitterSetId(name, resourceId);
                if (setId != -1) {
                    goto create;
                }
            }
            break;
        }
    }
    setId = system->SearchEmitterSetId("Unknown", 0);
    if (setId == -1) {
        return;
    }
    resourceId = 0;
create:
    if (!system->CreateEmitterSetId(&m_Handle, setId, resourceId,
                                    g_Manager->m_Categories.size() - 1, nullptr, false)) {
        return;
    }
    if (!m_Handle.IsValid()) {
        return;
    }
    nn::util::MatrixRowMajor4x3fType matrix;
    matrix._m.val[0] = nn::util::neon::VectorSet(1.0f, 0.0f, 0.0f);
    matrix._m.val[1] = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f);
    matrix._m.val[2] = nn::util::neon::VectorSet(0.0f, 0.0f, 1.0f);
    matrix._m.val[3] = nn::util::Vector3f::ConstantZero._v;
    m_Handle.GetEmitterSet()->SetMatrix(matrix);
    nn::vfx::EmitterSet* set = m_Handle.GetEmitterSet();
    set->m_pUserData = this;
    u16 billboardFlags = set->m_pEmitterSetResource->m_pResEmitterSet->m_BillboardFlags;
    if ((billboardFlags & 1) || (billboardFlags & 2)) {
        setBillboardType((billboardFlags & 1) ? 2 : 1);
    }
    if ((set->m_pEmitterSetResource->m_pResEmitterSet->m_CalcSpeed & 0xff) != 0) {
        m_Timer.m_Scale =
            static_cast<u8>(set->m_pEmitterSetResource->m_pResEmitterSet->m_CalcSpeed);
    }
    for (s32 i = 0; i < set->m_pEmitterSetResource->m_EmitterCount; i++) {
        nn::vfx::Emitter* emitter = set->GetAliveEmitter(i);
        if (emitter != nullptr) {
            emitter->m_pUserData = NewEmitterWork(emitter);
            for (nn::vfx::Emitter* child = emitter->m_pChildHead; child != nullptr;
                 child = child->m_pNextEmitter) {
                // The original gives the work buffer to the parent again, not to the child.
                emitter->m_pUserData = NewEmitterWork(emitter);
            }
        }
    }
    m_HasCustomShader = false;
    for (s32 i = 0; i < set->m_pEmitterSetResource->m_EmitterCount; i++) {
        nn::vfx::Emitter* emitter = set->GetAliveEmitter(i);
        if (emitter != nullptr) {
            if (emitter->m_pEmitterRes->m_pCustomShader != nullptr) {
                m_HasCustomShader = true;
            }
            for (nn::vfx::Emitter* child = emitter->m_pChildHead; child != nullptr;
                 child = child->m_pNextEmitter) {
                if (child->m_pEmitterRes->m_pCustomShader != nullptr) {
                    m_HasCustomShader = true;
                }
            }
        }
    }
}

EffectEmitter::~EffectEmitter() {
    if (m_Handle.IsValid()) {
        for (s32 i = 0; i < m_Handle.GetEmitterSet()->m_pEmitterSetResource->m_EmitterCount; i++) {
            nn::vfx::Emitter* emitter = m_Handle.GetEmitterSet()->GetAliveEmitter(i);
            if (emitter != nullptr) {
                FreeUserData(emitter);
                for (nn::vfx::Emitter* child = emitter->m_pChildHead; child != nullptr;
                     child = child->m_pNextEmitter) {
                    FreeUserData(child);
                }
            }
        }
        m_Handle.GetEmitterSet()->m_pUserData = nullptr;
        m_Handle.GetEmitterSet()->Kill(true);
    }
}

void EffectEmitter::kill() {
    if (m_Handle.IsValid()) {
        if (m_Handle.GetEmitterSet()->m_IsFadeRequest) {
            return;
        }
        m_Handle.GetEmitterSet()->Fade();
    }
}

void EffectEmitter::draw() {}

void EffectEmitter::updateBind() {}

void EffectEmitter::finalize() {}

bool NormalEmitter::calc() {
    if (!m_Handle.IsValid()) {
        return false;
    }
    if (!m_Handle.GetEmitterSet()->IsAlive()) {
        return false;
    }
    if (!m_IsSuspended && m_Delay > 0.0f) {
        m_Delay -= m_Timer.m_Parent->m_Rate;
        m_Handle.GetEmitterSet()->SetStopCalcAndDraw(true);
        return true;
    }
    f32 rate = m_Timer.update();
    if (m_IsStopCalc) {
        m_Handle.GetEmitterSet()->SetCalcEnable(true);
    } else {
        bool isCalc = rate != 0.0f;
        bool skipsHidden = g_Manager->m_SkipsHiddenCalc;
        m_Handle.GetEmitterSet()->SetCalcEnable(
            skipsHidden && isCalc ? m_IsVisible || m_HasCustomShader : !skipsHidden && isCalc);
    }
    if (m_Bind != nullptr && m_Bind->m_IsBound) {
        if (!m_Bind->update()) {
            kill();
            return true;
        }
    } else if (m_Effect != nullptr) {
        m_IsFinished = m_Effect->isShown();
    }
    m_Handle.GetEmitterSet()->SetVisible(m_IsFinished);
    m_Handle.GetEmitterSet()->m_UserParam = m_Velocity;
    if (update()) {
        if (m_ScreenViewproj != nullptr) {
            math::Vec3 world(m_WorldMatrix._m.val[3]);
            // Not a math::Vec3 of its own: main leaves the result uninitialised before the call.
            nn::util::Vector3fType screen;
            m_ScreenViewproj->calcScreenPos(static_cast<math::Vec3*>(&screen), world);
            f32 width = gfx::g_Manager->m_Width;
            f32 height = gfx::g_Manager->m_Height;
            m_WorldMatrix._m.val[3] = nn::util::neon::VectorSet(
                width * screen._v[0] * 0.5f, height * screen._v[1] * 0.5f, 0.0f);
        }
        m_Handle.GetEmitterSet()->SetMatrix(m_WorldMatrix);
        if (!m_ScreenPosToggle) {
            s32 count = m_Handle.GetEmitterSet()->m_CreatedEmitterCount;
            for (s32 i = 0; i < count; i++) {
                nn::vfx::Emitter* emitter = m_Handle.GetEmitterSet()->GetAliveEmitter(i);
                if (emitter != nullptr) {
                    // The translation, rebuilt from its three components.
                    float32x4_t translation = m_WorldMatrix._m.val[3];
                    emitter->m_ScreenPosition = nn::util::neon::VectorSet(
                        translation[0], translation[1], translation[2]);
                }
            }
            m_ScreenPosToggle ^= 1;
        }
    }
    if (m_ForceCalcFrames > 0) {
        m_Handle.GetEmitterSet()->ForceCalc(m_ForceCalcFrames);
        m_ForceCalcFrames = 0;
    }
    m_Handle.GetEmitterSet()->m_Color = m_Color;
    return true;
}

void NormalEmitter::pause() {
    if (m_Handle.IsValid()) {
        if (m_Handle.GetEmitterSet()->IsAlive()) {
            m_Timer.m_Scale = 0.0f;
        }
    }
}

void NormalEmitter::resume() {
    if (m_Handle.IsValid()) {
        if (m_Handle.GetEmitterSet()->IsAlive()) {
            m_Timer.m_Scale = 1.0f;
        }
    }
}

NormalEmitter::~NormalEmitter() {}

bool NormalEmitter::isLoop() {
    if (!m_Handle.IsValid()) {
        return false;
    }
    const nn::vfx::Handle& handle = m_Handle;
    if (handle.GetEmitterSet()->m_IsLoopForced) {
        return true;
    }
    return handle.GetEmitterSet()->IsLoop();
}

void NormalEmitter::setEmissionRatioScale(f32 scale) {
    m_Handle.GetEmitterSet()->SetEmissionRatioScale(scale);
}

void NormalEmitter::setEmissionIntervalScale(f32 scale) {
    m_Handle.GetEmitterSet()->SetEmissionIntervalScale(scale);
}

void NormalEmitter::setParticleLifeScale(f32 scale) {
    m_Handle.GetEmitterSet()->SetParticleLifeScale(scale);
}

void NormalEmitter::setColor0(const float32x4_t* color) {
    m_Handle.GetEmitterSet()->SetEmitterColor0(color);
}

void NormalEmitter::setColor1(const float32x4_t* color) {
    m_Handle.GetEmitterSet()->SetEmitterColor1(color);
}

void NormalEmitter::draw() {}

void NormalEmitter::updateBind() {}

ModelEmitter::~ModelEmitter() {
    m_Model->m_Emitter = nullptr;
    m_Model->destroy();
}

inline void ModelEmitter::updateTransform() {
    f32 rate = m_Timer.update();
    if (m_Bind != nullptr && m_Bind->m_IsBound) {
        if (!m_Bind->update()) {
            if (strcmp(m_Effect->m_Data->m_Name, "CMN_ITEM_Coin10000_Get") != 0) {
                m_IsKilled = true;
            }
            return;
        }
    } else if (m_Effect != nullptr) {
        m_IsFinished = m_Effect->isShown();
    }
    m_Model->setHiddenByScript(!m_IsFinished);
    nn::util::Vector3fType position;
    position._v = vaddq_f32(m_Translate->m_Vec, vmulq_n_f32(vld1q_f32(&m_Velocity.x), rate));
    m_Translate->set(position);
    if (update()) {
        if (m_ScreenViewproj != nullptr) {
            math::Vec3 world(m_WorldMatrix._m.val[3]);
            nn::util::Vector3fType screen;
            m_ScreenViewproj->calcScreenPos(static_cast<math::Vec3*>(&screen), world);
            f32 width = gfx::g_Manager->m_Width;
            f32 height = gfx::g_Manager->m_Height;
            m_WorldMatrix._m.val[3] = nn::util::neon::VectorSet(
                width * screen._v[0] * 0.5f, height * screen._v[1] * 0.5f, 0.0f);
        }
        gfx::models::EffectModelObj* model = m_Model;
        gfx::SrtOrderMtx43* matrix = model->m_Matrix;
        matrix->m_Mtx = m_WorldMatrix;
        *matrix->m_OwnerDirty = true;
        bool wasDirty = model->m_Srt->m_IsDirty;
        model->m_Srt->m_IsDirty = false;
        nn::util::Vector3fType translation;
        translation._v = m_WorldMatrix._m.val[3];
        model->m_Translate->set(translation);
        if (!model->m_LocatorChanged && model->m_Srt->m_IsDirty) {
            model->m_LocatorChanged = true;
        }
        model->m_Srt->m_IsDirty |= wasDirty;
    }
}

bool ModelEmitter::calc() {
    if (m_IsKilled) {
        return false;
    }
    if (!m_IsSuspended && m_Delay > 0.0f) {
        m_Delay -= m_Timer.m_Parent->m_Rate;
        m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        if (m_IsKilled) {
            return false;
        }
    } else {
        updateTransform();
        if (m_IsKilled) {
            return false;
        }
        m_Model->DefaultObj::calc();
        m_Model->DefaultObj::calcWorld();
    }
    gfx::ModelAnimSet* animSet = m_Model->m_AnimSet;
    if (animSet != nullptr) {
        gfx::ModelAnim* anim = animSet->m_Anims[0];
        if (anim != nullptr) {
            gfx::AnimFrameCtrl* frameCtrl = anim->m_FrameCtrl;
            if (frameCtrl == nullptr) {
                return false;
            }
            if (frameCtrl->m_PlayPolicy == nn::g3d::PlayPolicy_Onetime && anim->m_IsEnded) {
                return false;
            }
        }
    }
    return true;
}

void ModelEmitter::pause() {
    if (m_IsKilled) {
        return;
    }
    gfx::ModelAnimSet* animSet = m_Model->m_AnimSet;
    for (s32 i = 0; i < static_cast<s32>(animSet->m_Anims.size()); i++) {
        if (animSet->m_Anims[i] != nullptr) {
            animSet->m_Anims[i]->m_IsPaused = true;
        }
    }
}

void ModelEmitter::resume() {
    if (m_IsKilled) {
        return;
    }
    gfx::ModelAnimSet* animSet = m_Model->m_AnimSet;
    for (s32 i = 0; i < static_cast<s32>(animSet->m_Anims.size()); i++) {
        if (animSet->m_Anims[i] != nullptr) {
            animSet->m_Anims[i]->m_IsPaused = false;
        }
    }
}

bool ModelEmitter::isLoop() {
    gfx::ModelAnimSet* animSet = m_Model->m_AnimSet;
    if (animSet == nullptr) {
        return true;
    }
    gfx::ModelAnim* anim = animSet->m_Anims[0];
    if (anim == nullptr) {
        return true;
    }
    gfx::AnimFrameCtrl* frameCtrl = anim->m_FrameCtrl;
    if (frameCtrl == nullptr) {
        return false;
    }
    return frameCtrl->m_PlayPolicy != nn::g3d::PlayPolicy_Onetime;
}

void ModelEmitter::draw() {}

void ModelEmitter::updateBind() {}

void NormalEmitter::setVisible(bool visible) { m_IsVisible = visible; }

bool NormalEmitter::isVisible() { return m_IsVisible; }

void NormalEmitter::setStopCalc(bool stop) { m_IsStopCalc = stop; }

bool Emitter::isLoop() { return true; }

void Emitter::setVisible(bool visible) {}

bool Emitter::isVisible() { return true; }

void Emitter::setStopCalc(bool stop) {}

void Emitter::setEmissionRatioScale(f32 scale) {}

void Emitter::setEmissionIntervalScale(f32 scale) {}

void Emitter::setParticleLifeScale(f32 scale) {}

void Emitter::setColor0(const float32x4_t* color) {}

void Emitter::setColor1(const float32x4_t* color) {}

void ModelEmitter::kill() { m_IsKilled = true; }

namespace {

// Multiplies `matrix` by the rotation of `degree` about the X (0), Y (1) or Z (2) axis; nothing
// for 0. The same as gfx::Srt's rotation orders.
inline void MulAxisRotate(nn::util::MatrixRowMajor4x3fType* matrix, s32 axis, f32 degree) {
    if (degree == 0.0f) {
        return;
    }
    f32 s;
    f32 c;
    nn::util::SinCosEst(&s, &c, degree * (nn::util::FloatPi / nn::util::detail::FloatDegree180));
    float32x4x4_t r;
    switch (axis) {
    case 0:
        r.val[0] = float32x4_t{1.0f, 0.0f, 0.0f, 0.0f};
        r.val[1] = float32x4_t{0.0f, c, s, 0.0f};
        r.val[2] = float32x4_t{0.0f, -s, c, 0.0f};
        break;
    case 1:
        r.val[0] = float32x4_t{c, 0.0f, -s, 0.0f};
        r.val[1] = float32x4_t{0.0f, 1.0f, 0.0f, 0.0f};
        r.val[2] = float32x4_t{s, 0.0f, c, 0.0f};
        break;
    default:
        r.val[0] = float32x4_t{c, s, 0.0f, 0.0f};
        r.val[1] = float32x4_t{-s, c, 0.0f, 0.0f};
        r.val[2] = float32x4_t{0.0f, 0.0f, 1.0f, 0.0f};
        break;
    }
    r.val[3] = vdupq_n_f32(0.0f);
    matrix->_m = nn::util::neon::MatrixMultiply4x3(matrix->_m, r);
}

}  // namespace

// 0x7100930b34
void Srt::setTransform(const nn::util::Vector3fType& translate,
                       const nn::util::Vector3fType& rotate,
                       const nn::util::Vector3fType& scale) {
    if (translate._v[0] == 0.0f && translate._v[1] == 0.0f && translate._v[2] == 0.0f &&
        rotate._v[0] == 0.0f && rotate._v[1] == 0.0f && rotate._v[2] == 0.0f &&
        scale._v[0] == 1.0f && scale._v[1] == 1.0f && scale._v[2] == 1.0f) {
        return;
    }
    if (m_Matrix == nullptr) {
        m_Matrix = createSrtOrder_MulMtx43(static_cast<u8*>(m_BindWork) + MATRIX_OFFSET);
        m_Matrix->m_Name = "Diff";
    }
    nn::util::MatrixRowMajor4x3fType matrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    MulAxisRotate(&matrix, 2, rotate._v[2]);
    MulAxisRotate(&matrix, 1, rotate._v[1]);
    MulAxisRotate(&matrix, 0, rotate._v[0]);
    if (!(scale._v[0] == 1.0f && scale._v[1] == 1.0f && scale._v[2] == 1.0f)) {
        matrix._m.val[0] = vmulq_n_f32(matrix._m.val[0], scale._v[0]);
        matrix._m.val[1] = vmulq_n_f32(matrix._m.val[1], scale._v[1]);
        matrix._m.val[2] = vmulq_n_f32(matrix._m.val[2], scale._v[2]);
    }
    matrix._m.val[3] = translate._v;
    m_Matrix->m_Mtx = matrix;
    *m_Matrix->m_OwnerDirty = true;
}


// The lights an emitter makes: the custom action callbacks of the vfx system (eft::Manager::
// initialize registers them) keep a point or spot light at each emitter or particle.

// Binds the custom shader of a draw path (0x71001c01b0; nn::vfx library code).
void BindCustomShader(nn::vfx::RenderStateSetArg& arg);

namespace {

// The parameters of the light an emitter makes, or null.
inline const EmitterLightParam* GetLightParam(nn::vfx::Emitter* emitter) {
    return static_cast<const EmitterLightParam*>(emitter->m_pEmitterRes->m_pCustomShader);
}

// The game's emitter behind a vfx emitter, or null.
inline Emitter* GetEmitter(nn::vfx::Emitter* emitter) {
    return static_cast<Emitter*>(emitter->m_pEmitterSet->m_pUserData);
}

const f32 RAD_TO_DEG = 57.29578f;

}  // namespace

// 0x710092e2c4
// Makes a point light in the emitter's scene and adds it to the emitter's lights; ids count from 1.
static EmitterLight CreatePointLight(Emitter* emitter) {
    EmitterLight light;
    if (emitter->m_Scene->m_LightGroup != nullptr) {
        light.m_PointLight = emitter->m_Scene->m_LightGroup->createPointLight();
    }
    light.m_Id = ++emitter->m_LightCount;
    emitter->m_Lights.push_back(light);
    return light;
}

// 0x710092e7b4
static EmitterLight CreateSpotLight(Emitter* emitter) {
    EmitterLight light;
    if (emitter->m_Scene->m_LightGroup != nullptr) {
        light.m_SpotLight = emitter->m_Scene->m_LightGroup->createSpotLight();
    }
    light.m_Id = ++emitter->m_LightCount;
    emitter->m_Lights.push_back(light);
    return light;
}

// The kind of custom action parameters that make a light (the point and the spot callbacks both
// ask for it).
static const s32 LIGHT_PARAM_TYPE = 100;

// 0x710092b130
// Makes a point light for `emitter` from `param` and names it `*name` + "." + its id (`name` is
// changed too); an empty light unless the parameters are a light's and the emitter has a scene.
// The light has the parameters' radii, colour and intensity, and does not take the probes' light
// scale or the back surface.
static EmitterLight AddPointLight(Emitter* emitter, const EmitterLightParam* param, std::string* name) {
    if (param->m_Type != LIGHT_PARAM_TYPE || emitter->m_Scene == nullptr) {
        return EmitterLight();
    }
    EmitterLight light = CreatePointLight(emitter);
    std::string suffix = std::to_string(static_cast<s32>(light.m_Id));
    suffix.insert(0, ".");
    name->append(suffix);
    if (light.m_PointLight.isValid()) {
        gfx::LightInfo* info = light.m_PointLight.m_Light;
        snprintf(info->m_Name, sizeof(info->m_Name), "%s", name->c_str());
        info->m_InnerRadius = param->m_InnerRadius;
        info->m_OuterRadius = param->m_OuterRadius;
        info->m_Color._v = nn::util::neon::VectorSet(param->m_Color.x, param->m_Color.y, param->m_Color.z, 0.0f);
        info->m_Intensity = param->m_Intensity;
        bool castShadow = (param->m_Flags & EmitterLightParam::FLAG_CAST_SHADOW) != 0;
        info->m_CastShadow = castShadow;
        info->m_DefaultCastShadow = castShadow;
        info->m_ScalesWithProbes = false;
        info->m_ApplyBackSurface = false;
    }
    return light;
}

// 0x710092b690
// The same for a spot light: the parameters' cone angles, and no shadow flag.
static EmitterLight AddSpotLight(Emitter* emitter, const EmitterLightParam* param, std::string* name) {
    if (param->m_Type != LIGHT_PARAM_TYPE || emitter->m_Scene == nullptr) {
        return EmitterLight();
    }
    EmitterLight light = CreateSpotLight(emitter);
    std::string suffix = std::to_string(static_cast<s32>(light.m_Id));
    suffix.insert(0, ".");
    name->append(suffix);
    if (light.m_SpotLight.isValid()) {
        gfx::LightInfo* info = light.m_SpotLight.m_Light;
        snprintf(info->m_Name, sizeof(info->m_Name), "%s", name->c_str());
        info->m_OuterConeAngle = param->m_OuterCone;
        info->m_InnerConeAngle = param->m_InnerCone;
        info->m_OuterRadius = param->m_OuterRadius;
        info->m_InnerRadius = param->m_InnerRadius;
        info->m_Color._v = nn::util::neon::VectorSet(param->m_Color.x, param->m_Color.y, param->m_Color.z, 0.0f);
        info->m_Intensity = param->m_Intensity;
        info->m_ScalesWithProbes = false;
        info->m_ApplyBackSurface = false;
    }
    return light;
}

// 0x710092bb80
// Points the spot light along the direction the emitter's matrix `matrix` (four rows) and the
// euler angles (`x`, `y`, `z`) in degrees give: sets the light's azimuth and altitude and the
// direction from them.
// TODO: main works the direction out from the three angles and the matrix's rows (about 0x240
// bytes of vector maths); the matrix's third row stands in for it here.
static void SetSpotLightTarget(gfx::SpotLight* light, const float32x4_t* matrix, f32 x, f32 y, f32 z) {
    float32x4_t direction = matrix[2];
    f32 horizontal = sqrtf(direction[0] * direction[0] + direction[2] * direction[2]);
    f32 azimuth = atan2f(direction[0], -direction[2]) * RAD_TO_DEG;
    if (azimuth < 0.0f) {
        azimuth += 360.0f;
    }
    f32 altitude = atan2f(direction[1], horizontal) * RAD_TO_DEG;
    light->setDirection(azimuth, altitude);
}

// 0x7100929ee0
// Makes the light of a new particle of `vfxEmitter` (a point light, or with `point` false a
// spot light) under the emitter's name; its id, or 0.
static u64 CreateParticleLight(nn::vfx::Emitter* vfxEmitter, bool point) {
    Emitter* emitter = GetEmitter(vfxEmitter);
    if (emitter == nullptr) {
        return 0;
    }
    const EmitterLightParam* param = GetLightParam(vfxEmitter);
    if (param == nullptr) {
        return 0;
    }
    std::string name;
    if (emitter->m_Name != nullptr) {
        name.append(emitter->m_Name);
    }
    std::string lightName(name);
    if (point) {
        return AddPointLight(emitter, param, &lightName).m_Id;
    }
    return AddSpotLight(emitter, param, &lightName).m_Id;
}

// The light the callbacks keep for an effect's emitter is named "emt." and the effect's name
// (or "<noname>"); AddPointLight and AddSpotLight add its id.
static std::string MakeEmitterLightName(const Emitter* emitter) {
    std::string name("emt.");
    if (emitter->m_Effect != nullptr) {
        name.append(emitter->m_Effect->m_Name[0] != '\0' ? emitter->m_Effect->m_Name : "<noname>");
    }
    return name;
}

// The brightness an effect light follows from the vfx emitter: its two scale values (its fade
// and the like), each used only when the emitter's data asks for it.
static f32 EmitterBrightness(nn::vfx::Emitter* vfxEmitter) {
    const nn::vfx::detail::ResEmitter* data = vfxEmitter->m_pEmitterRes->m_pResEmitter;
    f32 brightness = data->m_UsesScaleB ? vfxEmitter->m_ScaleB : 1.0f;
    return data->m_UsesScaleA ? brightness * vfxEmitter->m_ScaleA : brightness;
}

// Whether an effect light is shown: not while the effects are hidden, and while its emitter is
// not done.
static bool IsEmitterLightShown(const Emitter* emitter) {
    return !g_Manager->m_IsHidden && emitter->m_IsFinished;
}

// The length of an axis of the vfx emitter's matrix, which is the scale along it.
static f32 AxisScale(float32x4_t axis) {
    return sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
}

// 0x7100928f80
// Every frame, keeps the point light of an effect's emitter (made the first time, id 1) at the
// emitter: its position is the emitter's, its radii follow the emitter's x scale (flag bit 0), its
// brightness the emitter's fade values (bit 2), and it is shown with the emitter.
static void OnEmitterPostCalcPointLight(nn::vfx::EmitterPostCalcArg& arg) {
    Emitter* emitter = GetEmitter(arg.pEmitter);
    if (emitter == nullptr) {
        return;
    }
    const EmitterLightParam* param = GetLightParam(arg.pEmitter);
    if (param == nullptr) {
        return;
    }
    EmitterLight light;
    bool found = false;
    for (const EmitterLight& entry : emitter->m_Lights) {
        if (entry.m_Id == 1) {
            light = entry;
            found = true;
            break;
        }
    }
    if (!found) {
        std::string name = MakeEmitterLightName(emitter);
        light = AddPointLight(emitter, param, &name);
    }
    if (!light.m_PointLight.isValid()) {
        return;
    }
    gfx::LightInfo* info = light.m_PointLight.m_Light;
    float32x4_t position = arg.pEmitter->m_WorldPosition;
    if (param->m_Flags & EmitterLightParam::FLAG_SCALE_RADII) {
        f32 scale = AxisScale(arg.pEmitter->m_WorldAxes[0]);
        info->m_InnerRadius = std::max(param->m_InnerRadius * scale, 1.0f);
        info->m_OuterRadius = std::max(scale * param->m_OuterRadius, 1.0f);
    }
    if (param->m_Flags & EmitterLightParam::FLAG_FOLLOW_BRIGHTNESS) {
        info->m_AnimIntensity = EmitterBrightness(arg.pEmitter);
    }
    info->m_Visible = IsEmitterLightShown(emitter);
    info->m_Position._v = position;
}

// 0x7100929650
// The same for the spot light, found by the vfx emitter's name (made the first time and named
// so); its cone angles follow the emitter's x scale and its radii its z scale, and it is
// pointed by SetSpotLightTarget.
static void OnEmitterPostCalcSpotLight(nn::vfx::EmitterPostCalcArg& arg) {
    Emitter* emitter = GetEmitter(arg.pEmitter);
    if (emitter == nullptr) {
        return;
    }
    const EmitterLightParam* param = GetLightParam(arg.pEmitter);
    if (param == nullptr) {
        return;
    }
    gfx::SpotLight light = emitter->findSpotLight(std::string(arg.pEmitter->m_pEmitterResource->name));
    if (!light.isValid()) {
        std::string name = MakeEmitterLightName(emitter);
        EmitterLight made = AddSpotLight(emitter, param, &name);
        light = made.m_SpotLight;
        // Named after the vfx emitter, which is how the next frame finds it.
        std::string foundName(arg.pEmitter->m_pEmitterResource->name);
        for (EmitterLight& entry : emitter->m_Lights) {
            if (entry.m_Id == made.m_Id) {
                entry.m_Name = foundName;
                break;
            }
        }
    }
    if (!light.isValid()) {
        return;
    }
    gfx::LightInfo* info = light.m_Light;
    float32x4_t axes[4] = {arg.pEmitter->m_WorldAxes[0], arg.pEmitter->m_WorldAxes[1],
                           arg.pEmitter->m_WorldAxes[2], arg.pEmitter->m_WorldPosition};
    if (param->m_Flags & EmitterLightParam::FLAG_SCALE_RADII) {
        f32 coneScale = AxisScale(axes[0]);
        info->m_OuterConeAngle = std::max(param->m_OuterCone * coneScale, 1.0f);
        info->m_InnerConeAngle = std::max(param->m_InnerCone * coneScale, 1.0f);
        f32 radiusScale = AxisScale(axes[2]);
        info->m_InnerRadius = std::max(radiusScale * param->m_InnerRadius, 1.0f);
        info->m_OuterRadius = std::max(radiusScale * param->m_OuterRadius, 1.0f);
    }
    if (param->m_Flags & EmitterLightParam::FLAG_FOLLOW_BRIGHTNESS) {
        info->m_AnimIntensity = EmitterBrightness(arg.pEmitter);
    }
    info->m_Visible = IsEmitterLightShown(emitter);
    info->m_Position._v = axes[3];
    SetSpotLightTarget(&light, axes, param->m_TargetRotation.x, param->m_TargetRotation.y,
                       param->m_TargetRotation.z);
}

// 0x7100929ea0
static bool OnParticleEmitNone(nn::vfx::ParticleEmitArg& arg) {
    return false;
}

// 0x7100929eb0
static bool OnParticleEmitPointLight(nn::vfx::ParticleEmitArg& arg) {
    arg.pUserData = reinterpret_cast<void*>(CreateParticleLight(arg.pEmitter, true));
    return true;
}

// 0x710092a830
static bool OnParticleEmitSpotLight(nn::vfx::ParticleEmitArg& arg) {
    arg.pUserData = reinterpret_cast<void*>(CreateParticleLight(arg.pEmitter, false));
    return true;
}

// 0x710092a800
static bool OnParticleRemoveLight(nn::vfx::ParticleRemoveArg& arg) {
    Emitter* emitter = GetEmitter(arg.pEmitter);
    if (emitter != nullptr) {
        emitter->destroyLight(reinterpret_cast<u64>(arg.pUserData));
    }
    return true;
}

// 0x710092a180
// Keeps a particle's point light at the particle (its position, scale, and color through the
// vfx calculation routines 0x71001cf9d8 and 0x71001cffa4).
// TODO: main's 0x67c bytes are drafted from their shape only (particle position/scale/color
// use unlinked nn::vfx routines).
static bool OnParticleCalcPointLight(nn::vfx::ParticleCalcArg& arg) {
    Emitter* emitter = GetEmitter(arg.pEmitter);
    if (emitter == nullptr) {
        return true;
    }
    const EmitterLightParam* param = GetLightParam(arg.pEmitter);
    if (param == nullptr) {
        return true;
    }
    u64 id = reinterpret_cast<u64>(arg.pUserData);
    EmitterLight light;
    bool found = false;
    for (const EmitterLight& entry : emitter->m_Lights) {
        if (entry.m_Id == id) {
            light = entry;
            found = true;
            break;
        }
    }
    if (!found || !light.m_PointLight.isValid()) {
        return true;
    }
    gfx::LightInfo* info = light.m_PointLight.m_Light;
    // TODO: compute particle world position from arg.pEmitter particle arrays.
    float32x4_t position = arg.pEmitter->m_WorldPosition;
    info->m_Position._v = position;
    if (param->m_Flags & EmitterLightParam::FLAG_SCALE_RADII) {
        // TODO: multiply by particle scale from 0x71001cf9d8.
        f32 scale = AxisScale(arg.pEmitter->m_WorldAxes[0]);
        info->m_InnerRadius = std::max(param->m_InnerRadius * scale, 1.0f);
        info->m_OuterRadius = std::max(param->m_OuterRadius * scale, 1.0f);
    }
    // TODO: compute particle color/alpha via 0x71001cffa4.
    if (param->m_Flags & EmitterLightParam::FLAG_PARTICLE_COLOR) {
        info->m_Color._v = float32x4_t{param->m_Color.x, param->m_Color.y, param->m_Color.z, 0.0f};
    }
    if (param->m_Flags & EmitterLightParam::FLAG_FOLLOW_BRIGHTNESS) {
        info->m_AnimIntensity = EmitterBrightness(arg.pEmitter);
    }
    info->m_Visible = IsEmitterLightShown(emitter);
    return true;
}

// 0x710092a860
// The same for a spot light, pointed by SetSpotLightTarget.
// TODO: the three nn::vfx particle calculation routines (0x71001d16b4, 0x71001cf9d8, 0x71001cffa4)
// are not linked yet; uses emitter axes and param color/brightness until they are available.
static bool OnParticleCalcSpotLight(nn::vfx::ParticleCalcArg& arg) {
    Emitter* emitter = GetEmitter(arg.pEmitter);
    if (emitter == nullptr) {
        return true;
    }
    const EmitterLightParam* param = GetLightParam(arg.pEmitter);
    if (param == nullptr) {
        return true;
    }
    u64 id = reinterpret_cast<u64>(arg.pUserData);
    EmitterLight found;
    bool hasLight = false;
    for (const EmitterLight& light : emitter->m_Lights) {
        if (light.m_Id == id) {
            found = light;
            hasLight = true;
            break;
        }
    }
    if (!hasLight || !found.m_SpotLight.isValid()) {
        return true;
    }
    gfx::LightInfo* info = found.m_SpotLight.m_Light;
    float32x4_t axes[4] = {arg.pEmitter->m_WorldAxes[0], arg.pEmitter->m_WorldAxes[1],
                           arg.pEmitter->m_WorldAxes[2], arg.pEmitter->m_WorldPosition};
    info->m_Position._v = axes[3];
    SetSpotLightTarget(&found.m_SpotLight, axes, param->m_TargetRotation.x, param->m_TargetRotation.y,
                       param->m_TargetRotation.z);
    if (param->m_Flags & EmitterLightParam::FLAG_SCALE_RADII) {
        f32 coneScale = AxisScale(axes[0]);
        info->m_OuterConeAngle = std::max(param->m_OuterCone * coneScale, 1.0f);
        info->m_InnerConeAngle = std::max(param->m_InnerCone * coneScale, 1.0f);
        f32 radiusScale = AxisScale(axes[2]);
        info->m_InnerRadius = std::max(radiusScale * param->m_InnerRadius, 1.0f);
        info->m_OuterRadius = std::max(radiusScale * param->m_OuterRadius, 1.0f);
    }
    if (param->m_Flags & EmitterLightParam::FLAG_PARTICLE_COLOR) {
        info->m_Color = math::Vec3(param->m_Color.x, param->m_Color.y, param->m_Color.z);
    }
    if (param->m_Flags & EmitterLightParam::FLAG_FOLLOW_BRIGHTNESS) {
        info->m_AnimIntensity = EmitterBrightness(arg.pEmitter);
    }
    info->m_Visible = IsEmitterLightShown(emitter);
    return true;
}

// 0x710092bed0
// The draw paths of the game's shaders: an emitter with custom shader parameters binds them.
static bool OnDrawPathRenderStateSet(nn::vfx::RenderStateSetArg& arg) {
    bool hasShader = arg.pEmitter->m_pEmitterRes->m_pCustomShaderParam != nullptr;
    if (hasShader) {
        BindCustomShader(arg);
    }
    return hasShader;
}

// 0x710092bf10
// The custom field of a calculation type 7 emitter: moves its particles by the emitter's work
// buffer (EmitterWork).
static bool OnCustomFieldCalc(nn::vfx::CustomFieldArg& arg) {
    const f32* param = static_cast<const f32*>(arg.pEmitter->m_pEmitterRes->m_pCustomShaderParam);
    EmitterWork* work = static_cast<EmitterWork*>(arg.pEmitter->m_pUserData);
    if (param == nullptr || work == nullptr) {
        return false;
    }

    wld::GfxObj* gfx = g_Wld->m_GfxObj;
    gfx::Camera* cam = gfx->m_Scenes[gfx->m_SceneIndex == 0 ? 0 : 1].m_Camera3d;
    const nn::util::Vector3f& camPos = cam->m_View->m_Eye;
    f32 dx = camPos.GetX() - work->m_PrevCamPos.x;
    f32 dy = camPos.GetY() - work->m_PrevCamPos.y;
    f32 dz = camPos.GetZ() - work->m_PrevCamPos.z;
    f32 dist = std::fabs(std::sqrt(dx * dx + dy * dy + dz * dz));

    f32 prevOffset[6];
    for (s32 i = 0; i < 6; i++) {
        prevOffset[i] = work->m_Offset[i];
        work->m_Offset[i] += param[i] * dist;
    }

    f32 scale = param[6];
    for (s32 i = 0; i < 6; i++) {
        f32 prevWrap = work->m_Wrap[i];
        f32 nextWrap = prevWrap + (work->m_Offset[i] - prevOffset[i]) * scale;
        f32 a = work->m_Offset[i] - std::floor(work->m_Offset[i]);
        f32 b = nextWrap - std::floor(nextWrap);
        work->m_Wrap[i] = a;
        if (nextWrap >= work->m_Offset[i]) {
            if (b < a) {
                work->m_Wrap[i] = b + 1.0f;
            }
        } else if (b >= a) {
            work->m_Wrap[i] = b;
        } else {
            work->m_Wrap[i] = b + 1.0f;
        }
    }

    work->m_PrevCamPos = nn::util::Float3{camPos.GetX(), camPos.GetY(), camPos.GetZ()};
    return true;
}

// What eft::Manager::initialize does with the vfx system's callbacks: a light for each emitter
// (custom actions 1 and 2) or particle (3 and 4; 3 and 4 follow the particle), the shaders of the
// draw paths and the custom field.
void SetUpVfxCallbacks(nn::vfx::System* system) {
    using nn::vfx::CallbackId;
    using nn::vfx::CallbackSet;
    CallbackSet pointLightEmitter;
    pointLightEmitter.m_EmitterPostCalc = OnEmitterPostCalcPointLight;
    system->SetCallback(nn::vfx::CallbackId_CustomAction1, pointLightEmitter);
    CallbackSet spotLightEmitter;
    spotLightEmitter.m_EmitterPostCalc = OnEmitterPostCalcSpotLight;
    system->SetCallback(nn::vfx::CallbackId_CustomAction2, spotLightEmitter);
    CallbackSet noLight;
    noLight.m_ParticleEmit = OnParticleEmitNone;
    system->SetCallback(nn::vfx::CallbackId_CustomAction3, noLight);
    CallbackSet pointLightParticle;
    pointLightParticle.m_ParticleEmit = OnParticleEmitPointLight;
    pointLightParticle.m_ParticleRemove = OnParticleRemoveLight;
    pointLightParticle.m_ParticleCalc = OnParticleCalcPointLight;
    system->SetCallback(nn::vfx::CallbackId_CustomAction4, pointLightParticle);
    CallbackSet spotLightParticle;
    spotLightParticle.m_ParticleEmit = OnParticleEmitSpotLight;
    spotLightParticle.m_ParticleRemove = OnParticleRemoveLight;
    spotLightParticle.m_ParticleCalc = OnParticleCalcSpotLight;
    system->SetCallback(nn::vfx::CallbackId_CustomAction5, spotLightParticle);
    CallbackSet drawPath;
    drawPath.m_RenderStateSetOrCustomField = reinterpret_cast<void*>(OnDrawPathRenderStateSet);
    // FAKE: pragma loop unroll(disable) keeps SetUpVfxCallbacks <= 100 IR insts for ThinLTO import (docs/FAKES.md)
#pragma clang loop unroll(disable)
    for (s32 id = nn::vfx::CallbackId_CustomShader2; id <= nn::vfx::CallbackId_CustomShader7; id++) {
        system->SetCallback(static_cast<CallbackId>(id), drawPath);
    }
    CallbackSet customField;
    customField.m_RenderStateSetOrCustomField = reinterpret_cast<void*>(OnCustomFieldCalc);
    system->SetCallback(nn::vfx::CallbackId_CustomShader8, customField);
}

// 0x710092e138
gfx::SpotLight Emitter::findSpotLight(const std::string& name) const {
    for (const EmitterLight& light : m_Lights) {
        if (light.m_Name == name) {
            return light.m_SpotLight;
        }
    }
    return gfx::SpotLight();
}

// 0x710092e8ac
void Emitter::destroyLight(u64 id) {
    std::vector<EmitterLight>::iterator it = m_Lights.begin();
    for (; it != m_Lights.end(); ++it) {
        if (it->m_Id == id) {
            break;
        }
    }
    if (it == m_Lights.end()) {
        return;
    }
    if (it->m_PointLight.isValid() && m_Scene->m_LightGroup != nullptr) {
        m_Scene->m_LightGroup->destroyLight(it->m_PointLight);
    }
    if (it->m_SpotLight.isValid() && m_Scene->m_LightGroup != nullptr) {
        m_Scene->m_LightGroup->destroyLight(it->m_SpotLight);
    }
    m_Lights.erase(it);
}

namespace {

// Whether the resource file has an animation called `name` of any kind: skeletal, material,
// shape, bone visibility or scene.
bool HasAnim(const nn::g3d::ResFile* res, const char* name) {
    return (res->GetSkeletalAnimDic() != nullptr && res->GetSkeletalAnimDic()->FindIndex(name) >= 0) ||
           (res->GetMaterialAnimDic() != nullptr && res->GetMaterialAnimDic()->FindIndex(name) >= 0) ||
           (res->GetShapeAnimDic() != nullptr && res->GetShapeAnimDic()->FindIndex(name) >= 0) ||
           (res->GetBoneVisibilityAnimDic() != nullptr && res->GetBoneVisibilityAnimDic()->FindIndex(name) >= 0) ||
           (res->GetSceneAnimDic() != nullptr && res->GetSceneAnimDic()->FindIndex(name) >= 0);
}

// What the model is built from: the usual arguments, then the effect's data and the emitter that
// shows it.
struct EffectModelCreateArg : gfx::models::DefaultObj::CreateArg {
    const EffectData* m_Data;  // 0x28
    ModelEmitter* m_Emitter;   // 0x30
};

}  // namespace

// 0x710092f698
// Creates the model effect `data->m_ModelName` of the resource file `file` as an EffectModelObj
// in `scene` (the effect's category draws it with the rest of the scene), then plays the effect
// data's animations, one per channel of the model's animation set, in the order listed. The first
// animation found clears the channels. With m_RandomStartFrame each starts at the same random
// whole frame, picked once from the length of the first one played.
// The transform orders (scale, rotation, translation under the names "スケール（１）",
// "回転（１）", "座標（１）") are the base Srt's, made in its constructor; the emitter's own clock
// drives the model's animations.
// TODO: matches only in outline: main builds the three dictionary lookups inline and the
// frame size is 0xc0; the model-name lookup, the creation argument and the random-frame
// pick are written as the calls they are.
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) ModelEmitter::ModelEmitter(u32 category, gfx::SceneObj* scene, const char* name, fs::File* file,
                           const EffectData* data)
    : Emitter(category, scene, name, data), m_IsKilled(false), m_Model(nullptr) {
    nn::g3d::ResFile* res = nn::g3d::ResFile::ResCast(file->getData());
    EffectModelCreateArg arg;
    arg.m_Name = nullptr;
    arg.m_File = file;
    arg.m_Option = nullptr;
    arg.m_Flags = res->GetModelDic() != nullptr ? res->GetModelDic()->FindIndex(data->m_ModelName) : -1;
    arg.m_MemoryPoolSet = nullptr;
    arg.m_Data = data;
    arg.m_Emitter = this;
    gfx::models::EffectModelObj* model = new (mem::g_Manager->Alloc(sizeof(gfx::models::EffectModelObj), 0x10, 0))
        gfx::models::EffectModelObj(*scene->m_Manager, scene, arg);
    model->m_Emitter = this;
    scene->addModel(model);
    m_Model = model;
    model->prepare();
    // The animations run on this emitter's clock.
    model->m_AnimSet->m_Timer = reinterpret_cast<const sys::time::Timer*>(&m_Timer);

    bool playedFirst = false;
    s32 startFrame = -1;
    for (s32 i = 0; i < data->m_AnimCount; i++) {
        const char* animName = data->m_AnimNames[i];
        if (animName == nullptr || !HasAnim(res, animName)) {
            continue;
        }
        if (!playedFirst) {
            // Empties every channel of the animation set before the first one is played.
            gfx::ModelAnimSet* animSet = model->m_AnimSet;
            for (size_t channel = 0; channel < animSet->m_Anims.size() && channel < 16; channel++) {
                if (animSet->m_Anims[channel] != nullptr) {
                    animSet->m_Anims[channel]->unbind();
                    delete animSet->m_Anims[channel];
                    animSet->m_Anims[channel] = nullptr;
                }
            }
        }
        model->m_AnimSet->play(animName, i, 0);
        playedFirst = true;
        if (data->m_RandomStartFrame) {
            gfx::ModelAnim* anim = model->m_AnimSet->m_Anims[i];
            if (startFrame < 0) {
                f32 end = anim != nullptr && anim->m_FrameCtrl != nullptr ? anim->m_FrameCtrl->m_EndFrame : 0.0f;
                std::uniform_int_distribution<s32> dist(0, static_cast<s32>(end) - 1);
                startFrame = dist(math::g_RandomEngine);
            }
            if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
                anim->setFrame(static_cast<f32>(startFrame));
            }
        }
    }
}

}  // namespace eft
