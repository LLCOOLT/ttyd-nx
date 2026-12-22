// The large crowd (the GameCube release's ext driver, extdrv.c): many poses of a few characters,
// each character one gfx::models::ExtObj drawn as instances. The natives reach it through
// wld::fld::nannpc (SetupWithCount, ReleaseWithCount); its frame is wld::base::extMain, the name
// the RTTI of its job lambda gives.

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <string>

#include "fs/gfx_file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "gfx/anim/anim_set.h"
#include "gfx/cam/viewproj.h"
#include "gfx/camera.h"
#include "gfx/models/ext_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/task.h"
#include "math/matrix.h"
#include "mem/manager.h"
#include "pouch/pouch.h"
#include "sys/system.h"
#include "wld/btl/unit/model.h"
#include "wld/cam/manager.h"
#include "wld/fld/data.h"
#include "wld/fld/manager.h"
#include "wld/fld/nannpc.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/system.h"

namespace wld {
namespace fld {
namespace nannpc {

// Whether entries `a` and `b` show the same thing: they share one instance set.
static inline bool IsSameEntry(const Entry& a, const Entry& b) {
    return strcmp(a.chr, b.chr) == 0 && strcmp(a.anime, b.anime) == 0 && a.frame == b.frame;
}

// The model of the large crowd's entry `index`.
static inline gfx::models::ExtObj* GetEntryModel(MassWork& work, s32 index) {
    auto it = work.models.find(std::string(work.entries[index].chr));
    return it->second;
}

// The first animation of the instance set entry `index` is drawn with.
static inline gfx::ModelAnim* GetEntryAnime(MassWork& work, s32 index) {
    gfx::models::ExtObj* model = GetEntryModel(work, index);
    return model->m_InstanceSets[work.entrySets[index]].m_AnimSet->m_Anims[0].get();
}

// 0x710045d620
void SetupWithCount(s32 count, const Entry* entries, void (*init)(), void (*main)(), void (*main2)()) {
    MassWork& work = GetMassWork();

    // How many instance sets each character needs: one per entry, less the repeats of an
    // entry already listed.
    std::map<std::string, s32> setCounts;
    for (s32 i = 0; entries[i].chr != nullptr; i++) {
        auto it = setCounts.find(std::string(entries[i].chr));
        if (it == setCounts.end()) {
            setCounts[std::string(entries[i].chr)] = 1;
            continue;
        }
        bool repeat = false;
        for (s32 j = 0; j < i; j++) {
            // Written out: through IsSameEntry the test becomes a bool merged into `repeat`.
            if (strcmp(entries[i].chr, entries[j].chr) == 0 && strcmp(entries[i].anime, entries[j].anime) == 0 &&
                entries[i].frame == entries[j].frame) {
                repeat = true;
            }
        }
        if (!repeat) {
            it->second++;
        }
    }

    // One model per character.
    for (const Entry* entry = entries; entry->chr != nullptr; entry++) {
        if (work.models.find(std::string(entry->chr)) != work.models.end()) {
            continue;
        }
        const char* chr = entry->chr;
        char path[0x100];
        const fld::data::ModelData* modelData = fld::data::FindModelNpc(chr);
        if (fld::g_Manager->isBattle()) {
            modelData = btl::unit::FindModelBattle(chr);
        }
        bool lot = true;
        if (modelData != nullptr) {
            snprintf(path, sizeof(path), "contents:/%s/%s_Lot.bfres", modelData->m_Files->m_Directory,
                     modelData->m_Files->m_Name);
            if (!fs::g_Manager->exists(path)) {
                snprintf(path, sizeof(path), "contents:/%s/%s.bfres", modelData->m_Files->m_Directory,
                         modelData->m_Files->m_Name);
            }
        } else {
            snprintf(path, sizeof(path), "contents:/character/pera/%s_Lot.bfres", chr);
            if (!fs::g_Manager->exists(path)) {
                snprintf(path, sizeof(path), "contents:/character/pera/%s.bfres", chr);
                if (!fs::g_Manager->exists(path)) {
                    lot = false;
                    snprintf(path, sizeof(path), "contents:/character/tofu/%s.bfres", chr);
                    if (!fs::g_Manager->exists(path)) {
                        snprintf(path, sizeof(path), "contents:/character/tofu/%s_lite.bfres", chr);
                        if (!fs::g_Manager->exists(path)) {
                            snprintf(path, sizeof(path), "contents:/character/test/%s.bfres", chr);
                            if (!fs::g_Manager->exists(path)) {
                                snprintf(path, sizeof(path), "contents:/character/tofu/%s.bfres", "aud_kinopio");
                            }
                        }
                    }
                }
            }
        }
        fs::ResFile* file = fs::g_Manager->openNow<fs::ResFile>(path, &fs::g_Memory);

        gfx::models::ExtObj::InitArg arg;
        arg.m_Name = chr;
        arg.m_File = file;
        arg.m_InstanceMax = count;
        arg.m_SetCount = setCounts[std::string(chr)];
        arg.m_IsLot = lot;
        gfx::SceneObj* scene = fld::g_Manager->isBattle() ? g_Wld->m_GfxObj->m_Scenes[1].m_SceneObj
                                                         : g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj;
        gfx::models::ExtObj* model = new gfx::models::ExtObj(scene->m_Manager, scene, arg);
        scene->addModel(model);
        work.models[std::string(chr)] = model;
        work.files.emplace_back(file);
    }

    // The instance set of each entry: each new entry plays its motion at its frame in the next
    // set of its character's model.
    // The entries are counted again (main's own loop).
    s32 entryNum = 0;
    for (const Entry* entry = entries; entry->chr != nullptr; entry++) {
        entryNum++;
    }
    s32* entrySets = static_cast<s32*>(mem::g_Manager->Alloc(entryNum * sizeof(s32), 0x10, 0));
    memset(entrySets, 0, entryNum * sizeof(s32));
    work.entrySets.reset(entrySets);
    for (auto it = work.models.begin(); it != work.models.end(); ++it) {
        s32 set = 0;
        for (s32 i = 0; entries[i].chr != nullptr; i++) {
            if (it->first.compare(entries[i].chr) != 0) {
                continue;
            }
            bool repeat = false;
            for (s32 j = 0; j < i; j++) {
                if (IsSameEntry(entries[i], entries[j])) {
                    // As in main: the earlier entry's index, not its set.
                    work.entrySets[i] = j;
                    repeat = true;
                    break;
                }
            }
            if (repeat) {
                continue;
            }
            it->second->m_InstanceSets[set].m_AnimSet->play(entries[i].anime, 0, 0);
            gfx::ModelAnim* anime = it->second->m_InstanceSets[set].m_AnimSet->m_Anims[0].get();
            if (anime != nullptr && anime->m_FrameCtrl != nullptr) {
                anime->setFrame(entries[i].frame);
            }
            work.entrySets[i] = set;
            if (strcmp(entries[i].chr, "c_s_hand") == 0) {
                it->second->m_InstanceSets[set].m_AnimSet->play("N_ScrollA1", 1, 0);
            }
            set++;
        }
    }

    // The poses.
    work.num = count;
    work.table.reset(new MassNpc[count]);

    // `main2` is not used.
    work.main = main;
    work.entries = entries;
    work.disp = true;
    if (init != nullptr) {
        init();
    }
}

// 0x710045e6c0
void ReleaseWithCount() {
    MassWork& work = GetMassWork();
    for (auto it = work.models.begin(); it != work.models.end(); ++it) {
        it->second->destroy();
    }
    work.models.clear();
    for (fs::ResFile* file : work.files) {
        file->m_Manager->release(file);
    }
    work.files.clear();
    work.num = 0;
    work.table.reset();
    work.main = nullptr;
    work.entries = nullptr;
    work.entrySets.reset();
}

// 0x710045ee30
f32 GetEntryAnimeFrame(s32 index) {
    gfx::ModelAnim* anime = GetEntryAnime(GetMassWork(), index);
    if (anime == nullptr || anime->m_FrameCtrl == nullptr) {
        return 0.0f;
    }
    return anime->m_FrameCtrl->m_Frame;
}

// 0x710045efc0
void ResetEntryAnime(s32 index) {
    gfx::ModelAnim* anime = GetEntryAnime(GetMassWork(), index);
    if (anime != nullptr && anime->m_FrameCtrl != nullptr) {
        anime->setFrame(0.0f);
    }
}

// Inline in the original: the bool is converted where it is stored, after the set is found.
static inline void SetPlayAnime(gfx::models::ExtObj::InstanceSet* set, bool play) {
    set->m_PlayAnime = play;
}

// 0x710045f170
void SetEntryAnimePlay(s32 index, bool play) {
    MassWork& work = GetMassWork();
    SetPlayAnime(&GetEntryModel(work, index)->m_InstanceSets[work.entrySets[index]], play);
}

}  // namespace nannpc
}  // namespace fld

namespace base {

using fld::nannpc::MassNpc;
using fld::nannpc::MassWork;

// The SDK's MatrixSetRotateXyz (angles in radians about x, then y, then z) as main has it inlined: the whole
// sine before the cosine, and the (cy, 0) pair multiplied by (1, 0) as well.
static inline float32x4x4_t RotateXyz(float32x4_t radian) {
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
    float32x2_t cy_0 = vset_lane_f32(0.0f, cy, 1);
    float32x2_t sy_sy = vset_lane_f32(vgetq_lane_f32(s, 1), sy, 1);
    float32x2_t row0_hi = vmul_f32(sy_0, float32x2_t{-1.0f, 0.0f});
    float32x2_t q_lo = vmul_f32(sy_sy, czsz);
    float32x2_t q_hi = vmul_f32(cy_0, float32x2_t{1.0f, 0.0f});
    m.val[0] = vcombine_f32(row0_lo, row0_hi);
    float32x2_t szcz2 = vzip1_f32(s_hi, c_hi);
    float32x4_t q = vcombine_f32(q_lo, q_hi);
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

// Mtx43::MakeRotation with no translation.
static inline math::Mtx43 MakeTurn(const math::Vec3& v) {
    math::Mtx43 m;
    m._m = RotateXyz(v._v);
    return m;
}

static inline f32 Wrap360(f32 deg) {
    while (deg < 0.0f) {
        deg += 360.0f;
    }
    while (deg >= 360.0f) {
        deg -= 360.0f;
    }
    return deg;
}

// Within a turn either way.
static inline f32 WrapTurn(f32 deg) {
    while (deg < -360.0f) {
        deg += 360.0f;
    }
    while (deg >= 360.0f) {
        deg -= 360.0f;
    }
    return deg;
}

// `value` wrapped into [min, max).
static inline f32 WrapRange(f32 value, f32 min, f32 max) {
    f32 range = max - min;
    return min + std::fmod(std::fmod(value - min, range) + range, range);
}

static inline f32 WrapCameraRy(f32 deg) {
    while (deg >= 360.0f) {
        deg -= 360.0f;
    }
    if (deg < 0.0f) {
        deg += 360.0f;
    }
    return deg;
}

static inline f32 GetCameraRy() {
    gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d();
    const gfx::cam::View* view = camera->m_View;
    f32 dx = view->m_At.GetX() - view->m_Eye.GetX();
    f32 dz = view->m_At.GetZ() - view->m_Eye.GetZ();
    return WrapCameraRy(Atan2(-dx, -dz) * 57.29579f);
}

// The battle rotation about x, in radians: turned the other way when the pose is seen from the same side by both
// tests. A function of its own: main has the two factors of each case's product in that case's order (the angle
// first where it is negated), which clang keeps only when it optimises the cases before they are inlined.
static inline f32 GetTurnX(const MassNpc* pose, bool back1, bool back2) {
    if (back1) {
        if (back2) {
            return nn::util::DegreeToRadian(-pose->rotX);
        } else {
            return nn::util::DegreeToRadian(pose->rotX);
        }
    } else {
        if (back2) {
            return nn::util::DegreeToRadian(pose->rotX);
        } else {
            return nn::util::DegreeToRadian(-pose->rotX);
        }
    }
}

// 0x710045e910
void extMain() {
    MassWork* work = &fld::nannpc::GetMassWork();
    void* cameraRx;
    if (!(sys::GetActiveSystemFlags() & (sys::SYSTEM_FLAG_MENU | 0x8))) {
        if (work->main) {
            work->main();
        }
    }

    // The camera's direction on the ground, in degrees from 0 to 360, and whether it looks
    // from behind.
    f32 cameraRy = GetCameraRy();
    wld::cam::Manager* camManager = wld::cam::GetManager();
    bool cameraBack = camManager != nullptr && camManager->m_ForceUpdatePera;
    struct {
        f32* ry;
        void** rx;
        bool* back;
    } camInfo = {&cameraRy, &cameraRx, &cameraBack};

    if (work->num >= 1) {
        // 0x710045f798
        // Each worker takes the poses by the counter and builds their matrices.
        std::atomic<int> counter(0);
        gfx::WorkerFunction function([&work, &camInfo](std::atomic<int>* counter) {
            s32 next = (*counter)++;
            MassNpc* pose = work->table.get();
            for (s32 i = 0; i < work->num; i++, pose++) {
                if (i != next) {
                    continue;
                }
                const auto& info = camInfo;
                if (!(pose->flags & 2)) {
                    if (pose->setRotate) {
                        f32 angle = Wrap360(pose->angle);
                        pose->mtx = math::Mtx43::MakeTranslation(pose->pos);
                        pose->mtx.SetRotate(math::Vec3(0.0f, nn::util::DegreeToRadian(angle), 0.0f));
                        f32 rel = Wrap360(angle - *info.ry);
                        pose->mtx = math::Mtx43::MakeScale(pose->scale) * pose->mtx;
                        if (rel > 90.0f && rel <= 270.0f) {
                            pose->mtx = math::Mtx43::MakeScale(math::Vec3(1.0f, 1.0f, -1.0f)) * pose->mtx;
                        }
                    } else if (pose->flags & 8) {
                        pose->mtx = pose->mtx * math::Mtx43::MakeTranslation(pose->pos);
                    } else {
                        math::Mtx43 trans = math::Mtx43::MakeTranslation(pose->pos);
                        math::Vec3 angle(0.0f, 0.0f, nn::util::DegreeToRadian(pose->rotY));
                        math::Vec3 pivot(pose->pivotX, pose->pivotY, 0.0f);
                        math::Vec3 offset(pose->offsetX, pose->offsetY, 0.0f);
                        math::Mtx43 pre = math::Mtx43::MakeTranslation(-pivot);
                        math::Mtx43 rot = MakeTurn(angle);
                        math::Mtx43 post = math::Mtx43::MakeTranslation(pivot - offset);
                        pose->mtx = pre * rot * post * math::Mtx43::MakeScale(pose->scale) * trans;
                    }
                } else {
                    bool keep = !pose->flagA8 && pose->flagA9;
                    bool both = pose->flagA8 && pose->flagA9;
                    bool turning = pose->flagA8 && !pose->flagA9;
                    f32 cameraRy = *info.ry;
                    f32 offset = pose->flagAA ? -180.0f : 0.0f;
                    // Which side of the camera the pose looks to; within a turn either way. main wraps it
                    // a second time below without using the result.
                    f32 diff = WrapTurn(cameraRy - pose->dir + 90.0f);
                    f32 target;
                    if ((diff > 90.0f && diff <= 270.0f) || (diff < -90.0f && diff >= -270.0f)) {
                        target = cameraRy + 180.0f;
                        WrapTurn(diff);
                    } else {
                        target = GetCameraRy();
                    }
                    pose->reqRy = target;
                    f32 turned = cameraRy + offset;
                    if (*info.back) {
                        pose->ry = target;
                    } else if (keep) {
                        pose->ry = turned;
                    }
                    while (target - pose->ry > 180.0f) {
                        pose->ry += 360.0f;
                    }
                    while (target - pose->ry < -180.0f) {
                        pose->ry -= 360.0f;
                    }
                    pose->ry += (target - pose->ry) * 0.1f * pouch::g_PouchData->fieldTimeStep;
                    
                    f32 ry = Wrap360(turning ? turned : pose->ry);
                    pose->mtx = math::Mtx43::MakeTranslation(pose->pos);
                    pose->mtx.SetRotate(math::Vec3(0.0f, nn::util::DegreeToRadian(ry), 0.0f));
                    f32 rel = Wrap360(ry - *info.ry);
                    bool back1;
                    bool back2;
                    if (turning) {
                        back1 = pose->flagAA;
                        back2 = pose->flagAB;
                    } else {
                        back1 = rel > 90.0f && rel <= 270.0f;
                        f32 d2 = WrapRange(*info.ry - (pose->dir + 180.0f), 0.0f, 360.0f);
                        if (d2 > 180.0f) {
                            d2 -= 360.0f;
                        }
                        back2 = d2 > -90.0f && d2 <= 90.0f;
                    }
                    if (both) {
                        pose->flagA9 = false;
                        pose->flagAA = back1;
                        pose->flagAB = back2;
                    } else if (keep) {
                        pose->flagA9 = false;
                    }
                    math::Vec3 pivot(pose->pivotX, pose->pivotY, 0.0f);
                    math::Vec3 shift(pose->offsetX, pose->offsetY, 0.0f);
                    math::Vec3 turnX(GetTurnX(pose, back1, back2), 0.0f, 0.0f);
                    math::Vec3 turnZ(0.0f, 0.0f, nn::util::DegreeToRadian(pose->rotY));
                    math::Mtx43 rotZ = MakeTurn(turnZ);
                    math::Mtx43 rotX = MakeTurn(turnX);
                    math::Mtx43 pre = math::Mtx43::MakeTranslation(-pivot);
                    math::Mtx43 post = math::Mtx43::MakeTranslation(pivot - shift);
                    pose->mtx = pre * rotZ * rotX * post * math::Mtx43::MakeScale(pose->scale) * pose->mtx;
                    if (back1) {
                        pose->mtx = math::Mtx43::MakeScale(math::Vec3(1.0f, 1.0f, -1.0f)) * pose->mtx;
                    }
                }
                next = (*counter)++;
            }
        });
        std::atomic<int>* pc = &counter;
        // WorkerPool::start by hand.
        {
            gfx::WorkerPool* pool = gfx::g_WorkerPool;
            size_t count = pool->m_Workers.size();
            if (count != 0) {
                for (size_t i = 0; i < count; i++) {
                    gfx::Worker* worker = pool->m_Workers[i].get();
                    worker->m_Idle.wait();
                    worker->m_Function = &function;
                    worker->m_Counter = &counter;
                    worker->m_Idle.clear();
                    worker->m_Start.signal();
                }
            } else {
                // FAKE: keeps the empty-pool path a block of its own after the loop, so the
                // jump-threaded call block lands after the loop and falls into the call (FAKES.md).
                FAKE_VALUE(pc);
            }
        }
        function(pc);
        gfx::g_WorkerPool->waitIdle();
    }

    // One instance per pose in its character's model.
    if (work->models.empty()) {
        return;
    }
    for (auto it = work->models.begin(); it != work->models.end(); ++it) {
        it->second->m_InstanceCount = 0;
    }
    MassNpc* pose = work->table.get();
    MassWork* cur = work;
    for (s32 i = 0; i < cur->num; i++, pose++) {
        auto found = cur->models.find(std::string(cur->entries[pose->texId].chr));
        s32 set = work->entrySets[pose->texId];
        gfx::models::ExtObj* model = found->second;
        gfx::models::ExtObj::Instance& instance = model->m_Instances[model->m_InstanceCount];
        model->m_InstanceCount++;
        instance.m_Mtx = pose->mtx;
        instance.m_Set = set;
        instance.m_Visible = (pose->flags & 1) != 0;
        cur = work;
        if (cur->disp == false) { instance.m_Visible = false; }
        instance.m_Alpha = pose->alpha;
    }
}

}  // namespace base
}  // namespace wld
