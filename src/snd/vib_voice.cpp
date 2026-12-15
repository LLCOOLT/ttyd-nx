#include "snd/vib_voice.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "snd/actor.h"
#include "snd/data/voice_data.h"
#include "snd/evt/evt.h"
#include "snd/evt/trigger.h"
#include "snd/file_manager.h"
#include "snd/game.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/seq_voice.h"
#include "snd/slot.h"
#include "snd/sound_signal.h"
#include "snd/target/base.h"
#include "snd/vibration_group.h"
#include "snd/target/base_nx.h"

namespace snd {

// 0x710005725c
VibVoice::~VibVoice() {
    StopNow();
    if (m_OwnsActor && m_Actor.isValid()) {
        m_Owner->ReleaseActor(m_Actor, false);
        m_Actor.clear();
    }
    if (m_Buffer != nullptr) {
        m_Owner->m_VibrationBuffers.FreeIndexFirst(m_Buffer);
        m_Buffer = nullptr;
    }
    if (m_File.isValid()) {
        m_Owner->m_FileManager->CloseFile(m_File);
        m_File.clear();
    }
    if (m_Player != nullptr) {
        // FIXME: VibrationPlayer is this file's view of the TargetVibration the proxy made.
        g_Proxy->DestroyVibration(reinterpret_cast<TargetVibration*>(m_Player));
        m_Player = nullptr;
    }
}

// 0x7100057448: the deleting destructor of VibVoice, from the one above.

// 0x71000573d0
void VibVoice::StopNow() {
    if (m_Stopped) {
        return;
    }
    m_Parent.clear();
    SetStopped();
    m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_DONE;
    if (m_Player->IsPlaying()) {
        m_Player->Stop();
    }
}

// 0x71000574bc
void VibVoice::Release() { m_Slot.Get<Slot>()->RemoveVoice(this); }

// 0x71000574f0
void VibVoice::Update() { UpdateVoice(false); }

// 0x7100057500
void VibVoice::ReleaseIfStopped() {
    if (!m_Stopped) {
        return;
    }
    // A file still loading is waited for.
    if (m_File.isValid() && !m_File.Get<TargetFile>()->IsLoaded()) {
        return;
    }
    Release();
}

// 0x7100057564
void VibVoice::UpdateParam(f32 frames) {
    if (m_Stopped || m_State == VOICE_STATE_CREATED || m_Muted || m_Paused || m_Paused2) {
        return;
    }
    if (!IsEnvelopeEnd() && m_Data->m_MaxTime >= 0.0f) {
        f32 played = GetPlayFrames();
        f32 limit = m_Data->m_MaxTime / g_Proxy->GetFrameMilliSeconds();
        if (played >= limit) {
            m_TimeOver = true;
            StopRelease(0.0f, false);
            return;
        }
    }
    Param::UpdateAfterDelay(frames);
}

// 0x7100057664
void VibVoice::StopRelease(f32 time, bool force) {
    if (m_State < VOICE_STATE_PLAYING) {
        StopNow();
        return;
    }
    if (m_Stopped || IsEnvelopeRelease() || IsEnvelopeStopped() || IsEnvelopeDone()) {
        return;
    }
    // FAKE: main forms the envelope's address (kept in a saved register across the frame-time
    // calls) before materialising the state; no code (docs/FAKES.md).
    Fade::CtrlTypeAHDSR* envelope = &m_Envelope;
    FAKE_VALUE_VOLATILE(envelope);
    Fade::CtrlTypeAHDSR::State state = Fade::CtrlTypeAHDSR::STATE_RELEASE;
    FAKE_VALUE_VOLATILE(state);
    m_Envelope.m_State = state;
    if (force || time / g_Proxy->GetFrameMilliSeconds() >
                     m_Data->m_Envelope.m_ReleaseTime / g_Proxy->GetFrameMilliSeconds()) {
        envelope->SetRelease(time);
    }
}

// An amplitude the player takes: from 0 to 128.
static inline f32 ClampAmplitude(f32 amplitude) {
    if (amplitude >= 0.0f) {
        if (amplitude > 128.0f) {
            amplitude = 128.0f;
        }
    } else {
        amplitude = 0.0f;
    }
    return amplitude;
}

// 0x71000577a4
bool VibVoice::UpdateVoice(bool start) {
    if (m_Owner == nullptr || m_Stopped) {
        return false;
    }
    if (m_Invalid) {
        StopNow();
        return false;
    }

    // Follows the actor's position and velocity.
    Actor* actor = m_Actor.Get<Actor>();
    if (actor != nullptr) {
        if (!m_OwnsActor || actor->m_Following) {
            SetPos(actor->GetPos());
            SetVelocity(actor->GetVelocity());
        } else {
            SetVelocity(actor->GetVelocity());
        }
        m_Owner->UpdateVelocity(this);
    }

    if (start && GetDelay() <= 0.0f) {
        if (!IsSlotActive()) {
            StopNow();
            return false;
        }
        if (IsAutoStop() && AutoStopOutOfRange()) {
            return false;
        }
    }

    // Loads the vibration file and hands it to the player.
    if (m_State == VOICE_STATE_CREATED) {
        LoadVibration();
        m_State = VOICE_STATE_LOADING;
    }
    if (m_State == VOICE_STATE_LOADING) {
        if (m_Buffer->m_FileName[0] != '\0' && !m_Cached) {
            if (!m_File.isValid() || !m_File.Get<TargetFile>()->IsLoaded()) {
                goto loaded; // Still loading.
            }
            m_FileData = static_cast<const VibrationFile*>(m_File.Get<TargetFile>()->GetData());
            m_FileSize = m_File.Get<TargetFile>()->GetSize();
            m_Caching = false;
            m_Cached = true;
        }
        m_State = VOICE_STATE_STARTING;
    }
loaded:
    switch (m_State) {
    case VOICE_STATE_STARTING:
        if (m_Buffer->m_FileName[0] != '\0' && m_FileData != nullptr) {
            const VibrationFile* file = m_FileData;
            s32 offset = file->m_DataOffset;
            if (file->m_Type == VibrationFile::TYPE_LOOP) {
                const void* loop = file->At(file->m_LoopOffset);
                m_Player->SetVibration(file->At(offset), file->m_DataSize, loop, file->m_LoopSize);
            } else {
                // A one-shot vibration loops its whole data.
                const void* data = file->At(offset);
                m_Player->SetVibration(data, file->m_DataSize, data, file->m_DataSize);
            }
        }
        m_State = VOICE_STATE_STARTED;
        // fallthrough
    case VOICE_STATE_STARTED:
        if (!m_Caching) {
            if (!m_Prepared) {
                m_Preparing = false;
                m_Prepared = true;
            }
            if (!m_WaitStart) {
                m_State = VOICE_STATE_PREPARED;
            }
        }
        break;
    }

    if (IsPositionVolume() && actor != nullptr) {
        UpdatePositionVolume(actor);
    }

    // The volume and the pan become the two amplitudes, the pitch the frequency ratio.
    Manager* owner = m_Owner;
    f32 volume = CalcVolume() * owner->m_VibrationVolume;
    s32 mode = g_Proxy->GetTvOutputMode();
    const f32* scale = nullptr;
    if (mode == 1) {
        scale = &owner->m_VibrationModeVolume[0];
    } else if (mode == 2) {
        scale = &owner->m_VibrationModeVolume[1];
    }
    if (scale != nullptr) {
        volume *= *scale;
    }
    f32 pan = CalcPan();
    if (pan != pan) {
        pan = 0.0f;
    } else if (pan < -2.0f) {
        pan = -2.0f;
    } else if (pan > 2.0f) {
        pan = 2.0f;
    }
    f32 semitones = CalcPitch() * 12.0f;
    f32 fraction = semitones - static_cast<s32>(semitones);
    s32 index = static_cast<s32>(semitones);
    if (index < -84) {
        index = -84;
    }
    if (index > 84) {
        index = 84;
    }
    // The ratio of the whole semitone and the two around the fraction.
    s32 entry = index + 84;
    f32 from, to, ratio;
    if (fraction > 0.0f) {
        s32 next = entry >= 168 ? 168 : entry + 1;
        from = g_SemitoneRatios[entry];
        to = g_SemitoneRatios[next];
        ratio = from;
    } else {
        s32 prev = index < -83 ? 0 : entry - 1;
        from = g_SemitoneRatios[prev];
        to = g_SemitoneRatios[entry];
        ratio = to;
    }
    f32 pitch = ratio + fraction * (to - from);
    f32 low, high;
    if (pan < 0.0f) {
        low = 1.0f;
        if (pan < -1.0f) {
            high = 0.0f;
        } else {
            high = pan + 1.0f;
        }
    } else {
        high = 1.0f;
        if (pan > 1.0f) {
            low = 0.0f;
        } else {
            low = 1.0f - pan;
        }
    }
    if (start) {
        m_Player->SetAmplitudeLow(0.0f);
        m_Player->SetAmplitudeHigh(0.0f);
        m_Player->SetPitch(0.0f);
    } else {
        m_Player->SetAmplitudeLow(ClampAmplitude(volume * low));
        m_Player->SetAmplitudeHigh(ClampAmplitude(volume * high));
        m_Player->SetPitch(pitch);
    }
    m_Player->Update();

    if (m_Muted || m_Paused || m_Paused2 || start) {
        return true;
    }

    if (m_State == VOICE_STATE_PREPARED && GetDelay() <= 0.0f) {
        if (!IsSlotActive()) {
            StopNow();
            return false;
        }
        if (IsAutoStop() && AutoStopOutOfRange()) {
            return false;
        }
        if (!IsNoPlayList()) {
            m_Owner->AddPlayHistory(m_SubLabel, false, true, m_Invalid);
        }
        UpdateAfterDelay(0.0f);
        StartVibration();
        m_State = VOICE_STATE_PLAYING;
        UpdateVibration();
    } else if (m_State == VOICE_STATE_PLAYING) {
        UpdateVibration();
    } else {
        return true;
    }

    // Stops once its time is over, or once the envelope and the player are done.
    bool done;
    if (m_Data->m_MaxTime >= 0.0f) {
        if (IsEnvelopeEnd()) {
            goto check_active;
        }
        done = m_TimeOver;
    } else {
    check_active:
        done = (m_Data->m_NoSound == 0 || m_Data->m_Loop == 0 || IsEnvelopeEnd()) &&
               (IsEnvelopeDone() || !IsActive());
    }
    if (done) {
        StopNow();
        return false;
    }
    if (IsAutoStop() && AutoStopOutOfRange()) {
        return false;
    }
    return true;
}

// 0x7100057e84
bool VibVoice::AutoStopOutOfRange() {
    Actor* actor = m_Actor.Get<Actor>();
    if (actor != nullptr) {
        f32 x, y, z;
        f32 lx, ly, lz;
        actor->GetVelocity(x, y, z);
        Listener* listener = m_Owner->GetListenerHandle(actor->m_Target->m_Index).Get<Listener>();
        listener->GetPos(lx, ly, lz);
        f32 distance = fnd::Distance(x, y, z, lx, ly, lz);
        if (distance > GetDistance()) {
            g_Proxy->Print("#SoundLibrary warning : VibVoice AutoStop Out of range : %s\n", m_Label);
            StopNow();
            return true;
        }
    }
    return false;
}

// 0x7100057fdc
void VibVoice::LoadVibration() {
    if (m_Buffer->m_FileName[0] == '\0') {
        return;
    }
    // FIXME: FindVibration hands the file back as bytes; m_FileData reads it as a VibrationFile.
    if (m_Owner->m_VibrationGroup->FindVibration(m_Buffer->m_FileName,
                                                 reinterpret_cast<const u8**>(&m_FileData),
                                                 &m_FileSize)) {
        m_Caching = false;
        m_Cached = true;
        return;
    }
    char path[0x80];
    Sprintf(path, sizeof(path), "%s%s.bnvib.bin", g_Proxy->GetVibrationDirectory(),
            m_Buffer->m_FileName);
    m_File = m_Owner->m_FileManager->OpenFile(path, 0x20);
    m_File.Get<TargetFile>()->Load();
    m_Caching = true;
}

// 0x71000580b8
void VibVoice::StartVibration() {
    if (m_Buffer->m_FileName[0] == '\0' || m_Caching) {
        return;
    }
    if (!m_Prepared) {
        m_Preparing = false;
        m_Prepared = true;
    }
    m_Player->Play();
}

// 0x7100058100
void VibVoice::UpdateVibration() {
    if (m_Buffer->m_FileName[0] == '\0' || m_Caching) {
        return;
    }
    if (!m_Prepared) {
        m_Preparing = false;
        m_Prepared = true;
    }
    if (m_StartDelay > 0 && --m_StartDelay == 0) {
        m_Player->OnStartDelay();
    }
    if (m_StopDelay > 0 && --m_StopDelay == 0) {
        m_Player->OnStopDelay();
    }
}

// 0x7100058190
bool VibVoice::IsSlotActive() { return m_Slot.Get<Slot>()->IsPlayable(this); }

// 0x71000581c4
f32 VibVoice::GetDistance() const { return m_Distance; }

// 0x71000581cc
void VibVoice::StopFrom(Fade fade, Actor* actor, bool force) {
    if (m_Actor.Get<Actor>() != actor) {
        return;
    }
    StopFade(fade, force);
}

// 0x7100058234
void VibVoice::StopFade(const Fade& fade, bool force) {
    if (m_State < VOICE_STATE_PLAYING) {
        StopNow();
        return;
    }
    if (m_Stopped || IsEnvelopeRelease() || IsEnvelopeStopped() || IsEnvelopeDone()) {
        return;
    }
    m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_RELEASE;
    m_Envelope.SetRelease(Fade(fade), force);
}

// 0x710005833c
void VibVoice::Stop(Fade fade, bool force) { StopFade(fade, force); }

// 0x7100058344
void VibVoice::KillFrom(Actor* actor) {
    if (m_Actor.Get<Actor>() == actor) {
        StopNow();
    }
}

// 0x71000583d0
void VibVoice::Kill() { StopNow(); }

// The player has one mute switch, toggled; pausing and the second pause share its pause.

// 0x7100058438
void VibVoice::MuteFrom(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        Mute(fade, false);
    }
}

