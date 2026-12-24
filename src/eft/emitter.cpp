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

/** A plain emitter has nothing to draw. */
void Emitter::draw() {}

/** A plain emitter does not follow anything. */
void Emitter::updateBind() {}

/** A plain emitter holds nothing to give back. */
void Emitter::finalize() {}

namespace {

/** Frees what the light callbacks have hung on a vfx emitter. */
inline void FreeUserData(nn::vfx::Emitter* emitter) {
    if (emitter->m_pUserData != nullptr) {
        operator delete(emitter->m_pUserData);
        emitter->m_pUserData = nullptr;
    }
}

}  // namespace

namespace {

/** The work buffer of a vfx emitter: only an emitter of calculation type 7 has one. */
inline EmitterWork* NewEmitterWork(nn::vfx::Emitter* emitter) {
    if (emitter->m_pEmitterRes->m_pResEmitter->m_CalcType == 7) {
        return new EmitterWork();
    }
    return nullptr;
}

}  // namespace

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
    if (u8 speed = set->m_pEmitterSetResource->m_pResEmitterSet->m_CalcSpeed) {
        m_Timer.m_Scale = speed;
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
            if (emitter->m_pEmitterRes->m_pCustomActionParam != nullptr) {
                m_HasCustomShader = true;
            }
            for (nn::vfx::Emitter* child = emitter->m_pChildHead; child != nullptr;
                 child = child->m_pNextEmitter) {
                if (child->m_pEmitterRes->m_pCustomActionParam != nullptr) {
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

/** Fades the emitter set out, once. */
void EffectEmitter::kill() {
    if (m_Handle.IsValid()) {
        if (m_Handle.GetEmitterSet()->m_IsFadeRequest) {
            return;
        }
        m_Handle.GetEmitterSet()->Fade();
    }
}

/** The vfx system draws the particles. */
void EffectEmitter::draw() {}

/** The transform orders follow the bone. */
void EffectEmitter::updateBind() {}

/** The destructor does the work. */
void EffectEmitter::finalize() {}

/**
 * Steps the emitter: waits for its delay, then runs the emitter set at the timer's rate. False once the set
 * has ended.
 */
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

/** Stops the emitter's clock. */
void NormalEmitter::pause() {
    if (m_Handle.IsValid()) {
        if (m_Handle.GetEmitterSet()->IsAlive()) {
            m_Timer.m_Scale = 0.0f;
        }
    }
}

/** Lets the emitter's clock run again. */
void NormalEmitter::resume() {
    if (m_Handle.IsValid()) {
        if (m_Handle.GetEmitterSet()->IsAlive()) {
            m_Timer.m_Scale = 1.0f;
        }
    }
}

/** Whether the emitter set never ends by itself. */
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

/** Scales how many particles are emitted. */
void NormalEmitter::setEmissionRatioScale(f32 scale) {
    m_Handle.GetEmitterSet()->SetEmissionRatioScale(scale);
}

/** Scales the time between two emissions. */
void NormalEmitter::setEmissionIntervalScale(f32 scale) {
    m_Handle.GetEmitterSet()->SetEmissionIntervalScale(scale);
}

/** Scales how long the particles live. */
void NormalEmitter::setParticleLifeScale(f32 scale) {
    m_Handle.GetEmitterSet()->SetParticleLifeScale(scale);
}

/** Sets the first colour of the emitter set. */
void NormalEmitter::setColor0(const float32x4_t* color) {
    m_Handle.GetEmitterSet()->SetEmitterColor0(*reinterpret_cast<const nn::util::neon::Vector4fType*>(color));
}

/** Sets the second colour of the emitter set. */
void NormalEmitter::setColor1(const float32x4_t* color) {
    m_Handle.GetEmitterSet()->SetEmitterColor1(*reinterpret_cast<const nn::util::neon::Vector4fType*>(color));
}

/** The vfx system draws the particles. */
void NormalEmitter::draw() {}

/** The transform orders follow the bone. */
void NormalEmitter::updateBind() {}

ModelEmitter::~ModelEmitter() {
    m_Model->m_Emitter = nullptr;
    m_Model->destroy();
}

/** The part of calc that moves and places the model once its delay is over. */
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

/** Steps the model: hidden while its delay runs, then moved and placed. False once the effect has ended. */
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
    // FAKE: the original addresses m_Model from `this` again after the join (plain code keeps the member's address in a
    // saved register across both arms); no code.
    ModelEmitter* self = this;
    FAKE_VALUE(self);
    gfx::ModelAnimSet* animSet = self->m_Model->m_AnimSet;
    if (animSet != nullptr) {
        gfx::ModelAnim* anim = animSet->m_Anims[0].get();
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

/** Pauses every animation of the model. */
void ModelEmitter::pause() {
    if (m_IsKilled) {
        return;
    }
    gfx::ModelAnimSet* animSet = m_Model->m_AnimSet;
    for (s32 i = 0; i < static_cast<s32>(animSet->m_Anims.size()); i++) {
        auto* slot = &animSet->m_Anims[i];
        if (*slot != nullptr) {
            // FAKE: empty memory clobber: the original reloads the element after its null test
            FAKE_CLOBBER();
            (*slot)->m_IsPaused = true;
        }
    }
}

/** Lets every animation of the model run again. */
void ModelEmitter::resume() {
    if (m_IsKilled) {
        return;
    }
    gfx::ModelAnimSet* animSet = m_Model->m_AnimSet;
    for (s32 i = 0; i < static_cast<s32>(animSet->m_Anims.size()); i++) {
        auto* slot = &animSet->m_Anims[i];
        if (*slot != nullptr) {
            // FAKE: empty memory clobber: the original reloads the element after its null test
            FAKE_CLOBBER();
            (*slot)->m_IsPaused = false;
        }
    }
}

/** Whether the model's first animation repeats; true without one. */
bool ModelEmitter::isLoop() {
    gfx::ModelAnimSet* animSet = m_Model->m_AnimSet;
    if (animSet == nullptr) {
        return true;
    }
    gfx::ModelAnim* anim = animSet->m_Anims[0].get();
    if (anim == nullptr) {
        return true;
    }
    gfx::AnimFrameCtrl* frameCtrl = anim->m_FrameCtrl;
    if (frameCtrl == nullptr) {
        return false;
    }
    return frameCtrl->m_PlayPolicy != nn::g3d::PlayPolicy_Onetime;
}

/** The model is a render object of its own. */
void ModelEmitter::draw() {}

/** The transform orders follow the bone. */
void ModelEmitter::updateBind() {}

void NormalEmitter::setVisible(bool visible) { m_IsVisible = visible; }

bool NormalEmitter::isVisible() { return m_IsVisible; }

void NormalEmitter::setStopCalc(bool stop) { m_IsStopCalc = stop; }

/** A plain emitter never ends by itself. */
bool Emitter::isLoop() { return true; }

/** A plain emitter is always visible. */
void Emitter::setVisible(bool visible) {}

bool Emitter::isVisible() { return true; }

/** A plain emitter cannot be stopped. */
void Emitter::setStopCalc(bool stop) {}

/** A plain emitter has no particles. */
void Emitter::setEmissionRatioScale(f32 scale) {}

/** A plain emitter has no particles. */
void Emitter::setEmissionIntervalScale(f32 scale) {}

/** A plain emitter has no particles. */
void Emitter::setParticleLifeScale(f32 scale) {}

/** A plain emitter has no colours. */
void Emitter::setColor0(const float32x4_t* color) {}

/** A plain emitter has no colours. */
void Emitter::setColor1(const float32x4_t* color) {}

/** Marks the emitter as ended; the next calc reports it. */
void ModelEmitter::kill() { m_IsKilled = true; }

namespace {

/** The sine and cosine of the four angles of `radian`. */
// FAKE: the SDK's VectorSinCosEst and MatrixSetRotateXyz (nn::util::neon) with their steps in another order:
// the sine polynomial before the cosine one, and the y lanes built as {y, y} and {y, 0} pairs that are
// multiplied whole.
inline void LocalSinCos(float32x4_t* pOutSin, float32x4_t* pOutCos, float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(::nn::util::detail::FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-::nn::util::detail::FloatPi), x), x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t sinK0 = vdupq_n_f32(-SinCoefficients[0]);
    float32x4_t s = vfmaq_f32(vdupq_n_f32(SinCoefficients[1]), x2, sinK0);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[2]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[3]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[4]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(1.0f), s, x2);
    s = vmulq_f32(x, s);
    float32x4_t cosK0 = vdupq_n_f32(-CosCoefficients[0]);
    float32x4_t c = vfmaq_f32(vdupq_n_f32(CosCoefficients[1]), x2, cosK0);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[2]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[3]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[4]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(1.0f), c, x2);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    *pOutSin = s;
    *pOutCos = c;
}

/** The rotation matrix of angles in radians about x, then y, then z. */
inline float32x4x4_t LocalRotateXyz(float32x4_t radian) {
    float32x4_t s, c;
    LocalSinCos(&s, &c, radian);
    float32x2_t cy = vdup_n_f32(vgetq_lane_f32(c, 1));
    float32x4_t sx = vdupq_laneq_f32(s, 0);
    float32x2_t c_hi = vget_high_f32(c);
    float32x2_t cy_cy = vset_lane_f32(vgetq_lane_f32(c, 1), cy, 1);
    float32x2_t cy_0 = vset_lane_f32(0.0f, cy, 1);
    float32x2_t s_hi = vget_high_f32(s);
    float32x2_t czsz = vzip1_f32(c_hi, s_hi);
    float32x2_t sy = vdup_n_f32(vgetq_lane_f32(s, 1));
    float32x2_t sy_0 = vset_lane_f32(0.0f, sy, 1);
    float32x2_t row0_lo = vmul_f32(czsz, cy_cy);
    float32x2_t row0_hi = vmul_f32(sy_0, float32x2_t{-1.0f, 0.0f});
    float32x4_t row0 = vcombine_f32(row0_lo, row0_hi);
    float32x2_t sy_sy = vset_lane_f32(vgetq_lane_f32(s, 1), sy, 1);
    float32x2_t q_lo = vmul_f32(sy_sy, czsz);
    float32x2_t q_hi = vmul_f32(cy_0, float32x2_t{1.0f, 0.0f});
    float32x4_t cx = vdupq_laneq_f32(c, 0);
    float32x4_t q = vcombine_f32(q_lo, q_hi);
    float32x2_t szcz2 = vzip1_f32(s_hi, c_hi);
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x4_t q_sx = vmulq_f32(q, sx);
    float32x4_t szcz_cx = vmulq_f32(szcz, cx);
    float32x4_t szcz_cx_n = vmulq_f32(szcz_cx, float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f});
    float32x4_t row1 = vaddq_f32(szcz_cx_n, q_sx);
    float32x4_t szcz_sx = vmulq_f32(szcz, sx);
    float32x4_t szcz_sx_n = vmulq_f32(szcz_sx, float32x4_t{1.0f, -1.0f, 0.0f, 0.0f});
    float32x4_t q_cx = vmulq_f32(q, cx);
    float32x4_t row2 = vaddq_f32(szcz_sx_n, q_cx);
    float32x4x4_t r;
    r.val[0] = row0;
    r.val[1] = row1;
    r.val[2] = row2;
    r.val[3] = vdupq_n_f32(0.0f);
    return r;
}

/**
 * `matrix` times the rotation of `degree` about the X (0), Y (1) or Z (2) axis; `matrix` itself for 0. The
 * same as gfx::Srt's rotation orders.
 */
inline nn::util::MatrixRowMajor4x3fType MulAxisRotate(nn::util::MatrixRowMajor4x3fType matrix, s32 axis, f32 degree) {
    if (degree != 0.0f) {
        f32 radian = degree * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        f32 x = axis == 0 ? radian : 0.0f;
        f32 y = axis == 1 ? radian : 0.0f;
        f32 z = axis == 2 ? radian : 0.0f;
        float32x4_t rad = vcombine_f32(float32x2_t{x, y}, float32x2_t{z, 0.0f});
        float32x4x4_t r = LocalRotateXyz(rad);
        // MatrixMultiply4x3 written out.
        float32x4x4_t rows = matrix._m;
        float32x4x4_t product;
        product.val[0] = nn::util::neon::VectorTransformNormal(rows.val[0], r);
        product.val[1] = nn::util::neon::VectorTransformNormal(rows.val[1], r);
        product.val[2] = nn::util::neon::VectorTransformNormal(rows.val[2], r);
        product.val[3] = vaddq_f32(r.val[3], nn::util::neon::VectorTransformNormal(rows.val[3], r));
        matrix._m = product;
    }
    return matrix;
}

}  // namespace

