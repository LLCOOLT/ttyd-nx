#pragma once

// snd::VoiceBase and snd::Voice: a playing sound (class names from RTTI). VoiceBase joins
// snd::Obj, snd::Param and snd::HandlePtr and holds the voice's state; Voice adds the playback
// interface the library calls; snd::SeqVoice (sequences, snd/seq_voice.h) and snd::VibVoice
// (vibration, snd/vib_voice.h) derive from Voice. A voice plays its data through a back-end sound
// (m_Sound), started with a back-end start info (m_StartInfo). It can belong to an actor
// (m_Actor): the members ending in "From" act only when called for that actor. A voice may be the
// child of another (m_Parent, m_Link): its volume, pan and the rest add its parents'.
//
// Several offsets were named differently by different code; those carry both names in a union
// (FIXME: settle each against the disassembly).

#include "snd/data/voice_data.h"
#include "snd/fade.h"
#include "snd/file_stream_manager.h"
#include "snd/fnd/link_list.h"
#include "snd/fnd/mutex.h"
#include "snd/fnd/runtime_type_info.h"
#include "snd/handle_ptr.h"
#include "snd/name.h"
#include "snd/param.h"
#include "types.h"

namespace snd {

class Actor;
class Listener;
class Manager;
class Slot;
class Voice;
struct PlayParam;

namespace target {
class SoundHandle;
class StartInfo;
}  // namespace target

// The play states of VoiceBase::m_State.
enum VoiceState {
    VOICE_STATE_NONE,
    // Made; checks whether its stream data is cached (1), waits for its data (2), starts (3).
    VOICE_STATE_CREATED,
    VOICE_STATE_LOADING,
    VOICE_STATE_STARTING,
    // Started; waits for the back end to play (4), plays (5), plays to the end (6).
    VOICE_STATE_STARTED,
    VOICE_STATE_PREPARED,
    VOICE_STATE_PLAYING,
    VOICE_STATE_STOPPING,
    VOICE_STATE_STOPPED,
};

class VoiceBase : public Obj, public Param, public HandlePtr {
public:
    // A per-voice switch of the back end, read with BaseNX's switches: on routes the voice to the
    // switch's bus; fixed keeps that routing while the switch is off (VoiceBuffer::m_Options[0]
    // names the fixed one, m_Options[1] the one turned on).
    struct Switch {
        bool m_Fixed;
        bool m_On;
    };

    // (0x7100058ec0)
    VoiceBase(Manager* owner, const char* name, bool restart, u32 playFlags, VoiceBase* parent,
              s32 userId);
    // (0x710005eca0)
    ~VoiceBase() override {}

    // (0x710005ed1c)
    SND_RUNTIME_TYPEINFO_ROOT()

    // The state of a voice's play (m_State), as the sequence voices use it.
    enum State {
        STATE_NONE = -1,
        // Waiting for its data, starting, ...
        STATE_PREPARE = 1,
        STATE_WAIT = 5,
        STATE_START = 6,
        STATE_STARTED = 7,
        STATE_PLAY = 8,
        // Waiting for its release to run out.
        STATE_END = 10,
    };

