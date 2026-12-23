#pragma once

// snd::EffectSignal: the effect counterpart of snd::SoundSignal (class name from RTTI). It follows
// a target outside the library (a model) and starts the effects its effect signal data names when
// the target's animation reaches them, through the factory the game gives it (IEffectSignal). Each
// animation channel of the target has its own state (Channel). The manager keeps them in lists
// (m_Node).

#include "snd/fnd/list.h"
#include "snd/fnd/runtime_type_info.h"
#include "snd/fnd/vec3.h"
#include "snd/handle_ptr.h"
#include "snd/name.h"
#include "snd/param.h"
#include "types.h"

namespace snd {

class EffectTarget;
class IEffectSignal;
class SoundSignalTarget;

namespace data {
class EffectSignalData;
struct EffectSignalEntry;
}  // namespace data

class EffectSignal : public Obj, public Param, public HandlePtr {
public:
    // One effect of a channel: its entry and the effect it started.
    struct Element {
        const data::EffectSignalEntry* m_Entry;
        EffectTarget* m_Effect;
        bool m_IsStarted;
    };

    // One animation channel of the target (0x80 bytes).
    struct Channel {
        const data::EffectSignalData* m_Data;
        Element* m_Elements;
        // The label the effects are created with.
        char m_Label[0x40];
        // The animation frame last seen, -1 before the first.
        f32 m_Frame;
        s32 m_ElementNum;
        bool m_IsLooped;
        // The channel was (re)started and its first frame not handled yet.
        bool m_IsRestarted;
        Handle m_TriggerSet;
        Handle m_Action;
    };

    // (0x710002a284)
    EffectSignal(Manager* owner, IEffectSignal* factory, const char* name, s32 channelNum);
    // (0x710002a400)
    ~EffectSignal() override;

    void Release() override;
    void Update() override;

    SND_RUNTIME_TYPEINFO_ROOT()

    // Starts the effects of animation `name` of `target` on channel `index` (0x710002ab88), stops
    // those of channel `index`, killing them if `kill` (0x710002ad88), and tells a channel its
    // animation's frame (0x710002afd8). Static like SoundSignal's.
    static void StartAnime(EffectSignal* signal, SoundSignalTarget* target, const char* name, s32 index);
    static void StopAnime(EffectSignal* signal, s32 index, bool kill);
    static void SetAnimeFrame(EffectSignal* signal, f32 frame, s32 index);
    // Gives channel `index` animation data `data` of `target`: its elements made anew, the channel
    // marked active (inlined into StartAnime, as SoundSignal::SetAnimeData).
    void SetAnimeData(SoundSignalTarget* target, const data::EffectSignalData* data, s32 index);
    // Lets the frames start effects again (0x710002b0e8).
    void EnableTrigger();

    // The frame's work on every active channel (0x710002a5b0), and the start of one effect
    // (0x710002b0f0).
    void UpdateChannels();
    void CreateEffect(Channel* channel, Element* element, const data::EffectSignalEntry* entry);

    // The links of the manager's list of signals.
    fnd::ListNode<EffectSignal> m_Node;  // 0x8a0
    SoundSignalTarget* m_Target;         // 0x8b0
    Channel* m_Channels;                 // 0x8b8
    // Set to 1 when a debug entry reports m_DebugName.
    s32 m_DebugState;         // 0x8c0
    char m_DebugName[0x40];   // 0x8c4
    char m_Suffix[0x40];      // 0x904
    bool m_IsTriggerDisabled;  // 0x944
    // Starts the effects for both consoles' modes.
    bool m_IgnoresConsole;
    // Being given back to the manager.
    bool m_IsReleasing;
    // A bit for each channel that is playing.
    u32 m_ActiveChannels;  // 0x948
    s32 m_ChannelNum;      // 0x94c
    IEffectSignal* m_Factory;  // 0x950
};
static_assert(sizeof(EffectSignal) == 0x958, "EffectSignal layout");
static_assert(offsetof(EffectSignal, m_Node) == 0x8a0, "EffectSignal layout");
static_assert(offsetof(EffectSignal, m_Suffix) == 0x904, "EffectSignal layout");
static_assert(offsetof(EffectSignal, m_Factory) == 0x950, "EffectSignal layout");
static_assert(sizeof(EffectSignal::Channel) == 0x80, "EffectSignal::Channel layout");

}  // namespace snd
