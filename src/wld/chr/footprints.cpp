// wld::chr::Footprints: the prints a character's feet leave on the maps that have them.

#include <math.h>
#include <string.h>

#include "fs/file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "math/interp.h"
#include "nn/os/os_Tick.h"
#include "nn/util/util_MathEst.h"
#include "sys/time/manager.h"
#include "wld/chr/chr.h"
#include "wld/chr/parts.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace chr {

// The kinds of footprints (0x7100eef6b0); defined with the data of a unit not decompiled yet.
// FAKE: declared as a scalar array (with cast below) rather than Footprints::Data[], because Clang
// withholds `constant` from extern declarations of C++ record types (isTypeConstant ExcludeCtor=false),
// which adds a GOT barrier edge against s_FootprintsData loads in PostGenericScheduler.
extern __attribute__((visibility("hidden"))) const u64 s_FootprintsData[];

namespace {

// The scene the world draws its models in now (the battle's in a battle).
inline gfx::SceneObj* GetWorldScene() {
    return g_Wld->m_GfxObj->getSceneObj();
}

// The SDK's MatrixSetRotateXyz as Mtx43::SetRotate builds it (cos(y) times (1, 0) a real fmul).
inline float32x4x4_t RotateXyz(float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-FloatPi), x), x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t s = vdupq_n_f32(-SinCoefficients[0]);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[1]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[2]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[3]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[4]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(1.0f), s, x2);
    s = vmulq_f32(x, s);
    float32x4_t c = vdupq_n_f32(-CosCoefficients[0]);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[1]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[2]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[3]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[4]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(1.0f), c, x2);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    float32x4x4_t m;
    float32x2_t cy = vdup_n_f32(vgetq_lane_f32(c, 1));
    float32x2_t cy_cy = vset_lane_f32(vgetq_lane_f32(c, 1), cy, 1);
    float32x2_t c_hi = vget_high_f32(c);
    float32x2_t czsz = vget_low_f32(vzip2q_f32(c, s));
    float32x2_t s_hi = vget_high_f32(s);
    float32x2_t row0_lo = vmul_f32(czsz, cy_cy);
    float32x2_t sy = vdup_n_f32(vgetq_lane_f32(s, 1));
    float32x2_t sy_0 = vset_lane_f32(0.0f, sy, 1);
    float32x2_t row0_hi = vmul_f32(sy_0, float32x2_t{-1.0f, 0.0f});
    m.val[0] = vcombine_f32(row0_lo, row0_hi);
    float32x2_t sy_sy = vset_lane_f32(vgetq_lane_f32(s, 1), sy, 1);
    float32x2_t q_lo = vmul_f32(sy_sy, czsz);
    float32x2_t cy_0 = vset_lane_f32(0.0f, cy, 1);
    float32x2_t q_hi = vmul_f32(cy_0, float32x2_t{1.0f, 0.0f});
    float32x4_t q = vcombine_f32(q_lo, q_hi);
    float32x2_t szcz2 = vzip1_f32(s_hi, c_hi);
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x4_t q_sx = vmulq_laneq_f32(q, s, 0);
    float32x4_t szcz_cx = vmulq_laneq_f32(szcz, c, 0);
    float32x4_t szcz_cx_n = vmulq_f32(szcz_cx, float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f});
    m.val[1] = vaddq_f32(szcz_cx_n, q_sx);
    float32x4_t szcz_sx = vmulq_laneq_f32(szcz, s, 0);
    float32x4_t szcz_sx_n = vmulq_f32(szcz_sx, float32x4_t{1.0f, -1.0f, 0.0f, 0.0f});
    float32x4_t q_cx = vmulq_laneq_f32(q, c, 0);
    m.val[2] = vaddq_f32(szcz_sx_n, q_cx);
    m.val[3] = vdupq_n_f32(0.0f);
    return m;
}

inline const Footprints::Data* GetFootprintsData() {
    return reinterpret_cast<const Footprints::Data*>(s_FootprintsData);
}

