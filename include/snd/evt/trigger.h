#pragma once

// snd::evt triggers: a Trigger watches its data's conditions (a distance or a box around the
// triggers marked as targets, a string, an event flag, a timer) and runs the Actions attached to
// it when one holds. A TriggerSet groups up to ten triggers made from one TriggerSetData and passes
// positions and handles on to them. The TriggerManager owns both pools. The class names are from
// RTTI; the member names are invented from what the code does with them.

#include "nn/os/os_Mutex.h"
#include "snd/data/data.h"
#include "snd/evt/evt.h"
#include "snd/fnd/fast_alloc.h"
#include "snd/fnd/link_list.h"
#include "snd/fnd/vec3.h"
#include "snd/handle_ptr.h"
#include "snd/name.h"
#include "types.h"

namespace snd {

class Manager;

// The trigger data are in snd/data/data.h.

namespace evt {

class TriggerManager;
class TriggerSet;

class Trigger : public Name, private HandlePtr {
    // A handle reaches the object through its private base.
    friend class snd::Handle;

public:
    /** The flag comparisons of TriggerData::flagOp. */
    enum FlagOp {
        FLAG_OP_EQUAL,
        FLAG_OP_CHANGE,
        FLAG_OP_INCREASE,
        FLAG_OP_DECREASE,
    };

    /** An attached action. */
    struct ActionNode {
        Handle m_Action;
        ActionNode* m_Next = nullptr;
    };

    Trigger(TriggerManager* manager, const char* name = nullptr);
    ~Trigger() override;

    void SetData(const data::TriggerData* data);
    void Release();
    /** Takes the action if its id is one of the data's actions. */
    void AttachAction(Handle& action);
    /** Drops the attached actions that no longer exist. */
    void CleanActions();
    /** Tests the conditions; `frames` is the time since the last update. */
    void Update(f32 frames);
    /** Runs the attached actions that answer to the trigger's id at the trigger's volume. */
    void Fire();
    /** Fires once if the data asks for it on release. */
    void FireOnRelease();

    const HandlePtr* GetHandlePtr() const { return this; }

    void SetTriggerSet(const Handle& set);
    void SetId(s32 id);
    void SetVoice(const Handle& voice);
    void SetSlot(const Handle& slot);
    void SetPos(const fnd::Vec3& pos);
    void SetHeight(f32 min, f32 max);
    void SetRange(f32 range);
    void SetString(const char* str);

    /** Fires as the data's fireOnce and fireAlways say; `fired` remembers a fireOnce firing. */
    void FireCondition(bool& fired) {
        if (m_Data->fireOnce != 0) {
            if (!fired) {
                fired = true;
                Fire();
            }
        } else if (m_Data->fireAlways != 0) {
            Fire();
        }
    }

    TriggerManager* m_Manager;
    fnd::LinkList<Trigger>::Link m_Link;
    const data::TriggerData* m_Data;
    Handle m_TriggerSet;
    // Set by Release; the manager destroys the trigger in its next Collect.
    bool m_Released;
    s32 m_Id;
    // Set while the trigger fires in this update.
    bool m_Fired;
    ActionNode* m_Actions;
    bool m_TimerFired;
    bool m_ReleaseFired;
    // The frames left until the timer fires.
    f32 m_Timer;
    fnd::Vec3 m_Pos;
    // The height band the target triggers must be in, and the range of the distance tests (both
    // from the data when not set).
    f32 m_MinY;
    f32 m_MaxY;
    f32 m_Range;
    bool m_Inside;
    bool m_EnterFired;
    bool m_LeaveFired;
    f32 m_Volume;
    char m_String[0x40];
    bool m_StringFired;
    s32 m_FlagValue;
    s32 m_LastFlagValue;
    bool m_FlagFired;
    Handle m_Voice;
    Handle m_Slot;
    Handle m_Actor;
    nn::os::MutexType m_Mutex;
};

class TriggerSet : public Name, private HandlePtr {
    // A handle reaches the object through its private base.
    friend class snd::Handle;

public:
    TriggerSet(TriggerManager* manager, const char* name);
    ~TriggerSet() override;

    /** The set a handle points at (its HandlePtr base). */
    static TriggerSet* FromHandlePtr(HandlePtr* ptr) { return static_cast<TriggerSet*>(ptr); }

    /** Makes the data's triggers and hands each a handle to the set. */
    void SetData(const data::TriggerSetData* data);
    void Release();
    /** Nothing to do for a set. */
    void Collect();
    void Update(f32 frames);
    void AttachActionSet(Handle& set);
    void FireOnRelease();

    /** Passed on to every trigger of the set. */
    void SetId(s32 id);
    void SetVoice(const Handle& voice);
    void SetSlot(const Handle& slot);
    void SetPos(f32 x, f32 y, f32 z);
    void SetPos(const fnd::Vec3& pos);
    void SetHeight(f32 min, f32 max);
    void SetRange(f32 range);
    void SetString(const char* str);

    TriggerManager* m_Manager;
    fnd::LinkList<TriggerSet>::Link m_Link;
    const data::TriggerSetData* m_Data;
    bool m_Released;
    s32 m_Id;
    Handle m_Triggers[data::TriggerSetData::TRIGGER_COUNT];
    s32 m_TriggerCount;
};

class TriggerManager {
public:
    explicit TriggerManager(snd::Manager* owner);
    virtual ~TriggerManager();

    /** Makes the manager and keeps it in s_Instance. */
    static TriggerManager* Create(snd::Manager* owner);
    void Initialize();

    /** Destroys the released triggers and sets and drops the actions that are gone. */
    void Collect();
    void Update(f32 frames);

    Handle CreateTrigger(const char* name);
    Handle CreateTrigger(const data::TriggerData* data);
    void DestroyTrigger(Trigger* trigger);
    void DestroyTrigger(Handle& trigger);
    void ReleaseTrigger(Trigger* trigger);
    void DestroyAllTriggers();

    Handle CreateTriggerSet(const char* name, const char* set_name);
    Handle CreateTriggerSet(const data::TriggerSetData* data, const char* set_name);
    void DestroyTriggerSet(TriggerSet* set);
    void DestroyTriggerSet(Handle& set);
    void ReleaseTriggerSet(TriggerSet* set);
    void DestroyAllTriggerSets();

    /** Offers the actions of `set` to every trigger set. */
    void AttachActionSet(Handle& set);
    /**
     * The distance from `pos` to the nearest target trigger in `mask`, within the height band
     * (on the ground plane) when `use_height` is set; 99999 if there is none.
     */
    f32 GetNearestDistance(f32 min_y, f32 max_y, bool use_height, u32 mask, const fnd::Vec3& pos);
    /** The same over the targets inside the box of half sizes `width`, `depth` around `pos`. */
    f32 GetNearestDistanceInBox(f32 width, f32 depth, f32 min_y, f32 max_y, u32 mask, const fnd::Vec3& pos);

    // Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
    static __attribute__((visibility("hidden"))) TriggerManager* s_Instance;

    snd::Manager* m_Owner;
    fnd::LinkList<Trigger> m_Triggers;
    fnd::FastAlloc<Trigger, 0> m_TriggerPool;
    fnd::LinkList<TriggerSet> m_TriggerSets;
    fnd::FastAlloc<TriggerSet, 0> m_TriggerSetPool;
    nn::os::MutexType m_Mutex;
};

}  // namespace evt
}  // namespace snd
