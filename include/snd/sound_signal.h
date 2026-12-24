#pragma once

// snd::SoundSignal: a sound object that follows a target outside the library (an effect, a model,
// a menu), playing the sounds its signal data names when the target's animation reaches them
// (class name from RTTI). snd::Manager::CreateSoundSignal makes one; the target implements
// snd::SoundSignalTarget.

#include "snd/fnd/unique_ptr.h"
#include "snd/fnd/list.h"
#include "snd/fnd/link_list.h"
#include "snd/data/data.h"
#include "snd/handle_ptr.h"
#include "snd/name.h"
#include "snd/param.h"
#include "types.h"

namespace snd {

class SoundSignalEffectEmitter;
class SoundSignalTarget;
class Voice;

// snd::data::SoundSignalEntryData and SoundSignalData are in snd/data/data.h.

class SoundSignal : public Obj, public Param, public HandlePtr {
public:
    // The most control names it keeps.
    static const s32 CTRL_NAME_COUNT = 4;

    /** What a channel plays for one entry of its data. */
    struct Entry {
        Entry() {
            data = nullptr;
            emitter = nullptr;
            voice.Invalidate();
            frame = 0;
            played = false;
            usesSurroundCenter = false;
            effect.Invalidate();
        }

        const data::SoundSignalEntryData* data;
        SoundSignalEffectEmitter* emitter;
        Handle voice;
        // `range`: the distance at which the voice is no longer heard. `particleCount`: the particles the emitter
        // had at the last look; a new one plays the sound. `frame` clears both at once.
        union {
            u64 frame;
            f32 range;
            struct {
                f32 range_;
                s32 particleCount;
            };
        };
        bool played;
        // Whether the distance is measured from the manager's surround centre instead of the listener. Copied from
        // Voice::m_SetUp, which only vibrations set, so it stays false for sounds.
        bool usesSurroundCenter;
        // The event flag the entry sets when it plays (eventFlagName).
        Handle effect;
    };

    /**
     * One anime the signal follows: its data, the entries' state, the anime's name and frame, a
     * voice played without data, and the trigger and action sets it started.
     */
    struct Channel {
        Channel() : frame(-1.0f) {
            voice.Invalidate();
            active = false;
            inBattle = false;
            name[0] = '\0';
            data = nullptr;
            entries = nullptr;
            range = 0.0f;
            entryCount = 0;
            stopOnDestroy = false;
            triggerSet.Invalidate();
            actionSet.Invalidate();
        }

        const data::SoundSignalData* data;
        Entry* entries;
        char name[0x40];
        // -1 until the first frame.
        f32 frame;
        Handle voice;
        // The range of the voice played without data.
        f32 range;
        s32 entryCount;
        bool stopOnDestroy;
        u8 pad_71;
        bool active;
        // Whether the anime started during a battle. Its sounds play only as long as that doesn't change.
        bool inBattle;
        Handle triggerSet;
        Handle actionSet;

        /** Takes `data` and makes an Entry per entry of it. */
        void SetData(const data::SoundSignalData* data);
    };

    SoundSignal(Manager* owner, const char* name, s32 animeChannelCount, s32 lightChannelCount);
    ~SoundSignal() override;

    /** Gives the signal back to the manager; follows the target. */
    void Release() override;
    void Update() override;
    /** The data a signal without its own uses: none. */
    virtual const data::SoundSignalData* const* GetDefaultData() {
        static const data::SoundSignalData* s_DefaultData = DefaultData();
        return &s_DefaultData;
    }
    static const data::SoundSignalData* DefaultData() { return nullptr; }

