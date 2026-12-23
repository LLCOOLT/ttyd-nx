// snd::Actor (unit snd/actor from 0x7100027834; the unit also holds snd::Effect and the
// constructor of snd::EffectSignal, in src/snd/effect.cpp and src/snd/effect_signal.cpp).

#include "snd/actor.h"

#include "snd/evt/evt.h"
#include "snd/evt/trigger.h"
#include "snd/fnd/math.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/target/base.h"

namespace snd {

// 0x7100027834
Actor::Actor(Manager* owner, const char* name, s32 type, s32 option)
    : Obj(owner, name), m_Node(), m_Target(nullptr), m_Type(0), m_IsMoving(false), m_MovePos(),
      m_TargetPos(), m_IsActive(false), pad_901(), m_IsTargetPosChanged(false), m_IsPosReset(false),
      m_IsWarp(false), m_ScaleXZ(1.0f), m_ScaleY(1.0f), m_Flags(0) {
    // ActorTarget is target::Sound3DActor seen from the actor (actor.h).
    m_Target = reinterpret_cast<target::ActorTarget*>(g_Target->CreateSound3DActor(type, option));
    SetFlags(g_Proxy->GetOutputChannelCount());
}

// 0x7100027970 (the deleting destructor is 0x7100027a70)
Actor::~Actor() {
    g_Target->DestroySound3DActor(reinterpret_cast<target::Sound3DActor*>(m_Target));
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

// 0x7100027ae4
void Actor::Release() { m_Owner->DestroyReleasedActor(this); }

// 0x7100027af0
void Actor::Update() {}

// 0x7100027af4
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

// 0x71000284e8
void Actor::ApplyScale(f32& x, f32& y, f32& z) {
    Listener* listener = m_Owner->GetListener(m_Target->m_Index);
    if (listener == nullptr) {
        return;
    }
    f32 scaleXZ = m_ScaleXZ * listener->GetScaleXZ();
    if (scaleXZ != 1.0f) {
        fnd::Vec3 center = listener->GetListenerPos();
        f32 angle = static_cast<Param*>(listener)->GetStartTime();
        f32 dx = x - center.x;
        f32 dz = z - center.z;
        // FIXME: Param slot 34 of the listener gives the angle; GetStartTime is the slot's name in
        // Param, which the listener must override.
        fnd::Rotate(angle, &dx, &dz);
        dz = scaleXZ * dz;
        fnd::Rotate(fnd::NormalizeAngle(-angle), &dx, &dz);
        x = dx + center.x;
        z = dz + center.z;
    }
    f32 scaleY = m_ScaleY * listener->GetScaleY();
    if (scaleY != 1.0f) {
        fnd::Vec3 center = listener->GetListenerPos();
        y = scaleY * (y - center.y) + center.y;
    }
}

// 0x7100028640
void Actor::UpdateTarget() {
    if (!m_IsActive || !m_IsTargetPosChanged) {
        return;
    }
    m_IsTargetPosChanged = false;
    if (m_IsPosReset) {
        m_IsPosReset = false;
        m_Target->ResetPos();
    }
    fnd::Vec3 pos = m_TargetPos;
    m_Target->SetPos(pos);
}

// 0x71000286c4
void Actor::Detach() { m_Owner->ReleaseActor(this); }

// 0x71000286d0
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

// 0x7100028818
void Actor::SetPos(const fnd::Vec3& pos) { SetPos(pos.x, pos.y, pos.z); }

// 0x7100028840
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

// 0x7100028864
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

// 0x7100028888
void Actor::GetPos(f32& x, f32& y, f32& z) const {
    if (Actor* parent = m_Parent.Get<Actor>()) {
        parent->GetPos(x, y, z);
        return;
    }
    x = m_Pos.x;
    y = m_Pos.y;
    z = m_Pos.z;
}

// 0x710002899c
fnd::Vec3 Actor::GetPos() const {
    f32 x;
    f32 y;
    f32 z;
    GetPos(x, y, z);
    return fnd::Vec3(x, y, z);
}

// 0x7100028a54
void Actor::GetVelocity(f32& x, f32& y, f32& z) const {
    if (Actor* parent = m_Parent.Get<Actor>()) {
        parent->GetVelocity(x, y, z);
        return;
    }
    x = m_TargetPos.x;
    y = m_TargetPos.y;
    z = m_TargetPos.z;
}

// 0x7100028b68
fnd::Vec3 Actor::GetVelocity() const {
    f32 x;
    f32 y;
    f32 z;
    GetVelocity(x, y, z);
    return fnd::Vec3(x, y, z);
}

// Sets a free number on the actor's sound in the back end.
// 0x7100028c20
void Actor::SetUserParam(s32 param) { m_Target->SetUserParam(param); }

// 0x7100028c30
f32 Actor::CalcVolume() const {
    f32 volume = Param::CalcVolume();
    if (m_Action.isValid()) {
        volume *= m_Action.Get<evt::ActionSet>()->GetVolume();
    }
    return volume;
}

// 0x7100028cec
f32 Actor::CalcLpf() const {
    f32 lpf = m_Lpf.GetValue() + m_LpfEx.GetValue() + m_DistanceLpf;
    if (m_Action.isValid()) {
        lpf += m_Action.Get<evt::ActionSet>()->GetLpf();
    }
    return lpf;
}

// 0x7100028db4: GetRuntimeTypeInfo, from SND_RUNTIME_TYPEINFO_ROOT in the class.

// Sets all flags of the actor. They start out as the number of output channels.
// 0x7100028e14
void Actor::SetFlags(u32 flags) { m_Flags = flags; }

// 0x7100028e1c
u32 Actor::GetFlags() const { return m_Flags; }

// Sets the given flags of the actor and leaves the others.
// 0x7100028e24
void Actor::OnFlags(u32 flags) { m_Flags |= flags; }

// Clears the given flags of the actor.
// 0x7100028e34
void Actor::OffFlags(u32 flags) { m_Flags &= ~flags; }

// Whether any of the given flags is set.
// 0x7100028e44
bool Actor::IsFlags(u32 flags) const { return (m_Flags & flags) != 0; }

}  // namespace snd
