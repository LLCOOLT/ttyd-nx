#include "snd/env.h"

#include <string.h>

#include "snd/bgm.h"
#include "snd/evt/evt.h"
#include "snd/fnd/fast_alloc.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "snd/evt/trigger.h"
#include "snd/actor.h"
#include "snd/fnd/math.h"
#include "snd/listener.h"

namespace snd {
namespace fnd {

// Kept (possibly original): instantiated here, the file that has the code in the original.
template class FastAlloc<Env::Group, 0>;
template class FastAlloc<Env::Element, 0>;
template class FastAlloc<Env::Pos, 0>;

}  // namespace fnd
}  // namespace snd

namespace snd {

namespace {

Env* s_Instance;

// The names of the two groups.
const char* const GROUP_FIELD = "field";
const char* const GROUP_FIELD_SUB = "fieldSub";

// The distance the env elements use for "unplaced" and "far away".
const f32 FAR_DISTANCE = 9999.0f;

/**
 * Parks the voice of `element` in a free keep slot, for an element of the same id in the next
 * sound, unless a force stop was asked for.
 */
inline void KeepElementVoice(Env* env, Env::Element*& element) {
    if (env->m_ForceStop || element->m_Positions[0]->m_Type != Env::POS_GLOBAL || element->m_KeepId <= 0 ||
        !element->m_Voice.isValid()) {
        return;
    }
    for (Env::KeepVoice* keep = env->m_KeepVoices; keep != env->m_KeepVoices + Env::KEEP_VOICE_COUNT; keep++) {
        if (keep->m_Id == 0) {
            keep->m_Id = element->m_KeepId;
            keep->m_Voice = element->m_Voice;
            break;
        }
    }
    element->m_Voice.Invalidate();
}

/** Releases the trigger set and action set of an element. */
inline void ReleaseElementSets(Env::Element*& element) {
    if (element->m_TriggerSet.isValid()) {
        DestroySoundTrigger(element->m_TriggerSet);
    }
    if (element->m_ActionSet.isValid()) {
        DestroySoundAction(element->m_ActionSet);
    }
}

/**
 * Places the trigger set and action set of an ELEMENT_TRIGGER element at `listener`'s height,
 * held within the placement's height band.
 */
inline void PlaceElementSets(Env::Element*& element, const fnd::Vec3& listener) {
    Env::Pos* pos = element->m_Positions[0];
    element->m_Pos = pos->m_Pos1;

    if (evt::TriggerSet* triggers = element->m_TriggerSet.Get<evt::TriggerSet>()) {
        triggers->SetHeight(pos->m_Pos1.y, pos->m_Pos2.y);
        if (pos->m_Type == Env::POS_CIRCLE) {
            triggers->SetRange(fnd::Distance(pos->m_Pos1.x, pos->m_Pos1.z, pos->m_Pos2.x, pos->m_Pos2.z));
        }
        if (pos->m_Pos1.y <= -100.0f && pos->m_Pos2.y >= 100.0f) {
            triggers->SetPos(element->m_Pos.x, listener.y, element->m_Pos.z);
        } else if (listener.y < pos->m_Pos1.y) {
            triggers->SetPos(element->m_Pos.x, pos->m_Pos1.y, element->m_Pos.z);
        } else if (listener.y > pos->m_Pos2.y) {
            triggers->SetPos(element->m_Pos.x, pos->m_Pos2.y, element->m_Pos.z);
        } else {
            triggers->SetPos(element->m_Pos.x, listener.y, element->m_Pos.z);
        }
    }
    if (evt::ActionSet* actions = element->m_ActionSet.Get<evt::ActionSet>()) {
        if (pos->m_Pos1.y <= -100.0f && pos->m_Pos2.y >= 100.0f) {
            actions->SetPos(element->m_Pos.x, listener.y, element->m_Pos.z);
        } else if (listener.y < pos->m_Pos1.y) {
            actions->SetPos(element->m_Pos.x, pos->m_Pos1.y, element->m_Pos.z);
        } else if (listener.y > pos->m_Pos2.y) {
            actions->SetPos(element->m_Pos.x, pos->m_Pos2.y, element->m_Pos.z);
        } else {
            actions->SetPos(element->m_Pos.x, listener.y, element->m_Pos.z);
        }
    }
}

}  // namespace

/** Makes room for the groups, the elements and their places. */
Env::Env()
    : m_Current(nullptr), m_CurrentSub(nullptr), m_Last(nullptr), m_LastSub(nullptr), m_ForceStop(false) {
    m_PosAlloc.Setup(256);
    m_ElementAlloc.Initialize(64);
    m_GroupAlloc.Initialize(4);
}

/** Stops every group and frees its elements. */
Env::~Env() {
    for (Group* group : m_Groups) {
        StopGroup(group, 0.0f, false);
    }
    m_Current = nullptr;
    m_CurrentSub = nullptr;
    while (m_Groups.size() != 0) {
        m_GroupAlloc.Free(m_Groups.back());
        m_Groups.pop_back();
    }
    for (s32 i = 0; i < KEEP_VOICE_COUNT; i++) {
        KeepVoice& keep = m_KeepVoices[i];
        if (keep.m_Id != 0) {
            if (keep.m_Voice.isValid()) {
                keep.m_Voice.Get<Voice>()->Kill();
            }
            keep.m_Id = 0;
            keep.m_Voice.clear();
        }
    }
    m_PosAlloc.Finalize();
    m_ElementAlloc.Finalize();
    m_GroupAlloc.Finalize();
}

/**
 * Stops the sounds of every group over `fade` milliseconds. Voices the next room may go on with are kept playing unless
 * `force`.
 */
void Env::Stop(f32 fade, bool force) {
    for (Group* group : m_Groups) {
        StopGroup(group, fade, force);
    }
    m_Current = nullptr;
    m_CurrentSub = nullptr;
}

namespace env {

/** Makes the library's player of environment sounds. */
Env* Create() {
    Env* env = new Env();
    s_Instance = env;
    return env;
}

/** Deletes the library's player of environment sounds. */
void Destroy() {
    delete s_Instance;
    s_Instance = nullptr;
}

}  // namespace env

/** The per-frame update. */
void Env::Update() {
    for (Group* group : m_Groups) {
        if (group->m_Starting) {
            StartGroup(group);
        } else {
            UpdateGroup(group);
        }
    }
    // A kept voice that has ended frees its slot.
    for (s32 i = 0; i < KEEP_VOICE_COUNT; i++) {
        KeepVoice& keep = m_KeepVoices[i];
        if (keep.m_Id > 0 && !keep.m_Voice.isValid()) {
            keep.m_Id = 0;
            keep.m_Voice.clear();
        }
    }
}

/** Starts the elements of a group once the listener has been placed, then updates them. */
void Env::StartGroup(Group* group) {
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

    // The nearest return gain element applies; the others wait.
    Element* nearest = nullptr;
    f32 nearestDistance = 9999.0f;
    for (Element*& element : group->m_Elements) {
        if (element->m_Type == ELEMENT_RETURN_GAIN) {
            fnd::Vec3 elementPos;
            CalcElementPos(element, elementPos, pos);
            // Only the distance across: at the listener's height.
            elementPos.y = pos.y;
            f32 distance = fnd::Distance(pos, elementPos);
            // Kept (possibly original): branch hint.
            if (__builtin_expect(distance < nearestDistance, 0)) {
                nearest = element;
                nearestDistance = distance;
            }
        }
    }
    if (nearest != nullptr) {
        for (Element*& element : group->m_Elements) {
            if (element->m_Type == ELEMENT_RETURN_GAIN) {
                if (element == nearest) {
                    Manager::GetInstance()->m_Effect->SetParamAll(effect::PARAM_RETURN_GAIN,
                                                                  element->m_Value, 0.0f);
                    element->m_Stopped = false;
                } else {
                    element->m_Stopped = true;
                }
            }
        }
    }

    // The same for the env level.
    fnd::Vec3 pos2 = GetListenerPos();
    nearest = nullptr;
    nearestDistance = 9999.0f;
    for (Element*& element : group->m_Elements) {
        if (element->m_Type == ELEMENT_ENV_LEVEL) {
            fnd::Vec3 elementPos;
            CalcElementPos(element, elementPos, pos2);
            f32 distance = fnd::Distance(pos2, elementPos);
            // Kept (possibly original): branch hint.
            if (__builtin_expect(distance < nearestDistance, 0)) {
                nearest = element;
                nearestDistance = distance;
            }
        }
    }
    if (nearest != nullptr) {
        for (Element*& element : group->m_Elements) {
            if (element->m_Type == ELEMENT_ENV_LEVEL) {
                if (element == nearest) {
                    Effect* effect = Manager::GetInstance()->m_Effect;
                    effect->m_MasterSendAuxA = element->m_Value;
                    element->m_Stopped = false;
                } else {
                    element->m_Stopped = true;
                }
            }
        }
    }

    group->m_Starting = false;
    UpdateGroup(group);
}

/** Moves the sounds of a group with the listener. */
void Env::UpdateGroup(Group* group) {
    Handle listener = Manager::GetInstance()->GetListenerHandle(-1);
    if (!listener.isValid()) {
        return;
    }
    fnd::Vec3 listenerPos = listener.Get<Listener>()->GetPos();
    fnd::Vec3 pos = GetListenerPos();

    // The music playing quiets the env voices, by up to a quarter.
    f32 envBGMVolume = envbgm::GetInstance()->GetActiveVolume() * 2.0f;
    f32 bgmVolume = bgm::GetInstance()->GetCurrentVolume() * 2.0f;
    f32 musicLevel = bgmVolume;
    if (bgmVolume < envBGMVolume) {
        musicLevel = envBGMVolume;
    }
    if (musicLevel > 1.0f) {
        musicLevel = 1.0f;
    }

    for (Element*& element : group->m_Elements) {
        switch (element->m_Type) {
        case ELEMENT_BGM_PLAY: {
            if (element->m_Triggered) {
                break;
            }
            {
                fnd::Vec3 elementPos;
                CalcElementPos(element, elementPos, pos);
                // Only the distance across: at the listener's height.
                elementPos.y = pos.y;
                element->m_Pos = elementPos;
            }
            if (fnd::Distance(pos, element->m_Pos) < 1.0f) {
                if (element->m_Voice.GetPtr() == nullptr) {
                    if (!element->m_UseBGM) {
                        element->m_Voice =
                            se::Play("Env", element->m_Name, Fade(element->m_BGMFade), 0.0f, 1.0f, 0, 0x10001, 0);
                        if (Voice* voice = element->m_Voice.Get<Voice>()) {
                            voice->SetFlags(VOICE_FLAG_ENV_PLACE);
                            element->m_Range = voice->GetMaxDistance();
                        }
                    } else if (bgm::GetInstance()->IsActive()) {
                        bgm::GetInstance()->Stop(element->m_BGMFade, false);
                        bgm::GetInstance()->Play(element->m_Name, element->m_BGMFade, 0.0f, 1.0f, 0);
                    } else {
                        bgm::GetInstance()->Play(element->m_Name, 0.0f, 0.0f, 1.0f, 0);
                    }
                }
                element->m_Triggered = true;
            }
            break;
        }
        case ELEMENT_BGM_STOP: {
            {
                fnd::Vec3 elementPos;
                CalcElementPos(element, elementPos, pos);
                // Only the distance across: at the listener's height.
                elementPos.y = pos.y;
                element->m_Pos = elementPos;
            }
            if (fnd::Distance(pos, element->m_Pos) < 1.0f) {
                for (Element*& other : group->m_Elements) {
                    if (other->m_Type != ELEMENT_BGM_PLAY || other->m_KeepId != element->m_KeepId) {
                        continue;
                    }
                    if (!other->m_UseBGM) {
                        if (Voice* voice = other->m_Voice.Get<Voice>()) {
                            voice->Stop(Fade(element->m_BGMFade), true);
                        }
                    } else if (bgm::GetInstance()->IsActive()) {
                        bgm::GetInstance()->Stop(element->m_BGMFade, false);
                    }
                }
            }
            break;
        }
        case ELEMENT_RETURN_GAIN: {
            if (group->m_NoEffect) {
                break;
            }
            fnd::Vec3 elementPos;
            CalcElementPos(element, elementPos, pos);
            elementPos.y = pos.y;
            if (fnd::Distance(pos, elementPos) < 1.0f && element->m_Stopped) {
                // Entering this element: the others of its kind wait again.
                for (Element*& other : group->m_Elements) {
                    if (other->m_Type == ELEMENT_RETURN_GAIN && !other->m_Stopped) {
                        other->m_Stopped = true;
                    }
                }
                effect::SetParam(0, effect::PARAM_RETURN_GAIN, element->m_Value, 0.0f);
                element->m_Stopped = false;
            }
            break;
        }
        case ELEMENT_ENV_LEVEL: {
            if (group->m_NoEffect) {
                break;
            }
            fnd::Vec3 elementPos;
            CalcElementPos(element, elementPos, pos);
            if (fnd::Distance(pos, elementPos) < 1.0f && element->m_Stopped) {
                for (Element*& other : group->m_Elements) {
                    if (other->m_Type == ELEMENT_ENV_LEVEL && !other->m_Stopped) {
                        other->m_Stopped = true;
                    }
                }
                effect::SetEnvLevel(element->m_Value);
                element->m_Stopped = false;
            }
            break;
        }
        case ELEMENT_EFFECT: {
            if (group->m_NoEffect) {
                break;
            }
            fnd::Vec3 elementPos;
            CalcElementPos(element, elementPos, pos);
            elementPos.y = pos.y;
            if (fnd::Distance(pos, elementPos) < 1.0f && element->m_Stopped) {
                for (Element*& other : group->m_Elements) {
                    if (other->m_Type == ELEMENT_EFFECT && !other->m_Stopped) {
                        other->m_Stopped = true;
                    }
                }
                element->m_Stopped = false;
            }
            break;
        }
        case ELEMENT_TRIGGER:
            PlaceElementSets(element, listenerPos);
            break;
        default: {
            if (element->m_Positions[0]->m_Type == POS_GLOBAL) {
                // An unplaced voice: start it once prepared, or play it in time with the music.
                if (!element->m_Preparing) {
                    break;
                }
                if (!element->m_Manual) {
                    Voice* voice = element->m_Voice.Get<Voice>();
                    if (voice != nullptr && voice->IsPrepared()) {
                        voice->Start();
                        element->m_Preparing = false;
                        voice->SetEnvVolume(1.0f, 0.0f);
                    }
                } else if (bgm::GetInstance()->IsActive()) {
                    f32 time = bgm::GetInstance()->GetPlayTime();
                    element->m_Voice = se::Play("Env", element->m_Name, Fade(element->m_Fade), 0.0f, 1.0f,
                                                static_cast<s32>(time), 0x10001, 0);
                    if (Voice* voice = element->m_Voice.Get<Voice>()) {
                        voice->SetSpan(1.0f, 0.0f);
                        voice->SetFlags(VOICE_FLAG_ENV_GLOBAL);
                        element->m_Range = voice->GetMaxDistance();
                    }
                    element->m_Preparing = false;
                }
                break;
            }

            // A placed voice.
            if (element->m_Preparing) {
                if (!element->m_Manual) {
                    Voice* voice = element->m_Voice.Get<Voice>();
                    if (voice != nullptr && voice->IsPrepared()) {
                        voice->Start();
                        element->m_Preparing = false;
                        voice->SetEnvVolume(1.0f, 0.0f);
                    }
                } else if (bgm::GetInstance()->IsActive()) {
                    fnd::Vec3 elementPos;
                    CalcElementPos(element, elementPos, listenerPos);
                    f32 time = bgm::GetInstance()->GetPlayTime();
                    element->m_Voice = se::PlayPos("Env", element->m_Name, elementPos, Fade(element->m_Fade), 0.0f,
                                                   1.0f, static_cast<s32>(time), 0x10001, 0);
                    if (Voice* voice = element->m_Voice.Get<Voice>()) {
                        voice->SetFlags(VOICE_FLAG_ENV_PLACE);
                        element->m_Range = voice->GetMaxDistance();
                    }
                    element->m_Preparing = false;
                }
            }

            Voice* voice = element->m_Voice.Get<Voice>();
            if (voice != nullptr) {
                element->m_Range = voice->GetMaxDistance();
            }
            {
                fnd::Vec3 elementPos;
                CalcElementPos(element, elementPos, listenerPos);
                element->m_Pos = elementPos;
            }

            if (!element->m_UserStopped && !element->m_Preparing) {
                f32 distance = fnd::Distance(listenerPos, element->m_Pos);
                u8 manual = element->m_Manual;
                u8 noEffect = group->m_NoEffect;
                if (!manual && !noEffect) {
                    if (element->m_Stopped) {
                        if (distance <= element->m_Range) {
                            element->m_Voice = se::PlayPos("Env", element->m_Name, element->m_Pos, Fade(0.0f), 0.0f,
                                                           1.0f, 0, 0x10001, 0);
                            voice = element->m_Voice.Get<Voice>();
                            if (voice != nullptr) {
                                voice->SetFlags(VOICE_FLAG_ENV_PLACE);
                                element->m_Range = voice->GetMaxDistance();
                            }
                            element->m_Stopped = false;
                        }
                    } else if (distance > element->m_Range) {
                        // Out of range: stop until the listener comes back.
                        if (voice != nullptr) {
                            g_Proxy->Print("#Sound warning : Env Voice AutoStop Out of range : %s\n",
                                            voice->m_Label);
                            voice->Kill();
                        }
                        element->m_Stopped = true;
                        break;
                    }
                }
                if (!element->m_Stopped && voice != nullptr) {
                    Param* param = voice;
                    if (musicLevel > 0.0f) {
                        param->SetVolume(musicLevel * -0.25f + 1.0f, Fade(100.0f));
                    } else {
                        param->SetVolume(1.0f, Fade(100.0f));
                    }
                }
            }
            if (voice == nullptr) {
                break;
            }
            if (!element->m_FixedPos) {
                voice->m_Actor.Get<Actor>()->MovePos(element->m_Pos);
            } else {
                voice->m_Actor.Get<Actor>()->WarpPos(element->m_Pos);
            }
            break;
        }
        }
    }
}

/** Adds an empty group called `name`, unless there is one. */
void Env::AddGroup(const char* name) {
    if (FindGroup(name) != nullptr) {
        return;
    }
    Group* group = m_GroupAlloc.Create();
    strcpy(group->m_Name, name);
    m_Groups.emplace_back(group);
}

/** Stops the group `name` at once and removes it. */
void Env::RemoveGroup(const char* name) {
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

/**
 * Stops the sounds of a group over `fade` milliseconds and frees its elements. Voices the next room may go on with are
 * kept playing unless `force`.
 */
void Env::StopGroup(Group* group, f32 fade, bool force) {
    for (Element*& element : group->m_Elements) {
        if (!force) {
            if (!m_ForceStop && element->m_Positions.size() != 0) {
                KeepElementVoice(this, element);
            }
        }
        if (Voice* voice = element->m_Voice.Get<Voice>()) {
            voice->Stop(Fade(fade), true);
        }
        ReleaseElementSets(element);
    }
    ClearGroup(group);
}

/** Stops and removes every group, and forgets the last sounds. */
void Env::RemoveAllGroups() {
    while (m_Groups.size() != 0) {
        RemoveGroup(m_Groups.back()->m_Name);
    }
    m_Last = nullptr;
    m_LastSub = nullptr;
}

/**
 * Plays the environment sounds `data` in a group, taking over the voices that both the old and the
 * new ones have.
 */
void Env::PlayGroup(Group* group, const data::EnvData* data, f32 fade) {
    if (group == nullptr) {
        return;
    }
    // FAKE: the playing data is read through the member next to it: (&m_Current)[1] is m_CurrentSub, and
    // (&m_CurrentSub)[-1] is m_Current.
    if (strcmp(group->m_Name, GROUP_FIELD_SUB) == 0) {
        const data::EnvData* current = (&m_Current)[1];
        if (current != nullptr && strcmp(current->name, data->name) == 0) {
            return;
        }
        m_LastSub = data;
        m_CurrentSub = data;
    } else {
        const data::EnvData* current = (&m_CurrentSub)[-1];
        if (current != nullptr && strcmp(current->name, data->name) == 0) {
            return;
        }
        m_Last = data;
        m_Current = data;
    }

    for (s32 i = 0; i < data->m_ElementCount; i++) {
        const data::EnvElementData& elementData = data->m_Elements[i];
        if (elementData.m_Name == nullptr) {
            continue;
        }
        Element* element = m_ElementAlloc.Alloc();
        element->m_Type = elementData.m_Type;
        element->m_KeepId = elementData.m_KeepId;
        element->m_UseBGM = elementData.m_UseBGM != 0;
        element->m_Param = elementData.m_Param;
        element->m_Value = elementData.m_Value;
        element->m_BGMFade = elementData.m_BGMFade;
        element->m_Triggered = false;
        element->m_FixedPos = elementData.m_FixedPos;
        element->m_Manual = elementData.m_Manual;
        for (s32 j = 0; j < 32; j++) {
            const data::EnvPosData& posData = elementData.m_Pos[j];
            if (posData.m_Type == POS_NONE) {
                continue;
            }
            Pos* pos = m_PosAlloc.Create(posData.m_Type,
                                         fnd::Vec3(posData.m_X1, posData.m_Y1, posData.m_Z1),
                                         fnd::Vec3(posData.m_X2, posData.m_Y2, posData.m_Z2));
            element->m_Positions.emplace_back(pos);
        }
        const char* name = elementData.m_Name;
        SlotHandle slot = Manager::GetInstance()->GetSlotHandle(elementData.m_SlotName);
        if (m_Groups.size() != 0) {
            AddElement(m_Groups.back(), name, element, slot, fade);
        }
    }

    group->m_Starting = true;
    StartGroup(group);
    // The kept voices no element took over stop here.
    for (s32 i = 0; i < KEEP_VOICE_COUNT; i++) {
        KeepVoice& keep = m_KeepVoices[i];
        if (keep.m_Id > 0 && keep.m_Voice.isValid()) {
            keep.m_Voice.Get<Voice>()->Stop(Fade(500.0f), false);
        }
    }
    m_ForceStop = false;
}

/** Plays the environment sounds `data` in the group called `name`. */
void Env::Play(const char* name, const data::EnvData* data, f32 fade) {
    Group* group = FindGroup(name);
    if (group == nullptr) {
        return;
    }
    PlayGroup(group, data, fade);
}

/** Starts an element and adds it to a group. */
void Env::AddElement(Group* group, const char* name, Element* element, const Handle& slot, f32 fade) {
    if (group == nullptr) {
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
    element->m_Stopped = false;
    element->m_Fade = fade;

    switch (element->m_Type) {
    case ELEMENT_BGM_PLAY:
    case ELEMENT_BGM_STOP:
        break;
    case ELEMENT_RETURN_GAIN:
        element->m_Stopped = true;
        break;
    case ELEMENT_ENV_LEVEL:
        element->m_Stopped = true;
        break;
    case ELEMENT_EFFECT:
        element->m_Stopped = true;
        break;
    case ELEMENT_TRIGGER: {
        Pos* pos = element->m_Positions[0];
        element->m_Pos = pos->m_Pos1;
        element->m_TriggerSet = CreateSoundTrigger(element->m_Name);
        if (evt::TriggerSet* triggers = element->m_TriggerSet.Get<evt::TriggerSet>()) {
            triggers->SetHeight(pos->m_Pos1.y, pos->m_Pos2.y);
            if (pos->m_Type == POS_CIRCLE) {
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
    default:
        if (element->m_Positions[0]->m_Type == POS_GLOBAL) {
            if (!element->m_Manual) {
                if (element->m_KeepId == 0) {
                    element->m_Voice = se::Prepare("Env", name, Fade(fade), 0.0f, 1.0f, 0, 0x10001, 0);
                    if (Voice* voice = element->m_Voice.Get<Voice>()) {
                        voice->SetSpan(1.0f, 0.0f);
                        voice->SetFlags(VOICE_FLAG_ENV_GLOBAL);
                        element->m_Range = voice->GetMaxDistance();
                        voice->SetEnvVolume(0.0f, 0.0f);
                    }
                } else {
                    // Take over the voice an element of the same id left playing.
                    for (KeepVoice& keep : m_KeepVoices) {
                        if (keep.m_Id == element->m_KeepId) {
                            element->m_Voice = keep.m_Voice;
                            keep.Clear();
                            break;
                        }
                    }
                    if (!element->m_Voice.isValid()) {
                        element->m_Voice = se::Prepare("Env", name, Fade(fade), 0.0f, 1.0f, 0, 0x10001, 0);
                        if (Voice* voice = element->m_Voice.Get<Voice>()) {
                            voice->SetSpan(1.0f, 0.0f);
                            voice->SetFlags(VOICE_FLAG_ENV_GLOBAL);
                            voice->SetOption(data::VoiceBuffer::OPTION_KEEP_ON_EXIT, 1);
                            element->m_Range = voice->GetMaxDistance();
                            voice->SetEnvVolume(0.0f, 0.0f);
                        }
                    }
                }
            }
            element->m_Preparing = true;
        } else {
            if (!element->m_Manual) {
                fnd::Vec3 elementPos;
                CalcElementPos(element, elementPos, listenerPos);
                element->m_Voice = se::PreparePos("Env", name, elementPos, Fade(fade), 100.0f, 1.0f, 0,
                                                  0x10001, 0);
                if (Voice* voice = element->m_Voice.Get<Voice>()) {
                    voice->SetFlags(VOICE_FLAG_ENV_PLACE);
                    element->m_Range = voice->GetMaxDistance();
                    voice->SetEnvVolume(0.0f, 0.0f);
                }
            }
            element->m_Preparing = true;
        }
        break;
    }
    group->m_Elements.emplace_back(element);
}

/** The point of an element nearest `listener`, on a line or in a circle. */
void Env::CalcElementPos(Element* element, fnd::Vec3& out, const fnd::Vec3& listener) {
    out.x = FAR_DISTANCE;
    out.y = FAR_DISTANCE;
    out.z = FAR_DISTANCE;
    for (Pos* pos : element->m_Positions) {
        fnd::Vec3 point;
        switch (pos->m_Type) {
        case POS_GLOBAL:
            point = listener;
            break;
        case POS_HEIGHT: {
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
        case POS_LINE:
            CalcLinePos(pos, listener, point);
            break;
        case POS_BOX: {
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
        case POS_CIRCLE:
            CalcCirclePos(pos, listener, point);
            break;
        }
        f32 nearestDistance = fnd::Distance(out, listener);
        if (fnd::Distance(point, listener) < nearestDistance) {
            out = point;
        }
    }
    if (element->m_Type == ELEMENT_OVERHEAD) {
        // Directly above the listener, as far as the nearest point.
        f32 distance = fnd::Distance(listener, out);
        out.x = listener.x;
        out.y = distance + listener.y;
        out.z = listener.z;
    }
}

/** Frees the elements of a group. */
void Env::ClearGroup(Group* group) {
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

/** Ends the sounds of every group at once. Voices are kept for the next room unless `force`. */
void Env::Kill(bool force) {
    for (Group* group : m_Groups) {
        KillGroup(group, force);
    }
    m_Current = nullptr;
    m_CurrentSub = nullptr;
}

/** Ends the sounds of a group at once. Voices are kept for the next room unless `force`. */
void Env::KillGroup(Group* group, bool force) {
    for (Element*& element : group->m_Elements) {
        if (!force) {
            KeepElementVoice(this, element);
        }
        if (Voice* voice = element->m_Voice.Get<Voice>()) {
            voice->Kill();
        }
        ReleaseElementSets(element);
    }
    ClearGroup(group);
}

/** Plays the last sounds again. */
void Env::Resume() {
    if (const data::EnvData* data = m_Last) {
        if (Group* group = FindGroup(GROUP_FIELD)) {
            PlayGroup(group, data, 0.0f);
        }
    }
    if (const data::EnvData* data = m_LastSub) {
        if (Group* group = FindGroup(GROUP_FIELD_SUB)) {
            PlayGroup(group, data, 0.0f);
        }
    }
}

/** Stops the element called `name` in every group. */
void Env::StopElement(const char* name, f32 fade) {
    for (Group* group : m_Groups) {
        for (Element*& element : group->m_Elements) {
            if (strcmp(element->m_Name, name) != 0) {
                continue;
            }
            element->m_UserStopped = true;
            element->m_Stopped = true;
            if (Voice* voice = element->m_Voice.Get<Voice>()) {
                voice->Stop(Fade(fade), true);
            }
        }
    }
}

/** Starts the element called `name` again after StopElement. */
void Env::PlayElement(const char* name) {
    Handle listener = Manager::GetInstance()->GetListenerHandle(-1);
    if (!listener.isValid()) {
        return;
    }
    fnd::Vec3 listenerPos = listener.Get<Listener>()->GetPos();
    for (Group* group : m_Groups) {
        for (Element*& element : group->m_Elements) {
            if (strcmp(element->m_Name, name) != 0) {
                continue;
            }
            element->m_Stopped = false;
            element->m_UserStopped = false;
            if (element->m_Voice.GetPtr() != nullptr) {
                continue;
            }
            if (element->m_Positions[0]->m_Type == POS_GLOBAL) {
                element->m_Voice = se::Play("Env", element->m_Name, Fade(element->m_Fade), 0.0f, 1.0f, 0, 0x10001, 0);
                if (Voice* voice = element->m_Voice.Get<Voice>()) {
                    voice->SetSpan(1.0f, 0.0f);
                    voice->SetFlags(VOICE_FLAG_ENV_GLOBAL);
                    element->m_Range = voice->GetMaxDistance();
                }
            } else {
                fnd::Vec3 elementPos;
                CalcElementPos(element, elementPos, listenerPos);
                element->m_Voice = se::PlayPos("Env", element->m_Name, elementPos, Fade(element->m_Fade), 100.0f,
                                               1.0f, 0, 0x10001, 0);
                if (Voice* voice = element->m_Voice.Get<Voice>()) {
                    voice->SetFlags(VOICE_FLAG_ENV_PLACE);
                    element->m_Range = voice->GetMaxDistance();
                }
            }
        }
    }
}

/**
 * The listener's position, the manager's override if it has one; y is -100000 without a
 * listener.
 */
fnd::Vec3 Env::GetListenerPos() {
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

/** The place on the line of a sound that is nearest to the listener. */
void Env::CalcLinePos(const Pos* pos, const fnd::Vec3& listener, fnd::Vec3& out) {
    f32 x1 = pos->m_Pos1.x;
    f32 y1 = pos->m_Pos1.y;
    f32 z1 = pos->m_Pos1.z;
    f32 x2 = pos->m_Pos2.x;
    f32 y2 = pos->m_Pos2.y;
    f32 z2 = pos->m_Pos2.z;
    f32 ex = listener.x - x1;
    f32 dx = x2 - x1;
    f32 ez = listener.z - z1;
    f32 dz = z2 - z1;
    // The listener's projection onto the line, as a fraction of it.
    f32 t = (dx * ex + dz * ez) / (dx * dx + dz * dz);
    if (t >= 0.0f && t <= 1.0f) {
        f32 x = x2 * t + x1 * (1.0f - t);
        f32 z = z2 * t + z1 * (1.0f - t);
        out.x = x;
        out.z = z;
    } else {
        // Beyond an end: the nearer end.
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
    f32 low = y1;
    f32 high = y2;
    if (y1 > y2) {
        low = y2;
        high = y1;
    }
    if (low > listener.y) {
        out.y = low;
    } else if (high < listener.y) {
        out.y = high;
    } else {
        out.y = listener.y;
    }
}

/** The place in the circle of a sound that is nearest to the listener. */
void Env::CalcCirclePos(const Pos* pos, const fnd::Vec3& listener, fnd::Vec3& out) {
    f32 x = pos->m_Pos1.x;
    f32 y1 = pos->m_Pos1.y;
    f32 z = pos->m_Pos1.z;
    f32 x2 = pos->m_Pos2.x;
    f32 y2 = pos->m_Pos2.y;
    f32 z2 = pos->m_Pos2.z;
    f32 distance = fnd::Distance(x, z, listener.x, listener.z);
    f32 radius = fnd::Distance(x, z, x2, z2);
    if (!(distance < radius)) {
        // Outside: the circle's edge towards the listener.
        f32 angle = fnd::Angle(x, z, listener.x, listener.z);
        out.x = x;
        out.z = z;
        fnd::AddPolar(radius, angle, &out.x, &out.z);
    } else {
        out.x = listener.x;
        out.z = listener.z;
    }
    f32 low = y1;
    f32 high = y2;
    if (y1 > y2) {
        low = y2;
        high = y1;
    }
    if (low > listener.y) {
        out.y = low;
    } else if (high < listener.y) {
        out.y = high;
    } else {
        out.y = listener.y;
    }
}

namespace env {

/** Plays the environment sounds `flag_name` in the field's group. */
void Play(const char* flag_name, f32 fade) {
    Env* env = s_Instance;
    if (const data::EnvData* data = data::GetEnvData(flag_name)) {
        if (Env::Group* group = env->FindGroup(GROUP_FIELD)) {
            env->PlayGroup(group, data, fade);
        }
    }
}

/** Plays the environment sounds `flag_name` in the second group of the field. */
void PlaySub(const char* flag_name) {
    Env* env = s_Instance;
    if (const data::EnvData* data = data::GetEnvData(flag_name)) {
        if (Env::Group* group = env->FindGroup(GROUP_FIELD_SUB)) {
            env->PlayGroup(group, data, 0.0f);
        }
    }
}

/** Stops the environment sounds. With `force`, none is kept playing for the next room. */
void Stop(f32 fade, bool force) {
    s_Instance->Stop(fade, force);
}

/** Plays the environment sounds again that played last. */
void Resume() {
    s_Instance->Resume();
}

/** Turns the environment sounds down to `rate` of their volume. */
void Silent(f32 rate, f32 fade) {
    Env* env = s_Instance;
    for (Env::Group* group : env->m_Groups) {
        for (Env::Element*& element : group->m_Elements) {
            if (Voice* voice = element->m_Voice.Get<Voice>()) {
                voice->ApplySilent(rate, Fade(fade));
            }
        }
    }
}

/**
 * Starts the element `name` of the environment sounds again after StopElement. The fade is not
 * used.
 */
void PlayElement(const char* name, f32 fade) {
    s_Instance->PlayElement(name);
}

/** Stops the element `name` of the environment sounds until PlayElement. */
void StopElement(const char* name, f32 fade) {
    s_Instance->StopElement(name, fade);
}

/** Has the sounds of this room stop for good at the next change instead of being kept. */
void ForceStopRequest() {
    s_Instance->m_ForceStop = true;
}

/** Forgets the sounds kept for the next room. */
void ClearKeepVoices() {
    Env* env = s_Instance;
    for (s32 i = 0; i < Env::KEEP_VOICE_COUNT; i++) {
        env->m_KeepVoices[i].m_Id = 0;
        env->m_KeepVoices[i].m_Voice.Invalidate();
    }
}

}  // namespace env

}  // namespace snd
