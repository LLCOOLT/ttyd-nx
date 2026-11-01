#include "eft/emitter.h"

#include "nn/g3d/g3d_AnimObj.h"

namespace eft {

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

void NormalEmitter::pause() {
    if (m_Handle.IsValid()) {
        nn::vfx::EmitterSet* set = m_Handle.GetEmitterSet();
        if (set->m_EmitterCount >= 1 && set->m_IsReady) {
            m_CalcSpeed = 0.0f;
        }
    }
}

void NormalEmitter::resume() {
    if (m_Handle.IsValid()) {
        nn::vfx::EmitterSet* set = m_Handle.GetEmitterSet();
        if (set->m_EmitterCount >= 1 && set->m_IsReady) {
            m_CalcSpeed = 1.0f;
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
