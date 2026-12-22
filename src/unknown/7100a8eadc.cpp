// The Great Tree's puni system: the crowd models of the characters it creates, their update and
// their show and hide (mri::g_PuniScriptWork). The file's name is not known; main has it after
// gfx::Task and before the mri_puni natives. Including wld/fld/map/mri.h gives it the static
// initialiser of the shared tables (0x7100a905d0).

#include <cstdio>
#include <cstring>
#include <string>

#include "fake.h"
#include "fs/file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "gfx/anim/anim_set.h"
#include "gfx/models/ext_obj.h"
#include "gfx/scene_obj.h"
#include "math/matrix.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "sys/system.h"
#include "ui/hud/hud.h"
#include "wld/fld/data.h"
#include "wld/fld/map/mri.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/system.h"

extern __attribute__((visibility("hidden"))) const f32 g_SinTableDeg[];

namespace mri {

// The work's definition: its destructor is the one the static initialiser registers
// (0x7100a8eadc).
PuniScriptWork g_PuniScriptWork;

// The table CreatePunis points m_Pattern at (0x7100f07240, .data). Incomplete: only its first
// 0x20 halfwords are given (UNKNOWN: its size and reader); only CreatePunis refers to it.
static u16 g_PuniPattern[0x20] = {
    0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff,
    0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff,
    0x0000, 0x0000, 0x0000, 0xffff, 0x0000, 0x0000, 0x0000, 0xffff,
    0x0000, 0x0000, 0x0000, 0xffff, 0xffff, 0x0000, 0xffff, 0x0000,
};

// Creates `count` characters of the model names in `nameTable` (0x44 bytes each, an empty name
// ends it): one crowd model (ExtObj) per name, an instance set per character of that name.
// 0x7100a8eb40
void CreatePunis(s32 count, const char* nameTable, void (*init)(Puni*), void (*update)(Puni*), void (*draw)(Puni*)) {
    const char(*names)[0x44] = reinterpret_cast<const char(*)[0x44]>(nameTable);
    // The number of characters of each model.
    std::map<std::string, s32> counts;
    for (const char(*name)[0x44] = names; (*name)[0] != '\0'; name++) {
        std::map<std::string, s32>::iterator it = counts.find(*name);
        if (it == counts.end()) {
            counts[*name] = 1;
        } else {
            it->second++;
        }
    }
    PuniScriptWork& work = g_PuniScriptWork;
    work.m_Entries = static_cast<PuniScriptWork::Entry*>(
        g_ScriptAllocator.Allocate(static_cast<size_t>(count) * sizeof(PuniScriptWork::Entry), 0x20));
    work.m_EntryUsed = 0;
    work.m_EntryCount = count;
    work.m_Update = reinterpret_cast<void (*)()>(update);
    work.m_Draw = reinterpret_cast<void (*)()>(draw);
    work.m_Matrices = g_ScriptAllocator.Allocate(static_cast<size_t>(count) * 0x40, 0x20);
    work.m_Pattern = g_PuniPattern;
    work.m_Objects = static_cast<void**>(g_ScriptAllocator.Allocate(static_cast<size_t>(count) * 8, 0x20));
    work.m_LightAnimSet = nullptr;
    work.m_LightWork = nullptr;
    work.m_ModelNames = names;
    for (s32 i = 0; i < count; i++) {
        PuniScriptWork::Entry& entry = work.m_Entries[i];
        entry.m_Flags = 0;
        entry.m_Dir = 0.0f;
        entry.m_RotZ = 0.0f;
        entry.m_RotY = 0.0f;
        entry.m_Alpha = 0.0f;
        entry.m_Scale = 1.0f;
        entry.m_Matrix = nullptr;
        entry.m_Model = 0;
        entry.m_Attach = -1;
        entry.m_DispDir = 0.0f;
        entry.m_DispTurn = 0.0f;
        entry.m_TargetDir = 0.0f;
    }
    for (const char(*name)[0x44] = names; (*name)[0] != '\0'; name++) {
        if (work.m_Models.find(*name) == work.m_Models.end()) {
            char path[0x100];
            bool isNpc = false;
            const wld::fld::data::ModelData* npc = wld::fld::data::FindModelNpc(*name);
            if (npc != nullptr) {
                std::snprintf(path, sizeof(path), "contents:/%s/%s.bfres", npc->m_Files[0].m_Directory,
                              npc->m_Files[0].m_Name);
                isNpc = true;
            } else {
                std::sprintf(path, "contents:/character/tofu/%s.bfres", *name);
                if (!fs::g_Manager->exists(path)) {
                    std::sprintf(path, "contents:/character/tofu/%s.bfres", "aud_kinopio");
                }
            }
            fs::ResFile* file = fs::g_Manager->openNow<fs::ResFile>(path, &fs::g_Memory);
            gfx::models::ExtObj::InitArg arg;
            arg.m_Name = *name;
            arg.m_File = file;
            arg.m_InstanceMax = count;
            arg.m_SetCount = counts[*name];
            arg.m_IsLot = isNpc;
            // The field scene (not getSceneObj: main reads the first scene whichever is current).
            gfx::SceneObj* scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj;
            gfx::models::ExtObj* obj = new gfx::models::ExtObj(scene->m_Manager, scene, arg);
            scene->addModel(obj);
            work.m_Models[*name] = obj;
            work.m_Files.push_back(file);
        }
    }
    for (std::map<std::string, gfx::models::ExtObj*>::iterator it = work.m_Models.begin(); it != work.m_Models.end();
         ++it) {
        s32 setIdx = 0;
        bool flag = false;
        for (const char(*puni)[0x44] = names; (*puni)[0] != '\0'; puni++) {
            if (it->first.compare(*puni) != 0) {
                continue;
            }
            const char* animName = *puni + 0x20;
            it->second->m_InstanceSets[setIdx].m_AnimSet->play(animName, 0, 0);
            gfx::ModelAnim* anim0 = it->second->m_InstanceSets[setIdx].m_AnimSet->m_Anims[0].get();
            if (anim0 != nullptr && anim0->m_FrameCtrl != nullptr) {
                anim0->setFrame(*reinterpret_cast<const f32*>(*puni + 0x40));
            }
            if (std::strcmp(*puni, TOGESTRING.c_str()) == 0 && std::strcmp(animName, TOGEANIM_DWN.c_str()) == 0) {
                it->second->m_InstanceSets[setIdx].m_AnimSet->play("N_Light_WaitA1", 1, 0);
                f32 frame = flag ? 0.0f : 20.0f;
                gfx::ModelAnim* anim1 = it->second->m_InstanceSets[setIdx].m_AnimSet->m_Anims[1].get();
                if (anim1 != nullptr && anim1->m_FrameCtrl != nullptr) {
                    anim1->setFrame(frame);
                }
                flag = !flag;
                work.m_LightAnimSet = it->second->m_InstanceSets[setIdx].m_AnimSet.get();
            }
            setIdx++;
        }
    }
    for (s32 i = 0; i < count; i++) {
        *reinterpret_cast<s32*>(&work.m_Objects[i]) = i;
        *reinterpret_cast<void**>(reinterpret_cast<u8*>(&work.m_Entries[i]) + 0x18) =
            static_cast<u8*>(work.m_Matrices) + static_cast<u64>(i) * 0x40;
        *reinterpret_cast<f32*>(reinterpret_cast<u8*>(&work.m_Entries[i]) + 0x14) = 1.0f;
    }
    if (init != nullptr) {
        reinterpret_cast<void (*)()>(init)();
    }
}

// Destroys the crowd models and drops their files (wld::fld::Manager::releaseMap).
// 0x7100a8f6f0
void ReleasePuniSystem() {
    PuniScriptWork& work = g_PuniScriptWork;
    for (std::map<std::string, gfx::models::ExtObj*>::iterator it = work.m_Models.begin(); it != work.m_Models.end();
         ++it) {
        it->second->destroy();
    }
    work.m_Models.clear();
    for (fs::File* file : work.m_Files) {
        file->m_Manager->release(file);
    }
    work.m_Files.clear();
    if (work.m_Entries != nullptr) {
        g_ScriptAllocator.Free(work.m_Entries);
    }
    if (work.m_Matrices != nullptr) {
        g_ScriptAllocator.Free(work.m_Matrices);
    }
    if (work.m_Objects != nullptr) {
        g_ScriptAllocator.Free(work.m_Objects);
    }
    work.m_ModelNames = nullptr;
    work.m_Entries = nullptr;
    work.m_Matrices = nullptr;
    work.m_Objects = nullptr;
    work.m_Update = nullptr;
}

// Shows every character: each gets an instance of its model again.
// 0x7100a8f840
void ExtDispOn() {
    PuniScriptWork& work = g_PuniScriptWork;
    if (work.m_Models.empty()) {
        return;
    }
    for (std::map<std::string, gfx::models::ExtObj*>::iterator it = work.m_Models.begin(); it != work.m_Models.end();
         ++it) {
        it->second->m_InstanceCount = 0;
    }
    const PuniScriptWork::Entry* entry = work.m_Entries;
    for (s32 i = 0; i < work.m_EntryCount; i++, entry++) {
        std::map<std::string, gfx::models::ExtObj*>::iterator it =
            work.m_Models.find(work.m_ModelNames[entry->m_Model]);
        gfx::models::ExtObj* model = it->second;
        gfx::models::ExtObj::Instance& instance = model->m_Instances[model->m_InstanceCount];
        model->m_InstanceCount++;
        instance.m_Visible = true;
    }
}

// Hides the characters, but those whose flag bit 2 keeps them.
// 0x7100a8fa80
void ExtDispOff() {
    PuniScriptWork& work = g_PuniScriptWork;
    if (work.m_Models.empty()) {
        return;
    }
    for (std::map<std::string, gfx::models::ExtObj*>::iterator it = work.m_Models.begin(); it != work.m_Models.end();
         ++it) {
        it->second->m_InstanceCount = 0;
    }
    const PuniScriptWork::Entry* entries = work.m_Entries;
    for (s32 i = 0; i < work.m_EntryCount; i++, entries++) {
        const PuniScriptWork::Entry& entry = *entries;
        if (((entry.m_Flags >> 10) & 1) == 0) {
            continue;
        }
        std::map<std::string, gfx::models::ExtObj*>::iterator found =
            work.m_Models.find(work.m_ModelNames[entry.m_Model]);
        gfx::models::ExtObj* model = found->second;
        gfx::models::ExtObj::Instance& instance = model->m_Instances[model->m_InstanceCount];
        model->m_InstanceCount++;
        instance.m_Visible = false;
    }
}

// 0x7100a8fcc0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void UpdatePuniSystem() {
    if (pouch::g_PouchData->gameoverNoCheck) {
        return;
    }
    PuniScriptWork& work = g_PuniScriptWork;
    if (!(ui::hud::g_WinWork.flags & ui::hud::WIN_HIDDEN)) {
        bool opening = ui::hud::g_WinWork.openTimer != 0 && ui::hud::g_WinWork.openTimer < 200;
        if (opening || ui::hud::g_WinWork.openRequested) {
            goto draw;
        }
    }
    if (work.m_Update != nullptr) {
        work.m_Update();
    }
draw:
    if (work.m_Draw != nullptr) {
        work.m_Draw();
    }
    PuniScriptWork::Entry* entries = work.m_Entries;
    f32 camDir = wld::GetCamDir();
    f32 baseAngle = -camDir;
    if (camDir <= -360.0f) {
        baseAngle = -360.0f - camDir;
    }
    s32 n = work.m_EntryCount;
    while (n-- > 0) {
        PuniScriptWork::Entry& entry = *entries++;
        f32 angle = baseAngle - entry.m_Dir + 90.0f;
        while (angle < -360.0f) {
            angle += 360.0f;
        }
        while (angle >= 360.0f) {
            angle -= 360.0f;
        }
        u32 flags = entry.m_Flags;
        f32 targetDir;
        if ((angle > 90.0f && angle <= 270.0f) || (angle < -90.0f && angle >= -270.0f)) {
            targetDir = baseAngle + 180.0f;
        } else {
            targetDir = -wld::GetCamDir();
        }
        entry.m_TargetDir = targetDir;
        f32 dispDir = entry.m_DispDir;
        while (targetDir - dispDir > 180.0f) {
            dispDir += 360.0f;
        }
        while (targetDir - dispDir < -180.0f) {
            dispDir -= 360.0f;
        }
        if (flags & 2) {
            if (!entry.m_SnapDir) {
                dispDir = dispDir + (targetDir - dispDir) * 0.25f;
            } else {
                dispDir = targetDir;
            }
            entry.m_DispDir = dispDir;
            if ((dispDir > 90.0f && dispDir <= 270.0f) || (dispDir < -90.0f && dispDir >= -270.0f)) {
                entry.m_Flags |= 0x20;
            } else {
                entry.m_Flags &= ~0x20u;
            }
        } else {
            entry.m_DispDir = targetDir;
            dispDir = targetDir;
        }
        while (dispDir < 0.0f) {
            dispDir += 360.0f;
        }
        while (dispDir >= 360.0f) {
            dispDir -= 360.0f;
        }
        // FAKE: volatile reads of the table (docs/FAKES.md): main loads each value before m_Matrix.
        f32 c = const_cast<const volatile f32*>(g_SinTableDeg)[static_cast<s32>(dispDir + 90.0f)];
        reinterpret_cast<math::Vec3&>(entry.m_Matrix->_m.val[2]).set_z(c);
        f32 s = const_cast<const volatile f32*>(g_SinTableDeg)[static_cast<s32>(dispDir)];
        reinterpret_cast<math::Vec3&>(entry.m_Matrix->_m.val[0]).set_x(c);
        reinterpret_cast<math::Vec3&>(entry.m_Matrix->_m.val[2]).set_x(s);
        reinterpret_cast<math::Vec3&>(entry.m_Matrix->_m.val[0]).set_z(-s);
    }
    if (!work.m_Models.empty()) {
        for (std::map<std::string, gfx::models::ExtObj*>::iterator it = work.m_Models.begin();
             it != work.m_Models.end(); ++it) {
            it->second->m_InstanceCount = 0;
        }
        const PuniScriptWork::Entry* list = work.m_Entries;
        for (s32 i = 0; i < work.m_EntryCount; i++, list++) {
            const PuniScriptWork::Entry& entry = *list;
            const char* name = work.m_ModelNames[entry.m_Model];
            std::map<std::string, gfx::models::ExtObj*>::iterator found = work.m_Models.find(name);
            s32 instanceId = 0;
            for (s32 j = 0; j < entry.m_Model; j++) {
                if (std::strcmp(name, work.m_ModelNames[j]) == 0) {
                    instanceId++;
                }
            }
            math::Mtx43 mtx;
            math::Mtx43::Identity();
            if (entry.m_Flags & 1) {
                math::Mtx43 flip = math::Mtx43::Identity();
                flip.SetScale(math::Vec3(1.0f, 1.0f, 1.0f));
                f32 rotY = entry.m_RotY;
                math::Mtx43 t1 = math::Mtx43::Identity();
                t1.SetTranslate(math::Vec3(0.0f, rotY, 0.0f));
                f32 negY = -entry.m_RotY;
                math::Mtx43 t2 = math::Mtx43::Identity();
                t2.SetTranslate(math::Vec3(0.0f, negY, 0.0f));
                math::Mtx43 rot;
                rot.SetRotateAxis('Z', entry.m_RotZ);
                f32 sc = entry.m_Scale;
                math::Mtx43 scale = math::Mtx43::Identity();
                scale.SetScale(math::Vec3(sc, sc, 1.0f));
                mtx = flip * (scale * (t2 * (rot * (t1 * (*entry.m_Matrix)))));
                if (entry.m_Flags & 0x20) {
                    mtx = math::Mtx43::MakeScale(math::Vec3(1.0f, 1.0f, -1.0f)) * mtx;
                }
            }
            gfx::models::ExtObj* model = found->second;
            s32 index = model->m_InstanceCount;
            gfx::models::ExtObj::Instance* instance = &model->m_Instances[index];
            // FAKE: main computes the instance's address before it counts it (docs/FAKES.md).
            FAKE_VALUE(index);
            FAKE_VALUE(index);
            FAKE_VALUE(index);
            model->m_InstanceCount = index + 1;
            gfx::models::ExtObj::Instance& inst = *instance;
            inst.m_Mtx = mtx;
            inst.m_Set = instanceId;
            inst.m_Visible = (entry.m_Flags & 1) != 0;
        }
    }
    work.m_Unk38 = -1;
}

}  // namespace mri
