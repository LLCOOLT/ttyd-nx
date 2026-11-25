#include "eft/sound_signal.h"

#include <string.h>

#include "eft/effect.h"
#include "eft/emitter.h"
#include "snd/name.h"
#include "snd/proxy.h"

namespace eft {

s32 SoundSignalEffectEmitter::getChildParticleCount() {
    if (m_Emitter != nullptr && m_Emitter->m_pChildHead != nullptr) {
        return m_Emitter->m_pChildHead->GetParticleCount();
    }
    return 0;
}

s32 SoundSignalEffectEmitter::getParticleCount() {
    if (m_Emitter != nullptr) {
        return m_Emitter->GetParticleCount();
    }
    return 0;
}

snd::fnd::Vec3 SoundSignalEffectEmitter::getChildPosition() {
    if (m_Emitter != nullptr && m_Emitter->m_pChildHead != nullptr) {
        float32x4_t pos = m_Emitter->m_pChildHead->m_pEmitterSet->m_Position;
        m_Position.x = pos[0];
        m_Position.y = pos[1];
        m_Position.z = pos[2];
    }
    return m_Position;
}

snd::fnd::Vec3 SoundSignalEffectEmitter::getPosition() {
    if (m_Emitter != nullptr) {
        float32x4_t pos = m_Emitter->m_WorldPosition;
        m_Position.x = pos[0];
        m_Position.y = pos[1];
        m_Position.z = pos[2];
    }
    return m_Position;
}

SoundSignalTarget::~SoundSignalTarget() {
    snd::SoundSignal::Destroy(GetSoundSignal(m_Signal));
}

bool SoundSignalTarget::isAlive() { return m_Effect->m_Id != 0; }

bool SoundSignalTarget::isEnd() {
    Effect* effect = m_Effect;
    if (!effect->m_IsVisible && !effect->m_IsGroupVisible) {
        return false;
    }
    for (u32 i = 0; i < effect->m_EmitterCount; i++) {
        Emitter* emitter = effect->m_Emitters[i];
        if (emitter != nullptr && !emitter->m_IsFinished) {
            return false;
        }
    }
    return true;
}

snd::fnd::Vec3 SoundSignalTarget::getPosition() {
    if (m_IsActive) {
        Effect* effect = m_Effect;
        if (effect->m_EmitterCount >= 1) {
            Emitter* emitter = effect->m_Emitters[0];
            if (emitter != nullptr) {
                SrtBind* bind = emitter->m_Bind;
                if (bind != nullptr && bind->m_IsBound) {
                    if (bind->m_BoneIndex >= 0) {
                        m_Position.x = bind->m_BoneMatrix._m.val[3][0];
                        m_Position.y = bind->m_BoneMatrix._m.val[3][1];
                        m_Position.z = bind->m_BoneMatrix._m.val[3][2];
                    } else {
                        float32x4_t pos = emitter->m_WorldMatrix._m.val[3];
                        m_Position.x = pos[0];
                        m_Position.y = pos[1];
                        m_Position.z = pos[2];
                    }
                } else {
                    float32x4_t pos = emitter->m_WorldMatrix._m.val[3];
                    m_Position.x = pos[0];
                    m_Position.y = pos[1];
                    m_Position.z = pos[2];
                    if (__builtin_isnan(pos[0]) || __builtin_isnan(pos[1]) || __builtin_isnan(pos[2])) {
                        m_Position.x = 0.0f;
                        m_Position.y = -10000.0f;
                        m_Position.z = 0.0f;
                    }
                }
            }
        }
    }
    return m_Position;
}

snd::fnd::Vec3 SoundSignalTarget::getBonePosition(const char* bone) { return getPosition(); }

snd::SoundSignalEffectEmitter* SoundSignalTarget::createEffectEmitter(const char* name) {
    nn::vfx::Emitter* found = nullptr;
    Effect* effect = m_Effect;
    if (effect->m_EmitterCount >= 1 && effect->m_Emitters[0] != nullptr) {
        EffectEmitter* emitter = dynamic_cast<EffectEmitter*>(effect->m_Emitters[0]);
        if (emitter != nullptr) {
            nn::vfx::EmitterSet* set = emitter->m_Handle.GetEmitterSet();
            u32 count = set->m_EmitterCount;
            for (u32 i = 0; i < count; i++) {
                nn::vfx::Emitter* vfxEmitter = set->GetAliveEmitter(i);
                if (strcmp(vfxEmitter->m_pEmitterResource->name, name) == 0) {
                    found = vfxEmitter;
                    break;
                }
            }
        }
    }
    return new (snd::Alloc(sizeof(SoundSignalEffectEmitter), snd::ALLOC_ALIGNMENT))
        SoundSignalEffectEmitter(found);
}

void SoundSignalTarget::destroyEffectEmitter(snd::SoundSignalEffectEmitter* emitter) {
    emitter->~SoundSignalEffectEmitter();
    snd::Free(emitter);
}

bool SoundSignalTarget::isEffect() { return true; }

f32 SoundSignalTarget::getAnimeFrame(s32 index) { return 0.0f; }

f32 SoundSignalTarget::getAnimeSpeed(s32 index) { return 0.0f; }

bool SoundSignalTarget::isVisible() { return false; }

const char* SoundSignalTarget::getName() { return ""; }

const char* SoundSignalTarget::getAnimeName() { return ""; }

void SoundSignalTarget::updateBones() {}

void SoundSignalTarget::update() {}

EffectTarget::~EffectTarget() {}

void EffectTarget::setPosition(f32 x, f32 y, f32 z) { setPosition(snd::fnd::Vec3(x, y, z)); }

EffectSignal::~EffectSignal() {}

}  // namespace eft
