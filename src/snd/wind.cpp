#include "snd/env.h"

#include <cmath>
#include <cstring>

#include "snd/evt/evt.h"
#include "snd/fade.h"
#include "snd/fnd/fast_alloc.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/snd.h"
#include "snd/target/base.h"
#include "snd/voice.h"
#include "snd/evt/trigger.h"
#include "snd/fnd/math.h"

namespace snd {
namespace fnd {

template class FastAlloc<Wind::Group, 0>;

// FAKE: `Wind::Element::m_Name` lacks `{}` in `include/snd/env.h`; mirror `Element` with
// `char m_Name[0x40]{}` here so `Alloc()` matches without modifying the shared header.
template <>
Wind::Element* FastAlloc<Wind::Element, 0>::Alloc() {
    struct ElementInit {
        s32 m_Type = 1;
        Handle m_Voice;
        std::vector<Wind::Pos*> m_Positions;
        char m_Name[0x40]{};
        SlotHandle m_Slot;
        f32 m_Range = 0.0f;
        bool m_OutOfRange = false;
        s32 m_State = 0;
        s32 m_PosIndex = 0;
        Vec3 m_Pos;
        f32 m_Speed = 0.5f;
        f32 m_RateMin = 1.0f;
        f32 m_RateMax = 1.0f;
        f32 m_RatePeriod = 0.0f;
        f32 m_Rate = 1.0f;
        f32 m_RateStep = 0.0f;
        Handle m_TriggerSet;
        Handle m_ActionSet;
        s32 m_Tag = 0;
    };
    Wind::Element* obj = TakeSlot();
    new (obj) ElementInit();
    return obj;
}

template class FastAlloc<Wind::Element, 0>;
template class FastAlloc<Wind::Pos, 0>;

}  // namespace fnd
}  // namespace snd

