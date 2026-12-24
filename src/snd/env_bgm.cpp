#include "snd/env.h"

#include "snd/fnd/fast_alloc.h"
#include "snd/fnd/math.h"

namespace snd {
namespace fnd {

// Kept (possibly original): instantiated here, the file that has the code in the original.
template class FastAlloc<EnvBGM::Group, 0>;
template class FastAlloc<EnvBGM::Element, 0>;
template class FastAlloc<EnvBGM::Pos, 0>;

}  // namespace fnd
}  // namespace snd

#include <stdio.h>
#include <string.h>

#include "snd/bgm.h"
#include "snd/evt/evt.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "snd/evt/trigger.h"
#include "snd/listener.h"
#include "snd/actor.h"
#include "snd/proxy.h"

namespace snd {

namespace {

EnvBGM* s_Instance;

}  // namespace

namespace {

// The group every environment music plays in.
const char* const GROUP_FIELD = "field";

const f32 FAR_DISTANCE = 10000.0f;
// The nearest-element searches: StartGroup's (any distance) and UpdateGroup's zone searches,
// which also need the listener within a unit of the zone.
const f32 START_DISTANCE = 9999.0f;
const f32 ZONE_DISTANCE = 999.0f;

/** Calls `func` for every voice of an element that still exists. */
template <typename F>
inline void ForEachVoice(EnvBGM::Element*& element, F func) {
    for (s32 i = 0; i < EnvBGM::VOICE_COUNT; i++) {
        if (Voice* voice = element->m_Voices[i].Get<Voice>()) {
            func(voice);
        }
    }
}

/** Takes the positions of an element's data into the pool. */
inline void AddPositions(EnvBGM* envBGM, EnvBGM::Element* element, const data::EnvBGMElementData& elementData) {
    for (s32 j = 0; j < 32; j++) {
        const data::EnvPosData& posData = elementData.m_Pos[j];
        if (posData.m_Type == Env::POS_NONE) {
            continue;
        }
        EnvBGM::Pos* pos = envBGM->m_PosAlloc.Create(posData.m_Type,
                                                     fnd::Vec3(posData.m_X1, posData.m_Y1, posData.m_Z1),
                                                     fnd::Vec3(posData.m_X2, posData.m_Y2, posData.m_Z2));
        element->m_Positions.emplace_back(pos);
    }
}

/** A new element for `elementData`. */
// FAKE: always_inline: the original has copies in Play and Change.
__attribute__((always_inline)) inline EnvBGM::Element* NewElement(EnvBGM* envBGM, const data::EnvBGMElementData& elementData) {
    EnvBGM::Element* element = envBGM->m_ElementAlloc.Alloc();
    element->m_Type = elementData.m_Type;
    element->m_FixedPos = elementData.m_FixedPos;
    element->m_InnerRadius = elementData.m_InnerRadius;
    element->m_Value = elementData.m_Value;
    element->m_ChannelMask = elementData.m_ChannelMask;
    element->m_InverseMask = elementData.m_InverseMask;
    element->m_MixMode = elementData.m_MixMode;
    element->m_Stopped = true;
    AddPositions(envBGM, element, elementData);
    return element;
}

}  // namespace

/** Makes room for the groups, the elements and their places. */
EnvBGM::EnvBGM() : m_Current(nullptr), m_Last(nullptr) {
    m_PosAlloc.Setup(256);
    m_ElementAlloc.Initialize(64);
    m_GroupAlloc.Initialize(4);
}

/** Stops every group and frees its elements. */
EnvBGM::~EnvBGM() {
    for (Group* group : m_Groups) {
        StopGroup(group, 0.0f, false);
    }
    m_Current = nullptr;
    while (m_Groups.size() != 0) {
        m_GroupAlloc.Free(m_Groups.back());
        m_Groups.pop_back();
    }
    m_PosAlloc.Finalize();
    m_ElementAlloc.Finalize();
    m_GroupAlloc.Finalize();
}

/** Stops every group; without `keep` the music is forgotten. */
void EnvBGM::Stop(f32 fade, bool keep) {
    for (Group* group : m_Groups) {
        StopGroup(group, fade, keep);
    }
    if (!keep) {
        m_Current = nullptr;
    }
}

/** The per-frame update. */
void EnvBGM::Update() {
    for (Group* group : m_Groups) {
        if (group->m_Starting) {
            StartGroup(group);
        } else {
            UpdateGroup(group);
        }
    }
}

/** Starts the played music once the listener is placed, and updates the elements of a group. */
void EnvBGM::StartGroup(Group* group) {
    if (!group->m_Starting) {
        return;
    }
    Handle listener = Manager::GetInstance()->GetListenerHandle(-1);
    if (!listener.isValid()) {
        return;
    }
    fnd::Vec3 listenerPos = listener.Get<Listener>()->GetPos();
    fnd::Vec3 pos = GetListenerPos();
    if (listenerPos.y <= -100000.0f) {
        return;
    }

    // The nearest mix element sets the music's channel volumes at once.
    Element* nearest = nullptr;
    f32 nearestDistance = START_DISTANCE;
    for (std::vector<Element*>::iterator it = group->m_Elements.begin(), end = group->m_Elements.end(); it != end;
         ++it) {
        if ((*it)->m_Type == ELEMENT_MIX) {
            fnd::Vec3 elementPos;
            CalcElementPos(*it, elementPos, pos);
            f32 distance = fnd::Distance(pos, elementPos);
            if (distance < nearestDistance) {
                nearest = *it;
                nearestDistance = distance;
            }
        }
    }
    if (nearest != nullptr) {
        for (Element*& element : group->m_Elements) {
            if (element->m_Type != ELEMENT_MIX || element != nearest) {
                continue;
            }
            f32 level = element->m_Value;
            if (element->m_MixMode == MIX_CROSSFADE) {
                for (s32 ch = 0; ch < 8; ch++) {
                    if ((element->m_ChannelMask & (1 << ch)) != 0 && bgm::GetInstance()->IsActive(ch)) {
                        bgm::GetInstance()->SetVolume(ch, level, 0.0f);
                    }
                }
                level = 1.0f - level;
                for (s32 ch = 0; ch < 8; ch++) {
                    if ((element->m_InverseMask & (1 << ch)) != 0 && bgm::GetInstance()->IsActive(ch)) {
                        bgm::GetInstance()->SetVolume(ch, level, 0.0f);
                    }
                }
            } else if (element->m_MixMode == MIX_LAYERS) {
                // For a music whose channel layers may not all play: when channels of both masks
                // play, all of them take the element's level; otherwise the playing channels of the
                // mask (or, when none of them plays, those of the inverse mask) play at full volume.
                // Always at once.
                u32 playing = 0;
                for (s32 ch = 0; ch < 8; ch++) {
                    if ((element->m_ChannelMask & (1 << ch)) != 0) {
                        playing |= bgm::GetInstance()->IsActive(ch);
                    }
                }
                for (s32 ch = 0; ch < 8; ch++) {
                    if ((element->m_InverseMask & (1 << ch)) != 0 && bgm::GetInstance()->IsActive(ch)) {
                        playing |= 2;
                    }
                }
                if (playing == 3) {
                    for (s32 ch = 0; ch < 8; ch++) {
                        if ((element->m_ChannelMask & (1 << ch)) != 0) {
                            bgm::GetInstance()->SetVolume(ch, level, 0.0f);
                        }
                    }
                    for (s32 ch = 0; ch < 8; ch++) {
                        if ((element->m_InverseMask & (1 << ch)) != 0) {
                            bgm::GetInstance()->SetVolume(ch, level, 0.0f);
                        }
                    }
                } else {
                    bool set = false;
                    for (s32 ch = 0; ch < 8; ch++) {
                        if ((element->m_ChannelMask & (1 << ch)) != 0 && bgm::GetInstance()->IsActive(ch)) {
                            bgm::GetInstance()->SetVolume(ch, 1.0f, 0.0f);
                            set = true;
                        }
                    }
                    if (!set) {
                        for (s32 ch = 0; ch < 8; ch++) {
                            if ((element->m_InverseMask & (1 << ch)) != 0 && bgm::GetInstance()->IsActive(ch)) {
                                bgm::GetInstance()->SetVolume(ch, 1.0f, 0.0f);
                            }
                        }
                    }
                }
            }
            element->m_Stopped = false;
        }
    }

    // The nearest mark element sets the track volumes of its channels; the others stop.
    nearest = nullptr;
    nearestDistance = START_DISTANCE;
    for (std::vector<Element*>::iterator it = group->m_Elements.begin(), end = group->m_Elements.end(); it != end;
         ++it) {
        if ((*it)->m_Type == ELEMENT_MARK) {
            fnd::Vec3 elementPos;
            CalcElementPos(*it, elementPos, pos);
            f32 distance = fnd::Distance(pos, elementPos);
            if (distance < nearestDistance) {
                nearest = *it;
                nearestDistance = distance;
            }
        }
    }
    if (nearest != nullptr) {
        for (Element*& element : group->m_Elements) {
            if (element->m_Type != ELEMENT_MARK) {
                continue;
            }
            if (element == nearest) {
                for (s32 ch = 0; ch < 8; ch++) {
                    if ((element->m_ChannelMask & (1 << ch)) != 0) {
                        bgm::GetInstance()->SetTrackVolume(ch, element->m_Value, 0.0f);
                    }
                }
                element->m_Stopped = false;
            } else {
                element->m_Stopped = true;
            }
        }
    }

    // The blended marks: each one the listener is in sets its channels' track volumes to its
    // value times CalcMixRate; until one is found, those the listener is out of silence theirs.
    bool found = false;
    for (Element*& element : group->m_Elements) {
        if (element->m_Type != ELEMENT_MARK_2) {
            continue;
        }
        fnd::Vec3 elementPos;
        CalcElementPos(element, elementPos, pos);
        f32 rate = CalcMixRate(element, elementPos, pos);
        if (rate > 0.0f) {
            for (s32 ch = 0; ch < 8; ch++) {
                if ((element->m_ChannelMask & (1 << ch)) != 0) {
                    bgm::GetInstance()->SetTrackVolume(ch, rate * element->m_Value, 0.0f);
                }
            }
            element->m_Stopped = false;
            found = true;
        } else {
            if (!found) {
                for (s32 ch = 0; ch < 8; ch++) {
                    if ((element->m_ChannelMask & (1 << ch)) != 0) {
                        bgm::GetInstance()->SetTrackVolume(ch, 0.0f, 0.0f);
                    }
                }
            }
            element->m_Stopped = true;
        }
    }

    group->m_Starting = false;
    UpdateGroup(group);
}

/** Moves the music of a group with the listener. */
void EnvBGM::UpdateGroup(Group* group) {
    Handle listener = Manager::GetInstance()->GetListenerHandle(-1);
    if (!listener.isValid()) {
        return;
    }
    fnd::Vec3 listenerPos = listener.Get<Listener>()->GetPos();
    fnd::Vec3 pos = GetListenerPos();

    // The marks first. A mark of the mode MIX_LAYERS the listener enters also gives every voice of the group
    // its volume (m_Value) and fade (m_InnerRadius) below; -1 leaves the voices alone.
    f32 voiceVolume = -1.0f;
    f32 voiceFade = -1.0f;
    f32 nearestDistance = ZONE_DISTANCE;
    bool found = false;
    for (Element*& element : group->m_Elements) {
        if (element->m_Type == ELEMENT_MARK) {
            // A mark: when the listener comes within a unit of the nearest one, it takes over
            // from the other marks and sets the track volumes of both its masks' channels.
            u8 muted = group->m_Muted;
            u8 mutedForFF = group->m_MutedForFF;
            u8 paused = group->m_Paused;
            if (muted || mutedForFF || paused) {
                continue;
            }
            fnd::Vec3 elementPos;
            CalcElementPos(element, elementPos, pos);
            f32 distance = fnd::Distance(pos, elementPos);
            if (distance < 1.0f && distance < nearestDistance) {
                nearestDistance = distance;
                if (element->m_Stopped) {
                    for (Element*& other : group->m_Elements) {
                        if (other->m_Type == ELEMENT_MARK && !other->m_Stopped) {
                            other->m_Stopped = true;
                        }
                    }
                    if (element->m_MixMode == MIX_LAYERS) {
                        voiceFade = element->m_InnerRadius;
                        voiceVolume = element->m_Value;
                    }
                    for (s32 ch = 0; ch < 8; ch++) {
                        if ((element->m_ChannelMask & (1 << ch)) != 0) {
                            bgm::GetInstance()->SetTrackVolume(ch, element->m_Value, element->m_InnerRadius);
                        }
                    }
                    for (s32 ch = 0; ch < 8; ch++) {
                        if ((element->m_InverseMask & (1 << ch)) != 0) {
                            bgm::GetInstance()->SetTrackVolume(ch, element->m_Value, element->m_InnerRadius);
                        }
                    }
                    element->m_Stopped = false;
                }
            }
        } else if (element->m_Type == ELEMENT_MARK_2) {
            // A blended mark: its channels' track volumes follow CalcMixRate, as in StartGroup.
            u8 muted = group->m_Muted;
            u8 mutedForFF = group->m_MutedForFF;
            u8 paused = group->m_Paused;
            if (muted || mutedForFF || paused) {
                continue;
            }
            fnd::Vec3 elementPos;
            CalcElementPos(element, elementPos, pos);
            f32 rate = CalcMixRate(element, elementPos, pos);
            if (!(rate > 0.0f)) {
                if (!found) {
                    for (s32 ch = 0; ch < 8; ch++) {
                        if ((element->m_ChannelMask & (1 << ch)) != 0) {
                            bgm::GetInstance()->SetTrackVolume(ch, 0.0f, 0.0f);
                        }
                    }
                }
                element->m_Stopped = true;
            } else {
                for (s32 ch = 0; ch < 8; ch++) {
                    if ((element->m_ChannelMask & (1 << ch)) != 0) {
                        bgm::GetInstance()->SetTrackVolume(ch, rate * element->m_Value, 0.0f);
                    }
                }
                element->m_Stopped = false;
                found = true;
            }
        }
    }

    nearestDistance = ZONE_DISTANCE;
    for (Element*& element : group->m_Elements) {
        switch (element->m_Type) {
        case ELEMENT_BOX: {
            // A fanfare zone: inside it the music and the environment music are muted as for a
            // fanfare, over m_InnerRadius milliseconds.
            bool inside = IsInside(element, pos);
            if (element->m_Stopped) {
                if (inside) {
                    element->m_Stopped = false;
                    bgm::GetInstance()->MuteForFF(element->m_InnerRadius);
                    MuteForFF(element->m_InnerRadius);
                }
            } else if (!inside) {
                element->m_Stopped = true;
                bgm::GetInstance()->ResumeMute(element->m_InnerRadius);
                ResumeMuteForFF(element->m_InnerRadius);
            }
            break;
        }
        case ELEMENT_MIX: {
            // A mix zone: when the listener comes within a unit of the nearest one, it takes
            // over from the other mix zones and sets the music's channel volumes.
            u8 muted = group->m_Muted;
            u8 mutedForFF = group->m_MutedForFF;
            u8 paused = group->m_Paused;
            if (muted || mutedForFF || paused) {
                break;
            }
            fnd::Vec3 elementPos;
            CalcElementPos(element, elementPos, pos);
            f32 distance = fnd::Distance(pos, elementPos);
            if (!(distance < 1.0f) || !(distance < nearestDistance)) {
                break;
            }
            nearestDistance = distance;
            if (!element->m_Stopped) {
                break;
            }
            for (Element*& other : group->m_Elements) {
                if (other->m_Type == ELEMENT_MIX && !other->m_Stopped) {
                    other->m_Stopped = true;
                }
            }
            f32 level = element->m_Value;
            if (element->m_MixMode == MIX_CROSSFADE) {
                for (s32 ch = 0; ch < 8; ch++) {
                    if ((element->m_ChannelMask & (1 << ch)) != 0 && bgm::GetInstance()->IsActive(ch)) {
                        bgm::GetInstance()->SetVolume(ch, level, element->m_InnerRadius);
                    }
                }
                level = 1.0f - level;
                for (s32 ch = 0; ch < 8; ch++) {
                    if ((element->m_InverseMask & (1 << ch)) != 0 && bgm::GetInstance()->IsActive(ch)) {
                        bgm::GetInstance()->SetVolume(ch, level, element->m_InnerRadius);
                    }
                }
            } else if (element->m_MixMode == MIX_LAYERS) {
                // The layer mix of StartGroup.
                u32 playing = 0;
                for (s32 ch = 0; ch < 8; ch++) {
                    if ((element->m_ChannelMask & (1 << ch)) != 0) {
                        playing |= bgm::GetInstance()->IsActive(ch);
                    }
                }
                for (s32 ch = 0; ch < 8; ch++) {
                    if ((element->m_InverseMask & (1 << ch)) != 0 && bgm::GetInstance()->IsActive(ch)) {
                        playing |= 2;
                    }
                }
                if (playing == 3) {
                    for (s32 ch = 0; ch < 8; ch++) {
                        if ((element->m_ChannelMask & (1 << ch)) != 0) {
                            bgm::GetInstance()->SetVolume(ch, level, 0.0f);
                        }
                    }
                    for (s32 ch = 0; ch < 8; ch++) {
                        if ((element->m_InverseMask & (1 << ch)) != 0) {
                            bgm::GetInstance()->SetVolume(ch, level, 0.0f);
                        }
                    }
                } else {
                    bool set = false;
                    for (s32 ch = 0; ch < 8; ch++) {
                        if ((element->m_ChannelMask & (1 << ch)) != 0 && bgm::GetInstance()->IsActive(ch)) {
                            bgm::GetInstance()->SetVolume(ch, 1.0f, 0.0f);
                            set = true;
                        }
                    }
                    if (!set) {
                        for (s32 ch = 0; ch < 8; ch++) {
                            if ((element->m_InverseMask & (1 << ch)) != 0 && bgm::GetInstance()->IsActive(ch)) {
                                bgm::GetInstance()->SetVolume(ch, 1.0f, 0.0f);
                            }
                        }
                    }
                }
            }
            element->m_Stopped = false;
            break;
        }
        case ELEMENT_MARK:
        case ELEMENT_MARK_2:
            break;
        case ELEMENT_TRIGGER: {
            // The trigger and action sets follow the listener's height.
            Pos* pos = element->m_Positions[0];
            element->m_Pos = pos->m_Pos1;
            if (evt::TriggerSet* triggers = element->m_TriggerSet.Get<evt::TriggerSet>()) {
                triggers->SetHeight(pos->m_Pos1.y, pos->m_Pos2.y);
                if (pos->m_Type == Env::POS_CIRCLE) {
                    triggers->SetRange(fnd::Distance(pos->m_Pos1.x, pos->m_Pos1.z, pos->m_Pos2.x, pos->m_Pos2.z));
                }
                if (pos->m_Pos1.y <= -100.0f && pos->m_Pos2.y >= 100.0f) {
                    triggers->SetPos(element->m_Pos.x, listenerPos.y, element->m_Pos.z);
                } else if (listenerPos.y < pos->m_Pos1.y) {
                    triggers->SetPos(element->m_Pos.x, pos->m_Pos1.y, element->m_Pos.z);
                } else if (listenerPos.y > pos->m_Pos2.y) {
                    triggers->SetPos(element->m_Pos.x, pos->m_Pos2.y, element->m_Pos.z);
                } else {
                    triggers->SetPos(element->m_Pos.x, listenerPos.y, element->m_Pos.z);
                }
            }
            if (evt::ActionSet* actions = element->m_ActionSet.Get<evt::ActionSet>()) {
                if (pos->m_Pos1.y <= -100.0f && pos->m_Pos2.y >= 100.0f) {
                    actions->SetPos(element->m_Pos.x, listenerPos.y, element->m_Pos.z);
                } else if (listenerPos.y < pos->m_Pos1.y) {
                    actions->SetPos(element->m_Pos.x, pos->m_Pos1.y, element->m_Pos.z);
                } else if (listenerPos.y > pos->m_Pos2.y) {
                    actions->SetPos(element->m_Pos.x, pos->m_Pos2.y, element->m_Pos.z);
                } else {
                    actions->SetPos(element->m_Pos.x, listenerPos.y, element->m_Pos.z);
                }
            }
            break;
        }
        default: {
            // A voice element: start it once prepared, keep it at its nearest point and pause it
            // while the listener is out of its range.
            u8 muted = group->m_Muted;
            u8 mutedForFF = group->m_MutedForFF;
            u8 paused = group->m_Paused;
            u8 stopping = group->m_Stopping;
            if (muted || mutedForFF || paused || stopping) {
                break;
            }
            Voice* voice = element->m_Voices[0].Get<Voice>();
            Voice* voice2 = element->m_Voices[1].Get<Voice>();
            if (voice == nullptr) {
                break;
            }
            if (element->m_Type == ELEMENT_VOICE || element->m_Type == ELEMENT_VOICE_2) {
                if (element->m_Preparing && voice->IsPrepared()) {
                    voice->Start();
                    element->m_Preparing = false;
                }
            } else if (element->m_Type == ELEMENT_CHANNELS || element->m_Type == ELEMENT_CHANNELS_2) {
                if (element->m_Preparing && voice->IsPrepared() && voice2 != nullptr && voice2->IsPrepared()) {
                    voice->Start();
                    voice2->Start();
                    element->m_Preparing = false;
                }
            }
            element->m_Range = voice->GetMaxDistance();
            {
                fnd::Vec3 elementPos;
                CalcElementPos(element, elementPos, listenerPos);
                voice->m_Actor.Get<Actor>()->MovePos(elementPos);
                if (voice2 != nullptr) {
                    voice2->m_Actor.Get<Actor>()->MovePos(elementPos);
                }
            }
            // Silent while no listener is placed.
            if (pos.y <= -100000.0f) {
                voice->SetElementVolume(0.0f, 0.0f);
                if (voice2 != nullptr) {
                    voice2->SetElementVolume(0.0f, 0.0f);
                }
            } else {
                voice->SetElementVolume(1.0f, 0.0f);
                if (voice2 != nullptr) {
                    voice2->SetElementVolume(1.0f, 0.0f);
                }
            }
            if (voiceVolume >= 0.0f) {
                voice->SetVolumeEx(voiceVolume, voiceFade);
                if (voice2 != nullptr) {
                    voice2->SetVolumeEx(voiceVolume, voiceFade);
                }
            }
            if (element->m_UserStopped || element->m_FixedPos) {
                break;
            }
            fnd::Vec3 voicePos = voice->m_Actor.Get<Actor>()->GetPos();
            f32 voiceDistance = fnd::Distance(pos, voicePos);
            if (element->m_Stopped) {
                if (voiceDistance < element->m_Range) {
                    voice->ResumePause(100.0f);
                    if (voice2 != nullptr) {
                        voice2->ResumePause(100.0f);
                    }
                    element->m_Stopped = false;
                }
            } else if (voiceDistance >= element->m_Range) {
                g_Proxy->Print("#Sound warning : EnvBGM Voice AutoPause Out of range : %s\n", voice->m_Label);
                voice->Pause(100.0f, false);
                if (voice2 != nullptr) {
                    voice2->Pause(100.0f, false);
                    g_Proxy->Print("#Sound warning : EnvBGM Voice AutoPause Out of range : %s\n",
                                   voice2->m_Label);
                }
                element->m_Stopped = true;
            }
            break;
        }
        }
    }
}

/** Adds an empty group called `name`, unless there is one. */
void EnvBGM::AddGroup(const char* name) {
    if (FindGroup(name) != nullptr) {
        return;
    }
    Group* group = m_GroupAlloc.Create();
    strcpy(group->m_Name, name);
    m_Groups.emplace_back(group);
}

/** Stops the group `name` at once and removes it. */
void EnvBGM::RemoveGroup(const char* name) {
    for (auto it = m_Groups.begin(); it != m_Groups.end(); ++it) {
        Group* group = *it;
        if (strcmp(group->m_Name, name) == 0) {
            StopGroup(group, 0.0f, true);
            m_GroupAlloc.Free(*it);
            m_Groups.erase(it);
            return;
        }
    }
}

/** Stops the elements of a group; with `keep` the group stays until they have faded. */
void EnvBGM::StopGroup(Group* group, f32 fade, bool keep) {
    for (Element*& element : group->m_Elements) {
        ForEachVoice(element, [fade](Voice* voice) { voice->Stop(Fade(fade), true); });
        if (element->m_TriggerSet.isValid()) {
            DestroySoundTrigger(element->m_TriggerSet);
        }
        if (element->m_ActionSet.isValid()) {
            DestroySoundAction(element->m_ActionSet);
        }
    }
    if (!keep) {
        ClearGroup(group);
    } else {
        group->m_Stopping = true;
    }
}

/** Stops and removes every group, and forgets the last music. */
void EnvBGM::RemoveAllGroups() {
    while (m_Groups.size() != 0) {
        RemoveGroup(m_Groups.back()->m_Name);
    }
    m_Last = nullptr;
}

/** Plays the environment music `data`. */
void EnvBGM::Play(const data::EnvBGMData* data) {
    if (m_Groups.size() == 0) {
        return;
    }
    Group* group = m_Groups.back();
    if (m_Current != nullptr && strcmp(m_Current->name, data->name) == 0) {
        return;
    }
    m_Current = data;
    m_Last = data;
    for (s32 i = 0; i < data->m_ElementCount; i++) {
        const data::EnvBGMElementData& elementData = data->m_Elements[i];
        if (elementData.m_Name == nullptr) {
            continue;
        }
        Element* element = NewElement(this, elementData);
        const char* name = elementData.m_Name;
        SlotHandle slot = Manager::GetInstance()->GetSlotHandle(elementData.m_SlotName);
        AddElement(name, element, slot);
    }
    group->m_Starting = true;
    StartGroup(group);
}

/** Prepares an element and adds it to the last group. */
void EnvBGM::AddElement(const char* name, Element* element, const Handle& slot) {
    if (m_Groups.size() == 0) {
        return;
    }
    Handle listener = Manager::GetInstance()->GetListenerHandle(-1);
    if (!listener.isValid()) {
        return;
    }
    fnd::Vec3 listenerPos = listener.Get<Listener>()->GetPos();
    strcpy(element->m_Name, name);
    element->m_Slot = slot;
    element->m_Range = 0.0f;

    switch (element->m_Type) {
    // The zones play nothing.
    case ELEMENT_BOX:
        element->m_Range = 0.0f;
        element->m_Lpf = 0.0f;
        element->m_Stopped = true;
        break;
    case ELEMENT_MIX:
        element->m_Range = 0.0f;
        element->m_Lpf = 0.0f;
        element->m_Stopped = true;
        break;
    case ELEMENT_MARK:
        element->m_Range = 0.0f;
        element->m_Lpf = 0.0f;
        element->m_Stopped = true;
        break;
    case ELEMENT_MARK_2:
        element->m_Range = 0.0f;
        element->m_Lpf = 0.0f;
        element->m_Stopped = true;
        break;
    case ELEMENT_TRIGGER: {
        Pos* pos = element->m_Positions[0];
        element->m_Pos = pos->m_Pos1;
        element->m_TriggerSet = CreateSoundTrigger(element->m_Name);
        if (evt::TriggerSet* triggers = element->m_TriggerSet.Get<evt::TriggerSet>()) {
            triggers->SetHeight(pos->m_Pos1.y, pos->m_Pos2.y);
            if (pos->m_Type == Env::POS_CIRCLE) {
                triggers->SetRange(fnd::Distance(pos->m_Pos1.x, pos->m_Pos1.z, pos->m_Pos2.x, pos->m_Pos2.z));
            }
            if (pos->m_Pos1.y <= -100.0f && pos->m_Pos2.y >= 100.0f) {
                triggers->SetPos(element->m_Pos.x, listenerPos.y, element->m_Pos.z);
            } else if (listenerPos.y < pos->m_Pos1.y) {
                triggers->SetPos(element->m_Pos.x, pos->m_Pos1.y, element->m_Pos.z);
            } else if (listenerPos.y > pos->m_Pos2.y) {
                triggers->SetPos(element->m_Pos.x, pos->m_Pos2.y, element->m_Pos.z);
            } else {
                triggers->SetPos(element->m_Pos.x, listenerPos.y, element->m_Pos.z);
            }
        }
        element->m_ActionSet = CreateSoundAction(element->m_Name);
        if (evt::ActionSet* actions = element->m_ActionSet.Get<evt::ActionSet>()) {
            if (pos->m_Pos1.y <= -100.0f && pos->m_Pos2.y >= 100.0f) {
                actions->SetPos(element->m_Pos.x, listenerPos.y, element->m_Pos.z);
            } else if (listenerPos.y < pos->m_Pos1.y) {
                actions->SetPos(element->m_Pos.x, pos->m_Pos1.y, element->m_Pos.z);
            } else if (listenerPos.y > pos->m_Pos2.y) {
                actions->SetPos(element->m_Pos.x, pos->m_Pos2.y, element->m_Pos.z);
            } else {
                actions->SetPos(element->m_Pos.x, listenerPos.y, element->m_Pos.z);
            }
        }
        break;
    }
    default: {
        fnd::Vec3 pos = GetListenerPos();
        fnd::Vec3 elementPos;
        CalcElementPos(element, elementPos, pos);
        if (element->m_Type == ELEMENT_VOICE || element->m_Type == ELEMENT_VOICE_2) {
            Handle& handle = element->m_Voices[0];
            handle = se::PreparePos("EnvBGM", name, elementPos, Fade(0.0f), 200.0f, 1.0f, 0, 0x10001, 0);
            if (Voice* voice = handle.Get<Voice>()) {
                voice->SetFlags(VOICE_FLAG_MUSIC);
                voice->m_Switches[2].m_On = true;
                element->m_Range = voice->GetMaxDistance();
                element->m_Lpf = static_cast<Param*>(voice)->GetLpf();
            }
            element->m_Preparing = true;
        } else if (element->m_Type == ELEMENT_CHANNELS || element->m_Type == ELEMENT_CHANNELS_2) {
            Handle& handle = element->m_Voices[0];
            char channelName[0x100];
            sprintf(channelName, "%s_0ch", name);
            handle = se::PreparePos("EnvBGM_0ch", channelName, elementPos, Fade(0.0f), 200.0f, 1.0f, 0, 0x10001, 0);
            if (Voice* voice = handle.Get<Voice>()) {
                static_cast<Param*>(voice)->SetVolume(1.0f, Fade(0.0f));
                voice->SetFlags(VOICE_FLAG_MUSIC);
                voice->m_Switches[2].m_On = true;
                element->m_Range = voice->GetMaxDistance();
                element->m_Lpf = static_cast<Param*>(voice)->GetLpf();
            }
            sprintf(channelName, "%s_1ch", name);
            handle = element->m_Voices[1];
            handle = se::PreparePos("EnvBGM_1ch", channelName, elementPos, Fade(0.0f), 200.0f, 1.0f, 0, 0x10001, 0);
            if (Voice* voice = handle.Get<Voice>()) {
                static_cast<Param*>(voice)->SetVolume(0.0f, Fade(0.0f));
                voice->SetFlags(VOICE_FLAG_MUSIC);
                voice->m_Switches[2].m_On = true;
            }
            element->m_Preparing = true;
        }
        element->m_Stopped = false;
        break;
    }
    }
    m_Groups.back()->m_Elements.emplace_back(element);
}

/** Stops the environment music at once and plays `data` instead. */
void EnvBGM::Change(const data::EnvBGMData* data) {
    for (Group* group : m_Groups) {
        StopGroup(group, 0.0f, false);
    }
    m_Current = data;
    m_Last = data;
    for (s32 i = 0; i < data->m_ElementCount; i++) {
        const data::EnvBGMElementData& elementData = data->m_Elements[i];
        if (elementData.m_Name == nullptr) {
            continue;
        }
        Element* element = NewElement(this, elementData);
        const char* name = elementData.m_Name;
        SlotHandle slot = Manager::GetInstance()->GetSlotHandle(elementData.m_SlotName);
        AddElement(name, element, slot);
    }
    UpdateGroup(m_Groups.back());
}

/** The listener's position, as Env::GetListenerPos. */
fnd::Vec3 EnvBGM::GetListenerPos() {
    fnd::Vec3 pos(0.0f, -100000.0f, 0.0f);
    Handle listener = Manager::GetInstance()->GetListenerHandle(-1);
    if (listener.isValid()) {
        pos = listener.Get<Listener>()->GetPos();
        if (pos.y > -100000.0f && Manager::GetInstance()->IsListenerOffset()) {
            pos = Manager::GetInstance()->GetListenerOffset();
        }
    }
    return pos;
}

/** The point of an element nearest `listener`, on a line or in a circle. */
void EnvBGM::CalcElementPos(Element* element, fnd::Vec3& out, const fnd::Vec3& listener) {
    // The point of each placement nearest the listener; the nearest of them wins.
    out = fnd::Vec3(START_DISTANCE, START_DISTANCE, START_DISTANCE);
    for (Pos* pos : element->m_Positions) {
        fnd::Vec3 point;
        switch (pos->m_Type) {
        case Env::POS_GLOBAL:
            // Everywhere: at the listener.
            point = listener;
            break;
        case Env::POS_HEIGHT: {
            // The first corner, at the listener's height kept in the band.
            point = pos->m_Pos1;
            f32 y1 = pos->m_Pos1.y;
            f32 y2 = pos->m_Pos2.y;
            f32 high = y1 > y2 ? y1 : y2;
            f32 low = y1 > y2 ? y2 : y1;
            if (low > listener.y) {
                point.y = low;
            } else if (high < listener.y) {
                point.y = high;
            } else {
                point.y = listener.y;
            }
            break;
        }
        case Env::POS_LINE:
            CalcLinePos(pos, listener, point);
            break;
        case Env::POS_BOX: {
            // The listener kept in the box.
            point = pos->m_Pos1;
            f32 x1 = pos->m_Pos1.x;
            f32 y1 = pos->m_Pos1.y;
            f32 z1 = pos->m_Pos1.z;
            f32 x2 = pos->m_Pos2.x;
            f32 y2 = pos->m_Pos2.y;
            f32 z2 = pos->m_Pos2.z;
            f32 maxX = x1 > x2 ? x1 : x2;
            f32 minX = x1 > x2 ? x2 : x1;
            f32 maxZ = z1 > z2 ? z1 : z2;
            f32 minZ = z1 > z2 ? z2 : z1;
            f32 listenerX = listener.x;
            f32 listenerZ = listener.z;
            f32 halfX = (maxX - minX) * 0.5f;
            f32 halfZ = (maxZ - minZ) * 0.5f;
            f32 centerX = minX + halfX;
            f32 centerZ = minZ + halfZ;
            f32 boxMinX = centerX - halfX;
            f32 x = listenerX < boxMinX ? boxMinX : listenerX;
            f32 boxMaxX = centerX + halfX;
            point.x = x > boxMaxX ? boxMaxX : x;
            f32 boxMinZ = centerZ - halfZ;
            f32 z = listenerZ < boxMinZ ? boxMinZ : listenerZ;
            f32 boxMaxZ = centerZ + halfZ;
            point.z = z > boxMaxZ ? boxMaxZ : z;
            f32 high = y1 > y2 ? y1 : y2;
            f32 low = y1 > y2 ? y2 : y1;
            if (low > listener.y) {
                point.y = low;
            } else if (high < listener.y) {
                point.y = high;
            } else {
                point.y = listener.y;
            }
            break;
        }
        case Env::POS_CIRCLE:
            CalcCirclePos(pos, listener, point);
            break;
        }
        f32 nearestDistance = fnd::Distance(out, listener);
        if (fnd::Distance(point, listener) < nearestDistance) {
            out = point;
        }
    }
    if (element->m_Type == ELEMENT_VOICE_2) {
        // Overhead: above the listener, as far up as the nearest point is away.
        f32 distance = fnd::Distance(listener, out);
        out.x = listener.x;
        out.y = distance + listener.y;
        out.z = listener.z;
    }
}

/** Frees the elements of a group. */
void EnvBGM::ClearGroup(Group* group) {
    while (group->m_Elements.size() != 0) {
        Element* element = group->m_Elements.back();
        while (element->m_Positions.size() != 0) {
            m_PosAlloc.m_List.Give(element->m_Positions.back());
            element->m_Positions.pop_back();
        }
        element->m_Positions.shrink_to_fit();
        m_ElementAlloc.Free(element);
        group->m_Elements.pop_back();
    }
    group->m_Elements.shrink_to_fit();
}

/** Ends the environment music of every group at once. */
void EnvBGM::Kill() {
    for (Group* group : m_Groups) {
        KillGroup(group);
    }
    m_Current = nullptr;
}

/** Ends the music of a group without a fade and takes its triggers and actions down. */
void EnvBGM::KillGroup(Group* group) {
    for (Element*& element : group->m_Elements) {
        ForEachVoice(element, [](Voice* voice) { voice->Kill(); });
        if (element->m_TriggerSet.isValid()) {
            DestroySoundTrigger(element->m_TriggerSet);
        }
        if (element->m_ActionSet.isValid()) {
            DestroySoundAction(element->m_ActionSet);
        }
    }
    ClearGroup(group);
}

/** Turns the environment music of every group down to `rate` of its volume. */
void EnvBGM::Silent(f32 rate, f32 fade) {
    for (Group* group : m_Groups) {
        SilentGroup(group, rate, fade);
    }
}

/** Changes the volume of a group to `rate` over `fade` milliseconds. */
void EnvBGM::SilentGroup(Group* group, f32 rate, f32 fade) {
    for (Element*& element : group->m_Elements) {
        ForEachVoice(element, [rate, fade](Voice* voice) { voice->ApplySilent(rate, Fade(fade)); });
    }
}

/** Sets the volume stage that muting uses for the voices of a group. */
void EnvBGM::SetMuteVolumeGroup(Group* group, f32 vol, f32 fade) {
    for (Element*& element : group->m_Elements) {
        ForEachVoice(element, [vol, fade](Voice* voice) { voice->ApplyMuteVolume(vol, fade); });
    }
}

/** Pauses the environment music over `fade` milliseconds. */
void EnvBGM::Pause(f32 fade) {
    for (Group* group : m_Groups) {
        group->m_Paused = true;
        for (Element*& element : group->m_Elements) {
            ForEachVoice(element, [fade](Voice* voice) { voice->Pause(fade, false); });
        }
    }
}

/** Mutes the environment music over `fade` milliseconds; it plays on unheard. */
void EnvBGM::Mute(f32 fade) {
    for (Group* group : m_Groups) {
        group->m_Muted = true;
        for (Element*& element : group->m_Elements) {
            ForEachVoice(element, [fade](Voice* voice) { voice->Mute(fade, false); });
        }
    }
}

/** The mute a fanfare puts on the music while it plays. */
void EnvBGM::MuteForFF(f32 fade) {
    for (Group* group : m_Groups) {
        group->m_MutedForFF = true;
        for (Element*& element : group->m_Elements) {
            ForEachVoice(element, [fade](Voice* voice) { voice->Mute(fade, false); });
        }
    }
}

/** Goes on with paused environment music. */
void EnvBGM::ResumePause(f32 fade) {
    for (Group* group : m_Groups) {
        group->m_Paused = false;
        for (Element*& element : group->m_Elements) {
            ForEachVoice(element, [fade](Voice* voice) { voice->ResumePause(fade); });
        }
    }
}

/** Takes Mute back, except for groups that a fanfare still mutes. */
void EnvBGM::ResumeMute(f32 fade) {
    for (Group* group : m_Groups) {
        group->m_Muted = false;
        if (group->m_MutedForFF) {
            continue;
        }
        for (Element*& element : group->m_Elements) {
            ForEachVoice(element, [fade](Voice* voice) { voice->ResumeMute(fade); });
        }
    }
}

/** Takes a fanfare's mute back, except for groups that are still muted otherwise. */
void EnvBGM::ResumeMuteForFF(f32 fade) {
    for (Group* group : m_Groups) {
        group->m_MutedForFF = false;
        if (group->m_Muted) {
            continue;
        }
        for (Element*& element : group->m_Elements) {
            ForEachVoice(element, [fade](Voice* voice) { voice->ResumeMute(fade); });
        }
    }
}

/** The volume of every voice; the fade is not used. */
void EnvBGM::SetVolume(f32 vol, f32 fade) {
    for (Group* group : m_Groups) {
        for (Element*& element : group->m_Elements) {
            ForEachVoice(element, [vol](Voice* voice) { static_cast<Param*>(voice)->SetVolume(vol, Fade(0.0f)); });
        }
    }
}

/** The loudest voice that is heard. */
f32 EnvBGM::GetActiveVolume() {
    f32 volume = 0.0f;
    for (Group* group : m_Groups) {
        for (Element*& element : group->m_Elements) {
            if (element->m_Stopped) {
                continue;
            }
            ForEachVoice(element, [&volume](Voice* voice) {
                if (voice->IsActive() && !voice->IsMuted() && !voice->IsPaused()) {
                    f32 voiceVolume = voice->GetCurrentVolume();
                    volume = voiceVolume > volume ? voiceVolume : volume;
                }
            });
        }
    }
    return volume;
}

/** Stops the element called `name` until PlayElement. */
void EnvBGM::StopElement(const char* name, f32 fade) {
    for (Group* group : m_Groups) {
        for (Element*& element : group->m_Elements) {
            if (strcmp(element->m_Name, name) != 0) {
                continue;
            }
            element->m_UserStopped = true;
            element->m_Stopped = true;
            ForEachVoice(element, [fade](Voice* voice) { voice->Stop(Fade(fade), true); });
        }
    }
}

/** Starts the element called `name` again after StopElement. */
void EnvBGM::PlayElement(const char* name, f32 fade) {
    fnd::Vec3 pos = GetListenerPos();
    for (Group* group : m_Groups) {
        for (Element*& element : group->m_Elements) {
            if (strcmp(element->m_Name, name) != 0) {
                continue;
            }
            element->m_Stopped = false;
            element->m_UserStopped = false;
            Handle& handle = element->m_Voices[0];
            if (handle.GetPtr() != nullptr) {
                continue;
            }
            fnd::Vec3 elementPos;
            CalcElementPos(element, elementPos, pos);
            if (element->m_Type == ELEMENT_VOICE || element->m_Type == ELEMENT_VOICE_2) {
                handle = element->m_Voices[0];
                handle = se::PreparePos("EnvBGM", element->m_Name, elementPos, Fade(0.0f), 100.0f, 1.0f, 0,
                                        0x10001, 0);
                if (Voice* voice = handle.Get<Voice>()) {
                    voice->SetFlags(VOICE_FLAG_MUSIC);
                    voice->m_Switches[2].m_On = true;
                    element->m_Range = voice->GetMaxDistance();
                }
                element->m_Preparing = true;
            } else if (element->m_Type == ELEMENT_CHANNELS || element->m_Type == ELEMENT_CHANNELS_2) {
                char channelName[0x100];
                sprintf(channelName, "%s_0ch", element->m_Name);
                handle = element->m_Voices[0];
                handle = se::PreparePos("EnvBGM_0ch", element->m_Name, elementPos, Fade(0.0f), 100.0f, 1.0f, 0,
                                        0x10001, 0);
                if (Voice* voice = handle.Get<Voice>()) {
                    static_cast<Param*>(voice)->SetVolume(1.0f, Fade(0.0f));
                    voice->SetFlags(VOICE_FLAG_MUSIC);
                    voice->m_Switches[2].m_On = true;
                    element->m_Range = voice->GetMaxDistance();
                }
                sprintf(channelName, "%s_1ch", element->m_Name);
                handle = element->m_Voices[1];
                handle = se::PreparePos("EnvBGM_1ch", element->m_Name, elementPos, Fade(0.0f), 100.0f, 1.0f, 0,
                                        0x10001, 0);
                if (Voice* voice = handle.Get<Voice>()) {
                    static_cast<Param*>(voice)->SetVolume(0.0f, Fade(0.0f));
                    voice->SetFlags(VOICE_FLAG_MUSIC);
                    voice->m_Switches[2].m_On = true;
                }
                element->m_Preparing = true;
            }
        }
    }
}

/** Sets the volume of the voices of the element `name`. */
void EnvBGM::SetVolumeElement(const char* name, f32 vol, f32 fade) {
    for (Group* group : m_Groups) {
        for (Element*& element : group->m_Elements) {
            if (strcmp(element->m_Name, name) != 0) {
                continue;
            }
            ForEachVoice(element,
                         [vol, fade](Voice* voice) { static_cast<Param*>(voice)->SetVolume(vol, Fade(fade)); });
        }
    }
}

/** Sets the low-pass filter of the voices of the element `name`. */
void EnvBGM::SetLPFElement(const char* name, f32 lpf, f32 fade) {
    // The fade is not used: the filter moves at once.
    for (Group* group : m_Groups) {
        for (Element*& element : group->m_Elements) {
            if (strcmp(element->m_Name, name) != 0) {
                continue;
            }
            ForEachVoice(element, [&element, lpf](Voice* voice) {
                static_cast<Param*>(voice)->SetLpf(element->m_Lpf + lpf, 0.0f);
            });
        }
    }
}

/**
 * How much of its volume a blended mark (ELEMENT_MARK_2) gives the listener, `pos` being the mark's nearest point: 1
 * within the inner radius of its nearest circle, falling to 0 at the circle's edge.
 */
f32 EnvBGM::CalcMixRate(Element* element, const fnd::Vec3& pos, const fnd::Vec3& listener) {
    f32 rate = 0.0f;
    f32 nearestDistance = START_DISTANCE;
    for (Pos*& circle : element->m_Positions) {
        if (circle->m_Type != Env::POS_CIRCLE) {
            continue;
        }
        f32 x = circle->m_Pos1.x;
        f32 z = circle->m_Pos1.z;
        f32 rimX = circle->m_Pos2.x;
        f32 rimZ = circle->m_Pos2.z;
        f32 listenerDistance = fnd::Distance(x, z, listener.x, listener.z);
        f32 distance = fnd::Distance(x, z, pos.x, pos.z);
        f32 radius = fnd::Distance(x, z, rimX, rimZ);
        if (!(listenerDistance <= radius) || !(distance < nearestDistance)) {
            continue;
        }
        f32 outside = distance - element->m_InnerRadius;
        if (outside <= 0.0f) {
            nearestDistance = distance;
            rate = 1.0f;
            continue;
        }
        f32 width = radius - element->m_InnerRadius;
        rate = 0.0f;
        if (width <= 0.0f) {
            nearestDistance = distance;
            continue;
        }
        nearestDistance = distance;
        f32 value = 1.0f - outside / width;
        if (!(value < 0.0f)) {
            rate = value;
            if (rate > 1.0f) {
                rate = 1.0f;
            }
        }
    }
    return rate;
}

/** Whether `pos` is inside a box or circle of the element. */
bool EnvBGM::IsInside(Element* element, const fnd::Vec3& pos) {
    bool inside = false;
    for (Pos*& area : element->m_Positions) {
        if (area->m_Type == Env::POS_CIRCLE) {
            f32 x = area->m_Pos1.x;
            f32 y1 = area->m_Pos1.y;
            f32 z = area->m_Pos1.z;
            f32 rimX = area->m_Pos2.x;
            f32 y2 = area->m_Pos2.y;
            f32 rimZ = area->m_Pos2.z;
            f32 distance = fnd::Distance(x, z, pos.x, pos.z);
            if (distance <= fnd::Distance(x, z, rimX, rimZ)) {
                f32 low = y1 > y2 ? y2 : y1;
                f32 high = y1 > y2 ? y1 : y2;
                if ((low <= pos.y) & (high >= pos.y)) {
                    inside = true;
                }
            }
        } else if (area->m_Type == Env::POS_BOX) {
            f32 x1 = area->m_Pos1.x;
            f32 z1 = area->m_Pos1.z;
            f32 x2 = area->m_Pos2.x;
            f32 z2 = area->m_Pos2.z;
            f32 maxX = x1 > x2 ? x1 : x2;
            f32 minX = x1 > x2 ? x2 : x1;
            f32 maxZ = z1 > z2 ? z1 : z2;
            f32 minZ = z1 > z2 ? z2 : z1;
            // The ground rectangle as a centre and half sizes.
            f32 halfX = (maxX - minX) * 0.5f;
            f32 halfZ = (maxZ - minZ) * 0.5f;
            f32 px = pos.x;
            f32 pz = pos.z;
            f32 centerX = minX + halfX;
            f32 centerZ = minZ + halfZ;
            if (px >= centerX - halfX && px <= centerX + halfX && pz >= centerZ - halfZ && pz <= centerZ + halfZ) {
                f32 y1 = area->m_Pos1.y;
                f32 y2 = area->m_Pos2.y;
                f32 low = y1 > y2 ? y2 : y1;
                f32 high = y1 > y2 ? y1 : y2;
                if ((low <= pos.y) & (high >= pos.y)) {
                    inside = true;
                }
            }
        }
    }
    return inside;
}

/** The point of the line `pos` that is nearest to the listener. */
void EnvBGM::CalcLinePos(const Pos* pos, const fnd::Vec3& listener, fnd::Vec3& out) {
    f32 x1 = pos->m_Pos1.x;
    f32 y1 = pos->m_Pos1.y;
    f32 z1 = pos->m_Pos1.z;
    f32 x2 = pos->m_Pos2.x;
    f32 y2 = pos->m_Pos2.y;
    f32 z2 = pos->m_Pos2.z;
    // The listener projected on the line in the ground plane, as a fraction of the segment.
    f32 ex = listener.x - x1;
    f32 dx = x2 - x1;
    f32 ez = listener.z - z1;
    f32 dz = z2 - z1;
    f32 t = (dx * ex + dz * ez) / (dx * dx + dz * dz);
    if (t >= 0.0f && t <= 1.0f) {
        f32 x = x2 * t + x1 * (1.0f - t);
        f32 z = z2 * t + z1 * (1.0f - t);
        out.x = x;
        out.z = z;
    } else {
        // Off the segment: the nearer end (both ends measured at the first end's height).
        f32 distance1 = fnd::Distance(listener.x, listener.y, listener.z, x1, y1, z1);
        f32 distance2 = fnd::Distance(listener.x, listener.y, listener.z, x2, y1, z2);
        if (distance1 < distance2) {
            out.x = x1;
            out.z = z1;
        } else {
            out.x = x2;
            out.z = z2;
        }
    }
    f32 low = y1 > y2 ? y2 : y1;
    f32 high = y1 > y2 ? y1 : y2;
    if (low > listener.y) {
        out.y = low;
    } else if (high < listener.y) {
        out.y = high;
    } else {
        out.y = listener.y;
    }
}

/** The point of the circle `pos` that is nearest to the listener. */
void EnvBGM::CalcCirclePos(const Pos* pos, const fnd::Vec3& listener, fnd::Vec3& out) {
    f32 x = pos->m_Pos1.x;
    f32 y1 = pos->m_Pos1.y;
    f32 z = pos->m_Pos1.z;
    f32 rimX = pos->m_Pos2.x;
    f32 y2 = pos->m_Pos2.y;
    f32 rimZ = pos->m_Pos2.z;
    f32 distance = fnd::Distance(x, z, listener.x, listener.z);
    f32 radius = fnd::Distance(x, z, rimX, rimZ);
    if (distance < radius) {
        // Inside: the listener's own ground position.
        out.x = listener.x;
        out.z = listener.z;
    } else {
        // Outside: the point of the rim towards the listener.
        f32 angle = fnd::Angle(x, z, listener.x, listener.z);
        out.x = x;
        out.z = z;
        fnd::AddPolar(radius, angle, &out.x, &out.z);
    }
    f32 low = y1 > y2 ? y2 : y1;
    f32 high = y1 > y2 ? y1 : y2;
    if (low > listener.y) {
        out.y = low;
    } else if (high < listener.y) {
        out.y = high;
    } else {
        out.y = listener.y;
    }
}

namespace envbgm {

/** Makes the library's player of environment music. */
EnvBGM* Create() {
    EnvBGM* envBGM = new EnvBGM();
    s_Instance = envBGM;
    return envBGM;
}

/** Deletes the library's environment music object. */
void Destroy() {
    delete s_Instance;
    s_Instance = nullptr;
}

/** The player of environment music. */
EnvBGM* GetInstance() {
    return s_Instance;
}

/** Plays the environment music `flag_name`. */
void Play(const char* flag_name) {
    EnvBGM* envBGM = s_Instance;
    if (const data::EnvBGMData* data = data::GetEnvBGMData(flag_name)) {
        envBGM->Play(data);
    }
}

/** Switches to the environment music `flag_name` at once. */
void Change(const char* flag_name) {
    EnvBGM* envBGM = s_Instance;
    if (const data::EnvBGMData* data = data::GetEnvBGMData(flag_name)) {
        envBGM->Change(data);
    }
}

/** Stops the environment music over `fade` milliseconds. */
void Stop(f32 fade) {
    s_Instance->Stop(fade, false);
}

/** Plays the environment music again that played last. */
void Resume() {
    EnvBGM* envBGM = s_Instance;
    if (envBGM->m_Last != nullptr) {
        envBGM->Play(envBGM->m_Last);
    }
}

/** Turns the environment music down to `rate` of its volume. */
void Silent(f32 rate, f32 fade) {
    s_Instance->Silent(rate, fade);
}

/** Sets the volume stage that muting uses, for every voice. */
void SetMuteVolume(f32 vol, f32 fade) {
    EnvBGM* envBGM = s_Instance;
    for (EnvBGM::Group* group : envBGM->m_Groups) {
        envBGM->SetMuteVolumeGroup(group, vol, fade);
    }
}

/** Pauses the environment music. */
void Pause(f32 fade) {
    s_Instance->Pause(fade);
}

/** Goes on with paused environment music. */
void ResumePause(f32 fade) {
    s_Instance->ResumePause(fade);
}

/** Mutes the environment music. */
void Mute(f32 fade) {
    s_Instance->Mute(fade);
}

/** Takes the mute back. */
void ResumeMute(f32 fade) {
    s_Instance->ResumeMute(fade);
}

/** Sets the volume of the environment music. */
void SetVolume(f32 vol, f32 fade) {
    s_Instance->SetVolume(vol, fade);
}

/** Sets the volume of voice `ch` of every element. */
void SetVolume(s32 ch, f32 vol, f32 fade) {
    if (static_cast<u32>(ch) >= EnvBGM::VOICE_COUNT) {
        return;
    }
    EnvBGM* envBGM = s_Instance;
    for (EnvBGM::Group* group : envBGM->m_Groups) {
        for (EnvBGM::Element* element : group->m_Elements) {
            if (Voice* voice = element->m_Voices[ch].Get<Voice>()) {
                static_cast<Param*>(voice)->SetVolume(vol, Fade(fade));
            }
        }
    }
}

/** Starts the element `name` of the environment music again after StopElement. */
void PlayElement(const char* name, f32 fade) {
    s_Instance->PlayElement(name, fade);
}

/** Stops the element `name` of the environment music until PlayElement. */
void StopElement(const char* name, f32 fade) {
    s_Instance->StopElement(name, fade);
}

/** Sets the volume of the element `name`. */
void SetVolumeElement(const char* name, f32 vol, f32 fade) {
    s_Instance->SetVolumeElement(name, vol, fade);
}

/** Sets the low-pass filter of the element `name`. The fade has no effect. */
void SetLPFElement(const char* name, f32 lpf, f32 fade) {
    s_Instance->SetLPFElement(name, lpf, fade);
}

/**
 * Puts the volumes of the music's first track, which the environment music's zones change, back to
 * 1.
 */
void ResetBGM(f32 fade) {
    bgm::GetInstance()->SetVolume(0, 1.0f, fade);
    bgm::GetInstance()->SetTrackVolume(0, 1.0f, fade);
}

}  // namespace envbgm

/** Makes room for the groups, the elements and their places. */
// FAKE: noinline: the original calls it.
__attribute__((noinline)) Wind::Wind() : m_Current(nullptr), m_Last(nullptr), m_SpeedScale(1.0f), m_Paused(false) {
    m_PosAlloc.Setup(128);
    m_ElementAlloc.Initialize(64);
    m_GroupAlloc.Initialize(4);
}

}  // namespace snd
