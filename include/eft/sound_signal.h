#pragma once

// The effect side of the sound library's signals: an effect that sounds follow
// (eft::SoundSignalTarget), one vfx emitter in it (eft::SoundSignalEffectEmitter), and the factory the sound
// library starts effects with (eft::EffectSignal, eft::EffectTarget). Class names come from the RTTI; method
// and member names are invented.

#include "snd/handle_ptr.h"
#include "snd/manager.h"
#include "snd/sound_signal.h"
#include "snd/sound_signal_target.h"
#include "eft/handle.h"
#include "mem/manager.h"
#include "nn/vfx/vfx_Emitter.h"
#include "types.h"

namespace eft {

/** The sound signal a handle names, or null. */
inline snd::SoundSignal* GetSoundSignal(snd::Handle& handle) {
    return static_cast<snd::SoundSignal*>(handle.GetPtr());
}

class Effect;
class Manager;

/** One vfx emitter of an effect, as the sound library asks for it: its particle count and place. */
class SoundSignalEffectEmitter : public snd::SoundSignalEffectEmitter {
public:
    explicit SoundSignalEffectEmitter(nn::vfx::Emitter* emitter)
        : m_Emitter(emitter), m_Position(0.0f, -10000.0f, 0.0f) {}
    ~SoundSignalEffectEmitter() override {}
    s32 getChildParticleCount() override;
    s32 getParticleCount() override;
    snd::fnd::Vec3 getChildPosition() override;
    snd::fnd::Vec3 getPosition() override;

    nn::vfx::Emitter* m_Emitter;
    snd::fnd::Vec3 m_Position;  // the last known place, kept once the emitter is gone
};

/** An effect that a sound signal follows. */
class SoundSignalTarget : public snd::SoundSignalTarget {
public:
    /** Creates the sound signal that follows the effect. */
    // FAKE: defined in src/eft/sound_signal.cpp rather than here, which decides where the class's tables are.
    explicit SoundSignalTarget(Effect* effect);
    // FAKE: the global operator new written out as one of the class (see eft::Emitter::operator new).
    static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }
    ~SoundSignalTarget() override;
    bool isAlive() override;
    bool isDisp() override;
    bool isEffect() override;
    f32 getAnimeFrame(s32 index) override;
    f32 getAnimeEndFrame(s32 index) override;
    bool isAnimeLooped(s32 index) override;
    const char* getName() override;
    const char* getAnimeName() override;
    snd::fnd::Vec3 getPosition() override;
    snd::fnd::Vec3 getBonePosition(const char* bone) override;
    void updateBones() override;
    void update() override;
    snd::SoundSignalEffectEmitter* createEffectEmitter(const char* name) override;
    void destroyEffectEmitter(snd::SoundSignalEffectEmitter* emitter) override;

    Effect* m_Effect;
    snd::Handle m_Signal;  // the snd::SoundSignal that follows this effect
    snd::fnd::Vec3 m_Position;
    bool m_IsActive;  // getPosition follows the effect
};

/** An effect that the sound library has started. */
class EffectTarget : public snd::EffectTarget {
public:
    explicit EffectTarget(Manager* manager) : m_Manager(manager), m_Handle(Handle::NoInit()) {}
    ~EffectTarget() override;
    bool isAlive() override;
    void fade() override;
    void kill() override;
    void setPosition(const snd::fnd::Vec3& pos) override;
    void setPosition(f32 x, f32 y, f32 z) override;

    Manager* m_Manager;
    Handle m_Handle;
};

/** Starts effects for the sound library. */
class EffectSignal : public snd::IEffectSignal {
public:
    ~EffectSignal() override;
    snd::EffectTarget* create(const char* animeName, const char* label, f32 x, f32 y,
                              f32 z) override;
    snd::EffectTarget* create(const char* animeName, const char* label, const char* bone,
                              snd::SoundSignalTarget* owner) override;
    void destroy(snd::EffectTarget* target) override;

    Manager* m_Manager;
};

}  // namespace eft