namespace snd {

// The plane and space distances between two points, the angle in degrees from the first point to
// the second on the plane, and a step of `dist` along `angle` (snd/fnd/vec3.h).
using fnd::Angle;
using fnd::Distance;
using fnd::AddPolar;

namespace {

Wind* s_Instance;

// The height of a position that is not set.
const f32 NO_HEIGHT = -100000.0f;
// The milliseconds of a frame at 60 frames per second.
const f32 FRAME_MSEC = 1000.0f / 60.0f;

}  // namespace

// 0x7100084000
// Where the wind is heard from: the current listener's position, or the manager's fixed one;
// (0, NO_HEIGHT, 0) without a listener.
fnd::Vec3 GetListenerPos() {
    fnd::Vec3 pos(0.0f, NO_HEIGHT, 0.0f);
    Handle listener = Manager::GetInstance()->GetListenerHandle();
    if (listener.isValid()) {
        pos = listener.Get<Listener>()->GetPosition();
        if (pos.y > NO_HEIGHT && Manager::GetInstance()->IsListenerPosOverridden()) {
            pos = Manager::GetInstance()->GetListenerPosOverride();
        }
    }
    return pos;
}

// 0x7100082bb8
Wind::~Wind() {
    Stop(0.0f);
    while (m_Groups.size() != 0) {
        m_GroupAlloc.Free(m_Groups.back());
        m_Groups.pop_back();
    }
    m_PosAlloc.Finalize();
    m_ElementAlloc.Finalize();
    m_GroupAlloc.Finalize();
}

// 0x7100082f18
void Wind::Stop(f32 fade) {
    for (Group* group : m_Groups) {
        Stop(group, fade);
    }
    m_Current = nullptr;
}

// 0x71000832b4
void Wind::Update() {
    if (m_Paused) {
        return;
    }
    for (Group* group : m_Groups) {
        for (Element* element : group->m_Elements) {
            UpdateElement(element);
        }
    }
}

// 0x7100083324
void Wind::AddGroup(const char* name) {
    Group* found = nullptr;
    for (Group* group : m_Groups) {
        if (std::strcmp(group->m_Name, name) == 0) {
            found = group;
            break;
        }
    }
    if (found != nullptr) {
        return;
    }
    Group* group = m_GroupAlloc.Create();
    std::strcpy(group->m_Name, name);
    m_Groups.emplace_back(group);
}

// 0x71000834fc
void Wind::RemoveGroup(const char* name) {
    for (std::vector<Group*>::iterator it = m_Groups.begin(); it != m_Groups.end(); ++it) {
        Group* group = *it;
        if (std::strcmp(group->m_Name, name) == 0) {
            Stop(group, 0.0f);
            m_GroupAlloc.Free(*it);
            m_Groups.erase(it);
            return;
        }
    }
}

// 0x710008360c
void Wind::Stop(Group* group, f32 fade) {
    for (Element*& element : group->m_Elements) {
        if (Voice* voice = element->m_Voice.Get<Voice>()) {
            voice->Stop(Fade(fade), true);
        }
        if (element->m_TriggerSet.isValid()) {
            DestroySoundTrigger(element->m_TriggerSet);
        }
        if (element->m_ActionSet.isValid()) {
            DestroySoundAction(element->m_ActionSet);
        }
    }
    ClearGroup(group);
}

// 0x7100083710
void Wind::RemoveAllGroups() {
    while (m_Groups.size() != 0) {
        RemoveGroup(m_Groups.back()->m_Name);
    }
    m_Last = nullptr;
}

// 0x7100083754
void Wind::Play(const data::WindData* data) {
    if (m_Current != nullptr && std::strcmp(m_Current->name, data->name) == 0) {
        return;
    }
    m_Current = data;
    m_Last = data;
    for (s32 i = 0; i < data->count; i++) {
        const data::WindElementData& elementData = data->elements[i];
        if (elementData.name == nullptr) {
            continue;
        }
        Element* element = m_ElementAlloc.Create();
        element->m_Type = elementData.type;
        element->m_Speed = elementData.speed;
        element->m_RateMin = elementData.rateMin / 100.0f;
        element->m_RateMax = elementData.rateMax / 100.0f;
        element->m_RatePeriod = elementData.ratePeriod / FRAME_MSEC;
        element->m_Rate = 1.0f;
        element->m_RateStep = 0.0f;
        element->m_Tag = static_cast<s32>(elementData.tag);
        for (const data::WindPosData& posData : elementData.positions) {
            if (posData.type == 0) {
                continue;
            }
            Pos* pos = m_PosAlloc.Create(posData.type,
                                         fnd::Vec3(posData.start[0], posData.start[1], posData.start[2]),
                                         fnd::Vec3(posData.end[0], posData.end[1], posData.end[2]));
            element->m_Positions.emplace_back(pos);
        }
        AddElement(elementData.name, element, Manager::GetInstance()->GetSlotHandle(elementData.slotName));
    }
}

// 0x7100083a7c
void Wind::AddElement(const char* name, Element* element, SlotHandle slot) {
    if (m_Groups.size() == 0) {
        return;
    }
    std::strcpy(element->m_Name, name);
    element->m_Slot = slot;
    element->m_Range = 0.0f;
    element->m_OutOfRange = false;
    element->m_State = Element::STATE_START;
    m_Groups.back()->m_Elements.emplace_back(element);
}

// 0x7100083bcc
void Wind::ClearGroup(Group* group) {
    while (group->m_Elements.size() != 0) {
        Element* element = group->m_Elements.back();
        while (element->m_Positions.size() != 0) {
            m_PosAlloc.Free(element->m_Positions.back());
            element->m_Positions.pop_back();
        }
        element->m_Positions.shrink_to_fit();
        m_ElementAlloc.Free(element);
        group->m_Elements.pop_back();
    }
    group->m_Elements.shrink_to_fit();
}

// 0x7100083d70
void Wind::Pause(f32 fade) {
    for (Group* group : m_Groups) {
        for (Element* element : group->m_Elements) {
            if (Voice* voice = element->m_Voice.Get<Voice>()) {
                voice->Pause(fade, false);
            }
        }
    }
    m_Paused = true;
}

// 0x7100083e1c
void Wind::ResumePause(f32 fade) {
    for (Group* group : m_Groups) {
        for (Element* element : group->m_Elements) {
            if (Voice* voice = element->m_Voice.Get<Voice>()) {
                voice->ResumePause(fade);
            }
        }
    }
    m_Paused = false;
}

// Places `set` at `at`, at the height of `hear` kept in the height band of `pos` unless the band
// spans -100 to 100.
template <typename T>
inline void PlaceAt(T* set, const Wind::Pos* pos, const fnd::Vec3& at, const fnd::Vec3& hear) {
    if (pos->m_Start.y <= -100.0f && pos->m_End.y >= 100.0f) {
        set->SetPos(at.x, hear.y, at.z);
    } else if (hear.y < pos->m_Start.y) {
        set->SetPos(at.x, pos->m_Start.y, at.z);
    } else if (hear.y > pos->m_End.y) {
        set->SetPos(at.x, pos->m_End.y, at.z);
    } else {
        set->SetPos(at.x, hear.y, at.z);
    }
}

// 0x71000840d8
void Wind::UpdateElement(Element* element) {
    Handle listener = Manager::GetInstance()->GetListenerHandle();
    if (!listener.isValid()) {
        return;
    }
    // Where the wind is heard from, and where the listener itself is.
    fnd::Vec3 hearPos = GetListenerPos();
    fnd::Vec3 listenerPos = listener.Get<Listener>()->GetPosition();
    if (listenerPos.y <= NO_HEIGHT) {
        return;
    }

    if (element->m_Type == Element::TYPE_TRIGGER) {
        // The trigger set and the action set sit at the first point, at the height of the
        // listener kept within the points' heights.
        if (element->m_State == Element::STATE_START) {
            element->m_State = Element::STATE_PLAY;
            element->m_PosIndex = 0;
            const Pos* pos = element->m_Positions[0];
            element->m_Pos = pos->m_Start;
            element->m_TriggerSet = CreateSoundTrigger(element->m_Name);
            if (evt::TriggerSet* trigger = element->m_TriggerSet.Get<evt::TriggerSet>()) {
                trigger->SetId(element->m_Tag);
                trigger->SetHeight(pos->m_Start.y, pos->m_End.y);
                if (pos->m_Type == 5) {
                    trigger->SetRange(
                        fnd::Distance(pos->m_Start.x, pos->m_Start.z, pos->m_End.x, pos->m_End.z));
                }
                PlaceAt(trigger, pos, element->m_Pos, hearPos);
            }
            element->m_ActionSet = CreateSoundAction(element->m_Name);
            if (evt::ActionSet* set = element->m_ActionSet.Get<evt::ActionSet>()) {
                set->SetTag(element->m_Tag);
                PlaceAt(set, pos, element->m_Pos, hearPos);
            }
        } else if (element->m_State == Element::STATE_PLAY) {
            const Pos* pos = element->m_Positions[element->m_PosIndex];
            element->m_Pos = pos->m_Start;
            if (evt::TriggerSet* trigger = element->m_TriggerSet.Get<evt::TriggerSet>()) {
                trigger->SetHeight(pos->m_Start.y, pos->m_End.y);
                if (pos->m_Type == 5) {
                    trigger->SetRange(
                        fnd::Distance(pos->m_Start.x, pos->m_Start.z, pos->m_End.x, pos->m_End.z));
                }
                PlaceAt(trigger, pos, element->m_Pos, hearPos);
            }
            if (evt::ActionSet* set = element->m_ActionSet.Get<evt::ActionSet>()) {
                PlaceAt(set, pos, element->m_Pos, hearPos);
            }
        }
        return;
    }

    if (element->m_State == Element::STATE_START) {
        element->m_State = Element::STATE_PLAY;
        element->m_PosIndex = 0;
        const Pos* pos = element->m_Positions[0];
        element->m_Pos = pos->m_Start;
        element->m_Voice = se::PlayPos("wind", element->m_Name, element->m_Pos, Fade(0.0f), 0.0f, 1.0f);
        Voice* voice = element->m_Voice.Get<Voice>();
        if (voice == nullptr) {
            return;
        }
        voice->SetFlags(8);
        element->m_Range = voice->GetDistance();
        if (!(pos->m_Start.y <= -100.0f && pos->m_End.y >= 100.0f)) {
            voice->SetPos(element->m_Pos);
        } else {
            voice->SetPos(element->m_Pos.x, listenerPos.y, element->m_Pos.z);
        }
        return;
    }
    if (element->m_State != Element::STATE_PLAY) {
        return;
    }

    // The speed rate swings between its bounds.
    if (element->m_RatePeriod > 0.0f) {
        if (element->m_RateStep == 0.0f) {
            element->m_RateStep = (element->m_RateMax - element->m_RateMin) / element->m_RatePeriod;
        }
        element->m_Rate += element->m_RateStep * g_Target->GetFrameCount();
        if (element->m_RateStep < 0.0f) {
            if (element->m_Rate <= element->m_RateMin) {
                element->m_RateStep = (element->m_RateMax - element->m_RateMin) / element->m_RatePeriod;
                element->m_Rate = element->m_RateMin;
            }
        } else if (element->m_Rate >= element->m_RateMax) {
            element->m_RateStep = (element->m_RateMin - element->m_RateMax) / element->m_RatePeriod;
            element->m_Rate = element->m_RateMax;
        }
    }

    // Move towards the end of the current point, on to the next point once there.
    f32 speed = element->m_Speed;
    f32 rate = element->m_Rate;
    f32 frames = g_Target->GetFrameCount();
    f32 scale = m_SpeedScale;
    const Pos* pos = element->m_Positions[element->m_PosIndex];
    f32 dist;
    if (pos->IsFlat()) {
        dist = Distance(element->m_Pos.x, element->m_Pos.z, pos->m_End.x, pos->m_End.z);
    } else {
        dist = Distance(element->m_Pos.x, element->m_Pos.y, element->m_Pos.z, pos->m_End.x, pos->m_End.y,
                        pos->m_End.z);
    }
    if (dist == 0.0f) {
        element->m_PosIndex++;
        if (element->m_PosIndex >= element->m_Positions.size()) {
            element->m_PosIndex = 0;
        }
        element->m_Pos = element->m_Positions[element->m_PosIndex]->m_Start;
    } else {
        f32 move = speed * rate * frames * scale;
        if (dist <= move) {
            element->m_Pos = pos->m_End;
        } else if (pos->IsFlat()) {
            f32 angle = Angle(element->m_Pos.x, element->m_Pos.z, pos->m_End.x, pos->m_End.z);
            AddPolar(move, angle, &element->m_Pos.x, &element->m_Pos.z);
            element->m_Pos.y = listenerPos.y;
        } else {
            // A step of `move` along the largest axis.
            f32 endX = pos->m_End.x;
            f32 endY = pos->m_End.y;
            f32 endZ = pos->m_End.z;
            f32 x = element->m_Pos.x;
            f32 y = element->m_Pos.y;
            f32 z = element->m_Pos.z;
            f32 dx = endX - x;
            f32 dy = endY - y;
            f32 dz = endZ - z;
            f32 ax = std::fabs(dx);
            f32 ay = std::fabs(dy);
            f32 az = std::fabs(dz);
            f32 len = ay > ax ? ay : ax;
            len = az > len ? az : len;
            if (len != 0.0f) {
                dx /= len;
                dy /= len;
                dz /= len;
            }
            dx *= move;
            dy *= move;
            dz *= move;
            x += dx;
            y += dy;
            z += dz;
            element->m_Pos.x = x;
            element->m_Pos.y = y;
            element->m_Pos.z = z;
        }
    }

    Voice* voice = element->m_Voice.Get<Voice>();
    if (voice != nullptr) {
        if (!(pos->m_Start.y <= -100.0f && pos->m_End.y >= 100.0f)) {
            voice->SetPos(element->m_Pos);
        } else {
            voice->SetPos(element->m_Pos.x, listenerPos.y, element->m_Pos.z);
        }
    }

    // Out of the voice's reach the voice stops; it starts again once the listener is back.
    if (Distance(listenerPos, element->m_Pos) < element->m_Range) {
        if (element->m_OutOfRange) {
            element->m_OutOfRange = false;
            element->m_Voice = se::PlayPos("wind", element->m_Name, element->m_Pos, Fade(0.0f), 0.0f, 1.0f);
            Voice* restarted = element->m_Voice.Get<Voice>();
            if (restarted != nullptr) {
                restarted->SetFlags(8);
                element->m_Range = restarted->GetDistance();
            }
        }
    } else if (!element->m_OutOfRange) {
        element->m_OutOfRange = true;
        if (voice != nullptr) {
            g_Proxy->Print("#Sound warning : Wind Voice AutoStop Out of range : %s\n", voice->m_Label);
            voice->Stop(Fade(0.0f), true);
            element->m_Voice.clear();
        }
    }
}

namespace wind {

Wind* Create() {
    Wind* wind = new Wind();
    s_Instance = wind;
    return wind;
}

void Destroy() {
    delete s_Instance;
    s_Instance = nullptr;
}

void Play(const char* name) {
    Wind* wind = s_Instance;
    if (const data::WindData* data = data::GetWindData(name)) {
        wind->Play(data);
    }
}

void Stop(f32 fade) {
    Wind* wind = s_Instance;
    for (Wind::Group* group : wind->m_Groups) {
        wind->Stop(group, fade);
    }
    wind->m_Current = nullptr;
}

void Resume() {
    Wind* wind = s_Instance;
    if (wind->m_Last != nullptr) {
        wind->Play(wind->m_Last);
    }
}

}  // namespace wind

}  // namespace snd
