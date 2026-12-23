#pragma once

// snd::SeqVoice: a sequence voice (class name from RTTI), a voice that plays other voices, its
// elements, one of the ways data::SeqVoiceBuffer::Type names: a random one, the next of a
// shuffled or cycled order, all at once, the first whose condition holds, one after another, by
// the listener's distance, blended by distance, as layers with their own volumes, or as their
// event flags change. The elements are children: voices with their own handles (Children), whose
// m_Parent names the sequence. Most calls go on to every child.

#include "snd/data/voice_buffer.h"
#include "snd/handle_ptr.h"
#include "snd/voice.h"
#include "types.h"

namespace snd {

class Manager;
class Slot;
struct PlayParam;

class SeqVoice : public Voice {
public:
    // The handles of the children, one set per type (0x1528 bytes, in the sound library's
    // memory).
    struct Children {
        // (0x710004b7a8)
        Children() : m_ParallelLoop{}, m_ParallelEnded{}, m_SequenceIndex(0), m_EventStarted{} {}

        Handle m_Random;
        Handle m_Shuffle;
        Handle m_Cycle;
        Handle m_Parallel[data::SeqVoiceInfo::ELEMENT_MAX];
        bool m_ParallelLoop[data::SeqVoiceInfo::ELEMENT_MAX];
        bool m_ParallelEnded[data::SeqVoiceInfo::ELEMENT_MAX];
        Handle m_Select;
        Handle m_Sequence;
        s32 m_SequenceIndex;
        Handle m_Distance[data::SeqVoiceInfo::ELEMENT_MAX];
        Handle m_Blend;
        Handle m_Layer[data::SeqVoiceInfo::ELEMENT_MAX];
        // The event flags of an event-driven sequence and whether each has started its voice.
        Handle m_EventFlag[data::SeqVoiceInfo::ELEMENT_MAX];
        bool m_EventStarted[data::SeqVoiceInfo::ELEMENT_MAX];
        Handle m_Event[data::SeqVoiceInfo::ELEMENT_MAX];
    };

    // Plays the sequence `data` (with `sub` merged into it) in `slot` for `actor`, or at a
    // position (0x7100041f5c, 0x7100042760).
    SeqVoice(Manager* owner, Slot* slot, const char* name, const data::SeqVoiceData* data,
             data::SeqVoiceInfo* info, const data::VoiceBuffer* sub, Actor* actor, const PlayParam& param,
             VoiceBase* parent = nullptr);
    SeqVoice(Manager* owner, Slot* slot, const char* name, const data::SeqVoiceData* data,
             data::SeqVoiceInfo* info, const data::VoiceBuffer* sub, f32 x, f32 y, f32 z, const PlayParam& param,
             VoiceBase* parent = nullptr);
    // (0x7100042990)
    ~SeqVoice() override;

    void Release() override;
    void Update() override;
    // (0x710004a580)
    SND_RUNTIME_TYPEINFO(Voice)

    void ReleaseIfStopped() override;
    // (0x710004318c)
    void UpdateParam(f32 frames) override;
    f32 GetDistance() const override;
    void StopFrom(Fade fade, Actor* actor, bool force) override;
    void Stop(Fade fade, bool force) override;
    void KillFrom(Actor* actor) override;
    void Kill() override;
    void MuteFrom(f32 fade, Actor* actor) override;
    void Mute(f32 fade, bool force) override;
    void ResumeMuteFrom(f32 fade, Actor* actor) override;
    void ResumeMute(f32 fade) override;
    void PauseFrom(f32 fade, Actor* actor) override;
    void Pause(f32 fade, bool force) override;
    void ResumePauseFrom(f32 fade, Actor* actor) override;
    void ResumePause(f32 fade) override;
    void Pause2From(f32 fade, Actor* actor) override;
    void Pause2(f32 fade, bool force) override;
    void ResumePause2From(f32 fade, Actor* actor) override;
    void ResumePause2(f32 fade) override;
    bool IsActiveFrom(Actor* actor) override;
    bool IsActive() override;
    bool IsMuted() const override;
    bool IsPaused() const override;
    void SetChildVolume(f32 vol, f32 fade, u32 index) override;
    f32 GetChildVolume(u32 index) override;
    Handle GetChildHandle(u32 index) override;
    f32 CalcDistance() override;
    f32 GetPlayTime(s32 offset) override;
    bool IsPlayStarted() override;
    void UpdatePlayState() override;
    f32 GetStopTime() const override;
    // CalcVolume(nullptr) (0x7100048b94; its Param-base thunk 0x7100048d88).
    f32 CalcVolume() const override;
    void SetFlags(u32 flags) override;
    void OnFlags(u32 flags) override;
    void OffFlags(u32 flags) override;
    void SetHold(bool hold) override;
    bool IsSlotActive() override;
    s32 GetDataType() const override;
    s32 GetDataIndex() const override;
    bool UpdateVoice(bool force) override;

