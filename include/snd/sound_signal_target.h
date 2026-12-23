#pragma once

// The interfaces through which the sound library asks the outside world about sound signals
// (class names from RTTI; the effect, fade and menu code implement them): the object a signal
// follows (SoundSignalTarget), an effect emitter it follows (SoundSignalEffectEmitter), the effect
// a signal starts (EffectTarget) and the factory of those effects (IEffectSignal). The slot names
// follow what the overrides do (docs/NAME_PROVENANCE.md). The defaults are inline, so the first
// user's copy serves every class that keeps them.

#include "snd/fnd/vec3.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class SoundSignalEffectEmitter {
public:
    virtual ~SoundSignalEffectEmitter() {}
    virtual s32 getChildParticleCount() = 0;
    virtual s32 getParticleCount() = 0;
    virtual fnd::Vec3 getPosition() = 0;
    virtual fnd::Vec3 getChildPosition() = 0;
};

class SoundSignalTarget {
public:
    virtual ~SoundSignalTarget() {}
    virtual bool isAlive() = 0;
    /** Whether the object is shown; its sounds stop while it is not. */
    virtual bool isDisp() = 0;
    virtual bool isEffect() = 0;
    /** The frame and the end frame of the model's animation `index`, then of its light animation. */
    virtual f32 getAnimeFrame(s32 index) = 0;
    virtual f32 getAnimeEndFrame(s32 index) = 0;
    virtual f32 getLightAnimeFrame(s32 index) { return 0.0f; }
    virtual f32 getLightAnimeEndFrame(s32 index) { return 0.0f; }
    /** Guess: whether the animation starts again after its end (models: true, effects: false). */
    virtual bool isAnimeLooped(s32 index) = 0;
    virtual const char* getName() = 0;
    virtual const char* getAnimeName() = 0;
    virtual fnd::Vec3 getPosition() = 0;
    virtual fnd::Vec3 getBonePosition(const char* bone) = 0;
    virtual void updateBones() = 0;
    virtual void update() = 0;
    virtual SoundSignalEffectEmitter* createEffectEmitter(const char* name) { return nullptr; }
    virtual void destroyEffectEmitter(SoundSignalEffectEmitter* emitter) {}
    /**
     * Called when the signal starts a voice for the target, with the voice's handle and the
     * signal actor's (wld::base::SoundSignalTarget hands the voice to its owner).
     */
    virtual void notifyVoice(Handle voice, Handle actor) {}
};

class EffectTarget {
public:
    virtual ~EffectTarget() {}
    virtual bool isAlive() = 0;
    virtual void fade() = 0;
    virtual void kill() = 0;
    virtual void setPosition(const fnd::Vec3& pos) = 0;
    virtual void setPosition(f32 x, f32 y, f32 z) = 0;
};

class IEffectSignal {
public:
    virtual ~IEffectSignal() {}
    /**
     * Starts the effect `label` for the animation `animeName`: at a position, or on the bone `bone` of
     * the object the signal follows.
     */
    virtual EffectTarget* create(const char* animeName, const char* label, f32 x, f32 y, f32 z) = 0;
    virtual EffectTarget* create(const char* animeName, const char* label, const char* bone,
                                 SoundSignalTarget* owner) = 0;
    virtual void destroy(EffectTarget* target) = 0;
};

}  // namespace snd