// 0x71000584ac
void VibVoice::Mute(f32 fade, bool force) {
    if (m_Stopped || m_Muted) {
        return;
    }
    m_Player->ToggleMute();
    m_Muted = true;
}

// 0x71000584fc
void VibVoice::ResumeMuteFrom(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        ResumeMute(fade);
    }
}

// 0x710005856c
void VibVoice::ResumeMute(f32 fade) {
    if (m_Stopped || !m_Muted) {
        return;
    }
    m_Muted = false;
    m_Player->ToggleMute();
}

// 0x7100058594
void VibVoice::PauseFrom(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        Pause(fade, false);
    }
}

// 0x7100058608
void VibVoice::Pause(f32 fade, bool force) {
    if (m_Stopped || m_Paused) {
        return;
    }
    m_Paused = true;
    if (!m_Paused2) {
        m_Player->Pause();
    }
}

// 0x710005863c
void VibVoice::ResumePauseFrom(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        ResumePause(fade);
    }
}

// 0x71000586ac
void VibVoice::ResumePause(f32 fade) {
    if (m_Stopped || !m_Paused) {
        return;
    }
    m_Paused = false;
    if (!m_Paused2) {
        m_Player->Resume();
    }
}

// 0x71000586dc
void VibVoice::Pause2From(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        Pause2(fade, false);
    }
}