    // The play count (snd::g_VoicePlayCount) when the voice started.
    u64 m_PlayCount;  // 0x8a0
    u8 pad_8a8[0x8b0 - 0x8a8];
    // The voice's own copy of its data, from the manager's voice buffers, and where it came from.
    data::VoiceBuffer* m_Data;  // 0x8b0
    data::VoiceInfo* m_Info;    // 0x8b8
    // The back end's sound.
    union {
        target::SoundHandle* m_Sound;
        target::SoundHandle* m_Target;
    };  // 0x8c0
    // The stream cache entry it waits for (a stream of the manager's FileStreamManager).
    FileStreamManager::Stream* m_StreamCache;  // 0x8c8
    // The name it was played by (the data's, or "unknown"; printed in warnings) and the sub name
    // that replaced some of its data. FIXME: also read as the name of the voice's data.
    union {
        const char* m_Label;
        const char* m_DataName;
    };  // 0x8d0
    const char* m_SubLabel;          // 0x8d8
    target::StartInfo* m_StartInfo;  // 0x8e0
    // The back end's item for the data's sound: its id, its archive and the archive's data.
    s32 m_SoundId;        // 0x8e8
    s32 m_ArchiveId;      // 0x8ec
    void* m_ArchiveData;  // 0x8f0
    // What the back end's start returned (0 on success).
    s32 m_StartResult;  // 0x8f8
    // The distance to the listener, as last computed. FIXME: also read as the play length (ms).
    union {
        f32 m_Distance;
        f32 m_Length;
    };  // 0x8fc
    // The constructor's `restart`. FIXME: also read as "no parent slot".
    union {
        bool m_Restart;
        bool m_NoParentSlot;
    };  // 0x900
    s32 m_State;  // 0x904
    // The mixer slot it plays through, two more it takes parameters from (VoiceBuffer::
    // m_SubSlotName, m_SubSlot2Name), the actor it belongs to and the voice it is a child of.
    Handle m_Slot;      // 0x908
    Handle m_SubSlot;   // 0x918
    Handle m_SubSlot2;  // 0x928
    Handle m_Actor;     // 0x938
    Handle m_Parent;    // 0x948
    // The sound signal of its data.
    Handle m_Signal;  // 0x958
    // The order in which the voice joined its slot (Slot::m_Serial).
    u64 m_SlotSerial;  // 0x968
    bool m_Stopped;    // 0x970
    // Whether it made m_Actor itself (a voice played at a position) and gives it back.
    bool m_OwnsActor;  // 0x971
    // Whether the actor's position is copied every frame though it follows the actor; set when it
    // plays at a position of its own.
    union {
        bool m_ForcePosition;
        bool m_Positional;
    };  // 0x972
    bool m_HasParent;  // 0x973
    // FIXME: one flag under three names.
    union {
        bool m_NoSwitch;
        bool m_Initialized;
        bool m_IsSeqVoice;
    };  // 0x974
    // Set once VibVoice::Setup has run.
    bool m_SetUp;  // 0x975
    // Set by WaitStart: prepared but held until Start.
    union {
        bool m_WaitStart;
        bool m_Waiting;
    };  // 0x976
    u8 pad_977[0x978 - 0x977];
    // Set when the data names no sound the back end knows, or the start failed.
    union {
        bool m_Invalid;
        bool m_Silent;
    };  // 0x978
    // Set when it played for the data's m_MaxTime: Kill on the next update.
    union {
        bool m_TimeOver;
        bool m_KillRequested;
    };  // 0x979
    bool m_Hold;  // 0x97a
    // Whether the back end was asked to update it this frame.
    bool m_UpdateRequested;  // 0x97b
    bool m_Caching;          // 0x97c
    bool m_Cached;           // 0x97d
    bool m_Preparing;        // 0x97e
    bool m_Prepared;         // 0x97f
    // Where playing starts, in milliseconds (PlayParam::m_Mode).
    union {
        s32 m_SkipTime;
        s32 m_Mode;
    };  // 0x980
    bool m_Muted;   // 0x984
    bool m_Paused;  // 0x985
    // Mute and pause asked for before the back end had the sound.
    bool m_MutePending;   // 0x986
    bool m_PausePending;  // 0x987
    bool m_Paused2;       // 0x988
    // Switches 0-2 send to the aux buses, 3 and 4 to the first two sub mix buses; the voices of
    // snd::EnvBGM and the battle music turn switch 2 on.
    Switch m_Switches[5];  // 0x989
    // Whether it takes its position from the actor's velocity path.
    bool m_UseVelocity;  // 0x993
    u32 m_PlayFlags;     // 0x994
    // The back end's user parameter, the one it was asked for and the one it has (-1: none).
    s32 m_UserParam;         // 0x998
    s32 m_PendingUserParam;  // 0x99c
    // The constructor's `userId` (PlayParam::m_Id), shared by the voices one play request started;
    // a mixer slot never stops one of those to make room for another.
    union {
        s32 m_UserId;
        s32 m_PlayId;
    };  // 0x9a0
    // FIXME: also read as the play time of its sound (ms).
    union {
        f32 m_StopTime;
        f32 m_PlayTime;
    };  // 0x9a4
    u32 m_Flags;  // 0x9a8
    u8 pad_9ac[0x9b0 - 0x9ac];
    fnd::Mutex m_Mutex;  // 0x9b0
    // The biquad type to go back to once the slot's filter is done.
    s32 m_BiquadType;  // 0x9d0
    // The trigger set and the action set its data names, released through Manager+0x988
    // (evt::TriggerManager::DestroyTriggerSet) and Manager+0x990 (evt::ActionManager::
    // DestroyActionSet). FIXME: named as the effect signal and the event by the voice code.
    Handle m_EffectSignal;             // 0x9d8
    Handle m_Event;                    // 0x9e8
    Fade::CtrlTypeTime m_EventVolume;  // 0x9f8
    // A voice whose volume multiplies this one's.
    Handle m_Link;      // 0xa28
    bool m_LinkActive;  // 0xa38
    u8 pad_a39[0xa40 - 0xa39];
};
static_assert(sizeof(VoiceBase) == 0xa40, "VoiceBase layout");
static_assert(offsetof(VoiceBase, m_PlayCount) == 0x8a0, "VoiceBase layout");
static_assert(offsetof(VoiceBase, m_SubSlot) == 0x918, "VoiceBase layout");
static_assert(offsetof(VoiceBase, m_SlotSerial) == 0x968, "VoiceBase layout");
static_assert(offsetof(VoiceBase, m_Prepared) == 0x97f, "VoiceBase layout");
static_assert(offsetof(VoiceBase, m_UseVelocity) == 0x993, "VoiceBase layout");
static_assert(offsetof(VoiceBase, m_LinkActive) == 0xa38, "VoiceBase layout");

class Voice : public VoiceBase {
public:
    // Its place in its slot's voice list (Slot::m_Voices); sequence and vibration voices have a
    // second one at 0xa50.
    fnd::LinkNode<Voice> m_SlotNode;  // 0xa40
    // A voice with no data (0x7100059cc4), by data name and hash (0x7100059d1c), by data id
    // (0x7100059f78), from a data entry (0x710005a1d4), from a raw copy of one (0x710005a410), and
    // the two kinds played at a position (0x710005a638, 0x710005a8f0).
    Voice(Manager* owner, const char* name, const PlayParam& param, VoiceBase* parent);
    Voice(Manager* owner, Slot* slot, const char* name, const char* dataName, u32 hash,
          const char* subName, Actor* actor, const PlayParam& param, VoiceBase* parent);
    Voice(Manager* owner, Slot* slot, const char* name, u32 id, const char* subName, Actor* actor,
          const PlayParam& param, VoiceBase* parent = nullptr);
    Voice(Manager* owner, Slot* slot, const char* name, const data::VoiceData* data,
          const data::VoiceInfo* info, const char* subName, Actor* actor, const PlayParam& param,
          VoiceBase* parent);
    Voice(Manager* owner, Slot* slot, const char* name, const data::VoiceData* data,
          const data::VoiceInfo* info, Actor* actor, const PlayParam& param, VoiceBase* parent);
    Voice(Manager* owner, Slot* slot, const char* name, const char* dataName, u32 hash, f32 x, f32 y,
          f32 z, const char* subName, const PlayParam& param, VoiceBase* parent = nullptr);
    Voice(f32 x, f32 y, f32 z, Manager* owner, Slot* slot, const char* name,
          const data::VoiceData* data, const data::VoiceInfo* info, const char* subName,
          const PlayParam& param, VoiceBase* parent);
    // (0x710005ab60)
    ~Voice() override;

