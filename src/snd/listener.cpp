#include "snd/listener.h"

#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/target/base.h"
#include "snd/fnd/math.h"
#include "snd/target/base_nx.h"

namespace snd {

// Where a disabled listener is.
static const f32 DISABLED_HEIGHT = -100000.0f;

/** A listener called `name` that has not been placed yet. */
// FAKE: m_Surround is copied from a temporary, which only keeps its clears apart from those before it.
Listener::Listener(Manager* owner, const char* name, s32 index, s32 type)
    : Obj(owner, name), m_Node(), m_Target(nullptr),
      m_Surround(static_cast<const data::SurroundData&>(data::SurroundData())), m_Front(0.0f, 0.0f, -1.0f), m_TargetPos(),
      m_PrevPos(), m_Interpolate(false), m_PosLocked(false), m_InterpolateFrames(8.0f), m_SurroundChanged(false),
      m_Disabled(false) {
    m_Target = target::g_Target->CreateSound3DListener(index, type);
    m_Target->SetMaxBiquadFilterValue(0.8f);
    m_Target->SetInteriorSize(50.0f);
    m_Target->SetMaxVolumeDistance(10.0f);
    m_Target->SetUnitDistance(5.0f);
    m_Surround.maxBiquadFilterValue = 0.8f;
    m_Surround.interiorSize = 50.0f;
    m_Surround.maxVolumeDistance = 10.0f;
    m_Surround.unitDistance = 5.0f;
    m_Surround.sonicVelocity = 320.0f;
    m_Surround.depthScale = 1.0f;
    m_Surround.heightScale = 1.0f;
}

/** Gives the back end's listener back. */
Listener::~Listener() {
    target::g_Target->DestroySound3DListener(m_Target);
    m_Target = nullptr;
}

/** Gives the listener back to the manager. */
void Listener::Release() {
    m_Owner->ReleaseListener(this);
}

/** Has no work here; the manager calls UpdateParam. */
void Listener::Update() {}

/** Moves the parameters on by `frames`, or takes those of the listener it follows. */
void Listener::UpdateParam(f32 frames) {
    Listener* follow = m_Follow.Get<Listener>();
    if (follow == nullptr) {
        Param::UpdateAfterDelay(frames);
        if (m_Interpolate && !m_PosLocked) {
            m_Interpolate = false;
            m_Pos.x = m_PrevPos.x + (m_TargetPos.x - m_PrevPos.x) / m_InterpolateFrames;
            m_Pos.y = m_PrevPos.y + (m_TargetPos.y - m_PrevPos.y) / m_InterpolateFrames;
            m_Pos.z = m_PrevPos.z + (m_TargetPos.z - m_PrevPos.z) / m_InterpolateFrames;
        }
        return;
    }
    static_cast<Param&>(*this) = static_cast<const Param&>(*follow);
    m_Front = follow->m_Front;
    m_TargetPos = follow->m_TargetPos;
    m_PrevPos = follow->m_PrevPos;
    m_Surround = follow->m_Surround;
}

/** Sends the surround data to the back end if it changed, and the position. */
void Listener::Apply() {
    if (m_SurroundChanged) {
        m_SurroundChanged = false;
        m_Target->SetInteriorSize(m_Surround.interiorSize);
        m_Target->SetMaxVolumeDistance(m_Surround.maxVolumeDistance);
        m_Target->SetUnitDistance(m_Surround.unitDistance);
        target::Sound3DListener* target = m_Target;
        f32 velocity = m_Surround.sonicVelocity;
        target->SetSonicVelocity(velocity / (1000.0f / g_Proxy->GetFrameMilliSeconds()));
        m_Target->SetMaxBiquadFilterValue(m_Surround.maxBiquadFilterValue);
    }
    m_Target->UpdateMatrix(this);
}

/** The distance within which sounds do not fade, as the back end has it. */
f32 Listener::GetInteriorSize() const {
    return m_Target->GetInteriorSize();
}

/** The distance over which sounds fall by one step, as the back end has it. */
f32 Listener::GetUnitDistance() const {
    return m_Target->GetUnitDistance();
}

/** How much distances in depth count. */
f32 Listener::GetDepthScale() const {
    return m_Surround.depthScale;
}

/** How much distances in height count. */
f32 Listener::GetHeightScale() const {
    return m_Surround.heightScale;
}

/** Lets the listener hear again. */
void Listener::Enable() {
    m_Disabled = false;
}

/** Switches the listener off. */
void Listener::Disable() {
    m_Disabled = true;
}

/** The position; a disabled listener is far below everything. */
void Listener::GetPos(f32& x, f32& y, f32& z) const {
    if (m_Disabled) {
        x = 0.0f;
        y = DISABLED_HEIGHT;
        z = 0.0f;
        return;
    }
    x = m_Pos.x;
    y = m_Pos.y;
    z = m_Pos.z;
}

/** The position; a disabled listener is far below everything. */
fnd::Vec3 Listener::GetPos() const {
    if (m_Disabled) {
        return fnd::Vec3(0.0f, DISABLED_HEIGHT, 0.0f);
    }
    return m_Pos;
}

/** Puts the listener at a place, unless its position is locked. */
void Listener::SetPos(f32 x, f32 y, f32 z) {
    if (m_PosLocked) {
        return;
    }
    m_Pos.x = x;
    m_Pos.y = y;
    m_Pos.z = z;
    m_Interpolate = false;
}

/** Puts the listener at a place, unless its position is locked. */
void Listener::SetPos(const fnd::Vec3& pos) {
    if (m_PosLocked) {
        return;
    }
    m_Pos = pos;
    m_Interpolate = false;
}

/** The direction it faces. */
void Listener::SetFront(f32 x, f32 y, f32 z) {
    m_Front.x = x;
    m_Front.y = y;
    m_Front.z = z;
    m_Angle = fnd::Angle(0.0f, 0.0f, x, z);
}

/** Sets how sounds fade with the distance. */
void Listener::SetSurround(const data::SurroundData* data) {
    m_Surround = *data;
    m_SurroundChanged = true;
}

/** Sets how sounds fade with the distance, by the name of the settings in the sound data. */
void Listener::SetSurround(const char* name) {
    m_Surround = *data::GetSurroundData(name);
    m_SurroundChanged = true;
}

}  // namespace snd