// 0x7100058750
void VibVoice::Pause2(f32 fade, bool force) {
    if (m_Stopped || m_Paused2) {
        return;
    }
    m_Paused2 = true;
    if (!m_Paused) {
        m_Player->Pause();
    }
}

// 0x7100058784
void VibVoice::ResumePause2From(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        ResumePause2(fade);
    }
}

// 0x71000587f4
void VibVoice::ResumePause2(f32 fade) {
    if (m_Stopped || !m_Paused2) {
        return;
    }
    m_Paused2 = false;
    if (!m_Paused) {
        m_Player->Resume();
    }
}

// 0x7100058824
bool VibVoice::IsActiveFrom(Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        if (m_Data->m_MaxTime >= 0.0f && !IsEnvelopeRelease() && !IsEnvelopeStopped() &&
            !IsEnvelopeDone()) {
            if (!m_TimeOver) {
                return true;
            }
        } else {
            if (static_cast<u32>(m_State - VOICE_STATE_CREATED) <
                VOICE_STATE_PLAYING - VOICE_STATE_CREATED) {
                return true;
            }
            if (m_Data->m_NoSound != 0 && m_Data->m_Loop != 0) {
                return true;
            }
            if (m_StartDelay > 0) {
                return true;
            }
            if (m_StopDelay > 0) {
                return true;
            }
            if (m_Player->IsPlaying()) {
                return true;
            }
        }
    }
    return false;
}

