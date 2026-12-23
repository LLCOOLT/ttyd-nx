#pragma once

// snd::SoundSignal: a sound object that follows a target outside the library (an effect, a model,
// a menu), playing the sounds its signal data names when the target's animation reaches them
// (class name from RTTI). snd::Manager::CreateSoundSignal makes one; the target implements
// snd::SoundSignalTarget. Only the parts decompiled so far are declared.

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

    // What a channel plays for one entry of its data.
    struct Entry {
        Entry() {
            data = nullptr;
            emitter = nullptr;
            voice.Invalidate();
            frame = 0;
            played = false;
            looped = false;
            effect.Invalidate();
        }

        const data::SoundSignalEntryData* data;
        SoundSignalEffectEmitter* emitter;
        Handle voice;
        union {
            u64 frame;
            f32 range;
            struct {
                f32 range_;
                s32 particleCount;
            };
        };
        bool played;
        bool looped;
        Handle effect;
    };

    // One anime the signal follows: its data, the entries' state, the anime's name and frame, a
    // voice played without data, and the trigger and action sets it started.
    struct Channel {
        Channel() : frame(-1.0f) {
            voice.Invalidate();
            active = false;
            surround = false;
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
        bool surround;
        Handle triggerSet;
        Handle actionSet;

        // Takes `data` and makes an Entry per entry of it.
        void SetData(const data::SoundSignalData* data);
    };

    // (0x71000508b8)
    SoundSignal(Manager* owner, const char* name, s32 animeChannelCount, s32 lightChannelCount);
    // (0x7100050b14)
    ~SoundSignal() override;

    // Gives the signal back to the manager (0x7100050dd8); follows the target (0x7100050dec).
    void Release() override;
    void Update() override;
    // The data a signal without its own uses: none (0x7100055e70).
    virtual const data::SoundSignalData* const* GetDefaultData() {
        static const data::SoundSignalData* s_DefaultData = DefaultData();
        return &s_DefaultData;
    }
    static const data::SoundSignalData* DefaultData() { return nullptr; }

    // Takes the default actor, once (0x7100052e94). The game calls these three on the result of a
    // handle's GetPtr() and keeps the cast's null test, so they are static: a member call would let
    // the compiler assume `this` is not null.
    static void Start(SoundSignal* signal);
    // Follows `target` with the signal data called `name` (0x71000542c0).
    static void SetTarget(SoundSignal* signal, SoundSignalTarget* target, const char* name);
    // Stops the sounds it plays (0x7100052cf8).
    void Stop();
    // Stops the signal and gives it back to the manager (0x7100052e64).
    static void Destroy(SoundSignal* signal);
    // Plays the sounds of animation `name` of `target` on channel `index` (0x71000530e0), and
    // stops those of channel `index`, killing them at once if `kill`, else over `fade` frames
    // (0x71000533f4).
    static void StartAnime(SoundSignal* signal, SoundSignalTarget* target, const char* name, s32 index);
    static void StopAnime(SoundSignal* signal, s32 index, bool kill, f32 fade);
    // The same for the light animes (0x7100053a18, 0x7100053d1c), the effect anime
    // (0x710005465c) and the voice anime, which follows `voice` (0x7100054c30, 0x7100054ee8).
    static void StartLightAnime(SoundSignal* signal, SoundSignalTarget* target, const char* name, s32 index);
    static void StopLightAnime(SoundSignal* signal, s32 index, bool kill);
    static void StopEffectAnime(SoundSignal* signal, s32 index, bool kill);
    static void SetVoiceAnime(SoundSignal* signal, Voice* voice, const char* name);
    static void StopVoiceAnime(SoundSignal* signal, s32 index, bool kill);
    // Moves channel `index` to `frame`; a negative frame kills its sounds (0x710005537c).
    static void SetAnimeFrame(SoundSignal* signal, s32 index, f32 frame);
    // The name added to the signal data's (0x7100052f70); turns the control `name` on or off
    // without playing it (0x71000556d0); stops the sounds it plays over `fade` (0x71000554cc).
    static void SetAddName(SoundSignal* signal, const char* name);
    static void SetCtrlNameNoPlay(SoundSignal* signal, const char* name, bool on);
    static void Stop(SoundSignal* signal, f32 fade);
    // Pause and resume the playing of new sounds (0x71000554b0, 0x71000554bc); keep the signal
    // alive without a target (0x71000556c4).
    static void Pause(SoundSignal* signal);
    static void Resume(SoundSignal* signal);
    static void KeepAlive(SoundSignal* signal);

    // Stops every anime (0x7100050c00).
    void Clear();
    // Stops the sounds of every anime channel (0x7100052c88). Static like StopAnime: the field's
    // bellows fall calls it on a handle's GetPtr() and keeps the cast's null test.
    static void StopAnimeAll(SoundSignal* signal, f32 fade, bool kill);
    // Plays from `actor` (0x7100052f00).
    void SetActor(const Handle& actor);
    // Takes `data` for a channel (0x7100052f88, 0x71000538c0, 0x71000541b0, 0x7100054af0).
    void SetAnimeData(SoundSignalTarget* target, const data::SoundSignalData* data, s32 index);
    void SetLightAnimeData(SoundSignalTarget* target, const data::SoundSignalData* data, s32 index);
    void SetEffectAnimeData(SoundSignalTarget* target, const data::SoundSignalData* data);
    void SetVoiceAnimeData(Voice* voice, const data::SoundSignalData* data);
    // Lets new sounds play again (0x71000554c4).
    void ClearPause();
    // A frame's work: the voices of the channels without data (0x710005101c), the anime channels
    // (0x7100051480) and the light channels (0x7100052220).
    void UpdateRangeVoices();
    void UpdateAnime();
    void UpdateLightAnime();
    // Plays the voice of `entry` (0x71000557c4).
    void PlayEntry(Channel* channel, Entry* entry, const data::SoundSignalEntryData* data);

    // Where it sits in the manager's lists (Manager::m_SoundSignals and the others).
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
    // Set by KeepAlive, as the field is left (0x71000556c4).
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
