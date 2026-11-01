#pragma once

// Stand-ins for the parts of the sound library (namespace snd) that the effect code uses. The
// sound area has no headers yet; replace each declaration here with the sound area's own once it
// exists. Class names come from the RTTI; member names are invented (NAME_PROVENANCE.md).

#include <stddef.h>

#include "snd/fnd/vec3.h"
#include "types.h"

namespace snd {


// The heap the sound library allocates its objects from (the object 0x71024f4298 points to).
class Allocator {
public:
    virtual ~Allocator();
    virtual void* Alloc(size_t size, size_t alignment) = 0;
    virtual void Free(void* ptr) = 0;
};

extern Allocator* g_Allocator;

// The base through which a handle reaches a sound object. snd::SoundSignal and the other sound
// objects derive from snd::Obj and snd::Param before it, so it sits at 0x890 in each of them.
class HandlePtr {
    u8 pad_00[8];
};

class SoundSignalBody {
    u8 pad_000[0x890];
};

class SoundSignal : public SoundSignalBody, public HandlePtr {
public:
    static void destroy(SoundSignal* signal);  // 0x7100052e64
};

// A reference to a sound object by table slot and key. A slot index of HANDLE_INVALID marks an
// empty handle.
struct ObjHandle {
    static const u32 HANDLE_INVALID = 0x2000;

    HandlePtr* get() const;  // 0x710002c6a8

    u64 m_Key;
    u32 m_Index;
};

// What the sound library asks an effect emitter that a sound follows.
class SoundSignalEffectEmitter {
public:
    virtual ~SoundSignalEffectEmitter() {}
    virtual s32 getChildParticleCount() = 0;
    virtual s32 getParticleCount() = 0;
    virtual fnd::Vec3 getPosition() = 0;
    virtual fnd::Vec3 getChildPosition() = 0;
};

// What the sound library asks the object (an effect, a model, a menu) that plays a sound signal.
// The defaults are inline, so the first user's copy serves every class that keeps them.
class SoundSignalTarget {
public:
    virtual ~SoundSignalTarget() {}
    virtual bool isAlive() = 0;
    virtual bool isEnd() = 0;
    virtual bool isEffect() = 0;
    virtual f32 getAnimeFrame(s32 index) = 0;
    virtual f32 getAnimeSpeed(s32 index) = 0;
    virtual f32 getAnimeStartFrame() { return 0.0f; }
    virtual f32 getAnimeEndFrame() { return 0.0f; }
    virtual bool isVisible() = 0;
    virtual const char* getName() = 0;
    virtual const char* getAnimeName() = 0;
    virtual fnd::Vec3 getPosition() = 0;
    virtual fnd::Vec3 getBonePosition(const char* bone) = 0;
    virtual void updateBones() = 0;
    virtual void update() = 0;
    virtual SoundSignalEffectEmitter* createEffectEmitter(const char* name) { return nullptr; }
    virtual void destroyEffectEmitter(SoundSignalEffectEmitter* emitter) {}
    virtual void finalize() {}
};

// What the sound library asks the effect it starts from a signal.
class EffectTarget {
public:
    virtual ~EffectTarget() {}
    virtual bool isAlive() = 0;
    virtual void fade() = 0;
    virtual void kill() = 0;
    virtual void setPosition(const fnd::Vec3& pos) = 0;
    virtual void setPosition(f32 x, f32 y, f32 z) = 0;
};

// The factory the sound library uses to start effects.
class IEffectSignal {
public:
    virtual ~IEffectSignal() {}
    virtual EffectTarget* create(SoundSignal* signal, const char* label, f32 x, f32 y, f32 z) = 0;
    virtual EffectTarget* create(SoundSignal* signal, const char* label, const char* bone,
                                 void* model) = 0;
    virtual void destroy(EffectTarget* target) = 0;
};

}  // namespace snd