// 0x710005895c
bool VibVoice::IsActive() { return IsActiveFrom(m_Actor.Get<Actor>()); }

// 0x7100058998
bool VibVoice::IsMuted() const { return m_Muted; }

// 0x71000589a0
bool VibVoice::IsPaused() const { return m_Paused; }

// 0x71000589a8
f32 VibVoice::CalcVolume() const {
    VibVoice* self = const_cast<VibVoice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    Actor* actor = self->m_Actor.Get<Actor>();
    if (actor != nullptr && !actor->m_Active) {
        return 0.0f;
    }
    if (m_Invalid) {
        return 0.0f;
    }
    f32 volume = Param::CalcVolume() * m_Data->m_Volume;
    if (!g_Proxy->IsMonoOutput()) {
        s32 mode = g_Proxy->GetOutputMode();
        if (mode == 1) {
            volume *= m_Data->m_ModeVolume[0];
        } else if (mode == 2) {
            volume *= m_Data->m_ModeVolume[1];
        }
    }
    Slot* slot = self->m_Slot.Get<Slot>();
    if (slot != nullptr) {
        volume *= slot->CalcVolume();
    }
    if (Slot* subSlot = self->m_SubSlot.Get<Slot>()) {
        volume *= subSlot->CalcVolume();
    }
    if (Slot* subSlot = self->m_SubSlot2.Get<Slot>()) {
        volume *= subSlot->CalcVolume();
    }
    if (actor != nullptr) {
        volume *= actor->CalcVolume();
    }
    // Half of the volume, unless the parent already took half of its own.
    SeqVoice* parent = self->m_Parent.Get<SeqVoice>();
    if (parent != nullptr) {
        if (parent->m_Prepared) {
            volume *= parent->CalcVibrationVolume(slot);
        }
        if (IsHalfParentVolume() && !parent->IsHalfParentVolume()) {
            volume *= 0.5f;
        }
    } else if (IsHalfParentVolume()) {
        volume *= 0.5f;
    }
    return volume;
}

// 0x7100058bb8
f32 VibVoice::CalcPan() const {
    VibVoice* self = const_cast<VibVoice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    f32 pan = Param::CalcPan() + m_Data->m_Pan;
    if (SeqVoice* parent = self->m_Parent.Get<SeqVoice>()) {
        pan += parent->CalcTotalPan();
    }
    return pan;
}

// 0x7100058c80
f32 VibVoice::CalcPitch() const {
    VibVoice* self = const_cast<VibVoice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    f32 pitch = Param::CalcPitch() + m_Data->m_Pitch;
    if (Slot* slot = self->m_Slot.Get<Slot>()) {
        pitch += slot->CalcPitch();
    }
    if (Slot* slot = self->m_SubSlot.Get<Slot>()) {
        pitch += slot->CalcPitch();
    }
    if (Slot* slot = self->m_SubSlot2.Get<Slot>()) {
        pitch += slot->CalcPitch();
    }
    if (SeqVoice* parent = self->m_Parent.Get<SeqVoice>()) {
        pitch += parent->CalcTotalPitch();
    }
    return pitch;
}

// 0x7100058d7c
s32 VibVoice::GetDataType() const { return m_VibrationInfo->m_Type; }

// 0x7100058d88
s32 VibVoice::GetDataIndex() const { return m_VibrationInfo->m_Index; }

// 0x7100058d94: VibVoice::GetRuntimeTypeInfo, from SND_RUNTIME_TYPEINFO in snd/vib_voice.h.

// 0x7100058e84
f32 Voice::GetStopTime() const { return m_StopTime; }

// 0x7100058e8c
void Voice::SetFlags(u32 flags) { m_Flags = flags; }

// 0x7100058e94
void Voice::OnFlags(u32 flags) { m_Flags |= flags; }

// 0x7100058ea4
void Voice::OffFlags(u32 flags) { m_Flags &= ~flags; }

// 0x7100058eb4
void Voice::SetHold(bool hold) { m_Hold = hold; }

// A handle to the parent voice, cleared index first.
static inline Handle ParentHandle(VoiceBase* parent) {
    Handle handle;
    handle.Invalidate();
    if (parent != nullptr) {
        handle.Set(parent);
    }
    return handle;
}

// 0x7100058ec0
VoiceBase::VoiceBase(Manager* owner, const char* name, bool restart, u32 playFlags,
                     VoiceBase* parent, s32 userId)
    // The gaps between the members are cleared too (the stores of main cover them).
    : Obj(owner, name), m_PlayCount(0), pad_8a8(), m_Data(nullptr), m_Info(nullptr), m_Sound(nullptr),
      m_StreamCache(nullptr), m_Label(nullptr), m_SubLabel(nullptr), m_StartInfo(nullptr),
      m_SoundId(-1), m_ArchiveId(0), m_ArchiveData(nullptr), m_StartResult(-1),
      m_Distance(0.0f), m_Restart(restart), m_State(VOICE_STATE_NONE), m_Slot(), m_SubSlot(),
      m_SubSlot2(), m_Actor(), m_Parent(ParentHandle(parent)), m_Signal(), m_SlotSerial(0), m_Stopped(false),
      m_OwnsActor(false), m_ForcePosition(false), m_HasParent(false), m_NoSwitch(false),
      m_SetUp(false), m_WaitStart(false), pad_977(), m_Invalid(false), m_TimeOver(false), m_Hold(false),
      m_UpdateRequested(false), m_Caching(false), m_Cached(false), m_Preparing(false),
      m_Prepared(false), m_SkipTime(0), m_Muted(false), m_Paused(false), m_MutePending(false),
      m_PausePending(false), m_Paused2(false), m_Switches(),
      m_UseVelocity(false), m_PlayFlags(playFlags), m_UserParam(0), m_PendingUserParam(0),
      m_UserId(userId), m_StopTime(0.0f), m_Flags(0), m_Mutex(), m_BiquadType(0), m_EffectSignal(),
      m_Event(), m_EventVolume(1.0f, 1.0f, 0.0f), m_Link(), m_LinkActive(false) {
    m_Data = m_Owner->m_VoiceBuffers.Alloc();
    m_HasParent = m_Parent.isValid();
}

