#include "snd/evt/trigger.h"

#include "nn/util/util_MathEst.h"
#include "snd/fnd/math.h"

namespace snd {
namespace evt {

/** A trigger set called `name` without data. */
TriggerSet::TriggerSet(TriggerManager* manager, const char* name)
    : Name(name), HandlePtr(), m_Manager(manager), m_Link(), m_Data(nullptr), m_Released(false), m_Id(0), m_TriggerCount(0) {}

/** Destroys the triggers of the set. */
TriggerSet::~TriggerSet() {
    for (s32 i = 0; i < m_TriggerCount; i++) {
        m_Manager->DestroyTrigger(m_Triggers[i]);
    }
}

/** Nothing to do for a set. */
void TriggerSet::Collect() {}

/** Has no work of its own; the manager updates the triggers. */
void TriggerSet::Update(f32 frames) {}

/** Hands the set back to its manager. */
void TriggerSet::Release() {
    m_Manager->ReleaseTriggerSet(this);
}

/** Makes the data's triggers and hands each a handle to the set. */
void TriggerSet::SetData(const data::TriggerSetData* data) {
    m_Data = data;
    for (s32 i = 0; i < data::TriggerSetData::TRIGGER_COUNT; i++) {
        if (m_Data->triggers[i].trigger != nullptr) {
            m_Triggers[m_TriggerCount++] = m_Manager->CreateTrigger(m_Data->triggers[i].trigger);
        }
    }
    for (s32 i = 0; i < m_TriggerCount; i++) {
        Trigger* trigger = m_Triggers[i].Get<Trigger>();
        if (trigger != nullptr) {
            Handle self;
            // FAKE: Invalidate(), not clear(), which writes the two halves of the empty handle in the other order.
            self.Invalidate();
            self.Set(this);
            trigger->SetTriggerSet(self);
        }
    }
}

/** Sets the number of every trigger of the set. */
void TriggerSet::SetId(s32 id) {
    for (s32 i = 0; i < m_TriggerCount; i++) {
        Trigger* trigger = m_Triggers[i].Get<Trigger>();
        if (trigger != nullptr) {
            trigger->SetId(id);
        }
    }
}

/** Sets the voice that goes with every trigger of the set. */
void TriggerSet::SetVoice(const Handle& voice) {
    if (m_Data == nullptr) {
        return;
    }
    for (s32 i = 0; i < m_TriggerCount; i++) {
        Trigger* trigger = m_Triggers[i].Get<Trigger>();
        if (trigger != nullptr) {
            trigger->SetVoice(voice);
        }
    }
}

/** Sets the slot that goes with every trigger of the set. */
void TriggerSet::SetSlot(const Handle& slot) {
    if (m_Data == nullptr) {
        return;
    }
    for (s32 i = 0; i < m_TriggerCount; i++) {
        Trigger* trigger = m_Triggers[i].Get<Trigger>();
        if (trigger != nullptr) {
            trigger->SetSlot(slot);
        }
    }
}

/** Gives every trigger of the set all actions of an action set. */
void TriggerSet::AttachActionSet(Handle& handle) {
    ActionSet* set = handle.Get<ActionSet>();
    if (set == nullptr) {
        return;
    }
    for (s32 i = 0; i < m_TriggerCount; i++) {
        Trigger* trigger = m_Triggers[i].Get<Trigger>();
        if (trigger == nullptr) {
            continue;
        }
        for (s32 j = 0; j < set->m_ActionCount; j++) {
            trigger->AttachAction(set->m_Actions[j]);
        }
    }
}

/** Moves every trigger of the set. */
void TriggerSet::SetPos(f32 x, f32 y, f32 z) {
    fnd::Vec3 pos(x, y, z);
    for (s32 i = 0; i < m_TriggerCount; i++) {
        Trigger* trigger = m_Triggers[i].Get<Trigger>();
        if (trigger != nullptr) {
            trigger->SetPos(pos);
        }
    }
}

/** Moves every trigger of the set. */
void TriggerSet::SetPos(const fnd::Vec3& pos) {
    for (s32 i = 0; i < m_TriggerCount; i++) {
        Trigger* trigger = m_Triggers[i].Get<Trigger>();
        if (trigger != nullptr) {
            trigger->SetPos(pos);
        }
    }
}

/** Sets the lowest and the highest place of every trigger. */
void TriggerSet::SetHeight(f32 min, f32 max) {
    for (s32 i = 0; i < m_TriggerCount; i++) {
        Trigger* trigger = m_Triggers[i].Get<Trigger>();
        if (trigger != nullptr) {
            trigger->SetHeight(min, max);
        }
    }
}

/** Sets the range of every trigger. */
void TriggerSet::SetRange(f32 range) {
    for (s32 i = 0; i < m_TriggerCount; i++) {
        Trigger* trigger = m_Triggers[i].Get<Trigger>();
        if (trigger != nullptr) {
            trigger->SetRange(range);
        }
    }
}

/** Sets the text every trigger compares with. */
void TriggerSet::SetString(const char* str) {
    for (s32 i = 0; i < m_TriggerCount; i++) {
        Trigger* trigger = m_Triggers[i].Get<Trigger>();
        if (trigger != nullptr) {
            trigger->SetString(str);
        }
    }
}

/** Runs the actions that the set's triggers keep for their end. */
void TriggerSet::FireOnRelease() {
    for (s32 i = 0; i < m_TriggerCount; i++) {
        Trigger* trigger = m_Triggers[i].Get<Trigger>();
        if (trigger != nullptr) {
            trigger->FireOnRelease();
        }
    }
}

}  // namespace evt

namespace fnd {

namespace {

/** The ratio of atan(t) in degrees to 45 t, for t = i / 90. */
const f32 ATAN_SCALE[91] = {
    1.0f,
    1.27318704f,
    1.27303004f,
    1.27276802f,
    1.27240205f,
    1.27193201f,
    1.27135801f,
    1.27068102f,
    1.26990199f,
    1.26902103f,
    1.26803803f,
    1.26695597f,
    1.26577401f,
    1.26449394f,
    1.263116f,
    1.26164305f,
    1.26007497f,
    1.25841296f,
    1.25665903f,
    1.25481498f,
    1.25288105f,
    1.25085902f,
    1.248752f,
    1.24655998f,
    1.24428499f,
    1.24192905f,
    1.23949397f,
    1.23698103f,
    1.234393f,
    1.23173106f,
    1.22899699f,
    1.226192f,
    1.22332001f,
    1.22038198f,
    1.21737897f,
    1.21431506f,
    1.21118903f,
    1.20800602f,
    1.20476604f,
    1.20147097f,
    1.19812405f,
    1.19472694f,
    1.19128096f,
    1.18778706f,
    1.18425f,
    1.18066895f,
    1.17704701f,
    1.17338598f,
    1.16968703f,
    1.16595197f,
    1.162184f,
    1.15838397f,
    1.15455306f,
    1.15069306f,
    1.146806f,
    1.14289296f,
    1.13895702f,
    1.13499796f,
    1.13101804f,
    1.12701905f,
    1.12300205f,
    1.11896896f,
    1.11492002f,
    1.11085796f,
    1.10678303f,
    1.10269701f,
    1.09860098f,
    1.09449601f,
    1.09038401f,
    1.08626604f,
    1.082142f,
    1.07801402f,
    1.07388306f,
    1.06974995f,
    1.06561601f,
    1.06148195f,
    1.05734801f,
    1.05321598f,
    1.04908705f,
    1.04496002f,
    1.040838f,
    1.03672099f,
    1.03261006f,
    1.02850401f,
    1.02440596f,
    1.020316f,
    1.01623404f,
    1.01215994f,
    1.00809705f,
    1.00404298f,
    1.0f,
};

/** The nearest whole number. */
inline s32 Round(f32 value) {
    if (value >= 0.0f) {
        return static_cast<s32>(value + 0.5f);
    }
    return -static_cast<s32>(0.5f - value);
}

/** The angle of (dx, dz) in degrees, 0 towards -z and growing towards +x, from the table. */
inline f32 AngleOf(f32 dx, f32 dz) {
    f32 ax = fabsf(dx);
    f32 az = fabsf(dz);
    if (ax > az) {
        f32 angle = az / ax * 45.0f;
        angle *= ATAN_SCALE[Round(angle + angle)];
        if (dx >= 0.0f) {
            if (dz >= 0.0f) {
                return 90.0f + angle;
            }
            return 90.0f - angle;
        }
        if (dz >= 0.0f) {
            return 270.0f - angle;
        }
        return 270.0f + angle;
    }
    if (dz == 0.0f) {
        return 0.0f;
    }
    f32 angle = ax / az * 45.0f;
    angle *= ATAN_SCALE[Round(angle + angle)];
    if (dz >= 0.0f) {
        if (dx >= 0.0f) {
            return 180.0f - angle;
        }
        return 180.0f + angle;
    }
    if (dx >= 0.0f) {
        return angle;
    }
    return 360.0f - angle;
}

/** An angle in degrees, in radians. */
inline f32 ToRadians(f32 degrees) {
    return degrees * 3.1415927f / 180.0f;
}

}  // namespace

/** The distance between two points on the ground. */
f32 Distance(f32 x0, f32 z0, f32 x1, f32 z1) {
    f32 dx = x1 - x0;
    f32 dz = z1 - z0;
    return sqrtf(dx * dx + dz * dz);
}

/** The distance between two points in space. */
f32 Distance(f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1) {
    f32 dx = x1 - x0;
    f32 dy = y1 - y0;
    f32 dz = z1 - z0;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

/** The distance between two points (also declared in snd/fnd/math.h with Angle and AddPolar). */
f32 Distance(const Vec3& a, const Vec3& b) {
    return Distance(a.x, a.y, a.z, b.x, b.y, b.z);
}

/** `angle` brought into [0, 360). */
f32 NormalizeAngle(f32 angle) {
    if (angle < 0.0f) {
        do {
            angle += 360.0f;
        } while (angle < 0.0f);
    } else if (angle != 0.0f) {
        while (angle >= 360.0f) {
            angle -= 360.0f;
        }
    }
    return angle;
}

/** The angle on the ground, in degrees, from the first point to the second. */
f32 Angle(f32 x0, f32 z0, f32 x1, f32 z1) {
    return AngleOf(x1 - x0, z1 - z0);
}

/** The angle on the ground, in degrees, from `a` to `b`. */
f32 Angle(const Vec3& a, const Vec3& b) {
    return Angle(a.x, a.z, b.x, b.z);
}

/** Moves (x, z) by `distance` in the direction `angle`, in degrees. */
void AddPolar(f32 distance, f32 angle, f32* x, f32* z) {
    f32 rad = ToRadians(angle);
    f32 sin = nn::util::SinEst(rad);
    f32 cos = nn::util::CosEst(rad);
    *x += sin * distance;
    f32 zv = *z;
    *z = zv - cos * distance;
}

/** Turns (x, z) by `angle` degrees. */
void Rotate(f32 angle, f32* x, f32* z) {
    f32 rad = ToRadians(angle);
    f32 sin = nn::util::SinEst(rad);
    f32 cos = nn::util::CosEst(rad);
    f32 nx = *x * cos - sin * *z;
    f32 nz = sin * *x + *z * cos;
    *x = nx;
    *z = nz;
}

}  // namespace fnd
}  // namespace snd
