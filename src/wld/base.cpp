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
        gfx::models::ExtObj* model = new gfx::models::ExtObj(nullptr, scene, arg);
        scene->addModel(model);
        work.models[std::string(chr)] = model;
        work.files.push_back(file);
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
            gfx::models::ExtObj::InstanceSet& instances = it->second->m_InstanceSets[set];
            instances.m_AnimSet->play(entries[i].anime, 0, 0);
            gfx::ModelAnim* anime = instances.m_AnimSet->m_Anims[0].get();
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

static inline math::Mtx43 MakeIdentityMtx() {
    return math::Mtx43(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
}

static inline math::Mtx43 MakeRotationXyz(const math::Vec3& v) {
    float32x4_t s, c;
    nn::util::neon::VectorSinCosEst(&s, &c, v._v);
    f32 sx = vgetq_lane_f32(s, 0);
    f32 sy = vgetq_lane_f32(s, 1);
    f32 sz = vgetq_lane_f32(s, 2);
    f32 cx = vgetq_lane_f32(c, 0);
    f32 cy = vgetq_lane_f32(c, 1);
    f32 cz = vgetq_lane_f32(c, 2);
    float32x2_t czsz = {cz, sz};
    float32x4_t szcz = vcombine_f32(float32x2_t{sz, cz}, vdup_n_f32(0.0f));
    float32x4_t q = vcombine_f32(vmul_f32(vdup_n_f32(sy), czsz), vmul_f32(float32x2_t{cy, 0.0f}, float32x2_t{1.0f, 0.0f}));
    float32x4_t row1 = vaddq_f32(vmulq_f32(vmulq_n_f32(szcz, cx), float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f}), vmulq_n_f32(q, sx));
    float32x4_t row2 = vaddq_f32(vmulq_f32(vmulq_n_f32(szcz, sx), float32x4_t{1.0f, -1.0f, 0.0f, 0.0f}), vmulq_n_f32(q, cx));
    math::Mtx43 m = MakeIdentityMtx();
    m._m.val[0] = vcombine_f32(vmul_f32(vdup_n_f32(cy), czsz), vmul_f32(float32x2_t{sy, 0.0f}, float32x2_t{-1.0f, 0.0f}));
    m._m.val[1] = row1;
    m._m.val[2] = row2;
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
            f32& cameraRy = *camInfo.ry;
            bool& cameraBack = *camInfo.back;
            s32 next = (*counter)++;
            for (s32 i = 0; i < work->num; i++) {
                if (i != next) {
                    continue;
                }
                MassNpc& pose = work->table[i];
                if (!(pose.flags & 2)) {
                    if (pose.setRotate) {
                        f32 angle = Wrap360(pose.angle);
                        pose.mtx = MakeIdentityMtx();
                        pose.mtx.set_axis_w(pose.pos);
                        pose.mtx.SetRotate(math::Vec3(0.0f, nn::util::DegreeToRadian(angle), 0.0f));
                        f32 rel = Wrap360(angle - cameraRy);
                        pose.mtx = pose.mtx * math::Mtx43::MakeScale(pose.scale);
                        if (rel > 90.0f && rel <= 270.0f) {
                            pose.mtx = pose.mtx * math::Mtx43::MakeScale(math::Vec3(1.0f, 1.0f, -1.0f));
                        }
                    } else if (pose.flags & 8) {
                        pose.mtx = math::Mtx43::MakeTranslation(pose.pos) * pose.mtx;
                    } else {
                        math::Mtx43 rot = MakeRotationXyz(
                            math::Vec3(0.0f, 0.0f, nn::util::DegreeToRadian(pose.rotY)));
                        math::Mtx43 pre = math::Mtx43::MakeTranslation(math::Vec3(-pose.pivotX, -pose.pivotY, 0.0f));
                        math::Mtx43 post = math::Mtx43::MakeTranslation(
                            math::Vec3(pose.pivotX - pose.offsetX, pose.pivotY - pose.offsetY, 0.0f));
                        math::Mtx43 trans = math::Mtx43::MakeTranslation(pose.pos);
                        math::Mtx43 scale = math::Mtx43::MakeScale(pose.scale);
                        pose.mtx = MakeIdentityMtx() * (trans * post * rot * pre * scale);
                    }
                } else {
                    bool flagA8 = pose.flagA8;
                    bool flagA9 = pose.flagA9;
                    bool flagAA = pose.flagAA;
                    f32 offset = flagAA ? -100.0f : 0.0f;
                    f32 diff = Wrap360(cameraRy - pose.dir + 90.0f);
                    f32 target;
                    if ((diff > 90.0f && diff <= 270.0f) || (diff < -90.0f && diff >= -270.0f)) {
                        target = Wrap360(cameraRy + 180.0f);
                    } else {
                        target = GetCameraRy();
                    }
                    pose.reqRy = target;
                    f32 ry;
                    if (cameraBack) {
                        pose.ry = target;
                        ry = target;
                    } else if (!flagA8 && flagA9) {
                        ry = cameraRy + offset;
                        pose.ry = ry;
                    } else {
                        f32 cur = pose.ry;
                        f32 d = target - cur;
                        while (d > 180.0f) {
                            cur += 360.0f;
                            d = target - cur;
                            pose.ry = cur;
                        }
                        while (d < -180.0f) {
                            cur -= 360.0f;
                            d = target - cur;
                            pose.ry = cur;
                        }
                        f32 nextRy = cur + d * 0.1f * pouch::g_PouchData->fieldTimeStep;
                        pose.ry = nextRy;
                        ry = (flagA8 && !flagA9) ? (cameraRy + offset) : nextRy;
                    }
                    ry = Wrap360(ry);
                    pose.mtx = MakeIdentityMtx();
                    pose.mtx.set_axis_w(pose.pos);
                    pose.mtx.SetRotate(math::Vec3(0.0f, nn::util::DegreeToRadian(ry), 0.0f));
                    f32 rel = Wrap360(ry - cameraRy);
                    bool back1;
                    bool back2;
                    if (!flagA8 || flagA9) {
                        back1 = flagAA;
                        back2 = pose.flagAB;
                    } else {
                        back1 = (rel > 90.0f && rel <= 270.0f);
                        f32 d2 = std::fmodf(std::fmodf(cameraRy - (pose.dir + 180.0f), 360.0f) + 360.0f, 360.0f);
                        if (d2 > 180.0f) {
                            d2 -= 360.0f;
                        }
                        back2 = (d2 > -90.0f && d2 <= 90.0f);
                    }
                    if (flagA8 && flagA9) {
                        pose.flagA9 = false;
                        pose.flagAA = back1;
                        pose.flagAB = back2;
                    } else if (flagA9) {
                        pose.flagA9 = false;
                    }
                    f32 rx = (back1 != back2) ? -pose.rotX : pose.rotX;
                    math::Mtx43 rot = MakeRotationXyz(
                        math::Vec3(nn::util::DegreeToRadian(rx), 0.0f, nn::util::DegreeToRadian(pose.rotY)));
                    math::Mtx43 pre = math::Mtx43::MakeTranslation(math::Vec3(-pose.pivotX, -pose.pivotY, 0.0f));
                    math::Mtx43 post = math::Mtx43::MakeTranslation(
                        math::Vec3(pose.pivotX - pose.offsetX, pose.pivotY - pose.offsetY, 0.0f));
                    pose.mtx = pose.mtx * (post * rot * pre) * math::Mtx43::MakeScale(pose.scale);
                    if (back1) {
                        pose.mtx = pose.mtx * math::Mtx43::MakeScale(math::Vec3(1.0f, 1.0f, -1.0f));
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
