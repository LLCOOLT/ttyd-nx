// The large crowd (the GameCube release's ext driver, extdrv.c): many poses of a few characters,
// each character one gfx::models::ExtObj drawn as instances. The natives reach it through
// wld::fld::nannpc (SetupWithCount, ReleaseWithCount); its frame is wld::base::extMain, the name
// the RTTI of its job lambda gives.

#include <atomic>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <string>

#include "fs/gfx_file.h"
#include "fs/manager.h"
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
            if (IsSameEntry(entries[j], entries[i])) {
                repeat = true;
            }
        }
        if (!repeat) {
            it->second++;
        }
    }

    // One model per character.
    s32 entryNum = 0;
    for (const Entry* entry = entries; entry->chr != nullptr; entry++, entryNum++) {
        if (work.models.find(std::string(entry->chr)) != work.models.end()) {
            continue;
        }
        const char* chr = entry->chr;
        char path[0x100];
        bool lot = true;
        // TODO: the field's (0x7100567f60) or the battle's (0x71007a3660) model data of `chr`,
        // whose directory and name give "contents:/%s/%s_Lot.bfres" or "contents:/%s/%s.bfres".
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
        // TODO: the memory resource (the GOT slot 0x7100f0c0d8).
        fs::ResFile* file = fs::g_Manager->openNow<fs::ResFile>(path, nullptr);

        gfx::models::ExtObj::InitArg arg = {};
        arg.m_Name = chr;
        arg.m_File = file;
        arg.m_InstanceMax = count;
        arg.m_SetCount = setCounts[std::string(chr)];
        arg.m_IsLot = lot;
        // TODO: the battle's scene while a battle is shown (the conditions on the object at the
        // GOT slot 0x7100f0bf38 and PouchData + 0x49a5), else the field's.
        gfx::SceneObj* scene = g_Wld->m_GfxObj->getSceneObj();
        gfx::models::ExtObj* model = new gfx::models::ExtObj(nullptr, scene, arg);
        scene->addModel(model);
        work.models[std::string(chr)] = model;
        work.files.push_back(file);
    }

    // The instance set of each entry: each new entry plays its motion at its frame in the next
    // set of its character's model.
    s32* entrySets = static_cast<s32*>(mem::g_Manager->Alloc(entryNum * sizeof(s32), 0x10, 0));
    memset(entrySets, 0, entryNum * sizeof(s32));
    s32* old = work.entrySets;
    work.entrySets = entrySets;
    if (old != nullptr) {
        mem::g_Manager->Free(old);
    }
    for (auto it = work.models.begin(); it != work.models.end(); ++it) {
        s32 set = 0;
        for (s32 i = 0; entries[i].chr != nullptr; i++) {
            if (it->first.compare(entries[i].chr) != 0) {
                continue;
            }
            bool repeat = false;
            for (s32 j = 0; j < i; j++) {
                if (IsSameEntry(entries[j], entries[i])) {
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
    MassNpc* table = static_cast<MassNpc*>(mem::g_Manager->Alloc(count * sizeof(MassNpc), 0x10, 0));
    for (s32 i = 0; i < count; i++) {
        MassNpc& pose = table[i];
        memset(&pose, 0, sizeof(pose));
        pose.mtx = math::Mtx43::Identity();
        pose.alpha = 1.0f;
        pose.pos = math::Vec3(0.0f, 0.0f, 0.0f);
        pose.scale = math::Vec3(1.0f, 1.0f, 1.0f);
    }
    MassNpc* oldTable = work.table;
    work.table = table;
    if (oldTable != nullptr) {
        mem::g_Manager->Free(oldTable);
    }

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
    MassNpc* table = work.table;
    work.table = nullptr;
    if (table != nullptr) {
        mem::g_Manager->Free(table);
    }
    work.main = nullptr;
    work.entries = nullptr;
    s32* entrySets = work.entrySets;
    work.entrySets = nullptr;
    if (entrySets != nullptr) {
        mem::g_Manager->Free(entrySets);
    }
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

// 0x710045e910
void extMain() {
    MassWork* work = &fld::nannpc::GetMassWork();
    if (!(sys::GetActiveSystemFlags() & (sys::SYSTEM_FLAG_MENU | 0x8))) {
        if (work->main) {
            work->main();
        }
    }

    // The camera's direction on the ground, in degrees from 0 to 360, and whether it looks
    // from behind.
    gfx::Camera* camera = g_Wld->m_GfxObj->getCamera3d();
    const gfx::cam::View* view = camera->m_View;
    f32 cameraRy = Atan2(-(view->m_At.GetX() - view->m_Eye.GetX()), -(view->m_At.GetZ() - view->m_Eye.GetZ())) *
                   57.29579f;
    while (cameraRy >= 360.0f) {
        cameraRy -= 360.0f;
    }
    if (cameraRy < 0.0f) {
        cameraRy += 360.0f;
    }
    bool cameraBack = false;
    // TODO: the bool at + 0x2f1 of the camera controller's state (camera->m_Controller->m_State).

    if (work->num >= 1) {
        // 0x710045f798
        // Each worker takes the poses by the counter and builds their matrices (the closure holds
        // two references, work and cameraRy; cameraBack is not captured).
        gfx::WorkerPool::run([&work, &cameraRy](std::atomic<int>* counter) {
            s32 next = (*counter)++;
            for (s32 i = 0; i < work->num; i++) {
                if (i != next) {
                    continue;
                }
                MassNpc& pose = work->table[i];
                if (!(pose.flags & 2)) {
                    // TODO: a pose that does not face the camera: the matrix from the scale,
                    // the rotation about the rotation centre (MassNpc + 0x98..0xa4) and the
                    // position; flag 8 keeps the rotation, the byte at + 0xac sets the
                    // rotation with math::Mtx43::SetRotate.
                } else {
                    // TODO: a billboard: the turn toward cameraRy (+180 when it shows its back,
                    // by MassNpc::dir and cameraBack), eased into ry by the flags at + 0xa9..0xab,
                    // then the matrix as above.
                }
                next = (*counter)++;
            }
        });
    }

    // One instance per pose in its character's model.
    for (auto it = work->models.begin(); it != work->models.end(); ++it) {
        it->second->m_InstanceCount = 0;
    }
    for (s32 i = 0; i < work->num; i++) {
        MassNpc& pose = work->table[i];
        gfx::models::ExtObj* model = work->models.find(std::string(work->entries[pose.texId].chr))->second;
        gfx::models::ExtObj::Instance& instance = model->m_Instances[model->m_InstanceCount++];
        instance.m_Mtx = math::Mtx43::ToMatrix4x4f(pose.mtx);
        instance.m_Set = work->entrySets[pose.texId];
        instance.m_Visible = work->disp ? (pose.flags & 1) != 0 : false;
        instance.m_Alpha = pose.alpha;
    }
}

}  // namespace base
}  // namespace wld
