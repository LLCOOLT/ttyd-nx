#pragma once

// snd::VoiceBase and snd::Voice: a playing sound (class names from RTTI). VoiceBase joins
// snd::Obj, snd::Param and snd::HandlePtr and holds the voice's state; Voice adds the playback
// interface the library calls; snd::SeqVoice (sequences, snd/seq_voice.h) and snd::VibVoice
// (vibration, snd/vib_voice.h) derive from Voice. A voice plays its data through a back-end sound
// (m_Sound), started with a back-end start info (m_StartInfo). It can belong to an actor
// (m_Actor): the members ending in "From" act only when called for that actor. A voice may be the
// child of another (m_Parent, m_Link): its volume, pan and the rest add its parents'.
//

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

/** The play states of VoiceBase::m_State. */
enum VoiceState {
    VOICE_STATE_NONE,
    // Made: next, its data is asked for.
    VOICE_STATE_CREATED,
    // Waits for its data.
    VOICE_STATE_LOADING,
    // Its data is there: next, it is handed to the back end.
    VOICE_STATE_STARTING,
    // Waits until the back end is ready to play it.
    VOICE_STATE_STARTED,
    // Waits for Start and for its delay.
    VOICE_STATE_PREPARED,
    VOICE_STATE_PLAYING,
    // The last two are never set.
    VOICE_STATE_STOPPING,
    VOICE_STATE_STOPPED,
};

/** What a voice belongs to (Voice::SetFlags, Voice::IsFlags). */
enum VoiceFlag {
    // The music; it plays on when the field's and the battle's sounds are stopped or paused.
    VOICE_FLAG_MUSIC = 1 << 0,
    VOICE_FLAG_BATTLE = 1 << 2,
    // The sounds of the surroundings: at a place, and heard everywhere.
    VOICE_FLAG_ENV_PLACE = 1 << 3,
    VOICE_FLAG_ENV_GLOBAL = 1 << 4,
    VOICE_FLAG_FANFARE = 1 << 5,
};

class VoiceBase : public Obj, public Param, public HandlePtr {
public:
    /**
     * A per-voice switch of the back end, read with BaseNX's switches: on routes the voice to the
     * switch's bus; fixed keeps that routing while the switch is off (the data's OPTION_FIXED_SEND
     * names the fixed one, OPTION_SEND_ON the one turned on).
     */
    struct Switch {
        bool m_Fixed;
        bool m_On;
    };

    VoiceBase(Manager* owner, const char* name, bool loadData, u32 playFlags, VoiceBase* parent,
              s32 listenerIndex);
    ~VoiceBase() override {}

    SND_RUNTIME_TYPEINFO_ROOT()

