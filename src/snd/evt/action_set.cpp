#include "snd/evt/evt.h"

#include "snd/fade.h"
#include "snd/proxy.h"
#include "snd/snd.h"
#include "snd/voice.h"

namespace snd {
namespace evt {

/** Destroys the actions of the set. */
ActionSet::~ActionSet() {
    for (s32 i = 0; i < m_ActionCount; i++) {
        m_Manager->DestroyAction(m_Actions[i]);
    }
}

/** Has no work once a frame. */
void ActionSet::Update() {}

/** Moves the parameters of every group by `ms` milliseconds. */
void ActionSet::UpdateTime(f32 ms) {
    if (m_ReleaseRequested) {
        return;
    }
    f32 rate = ms / 16.666666f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        m_Groups[i].volume.Update(rate);
        m_Groups[i].lpf.Update(rate);
        m_Groups[i].biquad.Update(rate);
        m_Groups[i].sendAuxA.Update(rate);
    }
    VoiceBase* voice = m_Voice.Get<VoiceBase>();
    if (voice != nullptr && m_VoiceAtPos) {
        voice->SetPos(m_Pos);
    }
}

/** Hands the set back to the manager. */
void ActionSet::Release() {
    m_Manager->ReleaseActionSet(this);
}

/** Makes the actions the data names. */
void ActionSet::SetData(const data::ActionSetData* data) {
    m_Data = data;
    for (s32 i = 0; i < data::ActionSetData::ACTION_COUNT; i++) {
        if (m_Data->actions[i].action != nullptr) {
            m_Actions[m_ActionCount++] = m_Manager->CreateAction(m_Data->actions[i].action);
        }
    }
    for (s32 i = 0; i < m_ActionCount; i++) {
        Action* action = m_Actions[i].Get<Action>();
        if (action != nullptr) {
            Handle self;
            // FAKE: Invalidate(), not clear(), which writes the two halves of the empty handle in the other order.
            self.Invalidate();
            self.Set(GetHandlePtr());
            action->SetActionSet(self);
        }
    }
}

/** Sets the voice that every action of the set works on. */
void ActionSet::SetVoice(const Handle& voice) {
    if (m_Data == nullptr) {
        return;
    }
    for (s32 i = 0; i < m_ActionCount; i++) {
        HandlePtr* ptr = m_Actions[i].GetPtr();
        if (ptr != nullptr) {
            Action::FromHandlePtr(ptr)->SetVoice(voice);
        }
    }
}

/** Sets the mixer slot that every action of the set works on. */
void ActionSet::SetSlot(const Handle& slot) {
    if (m_Data == nullptr) {
        return;
    }
    for (s32 i = 0; i < m_ActionCount; i++) {
        HandlePtr* ptr = m_Actions[i].GetPtr();
        if (ptr != nullptr) {
            Action::FromHandlePtr(ptr)->SetSlot(slot);
        }
    }
}

/** Sets the actor that the set and its actions work on. */
void ActionSet::SetActor(const Handle& actor) {
    if (m_Data == nullptr) {
        return;
    }
    m_Actor = actor;
    for (s32 i = 0; i < m_ActionCount; i++) {
        HandlePtr* ptr = m_Actions[i].GetPtr();
        if (ptr != nullptr) {
            Action::FromHandlePtr(ptr)->SetActor(actor);
        }
    }
}

/** Sets the number that a trigger must have to run the actions of the set. */
void ActionSet::SetTag(s32 tag) {
    if (m_Data == nullptr) {
        return;
    }
    for (s32 i = 0; i < m_ActionCount; i++) {
        HandlePtr* ptr = m_Actions[i].GetPtr();
        if (ptr != nullptr) {
            Action::FromHandlePtr(ptr)->SetTag(tag);
        }
    }
}

/** Moves the set and its actions. */
void ActionSet::SetPos(f32 x, f32 y, f32 z) {
    fnd::Vec3 pos(x, y, z);
    m_Pos = pos;
    for (s32 i = 0; i < m_ActionCount; i++) {
        HandlePtr* ptr = m_Actions[i].GetPtr();
        if (ptr != nullptr) {
            Action::FromHandlePtr(ptr)->SetPos(pos);
        }
    }
}

/** Moves the set and its actions. */
void ActionSet::SetPos(const fnd::Vec3& pos) {
    m_Pos = pos;
    for (s32 i = 0; i < m_ActionCount; i++) {
        HandlePtr* ptr = m_Actions[i].GetPtr();
        if (ptr != nullptr) {
            Action::FromHandlePtr(ptr)->SetPos(pos);
        }
    }
}

/** Plays the sound `name` as the set's own voice. */
void ActionSet::PlayVoice(const char* name, f32 fade) {
    m_Voice = se::Play("", name, Fade(fade), 0.0f, 1.0f);
    m_VoiceAtPos = false;
}

/** Plays the sound `name` at `pos` as the set's own voice. */
void ActionSet::PlayVoicePos(const char* name, const fnd::Vec3& pos, f32 fade) {
    m_Voice = se::PlayPos("", name, pos, Fade(fade), 0.0f, 1.0f);
    m_VoiceAtPos = true;
}

/** Lets the set's own voice fade out. */
void ActionSet::StopVoice(f32 fade) {
    if (m_Voice.isValid()) {
        se::Stop(m_Voice, Fade(fade));
    }
}

/** Whether the set's own voice still exists. */
bool ActionSet::IsVoiceValid() const {
    return m_Voice.isValid();
}

/** The parameters of group `index`. */
ActionSet::Group* ActionSet::GetGroup(s32 index) {
    return &m_Groups[index];
}

/** The number of the one that owns group `index`. */
s32 ActionSet::GetGroupOwner(s32 index) const {
    return m_GroupOwners[index];
}

/** Makes `owner` the owner of group `index`. */
void ActionSet::SetGroupOwner(s32 index, s32 owner) {
    m_GroupOwners[index] = owner;
}

/** The volumes of the groups nobody owns, multiplied. */
f32 ActionSet::GetVolume() const {
    f32 volume = 1.0f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        if (m_GroupOwners[i] < 0) {
            volume *= m_Groups[i].volume.value;
        }
    }
    return volume;
}

