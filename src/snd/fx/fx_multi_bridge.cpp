#include "snd/fx/fx_multi_bridge.h"

#include <cstring>

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_multi_bridge.h"

namespace snd {
namespace fx {

/**
 * A bridge that can hold `count` effects; it runs them one after the other in one place of a bus.
 */
FxMultiBridge::FxMultiBridge(Manager* owner, const char* name, s32 type, s32 option, s32 count)
    : FxBase(owner, name, type, option), m_Count(count), m_Effects(nullptr) {
    m_Effects = static_cast<Handle*>(snd::Alloc(sizeof(Handle) * m_Count, 0x20));
    for (s32 i = 0; i < m_Count; i++) {
        m_Effects[i].Invalidate();
    }
}

/** Deletes the effects still on the bridge. */
FxMultiBridge::~FxMultiBridge() {
    if (m_Effects != nullptr) {
        for (s32 i = 0; i < m_Count; i++) {
            if (m_Effects[i].isValid()) {
                fnd::Delete(m_Effects[i].Get<FxBase>());
                m_Effects[i].Invalidate();
            }
        }
        snd::Free(m_Effects);
    }
}

/** Updates each effect on the bridge. */
void FxMultiBridge::Update() {
    m_Mutex.Lock();
    for (s32 i = 0; i < m_Count; i++) {
        if (m_Effects[i].isValid()) {
            m_Effects[i].Get<FxBase>()->Update();
        }
    }
    m_Mutex.Unlock();
}

/** Moves the volumes of the effects on the bridge by `time` milliseconds. */
void FxMultiBridge::UpdateTime(f32 time) {
    m_Mutex.Lock();
    for (s32 i = 0; i < m_Count; i++) {
        if (m_Effects[i].isValid()) {
            m_Effects[i].Get<FxBase>()->UpdateTime(time);
        }
    }
    m_Mutex.Unlock();
}

/** Gives the effect back to its manager. */
void FxMultiBridge::Release() {
    FxBase::Release();
}

/**
 * Puts the effect `handle` names on the bridge, in the first free place; it must be of the
 * bridge's type. False if it is not, or the bridge is full.
 */
bool FxMultiBridge::Add(Handle handle) {
    if (GetType() != handle.Get<FxBase>()->GetType()) {
        return false;
    }
    bool added = false;
    m_Mutex.Lock();
    for (s32 i = 0; i < m_Count; i++) {
        if (!m_Effects[i].isValid()) {
            m_Effects[i] = handle;
            added = true;
            break;
        }
    }
    m_Mutex.Unlock();
    return added;
}

/** Takes the effect off the bridge, moving the ones after it up. False if it is not on it. */
bool FxMultiBridge::Remove(Handle handle) {
    bool removed = false;
    m_Mutex.Lock();
    for (s32 i = 0; i < m_Count; i++) {
        if (m_Effects[i].isValid() && m_Effects[i].Get<FxBase>() == handle.Get<FxBase>()) {
            for (; i < m_Count - 1; i++) {
                m_Effects[i] = m_Effects[i + 1];
            }
            m_Effects[m_Count - 1].Invalidate();
            removed = true;
            break;
        }
    }
    m_Mutex.Unlock();
    return removed;
}

}  // namespace fx
}  // namespace snd

namespace nn {
namespace atk {

/** Makes room for `count` user effects. */
FxMultiBridge::FxMultiBridge(int count) : m_Count(count), m_Effects(nullptr) {
    m_Effects = static_cast<EffectAux**>(snd::Alloc(sizeof(EffectAux*) * m_Count, 0x20));
    std::memset(m_Effects, 0, sizeof(EffectAux*) * m_Count);
}

/** Frees the list. The effects themselves belong to the sound library's bridge. */
FxMultiBridge::~FxMultiBridge() {
    if (m_Effects != nullptr) {
        snd::Free(m_Effects);
    }
}

/** Runs one block of sound through every effect on the bridge, one after the other. */
void FxMultiBridge::UpdateSamples(int32_t* samples, const UpdateSamplesArg& arg) {
    int frameCount = arg.readSampleCount / (arg.sampleCountPerAudioFrame * arg.channelCount);
    NN_ABORT_UNLESS(arg.readSampleCount % (arg.sampleCountPerAudioFrame * arg.channelCount) == 0 &&
                    frameCount <= arg.audioFrameCount);
    m_Mutex.Lock();
    for (int i = 0; i < m_Count; i++) {
        if (m_Effects[i] != nullptr) {
            m_Effects[i]->UpdateSamples(samples, arg);
        }
    }
    m_Mutex.Unlock();
}

/** Puts `effect` in the first free place; false if there is none. */
bool FxMultiBridge::Add(EffectAux* effect) {
    bool added = false;
    m_Mutex.Lock();
    for (int i = 0; i < m_Count; i++) {
        if (m_Effects[i] == nullptr) {
            m_Effects[i] = effect;
            added = true;
            break;
        }
    }
    m_Mutex.Unlock();
    return added;
}

/** Takes `effect` out, moving the ones after it up; false if it is not there. */
bool FxMultiBridge::Remove(EffectAux* effect) {
    bool removed = false;
    m_Mutex.Lock();
    for (int i = 0; i < m_Count; i++) {
        if (m_Effects[i] == effect) {
            for (; i < m_Count - 1; i++) {
                m_Effects[i] = m_Effects[i + 1];
            }
            m_Effects[m_Count - 1] = nullptr;
            removed = true;
            break;
        }
    }
    m_Mutex.Unlock();
    return removed;
}

}  // namespace atk
}  // namespace nn
