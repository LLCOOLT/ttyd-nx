#include "snd/slot.h"

#include <cstring>

#include "script/game.h"
#include "snd/data/data.h"
#include "snd/evt/evt.h"
#include "snd/evt/trigger.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/voice.h"
#include "snd/seq_voice.h"
#include "snd/vib_voice.h"

namespace snd {

namespace {

/** Whether `voice` counts against the limits: not stopped and not fading out. */
inline bool IsPlaying(Voice* voice) {
    return !voice->IsStopped() && !voice->IsEnvelopeRelease() && !voice->IsEnvelopeStopped() &&
           !voice->IsEnvelopeDone();
}

/** Whether the voice plays and its start delay is over. */
inline bool IsStarted(Voice* voice) {
    return IsPlaying(voice) && voice->GetDelay() == 0.0f;
}

}  // namespace

/** Ends every voice of the slot and gives back what it took. */
Slot::~Slot() {
    VibVoice* vibVoice;
    while ((vibVoice = m_VibVoices.Back()) != nullptr) {
        vibVoice->Kill();
        m_VibVoices.Erase(vibVoice);
        m_Owner->m_VibVoicePool.FreeIndexFirst(vibVoice);
    }
    SeqVoice* seqVoice;
    while ((seqVoice = m_SeqVoices.Back()) != nullptr) {
        seqVoice->Kill();
        m_SeqVoices.Erase(seqVoice);
        m_Owner->m_SeqVoicePool.FreeIndexFirst(seqVoice);
    }
    Voice* voice;
    while ((voice = m_Voices.Back()) != nullptr) {
        voice->Kill();
        m_Voices.Erase(voice);
        m_Owner->m_VoicePool.FreeIndexFirst(voice);
    }
    for (s32 i = 0; i < EVENT_SET_COUNT; i++) {
        if (m_TriggerSets[i].isValid()) {
            m_Owner->m_TriggerManager->DestroyTriggerSet(m_TriggerSets[i]);
            m_TriggerSets[i].clear();
        }
    }
    for (s32 i = 0; i < EVENT_SET_COUNT; i++) {
        if (m_ActionSets[i].isValid()) {
            m_Owner->m_ActionManager->DestroyActionSet(m_ActionSets[i]);
            m_ActionSets[i].clear();
        }
    }
}

/** Gives the slot back to the manager. */
void Slot::Release() {
    m_Owner->ReleaseSlot(this);
}

/** Has no work once a frame. */
void Slot::Update() {}

/** Moves the slot's values and the action set volumes by `frames`. */
void Slot::UpdateParam(f32 frames) {
    m_Mutex.Lock();
    Param::UpdateAfterDelay(frames);
    for (s32 i = 0; i < EVENT_SET_COUNT; i++) {
        m_ActionVolumes[i].Fade::CtrlTypeTime::Update(frames);
    }
    m_Mutex.Unlock();
}

/** Runs each voice's frame (Obj::Update). */
void Slot::UpdateVoices() {
    m_Mutex.Lock();
    for (Voice* voice = m_Voices.Front(); voice != nullptr;) {
        Voice* next = voice->m_SlotNode.next;
        voice->Update();
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Updates the sequences of the slot. */
void Slot::UpdateSeqVoices() {
    m_Mutex.Lock();
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr;) {
        SeqVoice* next = voice->m_SlotSubNode.next;
        voice->Update();
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Updates the vibrations of the slot. */
void Slot::UpdateVibVoices() {
    m_Mutex.Lock();
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr;) {
        VibVoice* next = voice->m_SlotSubNode.next;
        voice->Update();
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Releases the voices that have stopped. */
void Slot::ReleaseStoppedVoices() {
    GetManager()->m_Mutex.Lock();
    m_Mutex.Lock();
    for (Voice* voice = m_Voices.Front(); voice != nullptr;) {
        Voice* next = voice->m_SlotNode.next;
        voice->ReleaseIfStopped();
        voice = next;
    }
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr;) {
        SeqVoice* next = voice->m_SlotSubNode.next;
        voice->ReleaseIfStopped();
        voice = next;
    }
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr;) {
        VibVoice* next = voice->m_SlotSubNode.next;
        voice->ReleaseIfStopped();
        voice = next;
    }
    m_Mutex.Unlock();
    GetManager()->m_Mutex.Unlock();
}

/** Moves each voice's values by `frames` (Voice::IsPlayable). */
void Slot::UpdateVoiceParam(f32 frames) {
    m_Mutex.Lock();
    for (Voice* voice = m_Voices.Front(); voice != nullptr;) {
        Voice* next = voice->m_SlotNode.next;
        voice->UpdateParam(frames);
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Moves the fades of the sequences on by `frames`. */
void Slot::UpdateSeqVoiceParam(f32 frames) {
    m_Mutex.Lock();
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr;) {
        SeqVoice* next = voice->m_SlotSubNode.next;
        voice->UpdateParam(frames);
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Moves the fades of the vibrations on by `frames`. */
void Slot::UpdateVibVoiceParam(f32 frames) {
    m_Mutex.Lock();
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr;) {
        VibVoice* next = voice->m_SlotSubNode.next;
        voice->UpdateParam(frames);
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Asks the back end to update the plain voices. */
void Slot::RequestUpdateVoices() {
    m_Mutex.Lock();
    for (Voice* voice = m_Voices.Front(); voice != nullptr;) {
        Voice* next = voice->m_SlotNode.next;
        voice->RequestUpdate();
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Adds a plain voice to the slot. */
void Slot::AddVoice(Voice* voice) {
    GetManager()->m_Mutex.Lock();
    m_Mutex.Lock();
    m_Voices.PushBack(voice);
    voice->m_SlotSerial = m_Serial;
    m_VoiceCount = 0;
    m_Serial++;
    for (Voice* v = m_Voices.Front(); v != nullptr; v = v->m_SlotNode.next) {
        m_VoiceCount++;
    }
    m_Mutex.Unlock();
    GetManager()->m_Mutex.Unlock();
}

/** Destroys a voice of the slot. */
void Slot::RemoveVoice(Voice* voice) {
    GetManager()->m_Mutex.Lock();
    m_Mutex.Lock();
    for (Voice* v = m_Voices.Front(); v != nullptr; v = v->m_SlotNode.next) {
        if (v == voice) {
            m_Voices.Erase(voice);
            m_Owner->m_VoicePool.FreeIndexFirst(voice);
            break;
        }
    }
    m_VoiceCount = 0;
    for (Voice* v = m_Voices.Front(); v != nullptr; v = v->m_SlotNode.next) {
        m_VoiceCount++;
    }
    m_Mutex.Unlock();
    GetManager()->m_Mutex.Unlock();
}

/** Adds a sequence to the slot. */
void Slot::AddVoice(SeqVoice* voice) {
    GetManager()->m_Mutex.Lock();
    m_Mutex.Lock();
    m_SeqVoices.PushBack(voice);
    voice->m_SlotSerial = m_Serial;
    m_SeqVoiceCount = 0;
    m_Serial++;
    for (SeqVoice* v = m_SeqVoices.Front(); v != nullptr; v = v->m_SlotSubNode.next) {
        m_SeqVoiceCount++;
    }
    m_Mutex.Unlock();
    GetManager()->m_Mutex.Unlock();
}

/** Destroys a sequence of the slot. */
void Slot::RemoveVoice(SeqVoice* voice) {
    GetManager()->m_Mutex.Lock();
    m_Mutex.Lock();
    for (SeqVoice* v = m_SeqVoices.Front(); v != nullptr; v = v->m_SlotSubNode.next) {
        if (v == voice) {
            m_SeqVoices.Erase(voice);
            m_Owner->m_SeqVoicePool.FreeIndexFirst(voice);
            break;
        }
    }
    m_SeqVoiceCount = 0;
    for (SeqVoice* v = m_SeqVoices.Front(); v != nullptr; v = v->m_SlotSubNode.next) {
        m_SeqVoiceCount++;
    }
    m_Mutex.Unlock();
    GetManager()->m_Mutex.Unlock();
}

/** Adds a vibration to the slot. */
void Slot::AddVoice(VibVoice* voice) {
    GetManager()->m_Mutex.Lock();
    m_Mutex.Lock();
    m_VibVoices.PushBack(voice);
    voice->m_SlotSerial = m_Serial;
    m_VibVoiceCount = 0;
    m_Serial++;
    for (VibVoice* v = m_VibVoices.Front(); v != nullptr; v = v->m_SlotSubNode.next) {
        m_VibVoiceCount++;
    }
    m_Mutex.Unlock();
    GetManager()->m_Mutex.Unlock();
}

/** Destroys a vibration of the slot. */
void Slot::RemoveVoice(VibVoice* voice) {
    GetManager()->m_Mutex.Lock();
    m_Mutex.Lock();
    for (VibVoice* v = m_VibVoices.Front(); v != nullptr; v = v->m_SlotSubNode.next) {
        if (v == voice) {
            m_VibVoices.Erase(voice);
            m_Owner->m_VibVoicePool.FreeIndexFirst(voice);
            break;
        }
    }
    m_VibVoiceCount = 0;
    for (VibVoice* v = m_VibVoices.Front(); v != nullptr; v = v->m_SlotSubNode.next) {
        m_VibVoiceCount++;
    }
    m_Mutex.Unlock();
    GetManager()->m_Mutex.Unlock();
}

// The plain and sequence voices compete for the same room, so the checks of both walk both lists.
// A candidate voice is a plain or a sequence voice as its m_IsSeqVoice says.
namespace {

/**
 * Of the started voices that play data `index` and are not of `voice`'s play request: how many
 * there are (`count`), and the newest of them.
 */
inline Voice* FindNewestSameData(Slot* slot, Voice* voice, const s32& index, s32& count) {
    Voice* found = nullptr;
    u64 serial = 0;
    s32 n = 0;
    for (Voice* v = slot->m_Voices.Front(); v != nullptr; v = v->m_SlotNode.next) {
        if (IsStarted(v) && v->GetDataGroupIndex() == index) {
            n++;
            if (v->m_PlayCount != voice->m_PlayCount && v->m_SlotSerial > serial) {
                found = v;
                serial = v->m_SlotSerial;
            }
        }
    }
    for (SeqVoice* v = slot->m_SeqVoices.Front(); v != nullptr; v = v->m_SlotSubNode.next) {
        if (IsStarted(v) && v->GetDataGroupIndex() == index) {
            n++;
            if (v->m_PlayCount != voice->m_PlayCount && v->m_SlotSerial > serial) {
                found = v;
                serial = v->m_SlotSerial;
            }
        }
    }
    count = n;
    return found;
}

/** How many playing voices play data `index` (only the started ones if `started`). */
inline s32 CountSameData(Slot* slot, const s32& index, bool started) {
    s32 count = 0;
    for (Voice* v = slot->m_Voices.Front(); v != nullptr; v = v->m_SlotNode.next) {
        if ((started ? IsStarted(v) : IsPlaying(v)) && v->GetDataGroupIndex() == index) {
            count++;
        }
    }
    for (SeqVoice* v = slot->m_SeqVoices.Front(); v != nullptr; v = v->m_SlotSubNode.next) {
        if ((started ? IsStarted(v) : IsPlaying(v)) && v->GetDataGroupIndex() == index) {
            count++;
        }
    }
    return count;
}

/**
 * The oldest playing voice (started, if `started`) of data `index` that is not of `voice`'s play
 * request.
 */
inline Voice* FindOldestSameData(Slot* slot, Voice* voice, const s32& index, bool started) {
    u64 serial = ~0ull;
    Voice* found = nullptr;
    for (Voice* v = slot->m_Voices.Front(); v != nullptr; v = v->m_SlotNode.next) {
        if ((started ? IsStarted(v) : IsPlaying(v)) && v->GetDataGroupIndex() == index && v->m_PlayCount != voice->m_PlayCount &&
            v->m_SlotSerial < serial) {
            found = v;
            serial = v->m_SlotSerial;
        }
    }
    for (SeqVoice* v = slot->m_SeqVoices.Front(); v != nullptr; v = v->m_SlotSubNode.next) {
        if ((started ? IsStarted(v) : IsPlaying(v)) && v->GetDataGroupIndex() == index && v->m_PlayCount != voice->m_PlayCount &&
            v->m_SlotSerial < serial) {
            found = v;
            serial = v->m_SlotSerial;
        }
    }
    return found;
}

/**
 * The started voice of the lowest priority (the oldest of equals), `voice` itself included; how
 * many others there are.
 */
inline Voice* FindLowestPriority(Slot* slot, Voice* voice, s32& count) {
    Voice* lowest = voice;
    count = 0;
    for (Voice* v = slot->m_Voices.Front(); v != nullptr; v = v->m_SlotNode.next) {
        if (IsStarted(v) && v->m_PlayCount != lowest->m_PlayCount) {
            count++;
            if (v->GetPriority() < lowest->GetPriority()) {
                lowest = v;
            } else if (v->GetPriority() == lowest->GetPriority() && v->m_SlotSerial < lowest->m_SlotSerial) {
                lowest = v;
            }
        }
    }
    for (SeqVoice* v = slot->m_SeqVoices.Front(); v != nullptr; v = v->m_SlotSubNode.next) {
        if (IsStarted(v) && v->m_PlayCount != lowest->m_PlayCount) {
            count++;
            if (v->GetPriority() < lowest->GetPriority()) {
                lowest = v;
            } else if (v->GetPriority() == lowest->GetPriority() && v->m_SlotSerial < lowest->m_SlotSerial) {
                lowest = v;
            }
        }
    }
    return lowest;
}

/**
 * Against the newest voice of the same data (whose decimated volume is `volume`): -1 if it started
 * too recently (`warning`), 1 if `voice` plays decimated, 0 otherwise.
 */
inline s32 Decimate(Voice* voice, Voice* newest, f32& volume, const char* warning) {
    const data::VoiceBuffer* newestData = newest->m_Data;
    f32 played = newest->GetPlayFrames();
    if (played < newestData->m_DecimationTime / g_Proxy->GetFrameMilliSeconds()) {
        g_Proxy->Print(warning, voice->m_Label);
        return -1;
    }
    if (newestData->m_DecimationRange > 0.0f &&
        newest->GetPlayFrames() < newestData->m_DecimationRange / g_Proxy->GetFrameMilliSeconds()) {
        volume = volume + (newestData->m_DecimationVolume - volume) * 0.25f;
        voice->SetDistanceVolume(volume);
        voice->SetDistanceLpf(newestData->m_DecimationLpf);
        return 1;
    }
    return 0;
}

/** The checks of IsPlayable for a plain or a sequence voice, with the warnings of its kind. */
// FAKE: always_inline: the original has copies in IsPlayable(Voice*) and IsPlayable(SeqVoice*).
__attribute__((always_inline)) inline bool CheckVoice(Slot* slot, Voice* voice, const s32& index, f32& decimationVolume,
                                                      const char* decimationWarning, const char* firstWarning,
                                                      const char* stopWarning, const char* lowStopWarning,
                                                      bool started) {
    const data::VoiceBuffer* data = voice->m_Data;
    s32 count = 0;
    if (data->m_DecimationTime > 0.0f) {
        Voice* newest = FindNewestSameData(slot, voice, index, count);
        bool decimate = false;
        if (newest != nullptr) {
            s32 result = newest->m_IsSeqVoice
                             ? Decimate(voice, newest, static_cast<SeqVoice*>(newest)->m_Info->m_DecimationVolume,
                                        "#SoundLibrary warning : SeqVoice Decimation Priority : %s\n")
                             : Decimate(voice, newest, newest->m_Info->m_DecimationVolume, decimationWarning);
            if (result < 0) {
                return false;
            }
            decimate = result != 0;
        }
        if (!decimate) {
            decimationVolume = 1.0f;
        }
    }
    if (data->m_SlotLimit >= 0) {
        if (count == 0) {
            count = CountSameData(slot, index, started);
        }
        if (count > data->m_SlotLimit) {
            if (data->m_KeepOldest != 0) {
                g_Proxy->Print(firstWarning, voice->m_Label);
                return false;
            }
            Voice* oldest = FindOldestSameData(slot, voice, index, started);
            if (oldest != nullptr) {
                g_Proxy->Print(stopWarning, oldest->m_Label);
                if (oldest->IsUseSwitch()) {
                    oldest->Stop(Fade(0.0f), false);
                } else {
                    oldest->Kill();
                }
            }
        }
    }
    s32 limit = slot->m_Data.m_VoiceLimit;
    if (limit >= 0 && slot->m_VoiceCount > limit) {
        s32 others;
        Voice* lowest = FindLowestPriority(slot, voice, others);
        if (others != 0) {
            if (lowest == voice) {
                g_Proxy->Print("#SoundLibrary warning : Slot LowPriority : %s : %d\n", voice->m_Label,
                               voice->GetPriority());
                return false;
            }
            g_Proxy->Print(lowStopWarning, lowest->m_Label, lowest->GetPriority());
            if (lowest->IsUseSwitch()) {
                lowest->Stop(Fade(0.0f), false);
            } else {
                lowest->Kill();
            }
        }
    }
    return true;
}

}  // namespace

/**
 * Whether the slot lets the voice `voice` play: not too soon after the last one of the same data,
 * and not above the limits of the data and of the slot. Stops the voice of the lowest priority to
 * make room.
 */
bool Slot::IsPlayable(Voice* voice) {
    m_Mutex.Lock();
    bool playable = CheckVoice(this, voice, voice->m_Info->m_GroupIndex, voice->m_Info->m_DecimationVolume,
                               "#SoundLibrary warning : Voice Decimation Priority : %s\n",
                               "#SoundLibrary warning : Voice First Priority : %s\n",
                               "#SoundLibrary warning : Voice Stop LowPriority : %s\n",
                               "#SoundLibrary warning : Slot Voice Stop LowPriority : %s : %d\n", true);
    m_Mutex.Unlock();
    return playable;
}

/**
 * Whether the slot lets the sequence `voice` play: not too soon after the last one of the same
 * data, and not above the limits of the data and of the slot. Stops the voice of the lowest
 * priority to make room.
 */
bool Slot::IsPlayable(SeqVoice* voice) {
    m_Mutex.Lock();
    bool playable = CheckVoice(this, voice, voice->m_Info->m_GroupIndex, voice->m_Info->m_DecimationVolume,
                               "#SoundLibrary warning : SeqVoice Decimation Priority : %s\n",
                               "#SoundLibrary warning : SeqVoice First Priority : %s\n",
                               "#SoundLibrary warning : SeqVoice Stop LowPriority : %s\n",
                               "#SoundLibrary warning : Slot SeqVoice Stop LowPriority : %s : %d\n", false);
    m_Mutex.Unlock();
    return playable;
}

/**
 * Whether the slot lets the vibration `voice` play. Vibrations compete only with each other, and
 * one that comes too soon after another of the same data is refused.
 */
bool Slot::IsPlayable(VibVoice* voice) {
    m_Mutex.Lock();
    bool playable = true;
    const data::VoiceBuffer* data = voice->m_Data;
    data::VibrationInfo* vibInfo = voice->m_VibInfo;
    s32 count = 0;
    if (data->m_DecimationTime > 0.0f) {
        u64 serial = 0;
        VibVoice* newest = nullptr;
        for (VibVoice* v = m_VibVoices.Front(); v != nullptr; v = v->m_SlotSubNode.next) {
            if (IsPlaying(v) && v->GetDataGroupIndex() == vibInfo->m_GroupIndex) {
                count++;
                if (v->m_PlayCount != voice->m_PlayCount && v->m_SlotSerial > serial) {
                    newest = v;
                    serial = v->m_SlotSerial;
                }
            }
        }
        if (newest != nullptr) {
            const data::VoiceBuffer* newestData = newest->m_Data;
            if (newest->GetPlayFrames() < newestData->m_DecimationTime / g_Proxy->GetFrameMilliSeconds()) {
                g_Proxy->Print("#SoundLibrary warning : VibVoice Decimation Priority : %s\n", voice->m_Label);
                playable = false;
                goto done;
            }
        }
    }
    if (data->m_SlotLimit >= 0) {
        if (count == 0) {
            for (VibVoice* v = m_VibVoices.Front(); v != nullptr; v = v->m_SlotSubNode.next) {
                if (IsPlaying(v) && v->GetDataGroupIndex() == vibInfo->m_GroupIndex) {
                    count++;
                }
            }
        }
        if (count > voice->m_Data->m_SlotLimit) {
            if (data->m_KeepOldest != 0) {
                g_Proxy->Print("#SoundLibrary warning : VibVoice First Priority : %s\n", voice->m_Label);
                playable = false;
                goto done;
            }
            u64 serial = ~0ull;
            VibVoice* oldest = nullptr;
            for (VibVoice* v = m_VibVoices.Front(); v != nullptr; v = v->m_SlotSubNode.next) {
                if (IsPlaying(v) && v->GetDataGroupIndex() == vibInfo->m_GroupIndex &&
                    v->m_PlayCount != voice->m_PlayCount && v->m_SlotSerial < serial) {
                    oldest = v;
                    serial = v->m_SlotSerial;
                }
            }
            if (oldest != nullptr) {
                g_Proxy->Print("#SoundLibrary warning : VibVoice Stop LowPriority : %s\n", oldest->m_Label);
                if (oldest->IsUseSwitch()) {
                    oldest->Stop(Fade(0.0f), false);
                } else {
                    oldest->Kill();
                }
                m_VibVoiceCount--;
            }
        }
    }
    if (m_Data.m_VoiceLimit >= 0 && m_VoiceCount > m_Data.m_VoiceLimit) {
        VibVoice* lowest = voice;
        s32 others = 0;
        for (VibVoice* v = m_VibVoices.Front(); v != nullptr; v = v->m_SlotSubNode.next) {
            if (IsStarted(v) && v->m_PlayCount != lowest->m_PlayCount) {
                others++;
                if (v->GetPriority() < lowest->GetPriority()) {
                    lowest = v;
                } else if (v->GetPriority() == lowest->GetPriority()) {
                    lowest = v->m_SlotSerial < lowest->m_SlotSerial ? v : lowest;
                }
            }
        }
        if (others != 0) {
            if (lowest == voice) {
                g_Proxy->Print("#SoundLibrary warning : Slot LowPriority : %s\n", voice->m_Label);
                playable = false;
                goto done;
            }
            g_Proxy->Print("#SoundLibrary warning : Slot VibVoice Stop LowPriority : %s\n", lowest->m_Label);
            if (lowest->IsUseSwitch()) {
                lowest->Stop(Fade(0.0f), false);
            } else {
                lowest->Kill();
            }
            m_VibVoiceCount--;
        }
    }
done:
    m_Mutex.Unlock();
    return playable;
}

/** The voice called `name` that `actor` plays, or null. */
Voice* Slot::FindVoice(const char* name, Actor* actor) {
    Voice* found = nullptr;
    m_Mutex.Lock();
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr; voice = voice->m_SlotSubNode.next) {
        if (voice->m_Actor.Get<Actor>() == actor && std::strcmp(voice->GetName(), name) == 0) {
            found = voice;
            goto done;
        }
    }
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr; voice = voice->m_SlotSubNode.next) {
        if (voice->m_Actor.Get<Actor>() == actor && std::strcmp(voice->GetName(), name) == 0) {
            found = voice;
            goto done;
        }
    }
    for (Voice* voice = m_Voices.Front(); voice != nullptr; voice = voice->m_SlotNode.next) {
        if (voice->m_Actor.Get<Actor>() == actor && std::strcmp(voice->GetName(), name) == 0) {
            found = voice;
            break;
        }
    }
done:
    m_Mutex.Unlock();
    return found;
}

/** The voice called `name`, or null. */
Voice* Slot::FindVoice(const char* name) {
    Voice* found = nullptr;
    m_Mutex.Lock();
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr; voice = voice->m_SlotSubNode.next) {
        if (std::strcmp(voice->GetName(), name) == 0) {
            found = voice;
            goto done;
        }
    }
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr; voice = voice->m_SlotSubNode.next) {
        if (std::strcmp(voice->GetName(), name) == 0) {
            found = voice;
            goto done;
        }
    }
    for (Voice* voice = m_Voices.Front(); voice != nullptr; voice = voice->m_SlotNode.next) {
        if (std::strcmp(voice->GetName(), name) == 0) {
            found = voice;
            break;
        }
    }
done:
    m_Mutex.Unlock();
    return found;
}

/** Lets every sound of `actor` in the slot fade out. */
void Slot::StopAllFrom(const Fade& fade, Actor* actor) {
    m_Mutex.Lock();
    for (Voice* voice = m_Voices.Front(); voice != nullptr;) {
        Voice* next = voice->m_SlotNode.next;
        voice->StopFrom(Fade(fade), actor, false);
        voice = next;
    }
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr;) {
        SeqVoice* next = voice->m_SlotSubNode.next;
        voice->StopFrom(Fade(fade), actor, false);
        voice = next;
    }
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr;) {
        VibVoice* next = voice->m_SlotSubNode.next;
        voice->StopFrom(Fade(fade), actor, false);
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Lets every sound in the slot fade out. */
void Slot::StopAll(Fade fade) {
    m_Mutex.Lock();
    for (Voice* voice = m_Voices.Front(); voice != nullptr;) {
        Voice* next = voice->m_SlotNode.next;
        voice->Stop(Fade(fade), false);
        voice = next;
    }
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr;) {
        SeqVoice* next = voice->m_SlotSubNode.next;
        voice->Stop(Fade(fade), false);
        voice = next;
    }
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr;) {
        VibVoice* next = voice->m_SlotSubNode.next;
        voice->Stop(Fade(fade), false);
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Ends every sound of `actor` in the slot without a fade. */
void Slot::KillAllFrom(Actor* actor) {
    m_Mutex.Lock();
    for (Voice* voice = m_Voices.Front(); voice != nullptr;) {
        Voice* next = voice->m_SlotNode.next;
        voice->KillFrom(actor);
        voice = next;
    }
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr;) {
        SeqVoice* next = voice->m_SlotSubNode.next;
        voice->KillFrom(actor);
        voice = next;
    }
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr;) {
        VibVoice* next = voice->m_SlotSubNode.next;
        voice->KillFrom(actor);
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Ends every sound in the slot without a fade. */
void Slot::KillAll() {
    m_Mutex.Lock();
    for (Voice* voice = m_Voices.Front(); voice != nullptr;) {
        Voice* next = voice->m_SlotNode.next;
        voice->Kill();
        voice = next;
    }
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr;) {
        SeqVoice* next = voice->m_SlotSubNode.next;
        voice->Kill();
        voice = next;
    }
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr;) {
        VibVoice* next = voice->m_SlotSubNode.next;
        voice->Kill();
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Mutes every sound in the slot over `fade` milliseconds. */
void Slot::Mute(f32 fade, bool force) {
    m_Mutex.Lock();
    for (Voice* voice = m_Voices.Front(); voice != nullptr;) {
        Voice* next = voice->m_SlotNode.next;
        voice->Mute(fade, force);
        voice = next;
    }
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr;) {
        SeqVoice* next = voice->m_SlotSubNode.next;
        voice->Mute(fade, force);
        voice = next;
    }
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr;) {
        VibVoice* next = voice->m_SlotSubNode.next;
        voice->Mute(fade, force);
        voice = next;
    }
    m_Mutex.Unlock();
}

/**
 * Takes Mute back for the plain voices and the vibrations of the slot; its sequences stay muted.
 */
void Slot::ResumeMute(f32 fade) {
    m_Mutex.Lock();
    for (Voice* voice = m_Voices.Front(); voice != nullptr;) {
        Voice* next = voice->m_SlotNode.next;
        voice->ResumeMute(fade);
        voice = next;
    }
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr;) {
        VibVoice* next = voice->m_SlotSubNode.next;
        voice->ResumeMute(fade);
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Pauses every sound in the slot over `fade` milliseconds. */
void Slot::Pause(f32 fade) {
    m_Mutex.Lock();
    for (Voice* voice = m_Voices.Front(); voice != nullptr;) {
        Voice* next = voice->m_SlotNode.next;
        voice->Pause(fade, false);
        voice = next;
    }
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr;) {
        SeqVoice* next = voice->m_SlotSubNode.next;
        voice->Pause(fade, false);
        voice = next;
    }
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr;) {
        VibVoice* next = voice->m_SlotSubNode.next;
        voice->Pause(fade, false);
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Lets every paused sound in the slot go on. */
void Slot::ResumePause(f32 fade) {
    m_Mutex.Lock();
    for (Voice* voice = m_Voices.Front(); voice != nullptr;) {
        Voice* next = voice->m_SlotNode.next;
        voice->ResumePause(fade);
        voice = next;
    }
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr;) {
        SeqVoice* next = voice->m_SlotSubNode.next;
        voice->ResumePause(fade);
        voice = next;
    }
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr;) {
        VibVoice* next = voice->m_SlotSubNode.next;
        voice->ResumePause(fade);
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Turns every sound in the slot down to `rate` of its volume over `fade` milliseconds. */
void Slot::Silent(f32 rate, f32 fade) {
    m_Mutex.Lock();
    for (Voice* voice = m_Voices.Front(); voice != nullptr;) {
        Voice* next = voice->m_SlotNode.next;
        voice->ApplySilent(rate, Fade(fade));
        voice = next;
    }
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr;) {
        SeqVoice* next = voice->m_SlotSubNode.next;
        voice->ApplySilent(rate, Fade(fade));
        voice = next;
    }
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr;) {
        VibVoice* next = voice->m_SlotSubNode.next;
        voice->ApplySilent(rate, Fade(fade));
        voice = next;
    }
    m_Mutex.Unlock();
}

/** Whether `actor` plays a voice in the slot. */
bool Slot::IsActiveFrom(Actor* actor) {
    bool active = false;
    m_Mutex.Lock();
    for (Voice* voice = m_Voices.Front(); voice != nullptr;) {
        Voice* next = voice->m_SlotNode.next;
        if (voice->IsActiveFrom(actor)) {
            active = true;
            goto done;
        }
        voice = next;
    }
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr;) {
        SeqVoice* next = voice->m_SlotSubNode.next;
        if (voice->IsActiveFrom(actor)) {
            active = true;
            goto done;
        }
        voice = next;
    }
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr;) {
        VibVoice* next = voice->m_SlotSubNode.next;
        if (voice->IsActiveFrom(actor)) {
            active = true;
            break;
        }
        voice = next;
    }
done:
    m_Mutex.Unlock();
    return active;
}

