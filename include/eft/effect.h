#pragma once

// One running effect: what an eft::Handle points to. It owns up to EMITTER_MAX emitters (effect emitters on
// the vfx runtime, or model emitters) and, while a sound follows it, the sound signal target. The class has
// no RTTI; its name and member names are invented.

#include <string>

#include "nn/util/util_IntrusiveList.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {
template <class T>
class Handle;
namespace models {
class DefaultObj;
}
}  // namespace gfx

namespace wld {
namespace chr {
class ChrHandle;
}
}  // namespace wld

namespace eft {

class Emitter;
struct EffectData;
class SoundSignalTarget;

/** One running effect and its emitters. */
class Effect : public nn::util::IntrusiveListBaseNode<Effect> {
public:
    static const s32 EMITTER_MAX = 4;
    static const s32 NAME_LENGTH = 0x40;

    // The system flags that pause an effect by default (sys::SYSTEM_FLAG_MENU).
    static const u32 PAUSE_FLAGS_DEFAULT = 0x10;

    /** The manager's pool of effects is allocated from the memory manager (defined in eft/manager.cpp). */
    static void* operator new[](size_t size);

    /** Picks the constructor that sets only what a reused effect needs. */
    struct Fresh {};
    /** Clears the flags, the name and the emitters of an effect taken from the pool. */
    explicit Effect(Fresh) {
        m_KeepEmpty = false;
        m_IsEmpty = false;
        m_IsVisible = true;
        m_IsGroupVisible = true;
        m_IsSuspended = false;
        m_IsSkip = false;
        m_EmitterCount = 0;
        m_PauseFlags = PAUSE_FLAGS_DEFAULT;
        m_Name[0] = '\0';
    }

    /** An unused effect, as the pool holds it. */
    Effect()
        : m_Id(0),
          m_Data(nullptr),
          m_KeepEmpty(false),
          m_IsEmpty(false),
          m_IsVisible(true),
          m_IsGroupVisible(true),
          m_IsSuspended(false),
          m_IsSkip(false),
          m_NextFree(nullptr),
          m_SoundSignalTarget(nullptr),
          m_GroupId("") {
        m_EmitterCount = 0;
        m_PauseFlags = PAUSE_FLAGS_DEFAULT;
        for (s32 i = 0; i < EMITTER_MAX; i++) {
            m_Emitters[i] = nullptr;
        }
    }

    /** Resets the effect and creates its emitters in the scene `drawObj`, at the origin. */
    void initialize(void* drawObj);
    /** Creates the emitters at `pos`, turned by `rot` and scaled by `scale`; without a sound with `noSound`. */
    void initialize(void* drawObj, const nn::util::Vector3fType& pos,
                    const nn::util::Vector3fType& rot, f32 scale, bool noSound);
    /**
     * Resets the effect and creates its emitters on the bone `bone` of a model, or of a character's model,
     * offset by `offset` and scaled by `scale`. `bindFlags` tells what they follow (EffectData::m_BindFlags);
     * with none they are only placed there.
     */
    void initialize(u8 bindFlags, gfx::Handle<gfx::models::DefaultObj> model, const char* bone,
                    const nn::util::Vector3fType& offset, f32 scale);
    void initialize(u8 bindFlags, wld::chr::ChrHandle chr, const char* bone,
                    const nn::util::Vector3fType& offset, f32 scale);
    /** Creates the effect's first emitter in the scene `drawObj`: a vfx emitter set, or a model without one. */
    Emitter* createEmitter(void* drawObj);
    /** Creates the model an effect with an emitter set shows as well; null when it has none. */
    Emitter* createSubEmitter(void* drawObj);

    /** Places a new emitter in the next slot (createEmitter, createSubEmitter). */
    void addEmitter(Emitter* emitter);
    /** The emitter in slot `index`, or null past the last one. */
    Emitter* getEmitter(s32 index) const;
    /** Forgets the emitter in slot `index`; the effect is empty once every slot is null. */
    void removeEmitter(s32 index) {
        m_Emitters[index] = nullptr;
        u32 count = m_EmitterCount;
        size_t i = 0;
        if (count != 0) {
            if (m_Emitters[0] != nullptr) {
                return;
            }
            for (;;) {
                i++;
                if (i == count) {
                    break;
                }
                if (m_Emitters[i] != nullptr) {
                    if (i < count) {
                        return;
                    }
                    break;
                }
            }
        }
        m_IsEmpty = true;
    }
    /** Shown by its script and by its group. Both flags are read before either is tested. */
    bool isShown() const { return m_IsVisible && m_IsGroupVisible; }
    /** Sets the scale of every emitter. */
    void setScale(f32 x, f32 y, f32 z);
    /** Sets the x scale of every emitter. */
    void setScaleX(f32 x);
    /** Sets the rotation of every emitter about the y axis. */
    void setRotateY(f32 y);
    /** These set the translation, the scale or the rotation of every emitter. */
    void setTranslate(const nn::util::Vector3fType& translate);
    void setScale(const nn::util::Vector3fType& scale);
    void setRotate(const nn::util::Vector3fType& rotate);

    // 0x00: the node in its category's list of effects
    // Changes each time the effect is reused, 0 while it is free; an eft::Handle holds a copy.
    s32 m_Id;  // 0x10
    u32 m_Category;  // 0x14
    const EffectData* m_Data;  // 0x18: the effect's entry in the data tables
    // Kept when its last emitter is gone (otherwise m_IsEmpty has the manager kill it).
    bool m_KeepEmpty;  // 0x20
    bool m_IsEmpty;  // 0x21: every emitter is gone
    // Bytes, not bools: the emitters test each against 0 before combining them.
    u8 m_IsVisible;  // 0x22 (script eft::SetVisible)
    u8 m_IsGroupVisible;  // 0x23 (script eft::ShowGroup, HideGroup)
    bool m_IsSuspended;  // 0x24: its category is suspended
    bool m_IsSkip;  // 0x25: the script's eft::KillSkip ends it
    u8 pad_26[0x28 - 0x26];
    s32 m_EmitterCount;  // 0x28
    u32 m_PauseFlags;  // 0x2c: the system flags that pause it
    Emitter* m_Emitters[EMITTER_MAX];  // 0x30
    union {
        char m_Name[NAME_LENGTH];  // 0x50
        struct {
            u8 pad_50[8];
            Effect* m_NextFree;  // 0x58: the manager's free list, while unused
        };
    };
    SoundSignalTarget* m_SoundSignalTarget;  // 0x90
    std::string m_GroupId;  // 0x98
};
static_assert(sizeof(Effect) == 0xb0, "Effect layout");
static_assert(offsetof(Effect, m_Id) == 0x10, "Effect layout");
static_assert(offsetof(Effect, m_IsSkip) == 0x25, "Effect layout");
static_assert(offsetof(Effect, m_GroupId) == 0x98, "Effect layout");

}  // namespace eft
