#pragma once

// snd::Actor: a sound source in the world that voices play from (class name from RTTI). It joins
// snd::Obj, snd::Param and snd::HandlePtr like the voices. The manager makes actors by name and
// listener, updates their parameters every frame and applies them to the back end. An actor can
// follow a parent actor (m_Parent), whose parameters and position it then takes over; otherwise
// it moves towards the position it is sent to and passes where it is, scaled by the listener's
// scales, to its back-end object (m_Target). Its sound trigger and action, when it has them, add
// to its volume and low-pass. A voice played at a position makes its own (Voice::m_OwnsActor).

#include "snd/fnd/list.h"
#include "snd/fnd/mutex.h"
#include "snd/fnd/runtime_type_info.h"
#include "snd/fnd/vec3.h"
#include "snd/handle_ptr.h"
#include "snd/name.h"
#include "snd/param.h"
#include "types.h"

namespace snd {

class Manager;

namespace target {

class Sound3DActorNX;

// The back end's object for an actor (made by target::Base slot 39, released by slot 40); only the
// slots the actor calls are declared, named after their use.
// FIXME: this is target::Sound3DActor (snd/target/base_nx.h) seen from the actor's calls.
class ActorTarget {
public:
    virtual ~ActorTarget();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    // Slot 5: takes the actor's position; slot 7: forgets the last one; slot 8: applies them now.
    virtual void SetPos(const fnd::Vec3& pos);
    virtual void Slot6();
    virtual void ResetPos();
    virtual void SetUserParam(s32 param);

    // The 3D manager (listener) index and the sound archive index (mirrors Sound3DActorNX).
    s32 m_Index;
    s32 m_Archive;
};

}  // namespace target

class Actor : public Obj, public Param, public HandlePtr {
public:
    // (0x7100027834)
    Actor(Manager* owner, const char* name, s32 type, s32 option);
    // (0x7100027970)
    ~Actor() override;

    void Release() override;
    void Update() override;

    SND_RUNTIME_TYPEINFO_ROOT()

    // The Param overrides: the position is the parent's when there is one, and setting it moves the
    // actor there at once.
    void SetPos(f32 x, f32 y, f32 z) override;
    void SetPos(const fnd::Vec3& pos) override;
    void GetPos(f32& x, f32& y, f32& z) const override;
    fnd::Vec3 GetPos() const override;
    // The position passed to the back end (in Param's velocity slots).
    void GetVelocity(f32& x, f32& y, f32& z) const override;
    fnd::Vec3 GetVelocity() const override;

    virtual void SetFlags(u32 flags);
    virtual u32 GetFlags() const;
    virtual void OnFlags(u32 flags);
    virtual void OffFlags(u32 flags);
    virtual bool IsFlags(u32 flags) const;

    // Param's, times (plus) the action's.
    f32 CalcVolume() const override;
    f32 CalcLpf() const override;

    // The frame's work, run by the manager: takes over the parent's parameters, or moves the
    // values by `frames` and the position towards m_MovePos (0x7100027af4).
    void UpdateActor(f32 frames);
    // Scales a position about the listener by the actor's and the listener's scales (0x71000284e8).
    void ApplyScale(f32& x, f32& y, f32& z);
    // Passes a new position to the back end (0x7100028640) and applies it there (0x7100028c20).
    void UpdateTarget();
    void SetUserParam(s32 param);
    // Leaves the manager's lists, to be released once its voices are done (0x71000286c4).
    void Detach();
    // Sets the position to move to over the next frames (0x7100028840), or to jump to
    // (0x7100028864).
    void MovePos(const fnd::Vec3& pos);
    void WarpPos(const fnd::Vec3& pos);

    // The links of the manager's list of actors.
    fnd::ListNode<Actor> m_Node;  // 0x8a0
    // FIXME: one pointer under two names: the back end's 3D actor that plays its voices.
    union {
        target::ActorTarget* m_Target;
        target::Sound3DActorNX* m_Sound3DActor;
    };  // 0x8b0
    mutable Handle m_Parent;  // 0x8b8
    u32 m_Type;               // 0x8c8
    // A position is being moved to (MovePos, WarpPos). FIXME: the voices read it as "copy the
    // position even when they made the actor" (m_Following); one flag under two names.
    union {
        bool m_IsMoving;
        bool m_Following;
    };  // 0x8cc
    fnd::Vec3 m_MovePos;  // 0x8d0
    // The position passed to the back end.
    fnd::Vec3 m_TargetPos;  // 0x8e8
    // Cleared while its voices are silent. FIXME: one flag under two names.
    union {
        bool m_IsActive;
        bool m_Active;
    };  // 0x900
    u8 pad_901[0x905 - 0x901];
    bool m_IsTargetPosChanged;  // 0x905
    bool m_IsPosReset;          // 0x906
    // MovePos jumps instead of moving.
    bool m_IsWarp;  // 0x907
    f32 m_ScaleXZ;  // 0x908
    f32 m_ScaleY;   // 0x90c
    u32 m_Flags;    // 0x910
    u8 pad_914[0x918 - 0x914];
    fnd::Mutex m_Mutex;  // 0x918
    Handle m_TriggerSet;
    mutable Handle m_Action;
};
static_assert(sizeof(Actor) == 0x958, "Actor layout");
static_assert(offsetof(Actor, m_Node) == 0x8a0, "Actor layout");
static_assert(offsetof(Actor, m_IsTargetPosChanged) == 0x905, "Actor layout");
static_assert(offsetof(Actor, m_Mutex) == 0x918, "Actor layout");

}  // namespace snd
