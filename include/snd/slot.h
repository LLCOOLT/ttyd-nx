#pragma once

// snd::Slot: a mixer slot (class name from RTTI), a group of voices with its own parameters that
// add to theirs (the "slot" data, "snd::data::s_slotDataList"). The script reaches slots by name
// through the snd::slot functions (include/snd/snd.h). A slot can sit in a parent slot
// (m_Parent), whose values it adds to its own, and can follow up to four trigger sets and four
// action sets of the event system, whose volume, filters and send it adds as well. Only the parts
// decompiled so far are declared.

#include <stddef.h>

#include "snd/data/data.h"
#include "snd/fade.h"
#include "snd/fnd/link_list.h"
#include "snd/fnd/list.h"
#include "snd/fnd/mutex.h"
#include "snd/handle_ptr.h"
#include "snd/name.h"
#include "snd/param.h"
#include "types.h"

namespace snd {

class Actor;
class SeqVoice;
class VibVoice;
class Voice;

namespace data {

// FIXME: a second data::SlotData (m_Name, m_ParentName, m_Values, m_SignalNames) was defined
// here; its names are on the one in snd/data/data.h.

// A slot's copy of its slot data (0x494 bytes).
struct SlotBuffer {
    struct FakeTag {};
    SlotBuffer(FakeTag, void* parent)
        : m_Name{}, m_ParentName{}, m_VoiceLimit(0), m_SlotVolume(1.0f) {
        *static_cast<u64*>(parent) = 0;
        __builtin_memset(&m_LpfOffset, 0, sizeof(SlotBuffer) - offsetof(SlotBuffer, m_LpfOffset));
    }
    SlotBuffer()
        : m_Name{}, m_ParentName{}, m_VoiceLimit(0), m_SlotVolume(1.0f), m_LpfOffset(0.0f), m_HpfOffset(0.0f),
          m_FilterCount(0), m_SignalNames{} {}

    static const s32 SIGNAL_COUNT = 8;

    // Copies `data` (0x710004c244).
    void Set(const SlotData* data);

    char m_Name[0x40];
    char m_ParentName[0x40];
    // The five numbers of the slot data, in its order.
    union {
        u32 m_DataValues[5];
        struct {
            s32 m_VoiceLimit;
            f32 m_SlotVolume;
            f32 m_LpfOffset;
            f32 m_HpfOffset;
            s32 m_FilterCount;
        };
    };
    // The sound signals (the first four) and the effect signals the slot starts.
    char m_SignalNames[SIGNAL_COUNT][0x80];
};
static_assert(sizeof(SlotBuffer) == 0x494, "SlotBuffer size");

}  // namespace data

class Slot : public Obj, public Param, public HandlePtr {
public:
    // Makes the slot of `data` (0x710004c8fc).
    Slot(Manager* owner, const data::SlotData* data);
    // The number of trigger sets and action sets a slot follows.
    static const s32 EVENT_SET_COUNT = 4;

    // (0x710004cb1c)
    ~Slot() override;

    // Gives the slot back to the manager (0x710004d0a8); nothing to do once a frame (0x710004d0b4).
    void Release() override;
    void Update() override;

    // The data a slot without its own uses: none (0x7100050858).
    virtual const data::SlotData* const* GetDefaultData() {
        static const data::SlotData* s_DefaultData = DefaultData();
        return &s_DefaultData;
    }
    static const data::SlotData* DefaultData() { return nullptr; }
    // The values sent to the back end: the slot's own, plus its parent's and its action sets'
    // (0x710004fdf8-0x7100050768; the Param vtable reaches them through thunks).
    f32 CalcVolume() const override;
    f32 CalcPan() const override;
    f32 CalcSpan() const override;
    f32 CalcPitch() const override;
    f32 CalcLpf() const override;
    f32 CalcHpf() const override;
    f32 CalcBiquad() const override;
    f32 CalcSendAuxA() const override;
    f32 CalcSendAuxB() const override;
    f32 CalcSendAuxC() const override;

    // Moves the slot's values and the action set volumes by `frames` (0x710004d0b8).
    void UpdateParam(f32 frames);
    // Runs each voice's frame (Obj::Update) (0x710004d12c, 0x710004d17c, 0x710004d1cc).
    void UpdateVoices();
    void UpdateSeqVoices();
    void UpdateVibVoices();
    // Releases the voices that have stopped (0x710004d21c).
    void ReleaseStoppedVoices();
    // Moves each voice's values by `frames` (Voice::IsPlayable) (0x710004d2d4, 0x710004d334,
    // 0x710004d394).
    void UpdateVoiceParam(f32 frames);
    void UpdateSeqVoiceParam(f32 frames);
    void UpdateVibVoiceParam(f32 frames);
    // Asks the back end to update the plain voices (0x710004d3f4).
    void RequestUpdateVoices();
    // Adds a voice to the slot and takes one out, giving it back to the manager's pool
    // (0x710004d444-0x710004d998).
    void AddVoice(Voice* voice);
    void RemoveVoice(Voice* voice);
    void AddVoice(SeqVoice* voice);
    void RemoveVoice(SeqVoice* voice);
    void AddVoice(VibVoice* voice);
    void RemoveVoice(VibVoice* voice);
    // Whether `voice` may play: checks its data's decimation and limit and the slot's voice
    // limit, stopping the voice of the lowest priority to make room (0x710004daf0, 0x710004e490,
    // 0x710004edbc).
    bool IsPlayable(Voice* voice);
    bool IsPlayable(SeqVoice* voice);
    bool IsPlayable(VibVoice* voice);
    // The voice called `name` (that `actor` plays) (0x710004f2c8, 0x710004f404).
    Voice* FindVoice(const char* name, Actor* actor);
    Voice* FindVoice(const char* name);
    // Stops (over `fade`) or kills the voices (of `actor`) (0x710004f4d4-0x710004f7cc).
    void StopAllFrom(const Fade& fade, Actor* actor);
    void StopAll(const Fade& fade);
    void KillAllFrom(Actor* actor);
    void KillAll();

