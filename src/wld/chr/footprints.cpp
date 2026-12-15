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

inline const Footprints::Data* GetFootprintsData() {
    return reinterpret_cast<const Footprints::Data*>(s_FootprintsData);
}

}  // namespace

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
        math::Mtx43 rot(nn::util::neon::MatrixSetRotateXyz(math::Vec3(0.0f, nn::util::DegreeToRadian(shown->m_Angle), 0.0f)._v));
        const Data& data = GetFootprintsData()[m_Type];
        math::Mtx43 trans =
            math::Mtx43::MakeTranslation(math::Vec3(shown->m_IsLeft ? -data.m_FootOffset : data.m_FootOffset, 0.0f, 0.0f));
        math::Mtx43 scale = math::Mtx43::MakeScale(math::Vec3(data.m_Scale, data.m_Scale, data.m_Scale));
        math::Mtx43 mtx = scale * trans * rot * world;

        gfx::models::DefaultObj* model = shown->m_Model;
        model->m_Matrix->m_Mtx = mtx;
        *model->m_Matrix->m_OwnerDirty = true;

        bool wasDirty = model->m_Srt->m_IsDirty;
        model->m_Srt->m_IsDirty = false;
        model->setTranslate(math::Vec3(mtx.get_axis_w()));
        model->m_Srt->m_IsDirty |= wasDirty;
        model->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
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