/**
 * Sets the translation, rotation (degrees) and scale, through a matrix order made on first use; nothing is
 * made for the identity.
 */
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
    // The translation goes in first: the rotations and the scale apply to it too.
    matrix._m.val[3] = translate._v;
    matrix = MulAxisRotate(matrix, 2, rotate._v[2]);
    matrix = MulAxisRotate(matrix, 1, rotate._v[1]);
    matrix = MulAxisRotate(matrix, 0, rotate._v[0]);
    if (!(scale._v[0] == 1.0f && scale._v[1] == 1.0f && scale._v[2] == 1.0f)) {
        uint32x4_t s = vreinterpretq_u32_f32(scale._v);
        float32x4x4_t m;
        m.val[0] = vreinterpretq_f32_u32(vandq_u32(s, uint32x4_t{0xffffffff, 0, 0, 0}));
        m.val[1] = vreinterpretq_f32_u32(vandq_u32(s, uint32x4_t{0, 0xffffffff, 0, 0}));
        m.val[2] = vreinterpretq_f32_u32(vandq_u32(s, uint32x4_t{0, 0, 0xffffffff, 0}));
        m.val[3] = vdupq_n_f32(0.0f);
        // MatrixMultiply4x3 written out.
        float32x4x4_t rows = matrix._m;
        float32x4x4_t product;
        product.val[0] = nn::util::neon::VectorTransformNormal(rows.val[0], m);
        product.val[1] = nn::util::neon::VectorTransformNormal(rows.val[1], m);
        product.val[2] = nn::util::neon::VectorTransformNormal(rows.val[2], m);
        product.val[3] = vaddq_f32(m.val[3], nn::util::neon::VectorTransformNormal(rows.val[3], m));
        matrix._m = product;
    }
    gfx::SrtOrderMtx43* order = m_Matrix;
    order->m_Mtx = matrix;
    *order->m_OwnerDirty = true;
}


