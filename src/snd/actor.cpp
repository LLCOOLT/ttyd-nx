// snd::Actor: a named position in the world that voices play at and follow.

#include "snd/actor.h"

#include "snd/evt/evt.h"
#include "snd/evt/trigger.h"
#include "snd/fnd/math.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/target/base_nx.h"

namespace snd {

/**
 * An actor called `name`, with an object of its own in the back end, that plays through `option`
 * channels.
 */
Actor::Actor(Manager* owner, const char* name, s32 type, s32 option)
    : Obj(owner, name), m_Node(), m_Target(nullptr), m_Type(0), m_IsMoving(false), m_MovePos(), m_TargetPos(), m_IsActive(false), reserved_901(), m_IsTargetPosChanged(false), m_IsPosReset(false), m_IsWarp(false), m_ScaleXZ(1.0f), m_ScaleY(1.0f), m_Flags(0) {
    m_Target = static_cast<target::Sound3DActorNX*>(g_Target->CreateSound3DActor(type, option));
    SetFlags(g_Proxy->GetDefaultVoiceFlags());
}

/** Gives back the back end's object, the triggers and the action the actor held. */
Actor::~Actor() {
    g_Target->DestroySound3DActor(m_Target);
    m_Target = nullptr;
    if (m_TriggerSet.isValid()) {
        m_Owner->m_TriggerManager->DestroyTriggerSet(m_TriggerSet);
        m_TriggerSet.clear();
    }
    if (m_Action.isValid()) {
        m_Owner->m_ActionManager->DestroyActionSet(m_Action);
        m_Action.clear();
    }
}

/** Destroys the actor, once the manager has let it go. */
void Actor::Release() {
    m_Owner->DestroyReleasedActor(this);
}

/** Has no work here; the manager calls UpdateActor. */
void Actor::Update() {}

/**
 * The frame's work, run by the manager: takes over the parent's parameters, or moves the values
 * by `frames` and the position towards m_MovePos.
 */
void Actor::UpdateActor(f32 frames) {
    if (!m_IsActive) {
        return;
    }
    if (Actor* parent = m_Parent.Get<Actor>()) {
        if (m_TargetPos.x != parent->m_TargetPos.x || m_TargetPos.y != parent->m_TargetPos.y ||
            m_TargetPos.z != parent->m_TargetPos.z) {
            m_IsTargetPosChanged = true;
        }
        m_IsActive = parent->m_IsActive;
        static_cast<Param&>(*this) = *parent;
        m_TargetPos = parent->m_TargetPos;
        m_Flags = parent->m_Flags;
        return;
    }
    Param::UpdateAfterDelay(frames);
    f32 x = m_Pos.x;
    f32 y = m_Pos.y;
    f32 z = m_Pos.z;
    if (m_IsMoving) {
        if (m_IsWarp) {
            x = m_MovePos.x;
            y = m_MovePos.y;
            z = m_MovePos.z;
            m_IsPosReset = true;
        } else {
            f32 dx = m_MovePos.x - x;
            f32 dy = m_MovePos.y - y;
            f32 dz = m_MovePos.z - z;
            f32 distance = fnd::Distance(0.0f, 0.0f, dx, dz);
            if (distance < 0.1f) {
                x = m_MovePos.x;
                y = m_MovePos.y;
                z = m_MovePos.z;
            } else if (distance > 20.0f) {
                // Too far to glide: jump.
                x = m_MovePos.x;
                y = m_MovePos.y;
                z = m_MovePos.z;
                m_IsPosReset = true;
            } else if (distance > 10.0f) {
                x += dx * 0.5f;
                y += dy * 0.5f;
                z += dz * 0.5f;
            } else {
                x += dx * 0.25f;
                y += dy * 0.25f;
                z += dz * 0.25f;
            }
        }
        m_Pos.x = x;
        m_Pos.y = y;
        m_Pos.z = z;
    }
    ApplyScale(x, y, z);
    if (m_TargetPos.x != x || m_TargetPos.y != y || m_TargetPos.z != z) {
        m_TargetPos.x = x;
        m_IsTargetPosChanged = true;
        m_TargetPos.y = y;
        m_TargetPos.z = z;
    }
}

/** Scales a position about the listener by the actor's and the listener's scales. */
void Actor::ApplyScale(f32& x, f32& y, f32& z) {
    Listener* listener = m_Owner->GetListener(m_Target->m_Index);
    if (listener == nullptr) {
        return;
    }
    f32 scaleXZ = m_ScaleXZ * listener->GetDepthScale();
    if (scaleXZ != 1.0f) {
        fnd::Vec3 center = listener->GetPos();
        f32 angle = listener->GetAngle();
        f32 dx = x - center.x;
        f32 dz = z - center.z;
        fnd::Rotate(angle, &dx, &dz);
        dz = scaleXZ * dz;
        fnd::Rotate(fnd::NormalizeAngle(-angle), &dx, &dz);
        x = dx + center.x;
        z = dz + center.z;
    }
    f32 scaleY = m_ScaleY * listener->GetHeightScale();
    if (scaleY != 1.0f) {
        fnd::Vec3 center = listener->GetPos();
        y = scaleY * (y - center.y) + center.y;
    }
}

/** Passes a new position to the back end and applies it there. */
void Actor::UpdateTarget() {
    if (!m_IsActive || !m_IsTargetPosChanged) {
        return;
    }
    m_IsTargetPosChanged = false;
    if (m_IsPosReset) {
        m_IsPosReset = false;
        m_Target->ResetPosition();
    }
    fnd::Vec3 pos = m_TargetPos;
    m_Target->SetPosition(pos);
}

/** Leaves the manager's lists, to be released once its voices are done. */
void Actor::Detach() {
    m_Owner->ReleaseActor(this);
}

/** Puts the actor at a place at once. An actor that follows another one stays with it. */
void Actor::SetPos(f32 x, f32 y, f32 z) {
    if (m_Pos.x != x || m_Pos.y != y || m_Pos.z != z) {
        m_Pos.x = x;
        m_Pos.y = y;
        m_Pos.z = z;
        m_MovePos.x = x;
        m_MovePos.y = y;
        m_MovePos.z = z;
        ApplyScale(x, y, z);
        m_IsTargetPosChanged = true;
        m_TargetPos.x = x;
        m_TargetPos.y = y;
        m_TargetPos.z = z;
    }
    m_IsMoving = false;
    m_IsActive = true;
}

/** Puts the actor at a place at once. */
void Actor::SetPos(const fnd::Vec3& pos) {
    SetPos(pos.x, pos.y, pos.z);
}

/** Sets the position to move to over the next frames, or to jump to. */
void Actor::MovePos(const fnd::Vec3& pos) {
    f32 x = pos.x;
    f32 y = pos.y;
    f32 z = pos.z;
    m_IsWarp = false;
    m_MovePos.x = x;
    m_MovePos.y = y;
    m_MovePos.z = z;
    m_IsMoving = true;
    m_IsActive = true;
}

/** Asks for the actor to be put at `pos` at the next update, without moving there. */
void Actor::WarpPos(const fnd::Vec3& pos) {
    f32 x = pos.x;
    f32 y = pos.y;
    f32 z = pos.z;
    m_MovePos.x = x;
    m_MovePos.y = y;
    m_MovePos.z = z;
    m_IsWarp = true;
    m_IsMoving = true;
    m_IsActive = true;
}

/** The actor's position; that of the actor it follows, if there is one. */
void Actor::GetPos(f32& x, f32& y, f32& z) const {
    if (Actor* parent = m_Parent.Get<Actor>()) {
        parent->GetPos(x, y, z);
        return;
    }
    x = m_Pos.x;
    y = m_Pos.y;
    z = m_Pos.z;
}

/** The actor's position as a vector. */
fnd::Vec3 Actor::GetPos() const {
    f32 x;
    f32 y;
    f32 z;
    GetPos(x, y, z);
    return fnd::Vec3(x, y, z);
}

/** The position passed to the back end. */
void Actor::GetSurroundPos(f32& x, f32& y, f32& z) const {
    if (Actor* parent = m_Parent.Get<Actor>()) {
        parent->GetSurroundPos(x, y, z);
        return;
    }
    x = m_TargetPos.x;
    y = m_TargetPos.y;
    z = m_TargetPos.z;
}

/** The position passed to the back end as a vector. */
fnd::Vec3 Actor::GetSurroundPos() const {
    f32 x;
    f32 y;
    f32 z;
    GetSurroundPos(x, y, z);
    return fnd::Vec3(x, y, z);
}

/** Sets a free number on the actor's sound in the back end. */
void Actor::SetUserParam(s32 param) {
    m_Target->SetUserParam(param);
}

/** The volume of the actor, times that of its action set. */
f32 Actor::CalcVolume() const {
    f32 volume = Param::CalcVolume();
    if (m_Action.isValid()) {
        volume *= m_Action.Get<evt::ActionSet>()->GetVolume();
    }
    return volume;
}

/** The low-pass value of the actor: its two own values, that of its distance and that of its action set. */
f32 Actor::CalcLpf() const {
    f32 lpf = m_Lpf.GetValue() + m_LpfEx.GetValue() + m_DistanceLpf;
    if (m_Action.isValid()) {
        lpf += m_Action.Get<evt::ActionSet>()->GetLpf();
    }
    return lpf;
}

/** Sets all flags of the actor. They start out as the back end's default flags. */
void Actor::SetFlags(u32 flags) {
    m_Flags = flags;
}

/** All flags of the actor. */
u32 Actor::GetFlags() const {
    return m_Flags;
}

/** Sets the given flags of the actor and leaves the others. */
void Actor::OnFlags(u32 flags) {
    m_Flags |= flags;
}

/** Clears the given flags of the actor. */
void Actor::OffFlags(u32 flags) {
    m_Flags &= ~flags;
}

/** Whether any of the given flags is set. */
bool Actor::IsFlags(u32 flags) const {
    return (m_Flags & flags) != 0;
}

}  // namespace snd
