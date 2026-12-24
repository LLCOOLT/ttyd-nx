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

/** How many particles the first child emitter has. */
s32 SoundSignalEffectEmitter::getChildParticleCount() {
    if (m_Emitter != nullptr && m_Emitter->m_pChildHead != nullptr) {
        return m_Emitter->m_pChildHead->GetParticleCount();
    }
    return 0;
}

/** How many particles the emitter has. */
s32 SoundSignalEffectEmitter::getParticleCount() {
    if (m_Emitter != nullptr) {
        return m_Emitter->GetParticleCount();
    }
    return 0;
}

/** Where the first child emitter's set is, or the last known place. */
snd::fnd::Vec3 SoundSignalEffectEmitter::getChildPosition() {
    if (m_Emitter != nullptr && m_Emitter->m_pChildHead != nullptr) {
        float32x4_t pos = m_Emitter->m_pChildHead->m_pEmitterSet->m_Position;
        m_Position.x = pos[0];
        m_Position.y = pos[1];
        m_Position.z = pos[2];
    }
    return m_Position;
}

/** Where the emitter is, or the last known place. */
snd::fnd::Vec3 SoundSignalEffectEmitter::getPosition() {
    if (m_Emitter != nullptr) {
        float32x4_t pos = m_Emitter->m_WorldPosition;
        m_Position.x = pos[0];
        m_Position.y = pos[1];
        m_Position.z = pos[2];
    }
    return m_Position;
}

/** Creates the sound signal that follows the effect. */
SoundSignalTarget::SoundSignalTarget(Effect* effect)
    : m_Effect(effect), m_Position(0.0f, -10000.0f, 0.0f), m_IsActive(false) {
    m_Signal = snd::g_Manager->CreateSoundSignal();
}

/** Destroys the sound signal. */
SoundSignalTarget::~SoundSignalTarget() {
    snd::SoundSignal::Destroy(GetSoundSignal(m_Signal));
}

/** Whether the effect is still in use. */
bool SoundSignalTarget::isAlive() {
    return m_Effect->m_Id != 0;
}

/** True while the effect or its group is visible and all its emitters are shown. */
bool SoundSignalTarget::isDisp() {
    Effect* effect = m_Effect;
    if (!effect->m_IsVisible && !effect->m_IsGroupVisible) {
        return false;
    }
    for (u32 i = 0; i < effect->m_EmitterCount; i++) {
        Emitter* emitter = effect->m_Emitters[i];
        if (emitter != nullptr && !emitter->m_IsShown) {
            return false;
        }
    }
    return true;
}

/**
 * Where the effect is heard: at the bone its first emitter follows, or at that emitter; the last known place
 * while it is not active.
 */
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

/** An effect has no bones: its own place. */
snd::fnd::Vec3 SoundSignalTarget::getBonePosition(const char* bone) {
    return getPosition();
}

/** A sound emitter for the vfx emitter called `name` of the first emitter set, or null. */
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

/** Deletes a sound emitter of createEffectEmitter. */
void SoundSignalTarget::destroyEffectEmitter(snd::SoundSignalEffectEmitter* emitter) {
    emitter->~SoundSignalEffectEmitter();
    snd::Free(emitter);
}

/** Always true: the sound follows an effect, not a model. */
bool SoundSignalTarget::isEffect() {
    return true;
}

/** An effect has no animation frame. */
f32 SoundSignalTarget::getAnimeFrame(s32 index) {
    return 0.0f;
}

/** An effect has no animation. */
f32 SoundSignalTarget::getAnimeEndFrame(s32 index) {
    return 0.0f;
}

/** An effect has no animation to loop. */
bool SoundSignalTarget::isAnimeLooped(s32 index) {
    return false;
}

/** An effect has no name. */
const char* SoundSignalTarget::getName() {
    return "";
}

/** An effect has no animation name. */
const char* SoundSignalTarget::getAnimeName() {
    return "";
}

/** An effect has no bones. */
void SoundSignalTarget::updateBones() {}

/** Nothing to update. */
void SoundSignalTarget::update() {}

/** The effect runs on. */
EffectTarget::~EffectTarget() {}

/** Whether the effect still runs. */
bool EffectTarget::isAlive() {
    return m_Handle.isValid();
}

/** Lets the effect fade out. */
void EffectTarget::fade() {
    if (m_Handle.isValid()) {
        m_Manager->fadeEffect(m_Handle.m_Effect);
    }
}

/** Ends the effect at once. */
void EffectTarget::kill() {
    if (m_Handle.isValid()) {
        m_Manager->killEffect(m_Handle.m_Effect);
    }
}

/** Moves every emitter of the effect to `pos`. */
void EffectTarget::setPosition(const snd::fnd::Vec3& pos) {
    Effect* effect = m_Handle.m_Effect;
    nn::util::Vector3fType v;
    v._v = nn::util::neon::VectorSet(pos.x, pos.y, pos.z);
    for (u32 i = 0; i < static_cast<u32>(effect->m_EmitterCount); i++) {
        Emitter* emitter = effect->getEmitter(i);
        if (emitter != nullptr) {
            emitter->m_Translate->set(v);
        }
    }
}

/** Moves every emitter of the effect to (x, y, z). */
void EffectTarget::setPosition(f32 x, f32 y, f32 z) {
    setPosition(snd::fnd::Vec3(x, y, z));
}

/** Nothing to give back. */
EffectSignal::~EffectSignal() {}

/** Starts the effect `label` at (x, y, z). `animeName` is not used. */
snd::EffectTarget* EffectSignal::create(const char* animeName, const char* label, f32 x, f32 y,
                                        f32 z) {
    EffectTarget* target = new EffectTarget(m_Manager);
    // FAKE: copied in two pieces (see Handle::assignInPieces).
    target->m_Handle.assignInPieces(m_Manager->entry(label, nn::util::Vector3fType{{x, y, z}},
                                                     nn::util::Vector3f::ConstantZero, 1.0f, false));
    return target;
}

/**
 * Starts the effect `label` on the bone `bone` of the model `owner` (a wld::base::SoundSignalTarget) follows.
 * `animeName` is not used.
 */
snd::EffectTarget* EffectSignal::create(const char* animeName, const char* label, const char* bone,
                                        snd::SoundSignalTarget* owner) {
    EffectTarget* target = new EffectTarget(m_Manager);
    gfx::models::DefaultObj* obj = static_cast<wld::base::SoundSignalTarget*>(owner)->m_Model->getCurrentObj();
    target->m_Handle.assignInPieces(m_Manager->entry(
        label, gfx::Handle<gfx::models::DefaultObj>(obj), bone,
        nn::util::Vector3f::ConstantZero, 1.0f));
    return target;
}

/** Deletes a target of create. */
void EffectSignal::destroy(snd::EffectTarget* target) {
    if (target != nullptr) {
        delete target;
    }
}

}  // namespace eft