// The lights an emitter makes: the custom action callbacks of the vfx system (eft::Manager::
// initialize registers them) keep a point or spot light at each emitter or particle.

/** Binds the custom shader of a draw path (nn::vfx library code). */
void BindCustomShader(nn::vfx::RenderStateSetArg& arg);

namespace {

/** The parameters of the light an emitter makes, or null. */
inline const EmitterLightParam* GetLightParam(nn::vfx::Emitter* emitter) {
    return static_cast<const EmitterLightParam*>(emitter->m_pEmitterRes->m_pCustomActionParam);
}

/** The game's emitter behind a vfx emitter, or null. */
inline Emitter* GetEmitter(nn::vfx::Emitter* emitter) {
    return static_cast<Emitter*>(emitter->m_pEmitterSet->m_pUserData);
}

/** Reads three floats into x/y/z and zero into w without scalarising loads. */
// FAKE: z goes in as the bits of a 64-bit lane (the original loads it with an integer `ldr w`).
inline nn::util::Vector3fType LoadVector3(const nn::util::Float3& value) {
    nn::util::Vector3fType vector;
    vector._v = vcombine_f32(vld1_f32(&value.x),
                             vcreate_f32(*reinterpret_cast<const u32*>(&value.z)));
    return vector;
}

/** The entry at a byte offset of one of the emitter's per-particle arrays. */
inline const nn::util::Float4& ParticleRow(const nn::util::Float4* rows, size_t offset) {
    return *reinterpret_cast<const nn::util::Float4*>(reinterpret_cast<const u8*>(rows) + offset);
}

/**
 * The place of particle `index` in the world, from its own matrix or the emitter's, as the emitter's
 * coordinate type says.
 */
inline nn::util::Vector3fType CalcParticleWorldPosition(nn::vfx::Emitter* vfxEmitter, s32 index) {
    const nn::util::Float4* matX = vfxEmitter->m_pParticleMatX;
    const nn::vfx::detail::EmitterResource* res = vfxEmitter->m_pEmitterResource;
    // FAKE: a byte offset for the first matrix row and the position: the original shifts the index once.
    const size_t offset = static_cast<size_t>(index) * sizeof(nn::util::Float4);
    const nn::util::Float4& mx = ParticleRow(matX, offset);
    const nn::util::Float4* matY = vfxEmitter->m_pParticleMatY;
    const nn::util::Float4& my = matY[index];
    u8 coordType = res->m_CoordType;
    const nn::util::Float4& mz = vfxEmitter->m_pParticleMatZ[index];
    float32x4x4_t mtx;
    if (coordType == 0) {
        mtx.val[0] = vfxEmitter->m_WorldAxes[0];
        mtx.val[1] = vfxEmitter->m_WorldAxes[1];
        mtx.val[2] = vfxEmitter->m_WorldAxes[2];
        mtx.val[3] = vfxEmitter->m_WorldPosition;
    } else if (coordType == 2) {
        f32 mxx = mx.x, mxy = mx.y;
        f32 myy = my.y, mzy = mz.y;
        f32 mxz = mx.z;
        f32 myx = my.x, mzx = mz.x;
        f32 myz = my.z, mzz = mz.z;
        mtx.val[0] = nn::util::neon::VectorSet(mxx, myx, mzx);
        mtx.val[1] = nn::util::neon::VectorSet(mxy, myy, mzy);
        mtx.val[2] = nn::util::neon::VectorSet(mxz, myz, mzz);
        float32x4_t worldPosition = vfxEmitter->m_WorldPosition;
        mtx.val[3] = nn::util::neon::VectorSet(vgetq_lane_f32(worldPosition, 0),
                                               vgetq_lane_f32(worldPosition, 1),
                                               vgetq_lane_f32(worldPosition, 2));
    } else {
        f32 mxx = mx.x;
        f32 mxy = mx.y;
        f32 myy = my.y;
        f32 mzy = mz.y;
        f32 mxz = mx.z;
        f32 myx = my.x;
        f32 mzx = mz.x;
        f32 myz = my.z;
        f32 mzz = mz.z;
        f32 mxw = mx.w;
        f32 myw = my.w;
        f32 mzw = mz.w;
        mtx.val[0] = nn::util::neon::VectorSet(mxx, myx, mzx);
        mtx.val[1] = nn::util::neon::VectorSet(mxy, myy, mzy);
        mtx.val[2] = nn::util::neon::VectorSet(mxz, myz, mzz);
        mtx.val[3] = nn::util::neon::VectorSet(mxw, myw, mzw);
    }
    const nn::util::Float4& ptclPos = ParticleRow(vfxEmitter->m_pParticlePos, offset);
    float32x4_t pos = vcombine_f32(vld1_f32(&ptclPos.x),
                                   vcreate_f32(*reinterpret_cast<const u32*>(&ptclPos.z)));
    nn::util::Vector3fType worldPos;
    worldPos._v = nn::util::neon::VectorTransform(pos, mtx);
    return worldPos;
}

}  // namespace

/** Makes a point light in the emitter's scene and adds it to the emitter's lights; ids count from 1. */
// FAKE: noinline: file-local single-caller helper that the original keeps out of line.
__attribute__((noinline)) EmitterLight CreatePointLight(Emitter* emitter) {
    EmitterLight light;
    light.m_PointLight = emitter->m_Scene->m_LightGroup != nullptr ? emitter->m_Scene->m_LightGroup->createPointLight() : gfx::PointLight();
    light.m_Id = ++emitter->m_LightCount;
    emitter->m_Lights.emplace_back(light);
    return light;
}

/** Makes a spot light in the emitter's scene and adds it to the emitter's lights; ids count from 1. */
// FAKE: noinline: file-local single-caller helper that the original keeps out of line.
__attribute__((noinline)) EmitterLight CreateSpotLight(Emitter* emitter) {
    EmitterLight light;
    light.m_SpotLight = emitter->m_Scene->m_LightGroup != nullptr ? emitter->m_Scene->m_LightGroup->createSpotLight() : gfx::SpotLight();
    light.m_Id = ++emitter->m_LightCount;
    emitter->m_Lights.emplace_back(light);
    return light;
}

/**
 * The kind of custom action parameters that make a light (the point and the spot callbacks both ask for it).
 */
static const s32 LIGHT_PARAM_TYPE = 100;

/**
 * Makes a point light for `emitter` from `param` and names it `*name` + "." + its id (`name` is changed too);
 * an empty light unless the parameters are a light's and the emitter has a scene. The light has the
 * parameters' radii, colour and intensity, and does not take the probes' light scale or the back surface.
 */
