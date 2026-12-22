#include "snd/evt/evt.h"

#include "snd/fade.h"
#include "snd/proxy.h"
#include "snd/snd.h"
#include "snd/voice.h"

namespace snd {
namespace evt {

// 0x710008bdc0
ActionSet::~ActionSet() {
    for (s32 i = 0; i < m_ActionCount; i++) {
        m_Manager->DestroyAction(m_Actions[i]);
    }
}

// 0x710008c010
void ActionSet::Update() {}

// 0x710008c014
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

// 0x710008c1a4
void ActionSet::Release() { m_Manager->ReleaseActionSet(this); }

// 0x710008c1b0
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
            // FAKE: Invalidate() orders m_Index before m_Serial.
            self.Invalidate();
            self.Set(GetHandlePtr());
            action->SetActionSet(self);
        }
    }
}

// 0x710008c4a0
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

// 0x710008c518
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

// 0x710008c590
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

// 0x710008c618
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

// 0x710008c690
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

// 0x710008c72c
void ActionSet::SetPos(const fnd::Vec3& pos) {
    m_Pos = pos;
    for (s32 i = 0; i < m_ActionCount; i++) {
        HandlePtr* ptr = m_Actions[i].GetPtr();
        if (ptr != nullptr) {
            Action::FromHandlePtr(ptr)->SetPos(pos);
        }
    }
}

// 0x710008c7ac
void ActionSet::PlayVoice(const char* name, f32 fade) {
    m_Voice = se::Play("", name, Fade(fade), 0.0f, 1.0f);
    m_VoiceAtPos = false;
}

// 0x710008c824
void ActionSet::PlayVoicePos(const char* name, const fnd::Vec3& pos, f32 fade) {
    m_Voice = se::PlayPos("", name, pos, Fade(fade), 0.0f, 1.0f);
    m_VoiceAtPos = true;
}

// 0x710008c8b0
void ActionSet::StopVoice(f32 fade) {
    if (m_Voice.isValid()) {
        se::Stop(m_Voice, Fade(fade));
    }
}

// 0x710008c90c
bool ActionSet::IsVoiceValid() const { return m_Voice.isValid(); }

// 0x710008c914
ActionSet::Group* ActionSet::GetGroup(s32 index) { return &m_Groups[index]; }

// 0x710008c924
s32 ActionSet::GetGroupOwner(s32 index) const { return m_GroupOwners[index]; }

// 0x710008c930
void ActionSet::SetGroupOwner(s32 index, s32 owner) { m_GroupOwners[index] = owner; }

// 0x710008c93c
f32 ActionSet::GetVolume() const {
    f32 volume = 1.0f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        if (m_GroupOwners[i] < 0) {
            volume *= m_Groups[i].volume.value;
        }
    }
    return volume;
}

// 0x710008c990
f32 ActionSet::GetLpf() const {
    f32 lpf = 0.0f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        if (m_GroupOwners[i] < 0) {
            lpf += m_Groups[i].lpf.value;
        }
    }
    return lpf;
}

// 0x710008c9e8
f32 ActionSet::GetBiquad() const {
    f32 biquad = 0.0f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        if (m_GroupOwners[i] < 0) {
            biquad += m_Groups[i].biquad.value;
        }
    }
    return biquad;
}

// 0x710008ca40
f32 ActionSet::GetSendAuxA() const {
    f32 send = 0.0f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        if (m_GroupOwners[i] < 0) {
            send += m_Groups[i].sendAuxA.value;
        }
    }
    return send;
}

// 0x710008ca98
f32 ActionSet::GetVolume(s32 owner) const {
    f32 volume = 1.0f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        if (m_GroupOwners[i] == owner) {
            volume *= m_Groups[i].volume.value;
        }
    }
    return volume;
}

// 0x710008caec
f32 ActionSet::GetLpf(s32 owner) const {
    f32 lpf = 0.0f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        if (m_GroupOwners[i] == owner) {
            lpf += m_Groups[i].lpf.value;
        }
    }
    return lpf;
}

// 0x710008cb44
f32 ActionSet::GetSendAuxA(s32 owner) const {
    f32 send = 0.0f;
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        if (m_GroupOwners[i] == owner) {
            send += m_Groups[i].sendAuxA.value;
        }
    }
    return send;
}

// 0x710008cb9c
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

// 0x710008cd94
Event::Event(Manager* manager, const char* name)
    : Name(name), m_Manager(manager), m_Data(nullptr), m_Script(nullptr), m_Finished(false), m_Running(false) {}

}  // namespace evt
}  // namespace snd
