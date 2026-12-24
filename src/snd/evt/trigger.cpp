#include "snd/evt/trigger.h"

#include <string.h>

#include "snd/manager.h"
#include "snd/proxy.h"

namespace snd {
namespace evt {

namespace {

// The milliseconds of a frame at 60 frames per second: times are given in milliseconds.
const f32 FRAME_MSEC = 16.666666f;

}  // namespace

/** A trigger called `name` without data. */
Trigger::Trigger(TriggerManager* manager, const char* name)
    : Name(name), HandlePtr(), m_Manager(manager), m_Link(), m_Data(nullptr), m_TriggerSet(), m_Released(false), m_Id(0), m_Fired(false), m_Actions(nullptr), m_TimerFired(false), m_ReleaseFired(false), m_Timer(0.0f), m_Pos(), m_MinY(0.0f), m_MaxY(0.0f), m_Range(0.0f), m_Inside(false), m_EnterFired(false), m_LeaveFired(true), m_Volume(1.0f), m_StringFired(false), m_FlagValue(0), m_LastFlagValue(0), m_FlagFired(false), m_String(), m_Voice(), m_Slot(), m_Actor() {
    nn::os::InitializeMutex(&m_Mutex, true, 0);
    m_String[0] = '\0';
}

/** Runs the actions the trigger keeps for its end, and forgets its actions. */
Trigger::~Trigger() {
    FireOnRelease();
    ActionNode* node = m_Actions;
    while (node != nullptr) {
        ActionNode* next = node->m_Next;
        snd::Free(node);
        node = next;
    }
    m_Actions = nullptr;
    nn::os::FinalizeMutex(&m_Mutex);
}

/** Fires once if the data asks for it on release. */
void Trigger::FireOnRelease() {
    if (m_Data->fireOnRelease == 0 || m_ReleaseFired) {
        return;
    }
    m_ReleaseFired = true;
    m_Fired = true;
    for (ActionNode* node = m_Actions; node != nullptr; node = node->m_Next) {
        Action* action = node->m_Action.Get<Action>();
        if (action != nullptr && action->m_Tag == m_Id) {
            action->Execute(m_Volume);
        }
    }
}

/** Drops the attached actions that no longer exist. */
void Trigger::CleanActions() {
    if (m_Released) {
        return;
    }
    nn::os::LockMutex(&m_Mutex);
    ActionNode* prev = nullptr;
    ActionNode* node = m_Actions;
    while (node != nullptr) {
        if (node->m_Action.isValid()) {
            prev = node;
            node = node->m_Next;
            continue;
        }
        if (prev != nullptr) {
            prev->m_Next = node->m_Next;
        } else {
            m_Actions = node->m_Next;
        }
        snd::Free(node);
        // The walk starts over from the head.
        prev = nullptr;
        node = m_Actions;
    }
    nn::os::UnlockMutex(&m_Mutex);
}

/**
 * Runs the trigger's actions as its data asks: once when the condition becomes true (`fired` remembers it), or every
 * time.
 */
// FAKE: always_inline: the original has a copy at every use.
static inline __attribute__((always_inline)) void FireConditionInline(Trigger* self, bool& fired) {
    if (self->m_Data->fireOnce != 0) {
        if (!fired) {
            fired = true;
            self->Fire();
        }
    } else if (self->m_Data->fireAlways != 0) {
        self->Fire();
    }
}

/** The fade between `inner` and `range`, clamped at 0 (the caller clamps at 1). */
// FAKE: always_inline: the original has a copy at every use.
static inline __attribute__((always_inline)) f32 VolumeIn(f32 distance, f32 inner, f32 range) {
    f32 over = distance - inner;
    f32 span = range - inner;
    if (over < 0.0f) {
        over = 0.0f;
    }
    if (span <= 0.0f) {
        span = 1.0f;
    }
    f32 volume = 1.0f - over / span;
    if (volume < 0.0f) {
        volume = 0.0f;
    }
    return volume;
}

/** The enter volume: full inside `inner`, fading to 0 at `range` (inverted on request). */
// FAKE: always_inline: the original has a copy at every use.
static inline __attribute__((always_inline)) void SetVolume(Trigger* self, f32 distance, f32 inner, f32 range) {
    if (distance <= inner) {
        self->m_Volume = 1.0f;
    } else {
        self->m_Volume = VolumeIn(distance, inner, range);
        if (self->m_Volume > 1.0f) {
            self->m_Volume = 1.0f;
        }
    }
    if (self->m_Data->invertVolume != 0) {
        self->m_Volume = 1.0f - self->m_Volume;
    }
}

/** Tests the conditions; `frames` is the time since the last update. */
void Trigger::Update(f32 frames) {
    if (m_Released || m_Data == nullptr || m_Actions == nullptr) {
        return;
    }
    m_Fired = false;
    f32 step = frames / FRAME_MSEC;

    if (m_Data->useTimer != 0) {
        FireConditionInline(this, m_TimerFired);
        if (m_Timer > 0.0f) {
            m_Timer -= step;
            if (m_Timer <= 0.0f) {
                m_Timer = 0.0f;
                if (m_TriggerSet.isValid()) {
                    m_TriggerSet.Get<TriggerSet>()->FireOnRelease();
                }
            }
        }
    }

    // Only the enter and leave tests need the distances.
    if (m_Data->useEnter != 0 || m_Data->useLeave != 0) {
        if (m_Data->useEnter != 0) {
            const data::TriggerData* data = m_Data;
            f32 range;
            f32 distance;
            if (data->enterUseBox != 0) {
                f32 min_y = m_MinY;
                f32 max_y = m_MaxY;
                if (data->enterBoxHeight > 0.0f) {
                    min_y = m_Pos.y;
                    m_MinY = min_y;
                    max_y = min_y + data->enterBoxHeight;
                    m_MaxY = max_y;
                }
                f32 size = data->enterBoxWidth <= data->enterBoxHeight ? data->enterBoxWidth : data->enterBoxHeight;
                range = m_Range > 0.0f ? m_Range : size;
                distance = m_Manager->GetNearestDistanceInBox(data->enterBoxWidth, data->enterBoxDepth, min_y, max_y,
                                                              data->mask, m_Pos);
                if (m_Data->useVolume != 0) {
                    SetVolume(this, distance, 0.0f, range);
                }
            } else {
                if (data->enterUseHeight != 0 && data->enterHeight > 0.0f) {
                    m_MinY = m_Pos.y;
                    m_MaxY = m_Pos.y + data->enterHeight;
                }
                range = data->enterRange;
                if (m_Range > 0.0f) {
                    range = m_Range;
                }
                distance = m_Manager->GetNearestDistance(m_MinY, m_MaxY, data->enterUseHeight != 0, data->mask, m_Pos);
                if (m_Data->useVolume != 0) {
                    SetVolume(this, distance, m_Data->enterInnerRange, range);
                }
            }
            if (distance < range) {
                m_Inside = true;
                FireConditionInline(this, m_EnterFired);
            } else if (distance >= range + 1.0f) {
                // A trigger without fireOnce that fires always also fires here, outside the range.
                if (m_Data->fireOnce != 0) {
                    m_Inside = false;
                    m_EnterFired = false;
                } else if (m_Data->fireAlways != 0) {
                    Fire();
                }
            }
        }

        if (m_Data->useLeave != 0) {
            const data::TriggerData* data = m_Data;
            f32 range;
            f32 distance;
            if (data->leaveUseBox == 0) {
                if (data->leaveUseHeight != 0 && data->leaveHeight > 0.0f) {
                    m_MinY = m_Pos.y;
                    m_MaxY = m_Pos.y + data->leaveHeight;
                }
                range = data->leaveRange;
                if (m_Range > 0.0f) {
                    range = m_Range;
                }
                distance = m_Manager->GetNearestDistance(m_MinY, m_MaxY, data->leaveUseHeight != 0, data->mask, m_Pos);
            } else {
                f32 min_y = m_MinY;
                f32 max_y = m_MaxY;
                if (data->leaveBoxHeight > 0.0f) {
                    min_y = m_Pos.y;
                    m_MinY = min_y;
                    max_y = min_y + data->leaveBoxHeight;
                    m_MaxY = max_y;
                }
                // The size comes from the enter box.
                f32 size = data->enterBoxWidth <= data->enterBoxHeight ? data->enterBoxWidth : data->enterBoxHeight;
                range = m_Range > 0.0f ? m_Range : size;
                distance = m_Manager->GetNearestDistanceInBox(data->leaveBoxWidth, data->leaveBoxDepth, min_y, max_y,
                                                              data->mask, m_Pos);
            }
            if (distance >= range) {
                FireConditionInline(this, m_LeaveFired);
            } else if (distance < range - 1.0f) {
                m_LeaveFired = false;
            }
        }
    }

    if (m_Data->useString != 0 && m_String[0] != '\0') {
        if (strcmp(m_String, m_Data->string) == 0) {
            // The once test reads the timer's flag.
            if (m_Data->fireOnce != 0) {
                if (!m_TimerFired) {
                    m_StringFired = true;
                    Fire();
                }
            } else if (m_Data->fireAlways != 0) {
                Fire();
            }
        } else {
            m_StringFired = false;
        }
    }

    if (m_Data->useFlag == 0) {
        return;
    }
    Handle handle = m_Manager->m_Owner->m_EvtManager->GetFlag(m_Data->flagName);
    EventFlag* flag = handle.Get<EventFlag>();
    if (flag == nullptr) {
        return;
    }
    switch (m_Data->flagOp) {
    case FLAG_OP_EQUAL:
        if (flag->m_Value == m_Data->flagValue) {
            FireConditionInline(this, m_FlagFired);
        } else {
            m_FlagFired = false;
        }
        break;
    case FLAG_OP_CHANGE:
        if (flag->m_Value != m_FlagValue) {
            m_FlagValue = flag->m_Value;
            FireConditionInline(this, m_FlagFired);
        } else {
            m_FlagFired = false;
        }
        break;
    case FLAG_OP_DECREASE:
        if (flag->m_Value < m_FlagValue) {
            if (m_LastFlagValue != flag->m_Value) {
                FireConditionInline(this, m_FlagFired);
            }
        } else {
            m_FlagFired = false;
        }
        break;
    case FLAG_OP_INCREASE:
        if (flag->m_Value <= m_FlagValue) {
            m_FlagFired = false;
        } else if (m_LastFlagValue != flag->m_Value) {
            FireConditionInline(this, m_FlagFired);
        }
        break;
    default:
        break;
    }
    m_LastFlagValue = flag->m_Value;
}

/** Runs the attached actions that answer to the trigger's id at the trigger's volume. */
// FAKE: noinline: the original calls it.
__attribute__((noinline)) void Trigger::Fire() {
    m_Fired = true;
    for (ActionNode* node = m_Actions; node != nullptr; node = node->m_Next) {
        Action* action = node->m_Action.Get<Action>();
        if (action != nullptr && action->m_Tag == m_Id) {
            action->Execute(m_Volume);
        }
    }
}

/** Hands the trigger back to its manager. */
void Trigger::Release() {
    m_Manager->ReleaseTrigger(this);
}

/**
 * Sets what the trigger waits for, and takes the present value of its event flag so that only a
 * later change counts.
 */
void Trigger::SetData(const data::TriggerData* data) {
    m_Data = data;
    m_Timer = data->interval / FRAME_MSEC;
    if (data->useFlag != 0) {
        Handle handle = m_Manager->m_Owner->m_EvtManager->GetFlag(data->flagName);
        EventFlag* flag = handle.Get<EventFlag>();
        if (flag != nullptr) {
            m_FlagValue = flag->m_Value;
        }
    }
}

/** Sets the set the trigger belongs to. */
void Trigger::SetTriggerSet(const Handle& set) {
    m_TriggerSet = set;
}

/** Sets the trigger's number; it runs the actions with the same one. */
void Trigger::SetId(s32 id) {
    m_Id = id;
}

/** Sets the voice that goes with the trigger. Nothing reads it from there. */
void Trigger::SetVoice(const Handle& voice) {
    m_Voice = voice;
}

/** Sets the slot that goes with the trigger. Nothing reads it from there. */
void Trigger::SetSlot(const Handle& slot) {
    m_Slot = slot;
}

/** Takes the action if its id is one of the data's actions. */
void Trigger::AttachAction(Handle& handle) {
    Action* action = handle.Get<Action>();
    if (action == nullptr) {
        return;
    }
    bool attached = false;
    for (s32 i = 0; i < 4; i++) {
        if (action->GetId() != m_Data->actions[i]) {
            continue;
        }
        ActionNode* node = new (snd::Alloc(sizeof(ActionNode), ALLOC_ALIGNMENT)) ActionNode();
        node->m_Action = handle;
        node->m_Next = nullptr;
        nn::os::LockMutex(&m_Mutex);
        if (m_Actions != nullptr) {
            node->m_Next = m_Actions;
        }
        m_Actions = node;
        nn::os::UnlockMutex(&m_Mutex);
        attached = true;
    }
    if (!attached || m_Data == nullptr) {
        return;
    }
    // A new action fires the conditions that already hold again.
    if (m_Data->useTimer != 0) {
        m_TimerFired = false;
    }
    if (m_Data->useEnter != 0) {
        m_Inside = false;
        m_EnterFired = false;
    }
    if (m_Data->useLeave != 0) {
        m_LeaveFired = false;
    }
}

/** Moves the trigger. */
void Trigger::SetPos(const fnd::Vec3& pos) {
    m_Pos = pos;
}

/** Sets the lowest and the highest height at which the trigger works. */
void Trigger::SetHeight(f32 min, f32 max) {
    m_MinY = min;
    m_MaxY = max;
}

/** Sets the distance at which the trigger works. */
void Trigger::SetRange(f32 range) {
    m_Range = range;
}

/** Sets the text that the trigger compares. */
void Trigger::SetString(const char* str) {
    strcpy(m_String, str);
}

}  // namespace evt
}  // namespace snd