static EmitterLight AddPointLight(Emitter* emitter, const EmitterLightParam* param, std::string name) {
    if (param->m_Type != LIGHT_PARAM_TYPE) {
        return EmitterLight();
    }
    if (emitter->m_Scene == nullptr) {
        return EmitterLight();
    }
    EmitterLight light = CreatePointLight(emitter);
    name.append("." + std::to_string(static_cast<s32>(light.m_Id)));
    light.m_PointLight.setName(name.c_str());
    light.m_PointLight.setInnerRadius(param->m_InnerRadius);
    light.m_PointLight.setOuterRadius(param->m_OuterRadius);
    light.m_PointLight.setColor(LoadVector3(param->m_Color));
    light.m_PointLight.setIntensity(param->m_Intensity);
    light.m_PointLight.setCastShadow((param->m_Flags & EmitterLightParam::FLAG_CAST_SHADOW) != 0);
    light.m_PointLight.setScalesWithProbes(false);
    light.m_PointLight.setApplyBackSurface(false);
    return light;
}

/** The same for a spot light: the parameters' cone angles, and no shadow flag. */
static EmitterLight AddSpotLight(Emitter* emitter, const EmitterLightParam* param, std::string name) {
    if (param->m_Type != LIGHT_PARAM_TYPE) {
        return EmitterLight();
    }
    if (emitter->m_Scene == nullptr) {
        return EmitterLight();
    }
    const f32* cone = &param->m_InnerCone;
    EmitterLight light = CreateSpotLight(emitter);
    name.append("." + std::to_string(static_cast<s32>(light.m_Id)));
    light.m_SpotLight.setName(name.c_str());
    light.m_SpotLight.setConeAngles(cone[0], cone[1]);
    f32 inner = param->m_InnerRadius;
    f32 outer = param->m_OuterRadius;
    light.m_SpotLight.setRadius(outer, inner);
    light.m_SpotLight.setColor(LoadVector3(param->m_Color));
    light.m_SpotLight.setIntensity(param->m_Intensity);
    light.m_SpotLight.setScalesWithProbes(false);
    light.m_SpotLight.setApplyBackSurface(false);
    return light;
}

/**
 * Points the spot light along the direction the emitter's matrix `matrix` (four rows) and the euler angles
 * (`x`, `y`, `z`) in degrees give: sets the light's azimuth and altitude and the direction from them.
 */
inline float32x4x4_t SpotRotateXyz(float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-FloatPi), x), x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t s = vdupq_n_f32(-SinCoefficients[0]);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[1]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[2]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[3]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[4]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(1.0f), s, x2);
    s = vmulq_f32(x, s);
    float32x4_t c = vdupq_n_f32(-CosCoefficients[0]);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[1]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[2]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[3]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[4]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(1.0f), c, x2);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    f32 sx = vgetq_lane_f32(s, 0);
    f32 sy = vgetq_lane_f32(s, 1);
    f32 cx = vgetq_lane_f32(c, 0);
    f32 cy = vgetq_lane_f32(c, 1);
    float32x2_t cosYY = {cy, cy};
    float32x2_t cosZw = vget_high_f32(c);
    float32x2_t sinZw = vget_high_f32(s);
    float32x2_t czsz = vzip1_f32(cosZw, sinZw);
    float32x2_t sinY0 = {sy, 0.0f};
    float32x2_t cosY0 = {cy, 0.0f};
    float32x2_t qHigh = vmul_f32(cosY0, float32x2_t{1.0f, 0.0f});
    float32x2_t sinYY = {sy, sy};
    float32x4_t q = vcombine_f32(vmul_f32(sinYY, czsz), qHigh);
    float32x2_t szcz2 = vzip1_f32(sinZw, cosZw);
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x4x4_t m;
    m.val[0] = vcombine_f32(vmul_f32(czsz, cosYY), vmul_f32(sinY0, float32x2_t{-1.0f, 0.0f}));
    m.val[1] = vaddq_f32(vmulq_f32(vmulq_n_f32(szcz, cx), float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f}), vmulq_n_f32(q, sx));
    m.val[2] = vaddq_f32(vmulq_f32(vmulq_n_f32(szcz, sx), float32x4_t{1.0f, -1.0f, 0.0f, 0.0f}), vmulq_n_f32(q, cx));
    m.val[3] = vdupq_n_f32(0.0f);
    return m;
}

/** Points `light` along the z axis of `matrix` turned by the angles x, y and z (in degrees). */
// FAKE: noinline keeps ThinLTO from inlining into both callers as the original has it out-of-line.
__attribute__((noinline)) static void SetSpotLightTarget(gfx::SpotLight* light, const float32x4_t* matrix, f32 x, f32 y, f32 z) {
    float32x4_t angles = nn::util::neon::VectorSetLanes(
        nn::util::FloatPi * x / 180.0f,
        nn::util::FloatPi * y / 180.0f,
        nn::util::FloatPi * z / 180.0f);
    float32x4x4_t rot = SpotRotateXyz(angles);
    float32x4x4_t world = *reinterpret_cast<const float32x4x4_t*>(matrix);
    float32x4x4_t combined = nn::util::neon::MatrixMultiply4x3(rot, world);
    float32x4_t direction = nn::util::neon::VectorTransformNormal(
        nn::util::neon::VectorSetLanes(0.0f, 0.0f, 1.0f), combined);
    f32 altitude = nn::util::RadianToDegree(
        atan2f(direction[1], sqrtf(direction[0] * direction[0] + direction[2] * direction[2])));
    f32 azimuth = nn::util::RadianToDegree(atan2f(direction[0], -direction[2]));
    if (azimuth < 0.0f) {
        azimuth += 360.0f;
    }
    light->LightBase::setDirection(azimuth, altitude);
}

/**
 * Makes the light of a new particle of `vfxEmitter` (a point light, or with `point` false a spot light) under
 * the emitter's name; its id, or 0.
 */
static u64 CreateParticleLight(nn::vfx::Emitter* vfxEmitter, bool point) {
    Emitter* emitter = GetEmitter(vfxEmitter);
    if (emitter == nullptr) {
        return 0;
    }
    const EmitterLightParam* param = GetLightParam(vfxEmitter);
    if (param == nullptr) {
        return 0;
    }
    std::string name("ptcl.");
    if (emitter->m_Effect != nullptr) {
        name.append(emitter->m_Effect->m_Name[0] != '\0' ? emitter->m_Effect->m_Name : "<noname>");
    }
    if (point) {
        EmitterLight light = AddPointLight(emitter, param, name);
        return light.m_PointLight.isValid() ? light.m_Id : 0;
    } else {
        EmitterLight light = AddSpotLight(emitter, param, name);
        return light.m_SpotLight.isValid() ? light.m_Id : 0;
    }
}

/**
 * The light the callbacks keep for an effect's emitter is named "emt." and the effect's name (or "<noname>");
 * AddPointLight and AddSpotLight add its id.
 */
static std::string MakeEmitterLightName(const Emitter* emitter) {
    std::string name("emt.");
    if (emitter->m_Effect != nullptr) {
        name.append(emitter->m_Effect->m_Name[0] != '\0' ? emitter->m_Effect->m_Name : "<noname>");
    }
    return name;
}

