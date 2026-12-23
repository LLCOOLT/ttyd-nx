#pragma once

// The effect side of the sound library's signals: an effect that sounds follow
// (eft::SoundSignalTarget), one vfx emitter in it (eft::SoundSignalEffectEmitter), and the
// factory the sound library starts effects with (eft::EffectSignal, eft::EffectTarget). Class
// names come from the RTTI; method and member names are invented (NAME_PROVENANCE.md).

#include "snd/handle_ptr.h"
#include "snd/manager.h"
#include "snd/sound_signal.h"
#include "snd/sound_signal_target.h"
#include "eft/handle.h"
#include "mem/manager.h"
#include "nn/vfx/vfx_Emitter.h"
#include "types.h"

namespace eft {

// The sound signal a handle names, or null.
inline snd::SoundSignal* GetSoundSignal(snd::Handle& handle) {
    return static_cast<snd::SoundSignal*>(handle.GetPtr());
}

class Effect;
class Manager;

class SoundSignalEffectEmitter : public snd::SoundSignalEffectEmitter {
public:
    explicit SoundSignalEffectEmitter(nn::vfx::Emitter* emitter)
        : m_Emitter(emitter), m_Position(0.0f, -10000.0f, 0.0f) {}
    ~SoundSignalEffectEmitter() override {}
    s32 getChildParticleCount() override;    // 0x71003bb05c
    s32 getParticleCount() override;          // 0x71003bb078
    snd::fnd::Vec3 getChildPosition() override;  // 0x71003bb088
    snd::fnd::Vec3 getPosition() override;        // 0x71003bb0cc

    nn::vfx::Emitter* m_Emitter;
    snd::fnd::Vec3 m_Position;
};

class SoundSignalTarget : public snd::SoundSignalTarget {
public:
    // Creates the sound signal that follows the effect.
    // FAKE: out of line in src/eft/sound_signal.cpp: no function of main outside the destructors
    // stores this vtable, so a constructor inlined into the effect's functions would make the
    // vtable external and the destructors reach it through the GOT instead of directly.
    explicit SoundSignalTarget(Effect* effect);
    // FAKE: the global operator new's body as a class one (see eft::Emitter::operator new): main
    // reloads the new target's handle after storing the pointer.
    static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }
    ~SoundSignalTarget() override;                // 0x71003bb104
    bool isAlive() override;                      // 0x71003bb190
    bool isDisp() override;                        // 0x71003bb1a4
    bool isEffect() override;                     // 0x71003bb40c
    f32 getAnimeFrame(s32 index) override;        // 0x71003bb414
    f32 getAnimeEndFrame(s32 index) override;        // 0x71003bb41c
    bool isAnimeLooped(s32 index) override;           // 0x71003bb434
    const char* getName() override;               // 0x71003bb43c
    const char* getAnimeName() override;          // 0x71003bb448
    snd::fnd::Vec3 getPosition() override;        // 0x71003bb208
    snd::fnd::Vec3 getBonePosition(const char* bone) override;  // 0x71003bb2c8
    void updateBones() override;                  // 0x71003bb454
    void update() override;                       // 0x71003bb458
    snd::SoundSignalEffectEmitter* createEffectEmitter(const char* name) override;  // 0x71003bb2d4
    void destroyEffectEmitter(snd::SoundSignalEffectEmitter* emitter) override;     // 0x71003bb3c8

    Effect* m_Effect;
    snd::Handle m_Signal;  // the snd::SoundSignal that follows this effect
    snd::fnd::Vec3 m_Position;
    bool m_IsActive;
};

class EffectTarget : public snd::EffectTarget {
public:
    explicit EffectTarget(Manager* manager) : m_Manager(manager), m_Handle(Handle::NoInit()) {}
    ~EffectTarget() override;  // 0x71003bb7d8
    bool isAlive() override;                                // 0x71003bb498
    void fade() override;                                   // 0x71003bb4bc
    void kill() override;                                   // 0x71003bb4e0
    void setPosition(const snd::fnd::Vec3& pos) override;   // 0x71003bb504
    void setPosition(f32 x, f32 y, f32 z) override;         // 0x71003bb804

    Manager* m_Manager;
    Handle m_Handle;
};

class EffectSignal : public snd::IEffectSignal {
public:
    ~EffectSignal() override;
    snd::EffectTarget* create(const char* animeName, const char* label, f32 x, f32 y,
                              f32 z) override;  // 0x71003bb5c4
    snd::EffectTarget* create(const char* animeName, const char* label, const char* bone,
                              snd::SoundSignalTarget* owner) override;  // 0x71003bb684
    void destroy(snd::EffectTarget* target) override;  // 0x71003bb7c0

    Manager* m_Manager;
};

}  // namespace eft