// 0x7100059058
void Voice::PrintStartError(s32 result, const char* name) {
    switch (result) {
    case 0:
        break;
    case 1:
        g_Proxy->PrintError("#SoundLibrary error : LowPriority : %s\n", name);
        break;
    case 2:
        g_Proxy->PrintError("#SoundLibrary error : InvalidLabelString : %s\n", name);
        break;
    case 3:
        g_Proxy->PrintError("#SoundLibrary error : InvalidSoundId : %s\n", name);
        break;
    case 6:
        g_Proxy->PrintError("#SoundLibrary error : NotSequenceLoaded : %s\n", name);
        break;
    case 7:
        g_Proxy->PrintError("#SoundLibrary error : NotBankLoaded : %s\n", name);
        break;
    case 8:
        g_Proxy->PrintError("#SoundLibrary error : NotWsdLoaded : %s\n", name);
        break;
    case 9:
        g_Proxy->PrintError("#SoundLibrary error : NotWarcLoaded : %s\n", name);
        break;
    case 10:
        g_Proxy->PrintError("#SoundLibrary error : NotEnoughPlayerHeap : %s\n", name);
        break;
    case 0x80:
        g_Proxy->PrintError("#SoundLibrary error : PlayLimitOver(%d) : %s\n",
                            g_Proxy->GetPlayLimit(), name);
        break;
    default:
        g_Proxy->PrintError("#SoundLibrary error : ErrorCode[%d] : %s\n", result, name);
        break;
    }
}

// A random index from 0 to `max` (each about as likely; `max` itself slightly less).
static inline s32 RandomIndex(s32 max) {
    f32 r = static_cast<f32>(rand()) * (1.0f / 2147483648.0f);
    r = (static_cast<f32>(max) + 0.9f) * r;
    return static_cast<s32>(r);
}