/**
 * The brightness an effect light follows from the vfx emitter: its two scale values (its fade and the like),
 * each used only when the emitter's data asks for it.
 */
// FAKE: `inline` rather than `static` (no argument promotion), and the scales read in this order, so that the
// reads and the multiply come in the original's order.
inline f32 EmitterBrightness(nn::vfx::Emitter* vfxEmitter) {
    const nn::vfx::detail::ResEmitter* data = vfxEmitter->m_pEmitterRes->m_pResEmitter;
    f32 scaleB = vfxEmitter->m_ScaleB;
    f32 brightness = data->m_UsesScaleB ? scaleB : 1.0f;
    bool usesA = data->m_UsesScaleA;
    f32 scaleA = vfxEmitter->m_ScaleA;
    return usesA ? brightness * scaleA : brightness;
}

/** Whether an effect light is shown: not while the effects are hidden, and while its emitter is not done. */
static bool IsEmitterLightShown(const Emitter* emitter) {
    return !g_Manager->m_IsHidden && emitter->m_IsFinished;
}

/**
 * Every frame, keeps the point light of an effect's emitter (made the first time, id 1) at the emitter: its
 * position is the emitter's, its radii follow the emitter's x scale (flag bit 0), its brightness the
 * emitter's fade values (bit 2), and it is shown with the emitter.
 */
void OnEmitterPostCalcPointLight(nn::vfx::EmitterPostCalcArg& arg) {
    Emitter* emitter = GetEmitter(arg.pEmitter);
    if (emitter == nullptr) {
        return;
    }
    const EmitterLightParam* param = GetLightParam(arg.pEmitter);
    if (param == nullptr) {
        return;
    }
    EmitterLight light = FindLight(emitter, 1);
    if (!light.m_PointLight.isValid()) {
        std::string name = MakeEmitterLightName(emitter);
        light = AddPointLight(emitter, param, name);
        if (!light.m_PointLight.isValid()) {
            return;
        }
        // FAKE: a self-copy of the handle, which the original has here.
        light.m_PointLight = light.m_PointLight;
    }
    nn::util::Vector3fType position;
    position._v = arg.pEmitter->m_WorldPosition;
    if (param->m_Flags & EmitterLightParam::FLAG_SCALE_RADII) {
        f32 scale = nn::util::neon::VectorLength(arg.pEmitter->m_WorldAxes[0]);
        light.m_PointLight.setInnerRadius(std::max(param->m_InnerRadius * scale, 1.0f));
        light.m_PointLight.setOuterRadius(std::max(scale * param->m_OuterRadius, 1.0f));
    }
    if (param->m_Flags & EmitterLightParam::FLAG_FOLLOW_BRIGHTNESS) {
        light.m_PointLight.setAnimIntensity(EmitterBrightness(arg.pEmitter));
    }
    light.m_PointLight.setVisible(IsEmitterLightShown(emitter));
    light.m_PointLight.setPosition(position);
}

/**
 * The same for the spot light, found by the vfx emitter's name (made the first time and named so); its cone
 * angles follow the emitter's x scale and its radii its z scale, and it is pointed by SetSpotLightTarget.
 */
void OnEmitterPostCalcSpotLight(nn::vfx::EmitterPostCalcArg& arg) {
    Emitter* emitter = GetEmitter(arg.pEmitter);
    if (emitter == nullptr) {
        return;
    }
    const EmitterLightParam* param = GetLightParam(arg.pEmitter);
    if (param == nullptr) {
        return;
    }
    EmitterLight light = emitter->findSpotLight(std::string(arg.pEmitter->m_pEmitterResource->name));
    if (!light.m_SpotLight.isValid()) {
        std::string name = MakeEmitterLightName(emitter);
        light = AddSpotLight(emitter, param, name);
        // FAKE: a self-copy of the handle, which the original has here.
        light.m_SpotLight = light.m_SpotLight;
        if (!light.m_SpotLight.isValid()) {
            return;
        }
        // Named after the vfx emitter, which is how the next frame finds it.
        u64 id = light.m_Id;
        std::string foundName(arg.pEmitter->m_pEmitterResource->name);
        std::vector<EmitterLight>::iterator it =
            std::find_if(emitter->m_Lights.begin(), emitter->m_Lights.end(),
                         [id](const EmitterLight& entry) { return entry.m_Id == id; });
        if (it != emitter->m_Lights.end()) {
            it->m_Name = foundName;
        }
    }
    // FAKE: the axes and the position copied as one block (the original copies them with x-register pairs).
    float32x4_t axes[4];
    memcpy(axes, arg.pEmitter->m_WorldAxes, sizeof(axes));
    nn::util::Vector3fType position;
    position._v = axes[3];
    if (param->m_Flags & EmitterLightParam::FLAG_SCALE_RADII) {
        // FAKE: the radius scale worked out before the cone angles (the original's scalar multiplies).
        float32x4_t zAxis = axes[2];
        f32 radiusScale = nn::util::neon::VectorLength(zAxis);
        f32 coneScale = nn::util::neon::VectorLength(axes[0]);
        light.m_SpotLight.setConeAngles(std::max(param->m_InnerCone * coneScale, 1.0f),
                                        std::max(param->m_OuterCone * coneScale, 1.0f));
        f32 inner = std::max(radiusScale * param->m_InnerRadius, 1.0f);
        f32 outer = std::max(radiusScale * param->m_OuterRadius, 1.0f);
        light.m_SpotLight.setRadius(outer, inner);
    }
    if (param->m_Flags & EmitterLightParam::FLAG_FOLLOW_BRIGHTNESS) {
        light.m_SpotLight.setAnimIntensity(EmitterBrightness(arg.pEmitter));
    }
    light.m_SpotLight.setVisible(IsEmitterLightShown(emitter));
    light.m_SpotLight.setPosition(position);
    SetSpotLightTarget(&light.m_SpotLight, axes, param->m_TargetRotation.x, param->m_TargetRotation.y,
                       param->m_TargetRotation.z);
}

/** Emission callback of emitters without lights: nothing to add. */
bool OnParticleEmitNone(nn::vfx::ParticleEmitArg& arg) {
    return false;
}

/** Emission callback: gives the new particle a point light. */
bool OnParticleEmitPointLight(nn::vfx::ParticleEmitArg& arg) {
    arg.pUserData = reinterpret_cast<void*>(CreateParticleLight(arg.pEmitter, true));
    return true;
}

/** Emission callback: gives the new particle a spot light. */
bool OnParticleEmitSpotLight(nn::vfx::ParticleEmitArg& arg) {
    arg.pUserData = reinterpret_cast<void*>(CreateParticleLight(arg.pEmitter, false));
    return true;
}

/** Removal callback: destroys the particle's light. */
bool OnParticleRemoveLight(nn::vfx::ParticleRemoveArg& arg) {
    Emitter* emitter = GetEmitter(arg.pEmitter);
    if (emitter != nullptr) {
        emitter->destroyLight(reinterpret_cast<u64>(arg.pUserData));
    }
    return true;
}