    // (0x710005ebf0)
    SND_RUNTIME_TYPEINFO(VoiceBase)

    void Release() override;
    void Update() override;

    // Releases the voice once it has stopped.
    virtual void ReleaseIfStopped();
    // Moves the parameters by `frames`, and stops once it played for the data's m_MaxTime.
    virtual void UpdateParam(f32 frames);
    // Asks the back end to update the voice.
    virtual void RequestUpdate();
    // The distance to the listener, as last computed.
    virtual f32 GetDistance() const;
    // Stops over `fade`; `force` makes the fade's time the release time even if it is shorter.
    virtual void StopFrom(Fade fade, Actor* actor, bool force);
    virtual void Stop(Fade fade, bool force);
    // Stops at once.
    virtual void KillFrom(Actor* actor);
    virtual void Kill();
    // Mute, pause and the second pause (the one the music's Pause2 uses), each over `fade`
    // milliseconds.
    virtual void MuteFrom(f32 fade, Actor* actor);
    virtual void Mute(f32 fade, bool force);
    virtual void ResumeMuteFrom(f32 fade, Actor* actor);
    virtual void ResumeMute(f32 fade);
    virtual void PauseFrom(f32 fade, Actor* actor);
    virtual void Pause(f32 fade, bool force);
    virtual void ResumePauseFrom(f32 fade, Actor* actor);
    virtual void ResumePause(f32 fade);
    virtual void Pause2From(f32 fade, Actor* actor);
    virtual void Pause2(f32 fade, bool force);
    virtual void ResumePause2From(f32 fade, Actor* actor);
    virtual void ResumePause2(f32 fade);
    virtual bool IsActiveFrom(Actor* actor);
    virtual bool IsActive();
    virtual bool IsMuted() const;
    virtual bool IsPaused() const;
    // The volume of the voice's child `index` (a layer of a sequence voice; a plain voice is its
    // own child 0), and a handle to it (slots 32-34).
    virtual void SetChildVolume(f32 vol, f32 fade, u32 index);
    virtual f32 GetChildVolume(u32 index);
    virtual Handle GetChildHandle(u32 index);
    // The distance at which the voice falls silent (CalcMaxDistance).
    virtual f32 CalcDistance();
    // The play position, in milliseconds (`offset` is passed on to the sound's GetPlayPosition).
    virtual f32 GetPlayTime(s32 offset);
    virtual bool IsPlayStarted();
    virtual void UpdatePlayState();
    virtual bool IsPlayFinished();
    virtual f32 GetStopTime() const;
    // The values sent to the back end: the voice's own, its data's, its slots', its actor's and
    // its parents'.
    f32 CalcVolume() const override;
    f32 CalcPan() const override;
    f32 CalcSpan() const override;
    f32 CalcPitch() const override;
    f32 CalcLpf() const override;
    f32 CalcBiquad() const override;
    f32 CalcSendAuxA() const override;
    f32 CalcSendAuxB() const override;
    f32 CalcSendAuxC() const override;
    f32 CalcSubMixSendA() const override;
    f32 CalcSubMixSendB() const override;
    // The largest of Param's levels.
    virtual f32 CalcLevel();
    virtual void SetFlags(u32 flags);
    virtual u32 GetFlags() const;  // 0x710004a670
    virtual void OnFlags(u32 flags);
    virtual void OffFlags(u32 flags);
    virtual bool IsFlags(u32 flags) const;  // 0x710004a678
    virtual void SetHold(bool hold);
    virtual bool IsHold() const;  // 0x710004a688
    // Whether the slot plays the voice.
    virtual bool IsSlotActive();
    virtual s32 GetDataType() const;
    virtual s32 GetDataIndex() const;
    // The voice's work for one frame; false once it has stopped.
    virtual bool UpdateVoice(bool start);