/** How many voices of the slot play the data called `name`. */
s32 Slot::CountVoice(const char* name) {
    m_Mutex.Lock();
    s32 count = 0;
    for (Voice* voice = m_Voices.Front(); voice != nullptr; voice = voice->m_SlotNode.next) {
        if (std::strcmp(voice->m_SubLabel, name) == 0) {
            count++;
        }
    }
    for (SeqVoice* voice = m_SeqVoices.Front(); voice != nullptr;) {
        SeqVoice* next = voice->m_SlotSubNode.next;
        count += voice->CountLabel(name);
        voice = next;
    }
    for (VibVoice* voice = m_VibVoices.Front(); voice != nullptr; voice = voice->m_SlotSubNode.next) {
        if (std::strcmp(voice->m_SubLabel, name) == 0) {
            count++;
        }
    }
    m_Mutex.Unlock();
    return count;
}

/** The volume of the slot with those of the slots above it and its action sets. */
f32 Slot::CalcVolume() const {
    f32 volume = Param::CalcVolume() * m_Data.m_Volume;
    if (Slot* parent = m_Parent.Get<Slot>()) {
        volume *= parent->CalcVolume();
    }
    f32 actions[EVENT_SET_COUNT];
    for (s32 i = 0; i < EVENT_SET_COUNT; i++) {
        if (m_ActionSets[i].isValid()) {
            actions[i] = m_ActionSets[i].Get<evt::ActionSet>()->GetVolume();
            m_ActionVolumes[i].Set(actions[i], 0.0f);
            m_ActionVolumes[i].Set(1.0f, 500.0f);
        } else {
            actions[i] = m_ActionVolumes[i].m_Value;
        }
    }
    volume *= actions[0];
    volume *= actions[1];
    volume *= actions[2];
    volume *= actions[3];
    return volume;
}