/**
 * Keeps a particle's point light at the particle: its position, scale and colour, through the vfx library's
 * own calculation.
 */
void OnParticleCalcPointLight(nn::vfx::ParticleCalcArg& arg) {
    Emitter* emitter = GetEmitter(arg.pEmitter);
    if (emitter == nullptr) {
        return;
    }
    const EmitterLightParam* param = GetLightParam(arg.pEmitter);
    if (param == nullptr) {
        return;
    }
    float32x4_t random;
    float32x4_t vec;
    u64 id = reinterpret_cast<u64>(arg.pUserData);
    EmitterLight light = FindLight(emitter, id);
    if (!light.m_PointLight.isValid()) {
        return;
    }
    light.m_PointLight.setPosition(CalcParticleWorldPosition(arg.pEmitter, arg.particleIndex));
    if (param->m_Flags & EmitterLightParam::FLAG_SCALE_RADII) {
        float32x4_t scaleVec;
        random = arg.pEmitter->m_pParticleRandom[arg.particleIndex];
        vec = arg.pEmitter->m_pParticleScale[arg.particleIndex];
        nn::vfx::CalcParticleScale(arg.pEmitter->m_pCalcWork, &scaleVec, arg.pEmitter->m_pEmitterRes,
                                   &vec, &random, arg.life, arg.frame);
        scaleVec = vmulq_f32(scaleVec, arg.pEmitter->m_pEmitterSet->m_Scale);
        f32 scaleX = scaleVec[0];
        light.m_PointLight.setInnerRadius(std::max(param->m_InnerRadius * scaleX, 1.0f));
        light.m_PointLight.setOuterRadius(std::max(scaleX * param->m_OuterRadius, 1.0f));
    }
    float32x4_t colorVec;
    random = arg.pEmitter->m_pParticleRandom[arg.particleIndex];
    // FAKE: m_Color.z by its offset in the emitter, so its load does not go through m_Color's address.
    u32 colorZ = *reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(arg.pEmitter) + 0x62c);
    vec = vcombine_f32(vld1_f32(&arg.pEmitter->m_Color.x), vcreate_f32(colorZ));
    nn::vfx::CalcParticleColor(arg.pEmitter->m_pCalcWork, &colorVec, arg.pEmitter->m_pEmitterRes,
                               &random, arg.pEmitter->m_ColorWork, &vec,
                               arg.pEmitter->m_Alpha, arg.life, arg.frame);
    if (param->m_Flags & EmitterLightParam::FLAG_PARTICLE_COLOR) {
        nn::util::Vector3fType color;
        color._v = nn::util::neon::VectorSetLanes(param->m_Color.x * colorVec[0],
                                                  param->m_Color.y * colorVec[1],
                                                  param->m_Color.z * colorVec[2]);
        light.m_PointLight.setColor(color);
    }
    if (param->m_Flags & EmitterLightParam::FLAG_FOLLOW_BRIGHTNESS) {
        light.m_PointLight.setAnimIntensity(colorVec[3]);
    }
    light.m_PointLight.setVisible(IsEmitterLightShown(emitter));
}

/** The SDK's MatrixSetRotateXyz as wld/chr/footprints.cpp has it. */
inline float32x4x4_t ParticleRotateXyz(float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-FloatPi), x), x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t s = vdupq_n_f32(-SinCoefficients[0]);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[1]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[2]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[3]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[4]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(1.0f), s, x2);
    s = vmulq_f32(x, s);
    float32x4_t c = vdupq_n_f32(-CosCoefficients[0]);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[1]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[2]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[3]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[4]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(1.0f), c, x2);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    float32x4x4_t m;
    float32x2_t cy = vdup_n_f32(vgetq_lane_f32(c, 1));
    float32x2_t cy_cy = vset_lane_f32(vgetq_lane_f32(c, 1), cy, 1);
    float32x2_t c_hi = vget_high_f32(c);
    float32x2_t czsz = vget_low_f32(vzip2q_f32(c, s));
    float32x2_t s_hi = vget_high_f32(s);
    float32x2_t row0_lo = vmul_f32(czsz, cy_cy);
    float32x2_t sy = vdup_n_f32(vgetq_lane_f32(s, 1));
    float32x2_t sy_0 = vset_lane_f32(0.0f, sy, 1);
    float32x2_t row0_hi = vmul_f32(sy_0, float32x2_t{-1.0f, 0.0f});
    m.val[0] = vcombine_f32(row0_lo, row0_hi);
    float32x2_t sy_sy = vset_lane_f32(vgetq_lane_f32(s, 1), sy, 1);
    float32x2_t q_lo = vmul_f32(sy_sy, czsz);
    float32x2_t cy_0 = vset_lane_f32(0.0f, cy, 1);
    float32x2_t q_hi = vmul_f32(cy_0, float32x2_t{1.0f, 0.0f});
    float32x4_t q = vcombine_f32(q_lo, q_hi);
    float32x2_t szcz2 = vzip1_f32(s_hi, c_hi);
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x4_t q_sx = vmulq_laneq_f32(q, s, 0);
    float32x4_t szcz_cx = vmulq_laneq_f32(szcz, c, 0);
    float32x4_t szcz_cx_n = vmulq_f32(szcz_cx, float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f});
    m.val[1] = vaddq_f32(szcz_cx_n, q_sx);
    float32x4_t szcz_sx = vmulq_laneq_f32(szcz, s, 0);
    float32x4_t szcz_sx_n = vmulq_f32(szcz_sx, float32x4_t{1.0f, -1.0f, 0.0f, 0.0f});
    float32x4_t q_cx = vmulq_laneq_f32(q, c, 0);
    m.val[2] = vaddq_f32(szcz_sx_n, q_cx);
    m.val[3] = vdupq_n_f32(0.0f);
    return m;
}