// 0x71000591b0
void Voice::Initialize(const PlayParam& param) {
    // A voice that restarts has its sound's data loaded now.
    if (m_Restart && m_SoundId != -1 && !m_Invalid && m_ArchiveData == nullptr) {
        target::g_Target->LoadData(m_SoundId, m_ArchiveId);
    }
    m_Distance = CalcMaxDistance();

    SetRandomVolume(m_Data->m_RandomVolume[0], m_Data->m_RandomVolume[1]);
    SetRandomPan(m_Data->m_RandomPan[0], m_Data->m_RandomPan[1]);
    SetRandomSpan(m_Data->m_RandomSpan[0], m_Data->m_RandomSpan[1]);
    SetRandomPitch(m_Data->m_RandomPitch[0], m_Data->m_RandomPitch[1]);
    SetRandomDelay(m_Data->m_RandomDelay[0], m_Data->m_RandomDelay[1]);
    SetVolumeSwing(m_Data->m_VolumeSwing[0], m_Data->m_VolumeSwing[1], m_Data->m_VolumeSwing[2],
                   m_Data->m_VolumeSwing[3]);
    SetPitchSwing(m_Data->m_PitchSwing[0], m_Data->m_PitchSwing[1], m_Data->m_PitchSwing[2],
                  m_Data->m_PitchSwing[3]);
    SetSpanSwing(m_Data->m_SpanSwing[0], m_Data->m_SpanSwing[1], m_Data->m_SpanSwing[2],
                 m_Data->m_SpanSwing[3]);

    SetFadeVolume(0.0f, Fade(0.0f));
    SetBaseVolume(param.m_Volume + m_RandomVolume);
    SetFadeVolume(1.0f, param.m_Fade);
    SetPan(m_RandomPan, 0.0f);
    SetSpan(m_RandomSpan, 0.0f);
    SetPitch(m_RandomPitch, Fade(0.0f));
    SetDelay(param.m_Delay + m_Data->m_Delay + m_RandomDelay);
    SetPriority(m_Data->m_Priority);
    SetEnvelope(m_Data->m_Envelope[0], m_Data->m_Envelope[1], m_Data->m_Envelope[2],
                m_Data->m_Envelope[3], m_Data->m_Envelope[4]);

    if (m_Data->m_EffectSignalName[0] != '\0' && !param.m_NoSlot) {
        m_EffectSignal = m_Owner->m_TriggerManager->CreateTriggerSet(m_Data->m_EffectSignalName, GetName());
        if (m_EffectSignal.isValid()) {
            evt::TriggerSet* set = m_EffectSignal.Get<evt::TriggerSet>();
            Handle self;
            self.Invalidate();  // FAKE: Invalidate() orders m_Index before m_Serial.
            self.Set(this);
            set->SetVibVoice(self);
        }
    }
    if (m_Data->m_EventName[0] != '\0' && !param.m_NoActor) {
        m_Event = m_Owner->m_ActionManager->CreateActionSet(m_Data->m_EventName, GetName());
        if (m_Event.isValid()) {
            evt::ActionSet* set = m_Event.Get<evt::ActionSet>();
            Handle self;
            self.Invalidate();  // FAKE: Invalidate() orders m_Index before m_Serial.
            self.Set(this);
            set->SetVoice(self);
        }
    }

    if (m_Data->m_Options[0] > 0) {
        switch (m_Data->m_Options[0]) {
        case 1:
            m_Switches[0].m_Fixed = true;
            break;
        case 2:
            m_Switches[1].m_Fixed = true;
            break;
        case 3:
            m_Switches[2].m_Fixed = true;
            break;
        case 4:
            m_Switches[3].m_Fixed = true;
            break;
        case 5:
            m_Switches[4].m_Fixed = true;
            break;
        }
    }
    if (m_Data->m_Options[1] > 0) {
        switch (m_Data->m_Options[1]) {
        case 1:
            m_Switches[0].m_On = true;
            break;
        case 2:
            m_Switches[1].m_On = true;
            break;
        case 3:
            m_Switches[2].m_On = true;
            break;
        case 4:
            m_Switches[3].m_On = true;
            break;
        case 5:
            m_Switches[4].m_On = true;
            break;
        }
    }

    SetFlags(g_Proxy->GetOutputChannelCount());

    if (!m_Slot.isValid() && m_Data->m_SlotName[0] != '\0') {
        m_Slot = Handle(m_Owner->FindSlot(m_Data->m_SlotName));
    }
    if (!m_Slot.isValid()) {
        Handle system = m_Owner->m_SystemSlot;
        m_Slot = system;
    }
    m_Slot.Get<Slot>()->AddVoice(this);
    if (m_Data->m_SubSlotName[0] != '\0') {
        m_SubSlot = Handle(m_Owner->FindSlot(m_Data->m_SubSlotName));
    }
    if (m_Data->m_SubSlot2Name[0] != '\0') {
        m_SubSlot2 = Handle(m_Owner->FindSlot(m_Data->m_SubSlot2Name));
    }

    if (!m_OwnsActor) {
        Actor* actor = m_Actor.Get<Actor>();
        // An actor of another archive's player cannot play the voice: it gets an actor of its
        // own that follows that one.
        if (actor != nullptr && m_ArchiveId != actor->m_Sound3DActor->m_Archive) {
            if (Actor* a = m_Owner->GetActorHandle(nullptr, m_ArchiveId, -1).Get<Actor>()) {
                Handle parent = m_Actor;
                a->m_Parent = parent;
                m_Actor = Handle(a);
                m_OwnsActor = true;
                m_ForcePosition = true;
            }
        }
    }
    if (Actor* actor = m_Actor.Get<Actor>()) {
        SetFlags(actor->GetFlags());
        actor->m_ScaleXZ = m_Data->m_ActorParamA;
        actor->m_ScaleY = m_Data->m_ActorParamB;
        if (m_OwnsActor) {
            actor->Update();
            actor->UpdateActor(g_Proxy->GetFrameMilliSeconds());
        }
    }

    // A voice of several variations (m_BaseVolume of them) plays one of them a time; the others
    // are silenced: picked at random (1), in a random order (2) or in turn (3).
    if (m_Data->m_BaseVolume > 1.0f) {
        s32 count = static_cast<s32>(m_Data->m_BaseVolume);
        bool silence = false;
        // Declared here, not in the branches: case 1's two m_PlayCount stores stay on their own paths.
        s32 index;
        s32 played;
        s32 type = m_Data->m_DelayType;
        if (type == 3) {
            played = m_Info->m_PlayCount;
            silence = played > 0;
            m_Info->m_PlayCount = played + 1;
            if (m_Info->m_PlayCount >= count) {
                m_Info->m_PlayCount = 0;
            }
        } else if (type == 2) {
            played = m_Info->m_PlayCount;
            s32 target = m_Info->m_PlayTarget;
            silence = played != target;
            m_Info->m_PlayCount = played + 1;
            if (m_Info->m_PlayCount >= count) {
                m_Info->m_PlayCount = 0;
                m_Info->m_PlayTarget = RandomIndex(count - 1);
                if (!silence && m_Info->m_PlayTarget == 0) {
                    m_Info->m_PlayTarget = count - 1;
                }
            }
        }
        // What is not silenced yet can only be by the random pick (1), unless it draws 0 after a
        // played variation. One exit for every case that plays: main's silencing stores follow the
        // pick's code (its test of the flag jumps over it).
        do {
            if (!silence) {
                if (type != 1) {
                    break;
                }
                index = RandomIndex(count - 1);
                played = m_Info->m_PlayCount;
                if (index == 0 && played >= 1) {
                    m_Info->m_PlayCount = 0;
                    break;
                }
                m_Info->m_PlayCount = played + 1;
            }
            m_Data->m_NoSound = 1;
            m_Data->m_Loop = 0;
        } while (false);
    }

    m_BiquadType = m_Data->m_BiquadType;
    if (m_Data->m_Options[11] >= 1) {
        m_Signal = m_Owner->CreateSoundSignal(GetName(), 1, 1);
        if (SoundSignal* sig = m_Signal.Get<SoundSignal>()) {
            SoundSignal::SetVoiceAnime(sig, this, m_Data->m_LabelName);
        }
    }

    if (evt::EventFlag* flag =
            evt::Manager::GetInstance()->GetFlag(m_Data->m_EventFlagName).Get<evt::EventFlag>()) {
        s32* val = &flag->m_Value;
        if (m_Data->m_EventCountMode == 0) {
            *val = m_Data->m_EventValue;
        } else if (m_Data->m_EventCountMode == 1) {
            *val = *val + m_Data->m_EventValue;
        } else if (m_Data->m_EventCountMode == 2) {
            *val = *val - m_Data->m_EventValue;
        }
    }

    g_VoicePlayCount++;
    m_PlayCount = g_VoicePlayCount;
}

