#include "snd/fx/fx_multi_bridge.h"

#include <cstring>

#include "nn/diag/diag_Abort.h"
#include "snd/fx/atk/fx_multi_bridge.h"

namespace snd {
namespace fx {

FxMultiBridge::FxMultiBridge(Manager* owner, const char* name, s32 type, s32 option, s32 count)
    : FxBase(owner, name, type, option), m_Count(count), m_Effects(nullptr) {
    m_Effects = static_cast<Handle*>(snd::Alloc(sizeof(Handle) * m_Count, 0x20));
    for (s32 i = 0; i < m_Count; i++) {
        m_Effects[i].Invalidate();
    }
}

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

void FxMultiBridge::Update() {
    m_Mutex.Lock();
    for (s32 i = 0; i < m_Count; i++) {
        if (m_Effects[i].isValid()) {
            m_Effects[i].Get<FxBase>()->Update();
        }
    }
    m_Mutex.Unlock();
}

void FxMultiBridge::UpdateTime(f32 time) {
    m_Mutex.Lock();
    for (s32 i = 0; i < m_Count; i++) {
        if (m_Effects[i].isValid()) {
            m_Effects[i].Get<FxBase>()->UpdateTime(time);
        }
    }
    m_Mutex.Unlock();
}

void FxMultiBridge::Release() { FxBase::Release(); }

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

FxMultiBridge::FxMultiBridge(int count) : m_Count(count), m_Effects(nullptr) {
    m_Effects = static_cast<EffectAux**>(snd::Alloc(sizeof(EffectAux*) * m_Count, 0x20));
    std::memset(m_Effects, 0, sizeof(EffectAux*) * m_Count);
}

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