/** The pan of the slot and the slots above it. */
f32 Slot::CalcPan() const {
    f32 pan = Param::CalcPan();
    if (Slot* parent = m_Parent.Get<Slot>()) {
        pan += parent->CalcPan();
    }
    return pan;
}

/** The surround pan of the slot and the slots above it. */
f32 Slot::CalcSpan() const {
    f32 span = Param::CalcSpan();
    if (Slot* parent = m_Parent.Get<Slot>()) {
        span += parent->CalcSpan();
    }
    return span;
}

/** The pitch of the slot and the slots above it. */
f32 Slot::CalcPitch() const {
    f32 pitch = Param::CalcPitch();
    if (Slot* parent = m_Parent.Get<Slot>()) {
        pitch += parent->CalcPitch();
    }
    return pitch;
}

/** The low-pass value of the slot, the slots above it and its action sets. */
f32 Slot::CalcLpf() const {
    f32 lpf = Param::CalcLpf() + m_Data.m_Lpf;
    if (Slot* parent = m_Parent.Get<Slot>()) {
        lpf += parent->CalcLpf();
    }
    for (s32 i = 0; i < EVENT_SET_COUNT; i++) {
        if (m_ActionSets[i].isValid()) {
            lpf += m_ActionSets[i].Get<evt::ActionSet>()->GetLpf();
        }
    }
    return lpf;
}