// FAKE: Footprints with its constructor and its owner, which wld/chr/chr.h (694 units) does not have (docs/FAKES.md).
struct FootprintsImpl {
    explicit FootprintsImpl(Chr* chr)
        : m_Chr(chr), m_Files(), m_Prints(), m_Free(), m_Shown(), m_NextIsLeft(false), m_LastStepTicks(0), m_Initialized(false) {
        for (Print& print : m_Prints) {
            print.m_Model = nullptr;
        }
        for (fs::ResFile*& file : m_Files) {
            file = nullptr;
        }
    }

    using Print = Footprints::Print;

    u32 m_Type;                               // 0x000
    Chr* m_Chr;                               // 0x008: whose prints they are
    fs::ResFile* m_Files[2];                  // 0x010
    alignas(0x10) Print m_Prints[Footprints::PRINT_COUNT];  // 0x020
    std::list<Print*> m_Free;                 // 0x420
    std::list<Print*> m_Shown;                // 0x438
    bool m_NextIsLeft;                        // 0x450
    s64 m_LastStepTicks;                      // 0x458
    bool m_Initialized;                       // 0x460
};
static_assert(sizeof(FootprintsImpl) == sizeof(Footprints), "FootprintsImpl layout");
static_assert(offsetof(FootprintsImpl, m_Initialized) == offsetof(Footprints, m_Initialized), "FootprintsImpl layout");

}  // namespace

// The footprints of `chr` (Chr's constructor, which takes it from this unit at the link; provisional name).
Footprints* CreateFootprints(Chr* chr) {
    return reinterpret_cast<Footprints*>(new FootprintsImpl(chr));
}

// 0x71009456c8
Footprints::~Footprints() {
    for (s32 i = 0; i < PRINT_COUNT; i++) {
        if (m_Prints[i].m_Model != nullptr) {
            m_Prints[i].m_Model->destroy();
        }
    }
    for (s32 i = 0; i < 2; i++) {
        if (m_Files[i] != nullptr) {
            m_Files[i]->m_Manager->release(m_Files[i]);
        }
    }
    // m_Shown and m_Free are freed by their destructors.
}

// 0x7100945924
void Footprints::init(u32 type) {
    const fld::gmap::MapData* map = fld::g_Manager->m_MapData;
    if (strcmp(map->m_CourseId, "bom") != 0 && strcmp(map->m_MapId, "tik_22") != 0) {
        return;
    }
    m_Type = type;
    m_Files[0] = fs::g_Manager->openNow<fs::ResFile>(GetFootprintsData()[type].m_FileR, &fs::g_Memory);
    m_Files[1] = fs::g_Manager->openNow<fs::ResFile>(GetFootprintsData()[m_Type].m_FileL, &fs::g_Memory);

    // The prints take the two files in turn.
    s32 side = 0;
    for (Print* print = m_Prints; print != m_Prints + PRINT_COUNT; print++) {
        gfx::models::DefaultObj::CreateArg arg;
        arg.m_MemoryPoolSet = nullptr;
        arg.m_Flags = 0;
        arg.m_Name = nullptr;
        arg.m_Option = nullptr;
        arg.m_File = m_Files[side];
        arg.m_MemoryPoolSet = GetWorldScene()->m_MemoryPoolSet;
        *print = Print();

        gfx::SceneObj* scene = GetWorldScene();
        gfx::models::DefaultObj* model = new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
        scene->addModel(model);
        print->m_Model = model;
        model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        m_Free.push_back(print);
        side ^= 1;
    }
    m_Initialized = true;
}