// 0x7100059b3c
f32 Voice::CalcMaxDistance() {
    if (m_Invalid) {
        return 0.0f;
    }
    Manager* owner = m_Owner;
    const data::VoiceBuffer* data = m_Data;
    f32 ratio = g_Proxy->GetOutputMode() == 1 ? data->m_DecayRatio[0] : data->m_DecayRatio[1];
    if (ratio == 1.0f) {
        return 999999.0f;
    }
    Listener* listener = owner->GetListenerHandle(-1).Get<Listener>();
    f32 start = listener->GetMaxVolumeDistance();
    f32 step = listener->GetDecayDistance();
    // Steps away from the listener until the level falls below 1%.
    f32 distance = 0.0f;
    if (data->m_DecayCurve == 1) {
        f32 level = 1.0f;
        do {
            level *= ratio;
            distance += step;
        } while (!(level < 0.01f));
    } else {
        f32 level = 1.0f;
        do {
            level -= 1.0f - ratio;
            distance += step;
        } while (!(level < 0.01f));
    }
    return start + distance;
}

// 0x7100059c88
bool Voice::HasEffectSignal() { return m_Data->m_EffectSignalName[0] != '\0'; }

// 0x7100059c9c
bool Voice::HasEvent() { return m_Data->m_EventName[0] != '\0'; }

// 0x7100059cb0
bool Voice::IsUseDoppler() { return m_Data->IsOption(data::VoiceBuffer::OPTION_DOPPLER); }

// What every constructor with data does once the data is in place: takes a sound handle and a
// start info from the back end and finds the data's sound there.
static void SetUpSound(Voice* voice) {
    voice->m_Sound = target::g_Target->CreateSoundHandle();
    *reinterpret_cast<Voice**>(reinterpret_cast<u8*>(voice->m_Sound) + 0x20) = voice;
    voice->m_StartInfo = target::g_Target->CreateStartInfo();
    voice->m_Label = voice->m_Data->m_SoundLabel;
    const char* subLabel = voice->m_Data->m_Name;
    if (subLabel[0] == '\0') {
        subLabel = voice->m_Data->m_LabelName;
        // FAKE: keeps the branch (SimplifyCFG would fold it into a csel); no code (docs/FAKES.md).
        FAKE_VALUE(subLabel);
    }
    voice->m_SubLabel = subLabel;
    voice->m_SoundId = target::g_Target->GetItemIdArchive(voice->m_Data->m_SoundLabel, &voice->m_ArchiveId,
                                                         &voice->m_ArchiveData);
    if (voice->m_SoundId == -1 && voice->m_Data->m_NoSound == 0) {
        voice->PrintStartError(3, voice->m_Label);
        voice->m_Invalid = true;
    }
    voice->m_Sound->SetArchive(voice->m_ArchiveId);
    voice->m_Sound->SetGroupName(static_cast<const char*>(voice->m_ArchiveData));
    voice->m_Sound->SetSoundId(voice->m_SoundId);
}

// Data that was not found plays nothing under the name it was asked for.
static void SetMissingData(Voice* voice, const char* name) {
    strcpy(voice->m_Data->m_Name, name);
    strcpy(voice->m_Data->m_LabelName, name);
    strcpy(voice->m_Data->m_SoundLabel, name);
}

// 0x7100059cc4
Voice::Voice(Manager* owner, const char* name, const PlayParam& param, VoiceBase* parent)
    : VoiceBase(owner, name, param.m_Restart, param.m_Flags, parent, param.m_Id) {}

// 0x7100059d1c
Voice::Voice(Manager* owner, Slot* slot, const char* name, const char* dataName, u32 hash,
             const char* subName, Actor* actor, const PlayParam& param, VoiceBase* parent)
    : VoiceBase(owner, name, param.m_Restart, param.m_Flags, parent, param.m_Id) {
    m_State = VOICE_STATE_CREATED;
    {
        Handle slotHandle;
        slotHandle.Invalidate();
        if (slot != nullptr) {
            slotHandle.Set(slot);
        }
        m_Slot = slotHandle;
    }
    {
        Handle actorHandle;
        actorHandle.Invalidate();
        if (actor != nullptr) {
            actorHandle.Set(actor);
        }
        m_Actor = actorHandle;
    }
    m_SkipTime = param.m_Mode;
    if (const data::VoiceData* data = data::FindVoiceData(dataName, hash, &m_Info)) {
        m_Data->SetLabels(data);
    } else {
        SetMissingData(this, dataName);
        m_Invalid = true;
    }
    if (subName != nullptr) {
        // FIXME: `subName` is passed straight to VoiceBuffer::Merge, so it is a buffer, not a name.
        m_Data->Merge(reinterpret_cast<const data::VoiceBuffer*>(subName));
    }
    SetUpSound(this);
    Initialize(param);
}