    /** The state of a voice's play (m_State), as the sequence voices use it. */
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
    u8 reserved_8a8[0x8b0 - 0x8a8];
    // The voice's own copy of its data, from the manager's voice buffers, and where it came from.
    data::VoiceBuffer* m_Data;  // 0x8b0
    data::VoiceInfo* m_Info;    // 0x8b8
    // The back end's sound.
    target::SoundHandle* m_Sound;  // 0x8c0
    // The stream cache entry it waits for (a stream of the manager's FileStreamManager).
    FileStreamManager::Stream* m_StreamCache;  // 0x8c8
    // The name it was played by (the data's, or "unknown"; printed in warnings) and the sub name
    // that replaced some of its data.
    const char* m_Label;  // 0x8d0
    const char* m_SubLabel;          // 0x8d8
    target::StartInfo* m_StartInfo;  // 0x8e0
    // The back end's item for the data's sound: its id, its archive and the archive's data.
    s32 m_SoundId;        // 0x8e8
    s32 m_ArchiveId;      // 0x8ec
    void* m_ArchiveData;  // 0x8f0
    // What the back end's start returned (0 on success).
    s32 m_StartResult;  // 0x8f8
    // How far from the listener it can be heard; a sequence voice takes the largest of its children.
    f32 m_MaxDistance;  // 0x8fc
    // Whether Initialize asks the back end to load the sound's data (PlayParam::m_LoadData).
    bool m_LoadData;  // 0x900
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
    bool m_ForcePosition;  // 0x972
    bool m_HasParent;  // 0x973
    bool m_IsSeqVoice;  // 0x974
    // Set once VibVoice::Setup has run.
    bool m_SetUp;  // 0x975
    // Set by WaitStart: prepared but held until Start.
    bool m_WaitStart;  // 0x976
    u8 reserved_977[0x978 - 0x977];
    // Set when the data names no sound the back end knows, or the start failed.
    bool m_Invalid;  // 0x978
    // Set when it played for the data's m_MaxTime: Kill on the next update.
    bool m_TimeOver;  // 0x979
    bool m_Hold;  // 0x97a
    // Whether the back end was asked to update it this frame.
    bool m_UpdateRequested;  // 0x97b
    bool m_Caching;          // 0x97c
    bool m_Cached;           // 0x97d
    bool m_Preparing;        // 0x97e
    bool m_Prepared;         // 0x97f
    // Where playing starts, in milliseconds (PlayParam::m_SkipTime).
    s32 m_SkipTime;  // 0x980
    bool m_Muted;   // 0x984
    bool m_Paused;  // 0x985
    // Mute and pause asked for before the back end had the sound.
    bool m_MutePending;   // 0x986
    bool m_PausePending;  // 0x987
    bool m_Paused2;       // 0x988
    // Switches 0-2 send to the aux buses, 3 and 4 to the first two sub mix buses; the voices of
    // snd::EnvBGM and the battle music turn switch 2 on.
    Switch m_Switches[5];  // 0x989
    // Whether it also takes the actor's position for the surround sound (Manager::UpdateSurround). Never set.
    bool m_UseSurroundPos;  // 0x993
    u32 m_PlayFlags;     // 0x994
    // The back end's user parameter, the one it was asked for and the one it has (-1: none).
    s32 m_UserParam;         // 0x998
    s32 m_PendingUserParam;  // 0x99c
    // The back end's listener that hears it (PlayParam::m_ListenerIndex), and the sub mix it goes to.
    s32 m_ListenerIndex;  // 0x9a0
    // How loud the back end plays it now (BaseNX::UpdateVoice); a sequence voice takes the largest
    // of its children.
    f32 m_CurrentVolume;  // 0x9a4
    u32 m_Flags;  // 0x9a8
    u8 pad_9ac[0x9b0 - 0x9ac];
    fnd::Mutex m_Mutex;  // 0x9b0
    // The biquad type to go back to once the slot's filter is done.
    s32 m_BiquadType;  // 0x9d0
    // The trigger set and the action set its data names, and the volume the action set gives it.
    Handle m_TriggerSet;                // 0x9d8
    Handle m_ActionSet;                 // 0x9e8
    Fade::CtrlTypeTime m_ActionVolume;  // 0x9f8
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
static_assert(offsetof(VoiceBase, m_UseSurroundPos) == 0x993, "VoiceBase layout");
static_assert(offsetof(VoiceBase, m_LinkActive) == 0xa38, "VoiceBase layout");

class Voice : public VoiceBase {
public:
    // Its place in its slot's voice list (Slot::m_Voices); sequence and vibration voices have a
    // second one at 0xa50.
    fnd::LinkNode<Voice> m_SlotNode;  // 0xa40
    /**
     * A voice with no data, by data name and hash, by data id, from a data entry, from a copy of
     * one, and the two kinds played at a position. `sub` overrides values of the data.
     */
    Voice(Manager* owner, const char* name, const PlayParam& param, VoiceBase* parent);
    Voice(Manager* owner, Slot* slot, const char* name, const char* dataName, u32 hash,
          const data::VoiceBuffer* sub, Actor* actor, const PlayParam& param, VoiceBase* parent);
    Voice(Manager* owner, Slot* slot, const char* name, u32 id, const data::VoiceBuffer* sub, Actor* actor,
          const PlayParam& param, VoiceBase* parent = nullptr);
    Voice(Manager* owner, Slot* slot, const char* name, const data::VoiceData* data,
          const data::VoiceInfo* info, const data::VoiceBuffer* sub, Actor* actor, const PlayParam& param,
          VoiceBase* parent);
    Voice(Manager* owner, Slot* slot, const char* name, const data::VoiceBuffer* data,
          const data::VoiceInfo* info, Actor* actor, const PlayParam& param, VoiceBase* parent);
    Voice(Manager* owner, Slot* slot, const char* name, const char* dataName, u32 hash, f32 x, f32 y,
          f32 z, const data::VoiceBuffer* sub, const PlayParam& param, VoiceBase* parent = nullptr);
    Voice(f32 x, f32 y, f32 z, Manager* owner, Slot* slot, const char* name,
          const data::VoiceData* data, const data::VoiceInfo* info, const data::VoiceBuffer* sub,
          const PlayParam& param, VoiceBase* parent);
    ~Voice() override;

    SND_RUNTIME_TYPEINFO(VoiceBase)

    void Release() override;
    void Update() override;

