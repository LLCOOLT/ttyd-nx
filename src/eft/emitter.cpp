#include "eft/emitter.h"

#include "eft/manager.h"
#include "gfx/cam/viewproj.h"
#include "gfx/manager.h"
#include "math/vector.h"

#include "nn/g3d/g3d_AnimObj.h"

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

}  // namespace eft