// 0x7100945b14
void Footprints::updateHit(const math::Vec3& pos, f32 dir, f32 speed) {
    if (!m_Initialized) {
        return;
    }
    if (!m_Shown.empty()) {
        const Data& data = GetFootprintsData()[m_Type];
        // No print until the character is a step from the last one; standing still, none.
        math::Vec3 last = m_Shown.back()->m_Pos;
        f32 distance = (last - pos).Length();
        f32 range = data.m_StepMax - data.m_StepMin;
        f32 step = data.m_StepMin + (speed / 0.45f) * range;
        if (distance < step) {
            if (!(speed > 0.0f)) {
                return;
            }
            nn::os::Tick since;
            since.m_Value = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_TotalTicks - m_LastStepTicks;
            s64 msec = nn::os::ConvertToTimeSpan(since).GetMilliSeconds();
            if (static_cast<s32>(msec) < GetFootprintsData()[m_Type].m_StepMinMsec) {
                return;
            }
        }
    }

    // A free print, else the oldest shown one (placed before it leaves the shown list).
    auto place = [&](Print* p) {
        p->m_IsLeft = m_NextIsLeft;
        // main copies the 16 bytes of the vector (the base copy), not the lanes (math::Vec3::operator=)
        static_cast<nn::util::Vector3f&>(p->m_Pos) = pos;
        p->m_Angle = 360.0f - dir;
        p->m_Time = 0.0f;
        p->m_Alpha = 1.0f;
    };
    Print* print;
    if (m_Free.empty()) {
        print = m_Shown.front();
        place(print);
        m_Shown.pop_front();
        m_Shown.push_back(print);
    } else {
        print = m_Free.front();
        m_Free.pop_front();
        place(print);
        m_Shown.push_back(print);
    }

    if (Print* shown = m_Shown.back()) {
        math::Mtx43 world = math::Mtx43::MakeTranslation(shown->m_Pos + math::Vec3(0.0f, 1.0f, 0.0f));
        math::Mtx43 rot(RotateXyz(math::Vec3(0.0f, nn::util::DegreeToRadian(shown->m_Angle), 0.0f)._v));
        math::Mtx43 trans = math::Mtx43::MakeTranslation(math::Vec3(
            shown->m_IsLeft ? -GetFootprintsData()[m_Type].m_FootOffset : GetFootprintsData()[m_Type].m_FootOffset, 0.0f, 0.0f));
        math::Mtx43 scale = math::Mtx43::MakeScale(math::Vec3(
            GetFootprintsData()[m_Type].m_Scale, GetFootprintsData()[m_Type].m_Scale, GetFootprintsData()[m_Type].m_Scale));
        math::Mtx43 mtx = scale * trans * rot * world;

        gfx::models::DefaultObj* model = shown->m_Model;
        auto* matrix = model->m_Matrix;
        matrix->m_Mtx = mtx;
        *matrix->m_OwnerDirty = true;

        bool wasDirty = model->m_Srt->m_IsDirty;
        model->m_Srt->m_IsDirty = false;
        // DefaultObj::setTranslate, with the transform read once for its test and the restore
        model->m_Translate->set(math::Vec3(mtx.get_axis_w()));
        bool changed = model->m_LocatorChanged;
        gfx::Srt* srt = &*model->m_Srt;
        if (!changed && srt->m_IsDirty) {
            model->m_LocatorChanged = true;
        }
        srt->m_IsDirty |= wasDirty;
        shown->m_Model->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }

    m_NextIsLeft = !m_NextIsLeft;
    m_LastStepTicks = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_TotalTicks;
}

// 0x710094615c
void Footprints::update() {
    if (!m_Initialized) {
        return;
    }
    for (std::list<Print*>::iterator it = m_Shown.begin(); it != m_Shown.end();) {
        Print* print = *it;
        print->m_Time += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate * 16.666666f;
        print->m_Alpha = intplGetValue(0, 1.0f, 0.0f, print->m_Time, GetFootprintsData()[m_Type].m_FadeMsec);
        if (print->m_Alpha <= 0.0f) {
            it = m_Shown.erase(it);
            m_Free.push_back(print);
        } else {
            ++it;
        }
    }
    for (Print* print : m_Free) {
        print->m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    for (Print* print : m_Shown) {
        print->m_Model->setOpacity(print->m_IsLeft ? "Mt_Footprints_L" : "Mt_Footprints_R", print->m_Alpha);
    }
}

}  // namespace chr
}  // namespace wld