/** The high-pass value of the slot, the slots above it and its action sets. */
f32 Slot::CalcHpf() const {
    f32 hpf = Param::CalcHpf() + m_Data.m_Hpf;
    if (Slot* parent = m_Parent.Get<Slot>()) {
        hpf += parent->CalcHpf();
    }
    for (s32 i = 0; i < EVENT_SET_COUNT; i++) {
        if (m_ActionSets[i].isValid()) {
            hpf += m_ActionSets[i].Get<evt::ActionSet>()->GetBiquad();
        }
    }
    return hpf;
}

/** The biquad filter value of the slot and the slots above it. */
f32 Slot::CalcBiquad() const {
    f32 biquad = Param::CalcBiquad();
    if (Slot* parent = m_Parent.Get<Slot>()) {
        biquad += parent->CalcBiquad();
    }
    return biquad;
}

/** What the slot sends to the first effect bus, with the slots above it and its action sets. */
f32 Slot::CalcSendAuxA() const {
    f32 send = Param::CalcSendAuxA();
    if (Slot* parent = m_Parent.Get<Slot>()) {
        send += parent->CalcSendAuxA();
    }
    for (s32 i = 0; i < EVENT_SET_COUNT; i++) {
        if (m_ActionSets[i].isValid()) {
            send += m_ActionSets[i].Get<evt::ActionSet>()->GetSendAuxA();
        }
    }
    return send;
}

/** What the slot and the slots above it send to the second effect bus. */
f32 Slot::CalcSendAuxB() const {
    f32 send = Param::CalcSendAuxB();
    if (Slot* parent = m_Parent.Get<Slot>()) {
        send += parent->CalcSendAuxB();
    }
    return send;
}

/** What the slot and the slots above it send to the third effect bus. */
f32 Slot::CalcSendAuxC() const {
    f32 send = Param::CalcSendAuxC();
    if (Slot* parent = m_Parent.Get<Slot>()) {
        send += parent->CalcSendAuxC();
    }
    return send;
}

/** Whether this slot or a parent uses the filter. */
bool Slot::IsFilterActive() const {
    bool active = m_Data.m_UseFilter > 0;
    if (Slot* parent = m_Parent.Get<Slot>()) {
        active |= parent->IsFilterActive();
    }
    return active;
}

}  // namespace snd
