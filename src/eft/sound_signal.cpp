#include "eft/sound_signal.h"

#include <string.h>

#include "eft/effect.h"
#include "eft/emitter.h"
#include "eft/manager.h"
#include "eft/srt.h"
#include "gfx/handle.h"
#include "gfx/models/default_obj.h"
#include "wld/base/model.h"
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

SoundSignalTarget::SoundSignalTarget(Effect* effect)
    : m_Effect(effect), m_Position(0.0f, -10000.0f, 0.0f), m_IsActive(false) {
    m_Signal = snd::g_Manager->CreateSoundSignal();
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

// 0x71003bb7d8
EffectTarget::~EffectTarget() {}

// 0x71003bb498
bool EffectTarget::isAlive() { return m_Handle.isValid(); }

// 0x71003bb4bc
void EffectTarget::fade() {
    if (m_Handle.isValid()) {
        m_Manager->fadeEffect(m_Handle.m_Effect);
    }
}

// 0x71003bb4e0
void EffectTarget::kill() {
    if (m_Handle.isValid()) {
        m_Manager->killEffect(m_Handle.m_Effect);
    }
}

// 0x71003bb504
void EffectTarget::setPosition(const snd::fnd::Vec3& pos) {
    Effect* effect = m_Handle.m_Effect;
    for (u32 i = 0; i < static_cast<u32>(effect->m_EmitterCount); i++) {
        Emitter* emitter = static_cast<s32>(i) < effect->m_EmitterCount ? effect->m_Emitters[i] : nullptr;
        if (emitter != nullptr) {
            gfx::SrtOrderVec3* translate = emitter->m_Translate;
            translate->setX(pos.x);
            translate->setY(pos.y);
            translate->setZ(pos.z);
        }
    }
}

void EffectTarget::setPosition(f32 x, f32 y, f32 z) { setPosition(snd::fnd::Vec3(x, y, z)); }

EffectSignal::~EffectSignal() {}

// 0x71003bb5c4
snd::EffectTarget* EffectSignal::create(snd::SoundSignal* signal, const char* label, f32 x, f32 y,
                                        f32 z) {
    EffectTarget* target = new (mem::g_Manager->Alloc(sizeof(EffectTarget), 0x10, 0)) EffectTarget(m_Manager);
    nn::util::Vector3fType pos = {{x, y, z}};
    target->m_Handle = m_Manager->entry(label, pos, nn::util::Vector3f::ConstantZero, 1.0f, false);
    return target;
}

// `model` is the wld::base::SoundSignalTarget of the model the signal follows.
// 0x71003bb684
snd::EffectTarget* EffectSignal::create(snd::SoundSignal* signal, const char* label, const char* bone,
                                        void* model) {
    EffectTarget* target = new (mem::g_Manager->Alloc(sizeof(EffectTarget), 0x10, 0)) EffectTarget(m_Manager);
    wld::base::SoundSignalTarget* owner = static_cast<wld::base::SoundSignalTarget*>(model);
    gfx::Handle<gfx::models::DefaultObj> obj(owner->m_Model->getCurrentObj());
    target->m_Handle = m_Manager->entry(label, obj, bone, nn::util::Vector3f::ConstantZero, 1.0f);
    return target;
}

// 0x71003bb7c0
void EffectSignal::destroy(snd::EffectTarget* target) {
    if (target != nullptr) {
        delete target;
    }
}

}  // namespace eft
