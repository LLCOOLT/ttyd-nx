#include "snd/listener.h"

#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/target/base.h"
#include "snd/fnd/math.h"
#include "snd/target/base_nx.h"

namespace snd {

// Where a disabled listener is.
static const f32 DISABLED_HEIGHT = -100000.0f;

// 0x710002c894
// FAKE: (docs/FAKES.md) m_Surround is copied from a temporary: its lifetime markers sit between the
// m_Target store and m_Surround's zeroing, so the two zero runs stay apart and the late stores keep
// &m_Surround as their base.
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
    m_Surround.fadeTime = 320.0f;
    m_Surround.depthScale = 1.0f;
    m_Surround.heightScale = 1.0f;
}

// 0x710002ca2c
Listener::~Listener() {
    target::g_Target->DestroySound3DListener(m_Target);
    m_Target = nullptr;
}

// 0x710002cda4
void Listener::Release() {
    m_Owner->ReleaseListener(this);
}

// 0x710002cdb0
void Listener::Update() {}

// 0x710002cdb4
void Listener::UpdateParam(f32 frames) {
    Listener* follow = m_Follow.Get<Listener>();
    if (follow == nullptr) {
        Param::UpdateAfterDelay(frames);
        if (m_Interpolate && !m_PosLocked) {
            m_Interpolate = false;
            f32 count = m_InterpolateFrames;
            m_Pos.x = m_PrevPos.x + (m_TargetPos.x - m_PrevPos.x) / count;
            m_Pos.y = m_PrevPos.y + (m_TargetPos.y - m_PrevPos.y) / count;
            m_Pos.z = m_PrevPos.z + (m_TargetPos.z - m_PrevPos.z) / count;
        }
        return;
    }
    static_cast<Param&>(*this) = static_cast<const Param&>(*follow);
    m_Front = follow->m_Front;
    m_TargetPos = follow->m_TargetPos;
    m_PrevPos = follow->m_PrevPos;
    m_Surround = follow->m_Surround;
}

// 0x710002d690
void Listener::Apply() {
    if (m_SurroundChanged) {
        m_SurroundChanged = false;
        m_Target->SetInteriorSize(m_Surround.interiorSize);
        m_Target->SetMaxVolumeDistance(m_Surround.maxVolumeDistance);
        m_Target->SetUnitDistance(m_Surround.unitDistance);
        target::Sound3DListener* target = m_Target;
        f32 time = m_Surround.fadeTime;
        target->SetSonicVelocity(time / (1000.0f / g_Proxy->GetFrameMilliSeconds()));
        m_Target->SetMaxBiquadFilterValue(m_Surround.maxBiquadFilterValue);
    }
    m_Target->UpdateMatrix(this);
}

// 0x710002d760
f32 Listener::GetMaxVolumeDistance() const {
    // FAKE: 0x710002d760 calls slot 7 (GetInteriorSize), not slot 8 (GetMaxVolumeDistance).
    return m_Target->GetInteriorSize();
}

// 0x710002d770
f32 Listener::GetUnitDistance() const {
    return m_Target->GetUnitDistance();
}

// 0x710002d780
f32 Listener::GetDepthScale() const {
    return m_Surround.depthScale;
}

// 0x710002d788
f32 Listener::GetHeightScale() const {
    return m_Surround.heightScale;
}

// 0x710002d790
void Listener::Enable() {
    m_Disabled = false;
}

// 0x710002d798
void Listener::Disable() {
    m_Disabled = true;
}

// 0x710002d7a4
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

// 0x710002d824
fnd::Vec3 Listener::GetPos() const {
    if (m_Disabled) {
        return fnd::Vec3(0.0f, DISABLED_HEIGHT, 0.0f);
    }
    return m_Pos;
}

// 0x710002d8d0
void Listener::SetPos(f32 x, f32 y, f32 z) {
    if (m_PosLocked) {
        return;
    }
    m_Pos.x = x;
    m_Pos.y = y;
    m_Pos.z = z;
    m_Interpolate = false;
}

// 0x710002d910
void Listener::SetPos(const fnd::Vec3& pos) {
    if (m_PosLocked) {
        return;
    }
    m_Pos = pos;
    m_Interpolate = false;
}

// 0x710002d95c
void Listener::SetFront(f32 x, f32 y, f32 z) {
    m_Front.x = x;
    m_Front.y = y;
    m_Front.z = z;
    // FAKE: 0x460 is m_StartTime in Param's current layout.
    m_StartTime = fnd::Angle(0.0f, 0.0f, x, z);
}

// 0x710002d99c
void Listener::SetSurround(const data::SurroundData* data) {
    m_Surround = *data;
    m_SurroundChanged = true;
}

// 0x710002d9c8
void Listener::SetSurround(const char* name) {
    m_Surround = *data::GetSurroundData(name);
    m_SurroundChanged = true;
}

}  // namespace snd
