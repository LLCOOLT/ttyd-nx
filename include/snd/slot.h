#pragma once

// snd::Slot: a mixer slot (class name from RTTI), a group of voices with its own parameters that
// add to theirs (the "slot" data, "snd::data::s_slotDataList"). The script reaches slots by name
// through the snd::slot functions (include/snd/snd.h). A slot can sit in a parent slot
// (m_Parent), whose values it adds to its own, and can follow up to four trigger sets and four
// action sets of the event system, whose volume, filters and send it adds as well.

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

/** A slot's copy of its slot data (0x494 bytes). */
struct SlotBuffer {
    struct FakeTag {};
    SlotBuffer(FakeTag, void* parent)
        : m_Name{}, m_ParentName{}, m_VoiceLimit(0), m_Volume(1.0f) {
        *static_cast<u64*>(parent) = 0;
        __builtin_memset(&m_Lpf, 0, sizeof(SlotBuffer) - offsetof(SlotBuffer, m_Lpf));
    }
    SlotBuffer()
        : m_Name{}, m_ParentName{}, m_VoiceLimit(0), m_Volume(1.0f), m_Lpf(0.0f), m_Hpf(0.0f),
          m_UseFilter(0), m_EventSetNames{} {}

    static const s32 EVENT_SET_NAME_COUNT = 8;

    /** Copies `data`. */
    void Set(const SlotData* data);

    char m_Name[0x40];
    char m_ParentName[0x40];
    // How many voices may play at once (negative: any).
    s32 m_VoiceLimit;
    // Multiplies the volume of its voices; the next two are added to their filters.
    f32 m_Volume;
    f32 m_Lpf;
    f32 m_Hpf;
    // Above 0 to put its voices through the biquad filter.
    s32 m_UseFilter;
    // The trigger sets (the first four) and the action sets the slot follows.
    char m_EventSetNames[EVENT_SET_NAME_COUNT][0x80];
};
static_assert(sizeof(SlotBuffer) == 0x494, "SlotBuffer size");

}  // namespace data

class Slot : public Obj, public Param, public HandlePtr {
public:
    /** Makes the slot of `data`. */
    Slot(Manager* owner, const data::SlotData* data);
    // The number of trigger sets and action sets a slot follows.
    static const s32 EVENT_SET_COUNT = 4;

    ~Slot() override;

    /** Gives the slot back to the manager; nothing to do once a frame. */
    void Release() override;
    void Update() override;

    /** The data a slot without its own uses: none. */
    virtual const data::SlotData* const* GetDefaultData() {
        static const data::SlotData* s_DefaultData = DefaultData();
        return &s_DefaultData;
    }
    static const data::SlotData* DefaultData() { return nullptr; }
    /**
     * The values sent to the back end: the slot's own, plus its parent's and its action sets' (the
     * Param vtable reaches them through thunks).
     */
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

    /** Moves the slot's values and the action set volumes by `frames`. */
    void UpdateParam(f32 frames);
    /** Runs each voice's frame (Obj::Update). */
    void UpdateVoices();
    void UpdateSeqVoices();
    void UpdateVibVoices();
    /** Releases the voices that have stopped. */
    void ReleaseStoppedVoices();
    /** Moves each voice's values by `frames` (Voice::IsPlayable). */
    void UpdateVoiceParam(f32 frames);
    void UpdateSeqVoiceParam(f32 frames);
    void UpdateVibVoiceParam(f32 frames);
    /** Asks the back end to update the plain voices. */
    void RequestUpdateVoices();
    /** Adds a voice to the slot and takes one out, giving it back to the manager's pool. */
    void AddVoice(Voice* voice);
    void RemoveVoice(Voice* voice);
    void AddVoice(SeqVoice* voice);
    void RemoveVoice(SeqVoice* voice);
    void AddVoice(VibVoice* voice);
    void RemoveVoice(VibVoice* voice);
    /**
     * Whether `voice` may play: checks its data's decimation and limit and the slot's voice limit,
     * stopping the voice of the lowest priority to make room.
     */
    bool IsPlayable(Voice* voice);
    bool IsPlayable(SeqVoice* voice);
    bool IsPlayable(VibVoice* voice);
    /** The voice called `name` (that `actor` plays). */
    Voice* FindVoice(const char* name, Actor* actor);
    Voice* FindVoice(const char* name);
    /** Stops (over `fade`) or kills the voices (of `actor`). */
    void StopAllFrom(const Fade& fade, Actor* actor);
    void StopAll(Fade fade);
    void KillAllFrom(Actor* actor);
    void KillAll();

    /** Mute, pause and silence the slot's voices over `fade` milliseconds. */
    void Mute(f32 fade, bool force);
    void ResumeMute(f32 fade);
    void Pause(f32 fade);
    void ResumePause(f32 fade);
    void Silent(f32 rate, f32 fade);

    /** Starts the slot's signals. */
    void Initialize();
    /** Whether a voice of `actor` plays; how many voices play the data called `name`. */
    bool IsActiveFrom(Actor* actor);
    s32 CountVoice(const char* name);
    /** Whether this slot or a parent uses the filter. */
    bool IsFilterActive() const;

    // Its place in the manager's list of slots (Manager::m_Slots).
    fnd::ListNode<Slot> m_Node;  // 0x8a0
    // Its copy of the slot data; GetSlotHandle compares its name.
    data::SlotBuffer m_Data;  // 0x8b0
    mutable Handle m_Parent;  // 0xd48
    // The voices playing through the slot: the plain ones, linked by Voice::m_SlotNode, and the
    // sequence and vibration voices, linked by their m_SlotSubNode.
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
static_assert(offsetof(data::SlotBuffer, m_VoiceLimit) == 0x80, "SlotBuffer::m_VoiceLimit");
static_assert(offsetof(Slot, m_Parent) == 0xd48, "Slot::m_Parent");
static_assert(offsetof(Slot, m_Mutex) == 0xde8, "Slot::m_Mutex");
static_assert(offsetof(Slot, m_ActionVolumes) == 0xe88, "Slot::m_ActionVolumes");

}  // namespace snd