    /** Releases the voice once it has stopped. */
    virtual void ReleaseIfStopped();
    /** Moves the parameters by `frames`, and stops once it played for the data's m_MaxTime. */
    virtual void UpdateParam(f32 frames);
    /** Asks the back end to update the voice. */
    virtual void RequestUpdate();
    /** How far from the listener it can be heard. */
    virtual f32 GetMaxDistance() const;
    /** Stops over `fade`; `force` makes the fade's time the release time even if it is shorter. */
    virtual void StopFrom(Fade fade, Actor* actor, bool force);
    virtual void Stop(Fade fade, bool force);
    /** Stops at once. */
    virtual void KillFrom(Actor* actor);
    virtual void Kill();
    /**
     * Mute, pause and the second pause (the one the music's Pause2 uses), each over `fade`
     * milliseconds.
     */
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
    /**
     * The volume of the voice's child `index` (a layer of a sequence voice; a plain voice is its
     * own child 0), and a handle to it.
     */
    virtual void SetChildVolume(f32 vol, f32 fade, u32 index);
    virtual f32 GetChildVolume(u32 index);
    virtual Handle GetChildHandle(u32 index);
    /** The distance at which the voice falls silent (CalcMaxDistance). */
    virtual f32 CalcDistance();
    /** The play position, in milliseconds (`offset` is passed on to the sound's GetPlayPosition). */
    virtual f32 GetPlayTime(s32 offset);
    /** Whether the sound has looped since it started. */
    virtual bool HasLooped();
    /** Forgets that the sound has looped. */
    virtual void ResetLooped();
    /** Whether the sound's data loops. */
    virtual bool IsLoop();
    /** How loud the back end plays it now. */
    virtual f32 GetCurrentVolume() const;
    /**
     * The values sent to the back end: the voice's own, its data's, its slots', its actor's and
     * its parents'.
     */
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
    /** The largest of Param's levels. */
    virtual f32 CalcLevel();
    virtual void SetFlags(u32 flags);
    virtual u32 GetFlags() const;
    virtual void OnFlags(u32 flags);
    virtual void OffFlags(u32 flags);
    virtual bool IsFlags(u32 flags) const;
    virtual void SetHold(bool hold);
    virtual bool IsHold() const;
    /** Whether the slot plays the voice. */
    virtual bool IsSlotActive();
    /** The number of its data, and of the data whose limits it shares (VoiceInfo::m_GroupIndex). */
    virtual s32 GetDataNumber() const;
    virtual s32 GetDataGroupIndex() const;
    /** The voice's work for one frame; false once it has stopped. */
    virtual bool UpdateVoice(bool start);

    /** Reads the data's sound, slots and actor and starts loading it. */
    void Initialize(const PlayParam& param);
    /** Prints what a failed start of the back end returned. */
    static void PrintStartError(s32 result, const char* name);
    /** The distance at which its volume falls below 1%. */
    f32 CalcMaxDistance();
    /** Whether the data names a trigger set or an action set, and whether a sound signal follows the voice. */
    bool HasTriggerSet();
    bool HasActionSet();
    bool HasSoundSignal();

    /**
     * Stops through the envelope's release over `time` ms; once the release is shorter than the
     * data's, only if `force`. Before it plays, stops at once.
     */
    void StopRelease(f32 time, bool force);
    /** Stops at once, the same over a fade. */
    void StopNow();
    void StopFade(const Fade& fade, bool force);
    /** Marks it stopped and forgets its parents. */
    void SetStopped();
    bool IsFixedPosition();
    bool IsAutoStop();
    /** Stops it once the listener is out of the data's range; true if it did. */
    bool AutoStopOutOfRange();
    /** Fills in the start info and starts the back end's sound. */
    void StartSound();
    /** Whether it was prepared and is held, that is its data still loading, holds it and starts it. */
    bool IsWaitStart();
    void WaitStart();
    void Start();
    bool IsNoPlayList();
    /** Whether a prepared voice has loaded. */
    bool IsPrepared();
    /** Starts the prepared sound and sets the volume of each of its tracks. */
    void ApplyLevels();
    /** Whether the voice gets quieter when its place is off the screen; turns it down by how far out `actor` is. */
    bool IsPositionVolume();
    void UpdatePositionVolume(Actor* actor);
    /** Whether it has stopped. */
    bool IsStopped();
    /** Whether it still waits for its delay or its start, and whether it has begun to play. */
    bool IsWaiting();
    bool HasStarted();
    /**
     * Param's silence, mute and pause volumes, unless the voice is stopping or its envelope is
     * releasing.
     */
    void ApplySilent(f32 rate, Fade fade);
    void ApplyMuteVolume(f32 vol, f32 fade);
    void ApplyPauseVolume(f32 vol, f32 fade);
    /** Whether the voice plays at half its volume (not halved again when its parent is too). */
    bool IsHalfParentVolume() const;
    /** The back end's switches, also on for a parent. */
    bool IsSwitch0();
    bool IsSwitch1();
    bool IsSwitch2();
    bool IsSwitch3();
    bool IsSwitch4();
    /** The output scales the back end applies, times the parents'. */
    f32 CalcOutputVolume0();
    f32 CalcOutputVolume1();
    f32 CalcOutputVolume2();
    f32 CalcOutputScale();
    s32 GetBiquadType();
    /**
     * The data's options (data::VoiceBuffer::Option): read and set; whether it reads the back end's
     * switches.
     */
    bool IsOption(u32 index);
    void SetOption(u32 index, s32 value);
    bool IsUseSwitch();
};
static_assert(sizeof(Voice) == 0xa50, "Voice layout");
static_assert(offsetof(Voice, m_SlotNode) == 0xa40, "Voice layout");

}  // namespace snd