/** The same for a spot light, pointed by SetSpotLightTarget. */
void OnParticleCalcSpotLight(nn::vfx::ParticleCalcArg& arg) {
    Emitter* emitter = GetEmitter(arg.pEmitter);
    if (emitter == nullptr) {
        return;
    }
    const EmitterLightParam* param = GetLightParam(arg.pEmitter);
    if (param == nullptr) {
        return;
    }
    float32x4_t vec;  // the argument of each of the three calls
    u64 id = reinterpret_cast<u64>(arg.pUserData);
    EmitterLight light = FindLight(emitter, id);
    if (!light.m_SpotLight.isValid()) {
        return;
    }
    light.m_SpotLight.setPosition(CalcParticleWorldPosition(arg.pEmitter, arg.particleIndex));
    float32x4_t rotAngles;
    {
        float32x4_t rotate = arg.pEmitter->m_pParticleRotate[arg.particleIndex];
        vec = arg.pEmitter->m_pParticleRandom[arg.particleIndex];
        nn::vfx::CalcParticleRotate(arg.pEmitter->m_pCalcWork, &rotAngles, arg.pEmitter->m_pEmitterRes,
                                    &rotate, &vec, arg.frame);
    }
    {
        float32x4x4_t axes = ParticleRotateXyz(rotAngles);
        // FAKE: a barrier keeps the three angles' loads after the stores of the axes, as in the original.
        FAKE_CLOBBER();
        SetSpotLightTarget(&light.m_SpotLight, axes.val, param->m_TargetRotation.x,
                           param->m_TargetRotation.y, param->m_TargetRotation.z);
    }
    if (param->m_Flags & EmitterLightParam::FLAG_SCALE_RADII) {
        float32x4_t random = arg.pEmitter->m_pParticleRandom[arg.particleIndex];
        float32x4_t scaleVec;
        vec = arg.pEmitter->m_pParticleScale[arg.particleIndex];
        nn::vfx::CalcParticleScale(arg.pEmitter->m_pCalcWork, &scaleVec, arg.pEmitter->m_pEmitterRes,
                                   &vec, &random, arg.life, arg.frame);
        float32x4_t scale = vmulq_f32(scaleVec, arg.pEmitter->m_pEmitterSet->m_Scale);
        scaleVec = scale;
        f32 scaleZ = scale[2];
        light.m_SpotLight.setConeAngles(std::max(param->m_InnerCone * scale[0], 1.0f),
                                        std::max(param->m_OuterCone * scale[0], 1.0f));
        f32 inner = std::max(scaleZ * param->m_InnerRadius, 1.0f);
        light.m_SpotLight.setRadius(std::max(scaleZ * param->m_OuterRadius, 1.0f), inner);
    }
    float32x4_t random = arg.pEmitter->m_pParticleRandom[arg.particleIndex];
    float32x4_t colorVec;
    // FAKE: m_Color.z by its offset in the emitter, so its load does not go through m_Color's address.
    u32 colorZ = *reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(arg.pEmitter) + 0x62c);
    vec = vcombine_f32(vld1_f32(&arg.pEmitter->m_Color.x), vcreate_f32(colorZ));
    nn::vfx::CalcParticleColor(arg.pEmitter->m_pCalcWork, &colorVec, arg.pEmitter->m_pEmitterRes,
                               &random, arg.pEmitter->m_ColorWork, &vec,
                               arg.pEmitter->m_Alpha, arg.life, arg.frame);
    if (param->m_Flags & EmitterLightParam::FLAG_PARTICLE_COLOR) {
        nn::util::Vector3fType color;
        color._v = nn::util::neon::VectorSetLanes(param->m_Color.x * colorVec[0],
                                                  param->m_Color.y * colorVec[1],
                                                  param->m_Color.z * colorVec[2]);
        light.m_SpotLight.setColor(color);
    }
    if (param->m_Flags & EmitterLightParam::FLAG_FOLLOW_BRIGHTNESS) {
        light.m_SpotLight.setAnimIntensity(colorVec[3]);
    }
    light.m_SpotLight.setVisible(IsEmitterLightShown(emitter));
}

/** The draw paths of the game's shaders: an emitter with custom shader parameters binds them. */
static bool OnDrawPathRenderStateSet(nn::vfx::RenderStateSetArg& arg) {
    bool hasShader = arg.pEmitter->m_pEmitterRes->m_pCustomShaderParam != nullptr;
    if (hasShader) {
        BindCustomShader(arg);
    }
    return hasShader;
}

/** (x, y, z, 0) from a Float3: x and y as one 8-byte load, z in the upper half. */
inline float32x4_t LoadFloat3(const nn::util::Float3& value) {
    u32 z;
    std::memcpy(&z, &value.z, sizeof(z));
    return vcombine_f32(vld1_f32(&value.x), vcreate_f32(static_cast<u64>(z)));
}

/**
 * The draw of a custom shader 8 emitter: moves its particles by the emitter's work buffer (EmitterWork),
 * which it hands to the shader as custom uniform block 1.
 */
static bool OnCustomShaderRenderStateSet(nn::vfx::RenderStateSetArg& arg) {
    if (arg.pEmitter->m_pEmitterRes->m_pCustomShaderParam == nullptr) {
        return false;
    }
    if (arg.pEmitter->m_pUserData == nullptr) {
        return false;
    }
    nn::gfx::GpuAddress address;
    void* buffer = arg.pDrawParameterArg->pTemporaryBuffer->Map(&address, sizeof(EmitterWork));
    if (buffer != nullptr) {
        EmitterWork* work = static_cast<EmitterWork*>(arg.pEmitter->m_pUserData);
        const f32* param = static_cast<const f32*>(arg.pEmitter->m_pEmitterRes->m_pCustomShaderParam);
        wld::GfxObj* gfx = g_Wld->m_GfxObj;
        gfx::Camera* cam = gfx->m_SceneIndex ? gfx->m_Scenes[1].m_Camera3d : gfx->m_Scenes[0].m_Camera3d;
        math::Vec3 camPos = cam->m_View->m_Eye;
        math::Vec3 prevPos(LoadFloat3(work->m_PrevCamPos));
        // The distance the camera moved, negative when it moved towards -x.
        f32 length = (camPos - prevPos).Length();
        f32 dist = camPos.get_x() - prevPos.get_x() >= 0.0f ? length : -length;

        for (s32 i = 0; i < 6; i++) {
            work->m_Offset[i] += param[i] * dist;
        }
        f32 scale = param[6];
        for (s32 i = 0; i < 6; i++) {
            work->m_Wrap[i] += scale * (work->m_Offset[i] - work->m_Wrap[i]);
        }
        for (s32 i = 0; i < 6; i++) {
            f32 wrap = work->m_Wrap[i];
            f32 offset = work->m_Offset[i];
            work->m_Wrap[i] = wrap - std::floor(wrap);
            work->m_Offset[i] = offset - std::floor(offset);
            if (wrap >= offset) {
                if (work->m_Wrap[i] < work->m_Offset[i]) {
                    work->m_Wrap[i] += 1.0f;
                }
            } else if (work->m_Wrap[i] >= work->m_Offset[i]) {
                work->m_Offset[i] += 1.0f;
            }
        }

        nn::util::VectorStore(&work->m_PrevCamPos, camPos);
        *static_cast<EmitterWork*>(buffer) = *work;
        arg.GetShader()->BindCustomUniformBlock(arg.pCommandBuffer, 1, &address, sizeof(EmitterWork));
    }
    BindCustomShader(arg);
    return true;
}

/**
 * What eft::Manager::initialize registers with the vfx system: first the shaders of the draw paths (custom
 * shaders 2 to 7) and the custom field (custom shader 8)...
 */
void SetUpDrawPathCallbacks(nn::vfx::System& system) {
    nn::vfx::CallbackSet callbacks;
    callbacks.m_RenderStateSetOrCustomField = reinterpret_cast<void*>(OnDrawPathRenderStateSet);
    system.SetCallback(nn::vfx::CallbackId_CustomShader2, callbacks);
    system.SetCallback(nn::vfx::CallbackId_CustomShader3, callbacks);
    system.SetCallback(nn::vfx::CallbackId_CustomShader4, callbacks);
    system.SetCallback(nn::vfx::CallbackId_CustomShader5, callbacks);
    system.SetCallback(nn::vfx::CallbackId_CustomShader6, callbacks);
    system.SetCallback(nn::vfx::CallbackId_CustomShader7, callbacks);
    callbacks.m_RenderStateSetOrCustomField = reinterpret_cast<void*>(OnCustomShaderRenderStateSet);
    system.SetCallback(nn::vfx::CallbackId_CustomShader8, callbacks);
}