    // Mute, pause and silence the slot's voices over `fade` milliseconds (0x710004f86c,
    // 0x710004f934, 0x710004f9c4, 0x710004fa88, 0x710004fb40).
    void Mute(f32 fade, bool force);
    void ResumeMute(f32 fade);
    void Pause(f32 fade);
    void ResumePause(f32 fade);
    void Silent(f32 rate, f32 fade);

    // Starts the slot's signals (0x710004c3c0).
    void Initialize();
    // Whether a voice of `actor` plays (0x710004fc4c); how many voices play the data called
    // `name` (0x710004fd24).
    bool IsActiveFrom(Actor* actor);
    s32 CountVoice(const char* name);
    // Whether this slot or a parent uses the filter (0x7100050800).
    bool IsFilterActive() const;
    // The filter value it fades with (its slot 13). FIXME: not in the function list yet.
    f32 CalcBiquadFade();

    // FIXME: a second set of names was declared for the functions above, after where the
    // manager calls them: UpdateTarget (UpdateSeqVoices), UpdateReleases (UpdateVibVoices),
    // UpdateSeqVoiceParams/UpdateVoiceParams/UpdateVibVoiceParams (UpdateVoiceParam,
    // UpdateSeqVoiceParam, UpdateVibVoiceParam), Apply (RequestUpdateVoices), StopAllSE and
    // StopVoices (StopAllFrom, StopAll), RemoveActor (KillAllFrom), IsOwner (IsActiveFrom),
    // ReleaseVoice/ReleaseVibVoice (RemoveVoice), IsVoiceActive/IsVibVoiceActive (IsPlayable) and
    // IsBiquadActive (IsFilterActive). The callers use the names above.

    // Its place in the manager's list of slots (Manager::m_Slots). FIXME: also declared as a
    // LinkNode m_ManagerNode.
    fnd::ListNode<Slot> m_Node;  // 0x8a0
    union {
        // Its copy of the slot data; its name is compared by GetSlotHandle (FIXME: also declared
        // as a char m_SlotName[0x40]).
        data::SlotBuffer m_Data;  // 0x8b0
        // FIXME: the slot data's five numbers (m_Data.m_DataValues) as they are read.
        struct {
            u8 pad_8b0[0x930 - 0x8b0];
            // How many voices may play at once (negative: any).
            s32 m_VoiceLimit;  // 0x930
            // Multiplies the volume; added to the filters.
            f32 m_SlotVolume;  // 0x934
            f32 m_LpfOffset;   // 0x938
            f32 m_HpfOffset;   // 0x93c
            // Above 0 while the slot's filter is in use.
            s32 m_FilterCount;  // 0x940
        };
    };
    mutable Handle m_Parent;  // 0xd48
    // The voices playing through the slot, in three lists: the first threads them through
    // Voice::m_SlotNode (offset 0xa40), the other two through m_SlotSubNode (0xa50). FIXME: also
    // declared as fnd::OffsetLists of each kind of voice; which kinds each holds is provisional.
    fnd::LinkList<Voice> m_Voices;     // 0xd58
    fnd::LinkList<SeqVoice> m_SeqVoices;  // 0xd80
    fnd::LinkList<VibVoice> m_VibVoices;  // 0xda8
    s32 m_VoiceCount;     // 0xdd0
    s32 m_SeqVoiceCount;  // 0xdd4
    s32 m_VibVoiceCount;  // 0xdd8
    // Counts the voices that joined; each takes the next value (Voice::m_SlotSerial).
    u64 m_Serial;  // 0xde0
    fnd::Mutex m_Mutex;  // 0xde8
    // Handles to the trigger sets and action sets it follows.
    Handle m_TriggerSets[EVENT_SET_COUNT];         // 0xe08
    mutable Handle m_ActionSets[EVENT_SET_COUNT];  // 0xe48
    // Per action set: its volume, which returns to 1 over 500 ms once the set is gone.
    mutable Fade::CtrlTypeTime m_ActionVolumes[EVENT_SET_COUNT];  // 0xe88
};
static_assert(offsetof(Slot, m_Data) == 0x8b0, "Slot::m_Data");
static_assert(offsetof(Slot, m_VoiceLimit) == 0x930, "Slot::m_VoiceLimit");
static_assert(offsetof(Slot, m_Parent) == 0xd48, "Slot::m_Parent");
static_assert(offsetof(Slot, m_Mutex) == 0xde8, "Slot::m_Mutex");
static_assert(offsetof(Slot, m_ActionVolumes) == 0xe88, "Slot::m_ActionVolumes");

}  // namespace snd