// 0x7100059f78
Voice::Voice(Manager* owner, Slot* slot, const char* name, u32 id, const char* subName,
             Actor* actor, const PlayParam& param, VoiceBase* parent)
    : VoiceBase(owner, name, param.m_Restart, param.m_Flags, parent, param.m_Id) {
    m_State = VOICE_STATE_CREATED;
    {
        Handle slotHandle;
        slotHandle.Invalidate();
        if (slot != nullptr) {
            slotHandle.Set(slot);
        }
        m_Slot = slotHandle;
    }
    {
        Handle actorHandle;
        actorHandle.Invalidate();
        if (actor != nullptr) {
            actorHandle.Set(actor);
        }
        m_Actor = actorHandle;
    }
    m_SkipTime = param.m_Mode;
    if (const data::VoiceData* data = data::GetVoiceData(id, &m_Info, false)) {
        m_Data->SetLabels(data);
    } else {
        SetMissingData(this, "unknown");
        m_Invalid = true;
    }
    if (subName != nullptr) {
        // FIXME: `subName` is passed straight to VoiceBuffer::Merge, so it is a buffer, not a name.
        m_Data->Merge(reinterpret_cast<const data::VoiceBuffer*>(subName));
    }
    SetUpSound(this);
    Initialize(param);
}

// 0x710005a1d4
Voice::Voice(Manager* owner, Slot* slot, const char* name, const data::VoiceData* data,
             const data::VoiceInfo* info, const char* subName, Actor* actor,
             const PlayParam& param, VoiceBase* parent)
    : VoiceBase(owner, name, param.m_Restart, param.m_Flags, parent, param.m_Id) {
    m_State = VOICE_STATE_CREATED;
    {
        Handle slotHandle;
        slotHandle.Invalidate();
        if (slot != nullptr) {
            slotHandle.Set(slot);
        }
        m_Slot = slotHandle;
    }
    {
        Handle actorHandle;
        actorHandle.Invalidate();
        if (actor != nullptr) {
            actorHandle.Set(actor);
        }
        m_Actor = actorHandle;
    }
    m_SkipTime = param.m_Mode;
    if (data != nullptr) {
        m_Data->SetLabels(data);
    } else {
        m_Invalid = true;
    }
    m_Info = const_cast<data::VoiceInfo*>(info);
    if (subName != nullptr) {
        // FIXME: `subName` is passed straight to VoiceBuffer::Merge, so it is a buffer, not a name.
        m_Data->Merge(reinterpret_cast<const data::VoiceBuffer*>(subName));
    }
    SetUpSound(this);
    Initialize(param);
}

// 0x710005a410
Voice::Voice(Manager* owner, Slot* slot, const char* name, const data::VoiceData* data,
             const data::VoiceInfo* info, Actor* actor, const PlayParam& param, VoiceBase* parent)
    : VoiceBase(owner, name, param.m_Restart, param.m_Flags, parent, param.m_Id) {
    m_State = VOICE_STATE_CREATED;
    {
        Handle slotHandle;
        slotHandle.Invalidate();
        if (slot != nullptr) {
            slotHandle.Set(slot);
        }
        m_Slot = slotHandle;
    }
    {
        Handle actorHandle;
        actorHandle.Invalidate();
        if (actor != nullptr) {
            actorHandle.Set(actor);
        }
        m_Actor = actorHandle;
    }
    m_SkipTime = param.m_Mode;
    if (data != nullptr) {
        // FIXME: copies 0x520 bytes, a whole VoiceBuffer: `data` is one, not a VoiceData.
        memcpy(m_Data, data, 0x520);
    } else {
        m_Invalid = true;
    }
    m_Info = const_cast<data::VoiceInfo*>(info);
    SetUpSound(this);
    Initialize(param);
}

// 0x710005a638
Voice::Voice(Manager* owner, Slot* slot, const char* name, const char* dataName, u32 hash, f32 x,
             f32 y, f32 z, const char* subName, const PlayParam& param, VoiceBase* parent)
    : VoiceBase(owner, name, param.m_Restart, param.m_Flags, parent, param.m_Id) {
    m_State = VOICE_STATE_CREATED;
    m_Slot = Handle(slot);
    m_SkipTime = param.m_Mode;
    if (const data::VoiceData* data = data::FindVoiceData(dataName, hash, &m_Info)) {
        m_Data->SetLabels(data);
    } else {
        SetMissingData(this, dataName);
        m_Invalid = true;
    }
    if (subName != nullptr) {
        // FIXME: `subName` is passed straight to VoiceBuffer::Merge, so it is a buffer, not a name.
        m_Data->Merge(reinterpret_cast<const data::VoiceBuffer*>(subName));
    }
    SetUpSound(this);
    // Plays at the position through an actor of its own.
    SetPos(x, y, z);
    m_Actor = m_Owner->GetActorHandle(nullptr, m_ArchiveId, -1);
    if (Actor* actor = m_Actor.Get<Actor>()) {
        actor->SetPos(x, y, z);
        m_OwnsActor = true;
    }
    Initialize(param);
}

// 0x710005a8f0
Voice::Voice(f32 x, f32 y, f32 z, Manager* owner, Slot* slot, const char* name,
             const data::VoiceData* data, const data::VoiceInfo* info, const char* subName,
             const PlayParam& param, VoiceBase* parent)
    : VoiceBase(owner, name, param.m_Restart, param.m_Flags, parent, param.m_Id) {
    m_State = VOICE_STATE_CREATED;
    m_Slot = Handle(slot);
    m_SkipTime = param.m_Mode;
    m_Data->SetLabels(data);
    m_Info = const_cast<data::VoiceInfo*>(info);
    if (subName != nullptr) {
        // FIXME: `subName` is passed straight to VoiceBuffer::Merge, so it is a buffer, not a name.
        m_Data->Merge(reinterpret_cast<const data::VoiceBuffer*>(subName));
    }
    SetUpSound(this);
    SetPos(x, y, z);
    m_Actor = m_Owner->GetActorHandle(nullptr, m_ArchiveId, -1);
    if (Actor* actor = m_Actor.Get<Actor>()) {
        actor->SetPos(x, y, z);
        m_OwnsActor = true;
    }
    Initialize(param);
}

}  // namespace snd