/** The low-pass value of the groups nobody owns, added up. */
f32 ActionSet::GetLpf() const {
    f32 lpf = 0.0f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        if (m_GroupOwners[i] < 0) {
            lpf += m_Groups[i].lpf.value;
        }
    }
    return lpf;
}

/** The biquad filter value of the groups nobody owns, added up. */
f32 ActionSet::GetBiquad() const {
    f32 biquad = 0.0f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        if (m_GroupOwners[i] < 0) {
            biquad += m_Groups[i].biquad.value;
        }
    }
    return biquad;
}

/** What the groups nobody owns send to the first effect bus, added up. */
f32 ActionSet::GetSendAuxA() const {
    f32 send = 0.0f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        if (m_GroupOwners[i] < 0) {
            send += m_Groups[i].sendAuxA.value;
        }
    }
    return send;
}

/** The volumes of the groups of `owner`, multiplied. */
f32 ActionSet::GetVolume(s32 owner) const {
    f32 volume = 1.0f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        if (m_GroupOwners[i] == owner) {
            volume *= m_Groups[i].volume.value;
        }
    }
    return volume;
}

/** The low-pass value of the groups of `owner`, added up. */
f32 ActionSet::GetLpf(s32 owner) const {
    f32 lpf = 0.0f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        if (m_GroupOwners[i] == owner) {
            lpf += m_Groups[i].lpf.value;
        }
    }
    return lpf;
}

/** What the groups of `owner` send to the first effect bus, added up. */
f32 ActionSet::GetSendAuxA(s32 owner) const {
    f32 send = 0.0f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        if (m_GroupOwners[i] == owner) {
            send += m_Groups[i].sendAuxA.value;
        }
    }
    return send;
}

/** Moves every parameter back to its default over `fade` milliseconds and frees the groups. */
void ActionSet::ResetParams(f32 fade) {
    if (fade == 0.0f) {
        for (s32 i = 0; i < GROUP_COUNT; i++) {
            Group& group = m_Groups[i];
            group.volume.target = 1.0f;
            group.volume.value = 1.0f;
            group.volume.step = 0.0f;
            group.lpf.target = 0.0f;
            group.lpf.value = 0.0f;
            group.lpf.step = 0.0f;
            group.biquad.target = 0.0f;
            group.biquad.value = 0.0f;
            group.biquad.step = 0.0f;
            group.sendAuxA.target = 0.0f;
            group.sendAuxA.value = 0.0f;
            group.sendAuxA.step = 0.0f;
            m_GroupOwners[i] = -1;
        }
        return;
    }
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        Group& group = m_Groups[i];
        group.volume.target = 1.0f;
        group.volume.step = (1.0f - group.volume.value) / (fade / g_Proxy->GetFrameMilliSeconds());
        group.lpf.target = 0.0f;
        group.lpf.step = (0.0f - group.lpf.value) / (fade / g_Proxy->GetFrameMilliSeconds());
        group.biquad.target = 0.0f;
        group.biquad.step = (0.0f - group.biquad.value) / (fade / g_Proxy->GetFrameMilliSeconds());
        group.sendAuxA.target = 0.0f;
        group.sendAuxA.step = (0.0f - group.sendAuxA.value) / (fade / g_Proxy->GetFrameMilliSeconds());
        m_GroupOwners[i] = -1;
    }
}

/** An event called `name` without data. */
Event::Event(Manager* manager, const char* name)
    : Name(name), m_Manager(manager), m_Data(nullptr), m_Script(nullptr), m_Finished(false), m_Running(false) {}

}  // namespace evt
}  // namespace snd
