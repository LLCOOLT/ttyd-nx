#include "snd/sound_signal.h"

#include "snd/manager.h"

namespace snd {

void SoundSignal::Destroy(SoundSignal* signal) {
    signal->Stop();
    signal->m_Destroyed = true;
    signal->m_Owner->ReleaseSoundSignal(signal);
}

void SoundSignal::Start(SoundSignal* signal) {
    if (signal->m_Started) {
        return;
    }
    signal->m_Actor = signal->m_Owner->GetActorHandle(nullptr, 0, -1);
    signal->m_Started = true;
}

}  // namespace snd