/**
 * ...then a light for each emitter (custom actions 1 and 2) or particle (3 and 4; 3 and 4 follow the
 * particle).
 */
void SetUpLightCallbacks(nn::vfx::System& system) {
    nn::vfx::CallbackSet callbacks;
    callbacks.m_EmitterPostCalc = OnEmitterPostCalcPointLight;
    system.SetCallback(nn::vfx::CallbackId_CustomAction1, callbacks);
    callbacks.m_EmitterPostCalc = OnEmitterPostCalcSpotLight;
    system.SetCallback(nn::vfx::CallbackId_CustomAction2, callbacks);
    callbacks.m_EmitterPostCalc = nullptr;
    callbacks.m_ParticleEmit = OnParticleEmitNone;
    system.SetCallback(nn::vfx::CallbackId_CustomAction3, callbacks);
    callbacks.m_ParticleEmit = OnParticleEmitPointLight;
    callbacks.m_ParticleRemove = OnParticleRemoveLight;
    callbacks.m_ParticleCalc = OnParticleCalcPointLight;
    system.SetCallback(nn::vfx::CallbackId_CustomAction4, callbacks);
    callbacks.m_ParticleEmit = OnParticleEmitSpotLight;
    callbacks.m_ParticleRemove = OnParticleRemoveLight;
    callbacks.m_ParticleCalc = OnParticleCalcSpotLight;
    system.SetCallback(nn::vfx::CallbackId_CustomAction5, callbacks);
}

/** A copy of the spot light called `name`, or an empty entry. */
EmitterLight Emitter::findSpotLight(const std::string& name) const {
    for (const EmitterLight& light : m_Lights) {
        if (light.m_Name.compare(name) == 0) {
            return light;
        }
    }
    return EmitterLight();
}

/** Destroys the light with id `id` and drops it from m_Lights. */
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

/**
 * Whether the resource file has an animation called `name` of any kind: skeletal, material, shape, bone
 * visibility or scene.
 */
bool HasAnim(const nn::g3d::ResFile* res, const char* name) {
    return (res->GetSkeletalAnimDic() != nullptr && res->GetSkeletalAnimDic()->FindIndex(name) >= 0) ||
           (res->GetMaterialAnimDic() != nullptr && res->GetMaterialAnimDic()->FindIndex(name) >= 0) ||
           (res->GetShapeAnimDic() != nullptr && res->GetShapeAnimDic()->FindIndex(name) >= 0) ||
           (res->GetBoneVisibilityAnimDic() != nullptr && res->GetBoneVisibilityAnimDic()->FindIndex(name) >= 0) ||
           (res->GetSceneAnimDic() != nullptr && res->GetSceneAnimDic()->FindIndex(name) >= 0);
}

/**
 * What the model is built from: the usual arguments, then the effect's data and the emitter that shows it.
 */
struct EffectModelCreateArg : gfx::models::DefaultObj::CreateArg {
    EffectModelCreateArg() {
        m_Name = nullptr;
        m_File = nullptr;
        m_Option = nullptr;
        m_Flags = 0;
        m_MemoryPoolSet = nullptr;
        m_Data = nullptr;
        m_Emitter = nullptr;
    }

    const EffectData* m_Data;  // 0x28
    ModelEmitter* m_Emitter;   // 0x30
};

}  // namespace

/** A random frame of [0, last] (ModelEmitter's random start frame). */
static s32 RandomFrame(s32 last) {
    std::uniform_int_distribution<s32> dist(0, last);
    return dist(math::g_RandomEngine);
}

/**
 * Creates the model effect `data->m_ModelName` of the resource file `file` as an EffectModelObj in `scene`
 * (the effect's category draws it with the rest of the scene), then plays the effect data's animations, one
 * per channel of the model's animation set, in the order listed. The first animation found clears the
 * channels. With m_RandomStartFrame each starts at the same random whole frame, picked once from the length
 * of the first one played. The transform orders (scale, rotation, translation under the names "スケール（１）",
 * "回転（１）", "座標（１）") are the base Srt's, made in its constructor; the emitter's own clock drives the model's
 * animations. HasAnim reads the resource file again for each animation and looks in five dictionaries (scene
 * included).
 */
// FAKE: noinline: the original calls it out of line; clang would inline it.
// (smaller than the original, or another shape).
__attribute__((noinline)) ModelEmitter::ModelEmitter(u32 category, gfx::SceneObj* scene, const char* name, fs::File* file,
                           const EffectData* data)
    : Emitter(category, scene, name, data), m_IsKilled(false) {
    EffectModelCreateArg arg;
    arg.m_File = file;
    nn::g3d::ResFile* res = nn::g3d::ResFile::ResCast(file->getData());
    arg.m_Flags = res->GetModelDic() != nullptr ? res->GetModelDic()->FindIndex(data->m_ModelName) : -1;
    arg.m_Data = data;
    arg.m_Emitter = this;
    gfx::models::EffectModelObj* model = new (mem::g_Manager->Alloc(sizeof(gfx::models::EffectModelObj), 0x10, 0))
        gfx::models::EffectModelObj(*scene->m_Manager, scene, arg);
    model->m_Emitter = arg.m_Emitter;
    scene->addModel(model);
    m_Model = model;
    model->prepare();
    // The animations run on this emitter's clock.
    gfx::ModelAnimSet* animSet = m_Model->m_AnimSet.get();
    animSet->m_Timer = reinterpret_cast<const sys::time::Timer*>(&m_Timer);

    bool playedFirst = false;
    s32 startFrame = -1;
    u32 count = data->m_AnimCount;
    for (u32 i = 0; i < count; i++) {
        const char* animName = data->m_AnimNames[i];
        if (animName == nullptr || !HasAnim(nn::g3d::ResFile::ResCast(file->getData()), animName)) {
            continue;
        }
        gfx::ModelAnimSet* set = m_Model->m_AnimSet.get();
        if (!playedFirst) {
            // Empties every channel of the animation set before the first one is played.
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
            for (s32 channel = 0; channel < 16; channel++) {
                if (set->m_Anims[channel] != nullptr) {
                    set->m_Anims[channel]->unbind();
                    set->m_Anims[channel].reset();
                }
                set = m_Model->m_AnimSet.get();
            }
        }
        set->play(animName, i, 0);
        playedFirst = true;
        if (data->m_RandomStartFrame) {
            if (startFrame < 0) {
                gfx::ModelAnim* first = m_Model->m_AnimSet->getAnime(i);
                f32 end = 0.0f;
                if (first != nullptr && first->m_FrameCtrl != nullptr) {
                    end = first->m_FrameCtrl->m_EndFrame;
                }
                startFrame = RandomFrame(static_cast<s32>(end) - 1);
            }
            gfx::ModelAnim* anim = m_Model->m_AnimSet->getAnime(i);
            if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
                anim->setFrame(static_cast<f32>(startFrame));
            }
        }
    }
}

}  // namespace eft
