#include "snd/evt/evt.h"

#include "snd/fade.h"
#include "snd/manager.h"
#include "snd/slot.h"
#include "snd/snd.h"
#include "snd/voice.h"

namespace snd {
namespace evt {

// 0x710008b320
Action::~Action() {
    // The original tests its own voice here and does nothing with the result.
    if (m_OwnVoice.isValid()) {
    }
    if (m_Event.isValid()) {
        m_Manager->m_Owner->m_EvtManager->DestroyEvent(m_Event);
    }
}

// 0x710008b548
void Action::Update() {}

// 0x710008b54c
void Action::UpdateTime(f32 ms) {}

// 0x710008b550
void Action::Release() { m_Manager->ReleaseAction(this); }

// Sets what the action does.
// 0x710008b55c
void Action::SetData(const data::ActionData* data) { m_Data = data; }

// Sets the voice that the action works on.
// 0x710008b564
void Action::SetVoice(const Handle& voice) { m_Voice = voice; }

// Sets the mixer slot that the action works on.
// 0x710008b578
void Action::SetSlot(const Handle& slot) { m_Slot = slot; }

// Sets the actor that the action works on.
// 0x710008b58c
void Action::SetActor(const Handle& actor) { m_Actor = actor; }

// Sets the set whose values the action moves.
// 0x710008b5a0
void Action::SetActionSet(const Handle& set) { m_ActionSet = set; }

// Sets the number that a trigger must have to run the action.
// 0x710008b5b4
void Action::SetTag(s32 tag) { m_Tag = tag; }

// 0x710008b5bc
s32 Action::GetId() const {
    if (m_Data != nullptr) {
        return m_Data->id;
    }
    return 0;
}

// Sets the action's position.
// 0x710008b5d4
void Action::SetPos(const fnd::Vec3& pos) { m_Pos = pos; }

// Whether the action moves the parameter `ramp` of `set`.
static inline bool IsRampEnabled(const data::ActionRampData& ramp, const ActionSet* set) {
    return ramp.enable != 0 && set != nullptr;
}

// 0x710008b5e8
void Action::Execute(f32 volume) {
    if (m_ReleaseRequested) {
        return;
    }
    if (m_Data == nullptr) {
        return;
    }
    HandlePtr* set_ptr = m_ActionSet.GetPtr();
    ActionSet* set = ActionSet::FromHandlePtr(set_ptr);
    Voice* own_voice = m_OwnVoice.Get<Voice>();
    Voice* voice = m_Voice.Get<Voice>();
    Slot* slot = m_Slot.Get<Slot>();
    m_Executed = true;
    f32 scale = m_Data->useVolume != 0 ? volume : 1.0f;

    if (m_Data->playVoice != 0 && m_Data->voice != nullptr) {
        if (set_ptr != nullptr && !set->IsVoiceValid()) {
            if (m_Data->noPos != 0) {
                set->PlayVoice(m_Data->voice, m_Data->fadeIn);
            } else {
                set->PlayVoicePos(m_Data->voice, m_Pos, m_Data->fadeIn);
            }
        } else if (!m_OwnVoice.isValid()) {
            if (m_Data->noPos != 0) {
                m_OwnVoice = se::Play("", m_Data->voice, Fade(m_Data->fadeIn), 0.0f, 1.0f);
            } else {
                m_OwnVoice = se::PlayPos("", m_Data->voice, m_Pos, Fade(m_Data->fadeIn), 0.0f, 1.0f);
            }
        }
    }

    if (m_Data->stopVoice != 0) {
        if (set_ptr != nullptr && set->IsVoiceValid()) {
            set->StopVoice(m_Data->fadeOut);
        } else if (own_voice != nullptr) {
            own_voice->Stop(Fade(m_Data->fadeOut), false);
        }
        if (voice != nullptr) {
            voice->Stop(Fade(m_Data->fadeOut), false);
        } else if (slot != nullptr) {
            slot->StopAll(Fade(m_Data->fadeOut));
        }
    }

    if (IsRampEnabled(m_Data->volume, set)) {
        set->GetGroup(m_Data->group)->volume.MoveTo(scale * m_Data->volume.value, m_Data->volume.time);
        set->SetGroupOwner(m_Data->group, m_Data->volume.owner);
    }
    if (IsRampEnabled(m_Data->lpf, set)) {
        set->GetGroup(m_Data->group)->lpf.MoveTo(scale * m_Data->lpf.value, m_Data->lpf.time);
        set->SetGroupOwner(m_Data->group, m_Data->lpf.owner);
    }
    if (IsRampEnabled(m_Data->biquad, set)) {
        set->GetGroup(m_Data->group)->biquad.MoveTo(scale * m_Data->biquad.value, m_Data->biquad.time);
        set->SetGroupOwner(m_Data->group, m_Data->biquad.owner);
    }
    if (IsRampEnabled(m_Data->sendAuxA, set)) {
        set->GetGroup(m_Data->group)->sendAuxA.MoveTo(scale * m_Data->sendAuxA.value, m_Data->sendAuxA.time);
        set->SetGroupOwner(m_Data->group, m_Data->sendAuxA.owner);
    }

    if (m_Data->runEvent != 0 && !m_Event.isValid()) {
        m_Event = m_Manager->m_Owner->m_EvtManager->Run(m_Data->event);
        if (m_Event.isValid()) {
            Event::FromHandlePtr(m_Event.GetPtr())->SetActor(m_Actor);
            Event::FromHandlePtr(m_Event.GetPtr())->SetSlot(m_Slot);
            Event::FromHandlePtr(m_Event.GetPtr())->SetVoice(m_Voice);
        }
    }
}

// 0x710008bbf4
ActionSet::ActionSet(ActionManager* manager, const char* name)
    : Name(name), m_Manager(manager), m_Data(nullptr), m_ReleaseRequested(false), unk_44(0),
      m_ActionCount(0), m_Pos(), m_VoiceAtPos(false) {
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        Group& group = m_Groups[i];
        group.volume.value = 1.0f;
        group.volume.target = 1.0f;
        group.volume.step = 0.0f;
        group.lpf.value = 0.0f;
        group.lpf.target = 0.0f;
        group.lpf.step = 0.0f;
        group.biquad.value = 0.0f;
        group.biquad.target = 0.0f;
        group.biquad.step = 0.0f;
        group.sendAuxA.value = 0.0f;
        group.sendAuxA.target = 0.0f;
        group.sendAuxA.step = 0.0f;
    }
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        m_GroupOwners[i] = -1;
    }
}

}  // namespace evt
}  // namespace snd