    /**
     * Takes the default actor, once. Static like the functions below that take a `signal`: the signal comes from a
     * handle and may be null as far as the compiler knows.
     */
    static void Start(SoundSignal* signal);
    /** Follows `target` with the signal data called `name`. */
    static void SetTarget(SoundSignal* signal, SoundSignalTarget* target, const char* name);
    /** Lets go of the target or voice it follows and of the effect emitters it watches. The sounds play on. */
    void Stop();
    /** Stops the signal and gives it back to the manager. */
    static void Destroy(SoundSignal* signal);
    /**
     * Plays the sounds of animation `name` of `target` on channel `index`, and stops those of
     * channel `index`, killing them at once if `kill`, else over `fade` milliseconds.
     */
    static void StartAnime(SoundSignal* signal, SoundSignalTarget* target, const char* name, s32 index);
    static void StopAnime(SoundSignal* signal, s32 index, bool kill, f32 fade);
    /** The same for the light animes, the effect anime and the voice anime, which follows `voice`. */
    static void StartLightAnime(SoundSignal* signal, SoundSignalTarget* target, const char* name, s32 index);
    static void StopLightAnime(SoundSignal* signal, s32 index, bool kill);
    static void StopEffectAnime(SoundSignal* signal, s32 index, bool kill);
    static void SetVoiceAnime(SoundSignal* signal, Voice* voice, const char* name);
    static void StopVoiceAnime(SoundSignal* signal, s32 index, bool kill);
    /** Moves channel `index` to `frame`; a negative frame kills its sounds. */
    static void SetAnimeFrame(SoundSignal* signal, s32 index, f32 frame);
    /**
     * The name added to the signal data's; turns the control `name` on or off without playing it;
     * stops the sounds it plays over `fade`.
     */
    static void SetAddName(SoundSignal* signal, const char* name);
    static void SetCtrlNameNoPlay(SoundSignal* signal, const char* name, bool on);
    static void Stop(SoundSignal* signal, f32 fade);
    /** Pause and resume the playing of new sounds; keep the signal alive without a target. */
    static void Pause(SoundSignal* signal);
    static void Resume(SoundSignal* signal);
    static void KeepAlive(SoundSignal* signal);

    /** Stops every anime. */
    void Clear();
    /** Stops the sounds of every anime channel over `fade` milliseconds, or at once if `kill`. */
    static void StopAnimeAll(SoundSignal* signal, f32 fade, bool kill);
    /** Plays from `actor`. */
    void SetActor(const Handle& actor);
    /** Takes `data` for a channel. */
    void SetAnimeData(SoundSignalTarget* target, const data::SoundSignalData* data, s32 index);
    void SetLightAnimeData(SoundSignalTarget* target, const data::SoundSignalData* data, s32 index);
    void SetEffectAnimeData(SoundSignalTarget* target, const data::SoundSignalData* data);
    void SetVoiceAnimeData(Voice* voice, const data::SoundSignalData* data);
    /** Lets new sounds play again. */
    void ClearPause();
    /**
     * A frame's work: the voices of the channels without data, the anime channels and the light
     * channels.
     */
    void UpdateRangeVoices();
    void UpdateAnime();
    void UpdateLightAnime();
    /** Plays the voice of `entry`. */
    void PlayEntry(Channel* channel, Entry* entry, const data::SoundSignalEntryData* data);

    // Where it sits in the manager's lists (Manager::m_PlayingSignals, m_IdleSignals and m_StoppedSignals).
    fnd::ListNode<SoundSignal> m_Node;  // 0x8a0
    SoundSignalTarget* m_Target;        // 0x8b0
    fnd::UniquePtr<Channel> m_AnimeChannels;
    fnd::UniquePtr<Channel> m_LightChannels;
    Handle m_Actor;
    // The voice the voice anime follows.
    Handle m_Voice;
    // Set while m_Actor is the signal's own (Start).
    bool m_Started;
    s32 m_LastFrame;
    char m_LastLabel[0x40];
    char m_LastName[0x40];
    char m_AddName[0x40];
    bool m_Paused;     // 0x9b0
    bool m_Destroyed;  // 0x9b1
    // Set by KeepAlive, as the field is left.
    bool m_KeepAlive;  // 0x9b2
    // One bit per channel of each kind that plays.
    u32 m_AnimeMask;
    u32 m_EffectAnimeMask;
    u32 m_VoiceAnimeMask;
    u32 m_LightAnimeMask;
    s32 m_AnimeChannelCount;
    s32 m_LightChannelCount;
    // The hashes of the control names that are on.
    s32 m_CtrlNameCount;
    u32 m_CtrlNames[CTRL_NAME_COUNT];  // 0x9d0
    // Which of the manager's lists holds it (Manager::SignalState).
    s32 m_State;  // 0x9e0
};
static_assert(sizeof(SoundSignal) == 0x9e8, "SoundSignal layout");
static_assert(offsetof(SoundSignal, m_Node) == 0x8a0, "SoundSignal layout");
static_assert(offsetof(SoundSignal, m_State) == 0x9e0, "SoundSignal layout");

}  // namespace snd