    // Sets the parameters of the data and starts the children's storage (0x7100041874).
    void Initialize(const PlayParam& param);
    // Stops over `time` milliseconds (0x7100042bb8) or the way `fade` does (0x7100045af8): through
    // the voice's release if its data has one, else by stopping the children.
    void StopWithTime(f32 time, bool force);
    void StopWithFade(const Fade& fade, bool force);
    // Ends the voice and kills the children (0x7100043994).
    void KillVoice();
    // Whether the listener is beyond the data's range, which stops the voice (0x7100043c10).
    bool IsOutOfRange();
    // The play of each type (0x7100043d58-0x7100045738).
    void UpdateRandom();
    void UpdateShuffle();
    void UpdateCycle();
    void UpdateParallel();
    void UpdateSelect();
    void UpdateSequence();
    void UpdateDistance();
    void UpdateBlend();
    void UpdateLayer();
    void UpdateEvent();
    // How many children play under `label` (0x71000488fc).
    u32 CountLabel(const char* label);
    // The volume with the slot's, the actor's, the sequence's and the linked voice's, skipping
    // `skip` (0x7100048b9c), and without the output mode, link and signal factors for a vibration
    // (0x7100048d94).
    f32 CalcVolume(Slot* skip);
    f32 CalcVibrationVolume(Slot* skip);
    // The pan and the pitch with the parents' (0x7100048f18, 0x7100048f70).
    f32 CalcTotalPan();
    f32 CalcTotalPitch();
    // Plays the element `data` as a child; `length` gets its length (0x710004a394).
    VoiceHandle PlayChild(const data::VoiceBuffer* data, data::SeqVoiceInfo::Element* element, f32* length,
                          bool layer);

private:
    // Calls `func` with every child the type has.
    template <typename F>
    void ForEachChild(F func) {
        ForEachChild(func, func);
    }
    // The same, calling `cycleFunc` for the child of a cycle.
    template <typename F, typename G>
    void ForEachChild(F& func, G& cycleFunc);

public:
    // Its place in its slot's list of sequence voices (Slot::m_SeqVoices).
    fnd::LinkNode<SeqVoice> m_SlotSubNode;  // 0xa50
    data::SeqVoiceBuffer* m_Buffer;      // 0xa60
    // The play state of its data. FIXME: one field under two names; it hides VoiceBase::m_Info.
    union {
        data::SeqVoiceInfo* m_Info;
        data::SeqVoiceInfo* m_SeqInfo;
    };  // 0xa68
    Children* m_Children;  // 0xa70
    // Set until the first update has started the voice.
    bool m_Starting;
    // The parents' volume as last computed.
    f32 m_ParentVolume;
    bool m_Prepared;
};
static_assert(sizeof(SeqVoice) == 0xa88, "SeqVoice layout");
static_assert(offsetof(SeqVoice, m_SlotSubNode) == 0xa50, "SeqVoice layout");
static_assert(offsetof(SeqVoice, m_Children) == 0xa70, "SeqVoice layout");
static_assert(sizeof(SeqVoice::Children) == 0x1528, "SeqVoice::Children layout");

}  // namespace snd