    // Reads the data's sound, slots and actor and starts loading it (0x71000591b0).
    void Initialize(const PlayParam& param);
    // Prints what a failed start of the back end returned (0x7100059058).
    static void PrintStartError(s32 result, const char* name);
    // The distance at which its volume falls below 1% (0x7100059b3c).
    f32 CalcMaxDistance();
    // Whether the data names an effect signal (0x7100059c88) or an event (0x7100059c9c), and
    // whether its Doppler effect applies (0x7100059cb0).
    bool HasEffectSignal();
    bool HasEvent();
    bool IsUseDoppler();

    // Stops through the envelope's release over `time` ms; once the release is shorter than
    // the data's, only if `force` (0x710005b000). Before it plays, stops at once.
    void StopRelease(f32 time, bool force);
    // Stops at once (0x710005bafc), the same over a fade (0x710005c620).
    void StopNow();
    void StopFade(const Fade& fade, bool force);
    // Marks it stopped and forgets its parents (0x710005c524).
    void SetStopped();
    bool IsFixedPosition();
    bool IsAutoStop();
    // Stops it once the listener is out of the data's range; true if it did (0x710005bbc4).
    bool AutoStopOutOfRange();
    // Fills in the start info and starts the back end's sound (0x710005bd4c).
    void StartSound();
    // Whether it was prepared and is held, that is its data still loading (0x710005c2fc), holds it
    // (0x710005c54c) and starts it (0x710005c558).
    bool IsWaitStart();
    void WaitStart();
    void Start();
    bool IsNoPlayList();
    // Whether a prepared voice has loaded (0x710005c260).
    bool IsPrepared();
    // Sends the levels to the back end's sound (0x710005c318).
    void ApplyLevels();
    // Whether its volume falls with the distance (0x710005c3ec), and applies it (0x710005c404).
    bool IsPositionVolume();
    void UpdatePositionVolume(Actor* actor);
    // Whether it has stopped (0x710005c544).
    bool IsStopped();
    // Whether it plays (has started), or plays to the end (0x710005c560, 0x710005c5a4).
    bool IsPlaying();
    bool IsStopping();
    // Param's silence, mute and pause volumes, unless the voice is stopping or its envelope is
    // releasing (0x710005cef8-0x710005d014).
    void ApplySilent(f32 rate, Fade fade);
    void ApplyMuteVolume(f32 vol, f32 fade);
    void ApplyPauseVolume(f32 vol, f32 fade);
    // Whether its slot halves its volume (0x710005d83c).
    bool IsHalfParentVolume() const;
    // The back end's switches, also on for a parent (0x710005e600-0x710005e7e0).
    bool IsSwitch0();
    bool IsSwitch1();
    bool IsSwitch2();
    bool IsSwitch3();
    bool IsSwitch4();
    // The output scales the back end applies, times the parents' (0x710005e9dc-0x710005eafc).
    f32 CalcOutputVolume0();
    f32 CalcOutputVolume1();
    f32 CalcOutputVolume2();
    f32 CalcOutputScale();
    s32 GetBiquadType();
    // The data's options (data::VoiceBuffer::Option): read (0x710005eb68) and set (0x710005eb80);
    // whether it reads the back end's switches (0x710005eb90).
    bool IsOption(u32 index);
    void SetOption(u32 index, s32 value);
    bool IsUseSwitch();
};
static_assert(sizeof(Voice) == 0xa50, "Voice layout");
static_assert(offsetof(Voice, m_SlotNode) == 0xa40, "Voice layout");

}  // namespace snd
