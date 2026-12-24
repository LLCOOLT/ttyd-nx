// The Great Tree's Puni system: the crowd models of the characters it creates, their update and their
// show and hide (mri::g_PuniScriptWork). Including wld/fld/map/mri.h gives it the static initialiser of
// the shared tables.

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
#include "math/sin_table.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "sys/system.h"
#include "ui/hud/hud.h"
#include "wld/fld/data.h"
#include "wld/fld/map/mri.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/system.h"

namespace mri {

// The work of the crowd's natives.
PuniScriptWork g_PuniScriptWork;

/**
 * The table CreatePunis points m_Pattern at (.data). Incomplete: only its first 0x20 halfwords are given
 * (Unknown: its size and reader); only CreatePunis refers to it.
 */
static u16 g_PuniPattern[0x20] = {
    0xffff,
    0xffff,
    0xffff,
    0xffff,
    0xffff,
    0xffff,
    0xffff,
    0xffff,
    0xffff,
    0xffff,
    0xffff,
    0xffff,
    0xffff,
    0xffff,
    0xffff,
    0xffff,
    0x0000,
    0x0000,
    0x0000,
    0xffff,
    0x0000,
    0x0000,
    0x0000,
    0xffff,
    0x0000,
    0x0000,
    0x0000,
    0xffff,
    0xffff,
    0x0000,
    0xffff,
    0x0000,
};

/**
 * Creates `count` characters of the model names in `table` (0x44 bytes each, an empty name
 * ends it): one crowd model (ExtObj) per name, an instance set per character of that name.
 */
void CreatePunis(s32 count, const char* table, void (*init)(), void (*update)(), void (*draw)()) {
    // The parameter is a char pointer: the game's code differs with a pointer to the struct.
    const PuniMotionFrame* frames = reinterpret_cast<const PuniMotionFrame*>(table);
    // The number of characters of each model.
    std::map<std::string, s32> counts;
    for (const PuniMotionFrame* frame = frames; frame->m_Model[0] != '\0'; frame++) {
        std::map<std::string, s32>::iterator it = counts.find(frame->m_Model);
        if (it == counts.end()) {
            counts[frame->m_Model] = 1;
        } else {
            it->second++;
        }
    }
    PuniScriptWork& work = g_PuniScriptWork;
    work.m_Entries = static_cast<PuniModel*>(
        g_ScriptAllocator.Allocate(static_cast<size_t>(count) * sizeof(PuniModel), 0x20));
    work.m_EntryUsed = 0;
    work.m_EntryCount = count;
    work.m_Update = update;
    work.m_Draw = draw;
    work.m_Matrices =
        static_cast<math::Mtx43*>(g_ScriptAllocator.Allocate(static_cast<size_t>(count) * sizeof(math::Mtx43), 0x20));
    work.m_Pattern = g_PuniPattern;
    work.m_Objects = static_cast<PuniScriptWork::Object*>(
        g_ScriptAllocator.Allocate(static_cast<size_t>(count) * sizeof(PuniScriptWork::Object), 0x20));
    work.m_LightAnimSet = nullptr;
    work.m_LightWork = nullptr;
    work.m_Frames = frames;
    for (s32 i = 0; i < count; i++) {
        PuniModel& entry = work.m_Entries[i];
        entry.m_Flags = 0;
        entry.m_Dir = 0.0f;
        entry.m_RotZ = 0.0f;
        entry.m_PivotY = 0.0f;
        entry.m_Alpha = 0.0f;
        entry.m_Scale = 1.0f;
        entry.m_Matrix = nullptr;
        entry.m_Frame = 0;
        entry.m_Attach = -1;
        entry.m_DispDir = 0.0f;
        entry.m_DispTurn = 0.0f;
        entry.m_TargetDir = 0.0f;
    }
    for (const PuniMotionFrame* frame = frames; frame->m_Model[0] != '\0'; frame++) {
        if (work.m_Models.find(frame->m_Model) == work.m_Models.end()) {
            char path[0x100];
            bool isNpc = false;
            const wld::fld::data::ModelSet* npc = wld::fld::data::FindModelNpc(frame->m_Model);
            if (npc != nullptr) {
                std::snprintf(path, sizeof(path), "contents:/%s/%s.bfres", npc->m_Files[0].m_Directory,
                              npc->m_Files[0].m_Name);
                isNpc = true;
            } else {
                std::sprintf(path, "contents:/character/tofu/%s.bfres", frame->m_Model);
                if (!fs::g_Manager->exists(path)) {
                    std::sprintf(path, "contents:/character/tofu/%s.bfres", "aud_kinopio");
                }
            }
            fs::ResFile* file = fs::g_Manager->openNow<fs::ResFile>(path, &fs::g_Memory);
            gfx::models::ExtObj::InitArg arg;
            arg.m_Name = frame->m_Model;
            arg.m_File = file;
            arg.m_InstanceMax = count;
            arg.m_SetCount = counts[frame->m_Model];
            arg.m_IsLot = isNpc;
            gfx::SceneObj* scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj;
            gfx::models::ExtObj* obj = new gfx::models::ExtObj(scene->m_Manager, scene, arg);
            scene->addModel(obj);
            work.m_Models[frame->m_Model] = obj;
            work.m_Files.push_back(file);
        }
    }
    for (std::map<std::string, gfx::models::ExtObj*>::iterator it = work.m_Models.begin(); it != work.m_Models.end();
         ++it) {
        s32 setIdx = 0;
        bool secondHalf = false;
        for (const PuniMotionFrame* frame = frames; frame->m_Model[0] != '\0'; frame++) {
            if (it->first.compare(frame->m_Model) != 0) {
                continue;
            }
            const char* animName = frame->m_Anim;
            it->second->m_InstanceSets[setIdx].m_AnimSet->play(animName, 0, 0);
            gfx::ModelAnim* anim0 = it->second->m_InstanceSets[setIdx].m_AnimSet->m_Anims[0].get();
            if (anim0 != nullptr && anim0->m_FrameCtrl != nullptr) {
                anim0->setFrame(frame->m_Frame);
            }
            if (std::strcmp(frame->m_Model, PUNIGROUP_HAGURE.c_str()) == 0 && std::strcmp(animName, PUNIANIM_HAG.c_str()) == 0) {
                it->second->m_InstanceSets[setIdx].m_AnimSet->play("N_Light_WaitA1", 1, 0);
                f32 lightFrame = secondHalf ? 0.0f : 20.0f;
                gfx::ModelAnim* anim1 = it->second->m_InstanceSets[setIdx].m_AnimSet->m_Anims[1].get();
                if (anim1 != nullptr && anim1->m_FrameCtrl != nullptr) {
                    anim1->setFrame(lightFrame);
                }
                secondHalf = !secondHalf;
                work.m_LightAnimSet = it->second->m_InstanceSets[setIdx].m_AnimSet.get();
            }
            setIdx++;
        }
    }
    for (s32 i = 0; i < count; i++) {
        work.m_Objects[i].m_Number = i;
        work.m_Entries[i].m_Matrix = &work.m_Matrices[i];
        work.m_Entries[i].m_Scale = 1.0f;
    }
    if (init != nullptr) {
        init();
    }
}

/** Destroys the crowd models and drops their files (wld::fld::Manager::releaseMap). */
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
    work.m_Frames = nullptr;
    work.m_Entries = nullptr;
    work.m_Matrices = nullptr;
    work.m_Objects = nullptr;
    work.m_Update = nullptr;
}

/** Shows every character: each gets an instance of its model again. */
void ExtDispOn() {
    PuniScriptWork& work = g_PuniScriptWork;
    if (work.m_Models.empty()) {
        return;
    }
    for (std::map<std::string, gfx::models::ExtObj*>::iterator it = work.m_Models.begin(); it != work.m_Models.end();
         ++it) {
        it->second->m_InstanceCount = 0;
    }
    const PuniModel* entry = work.m_Entries;
    for (s32 i = 0; i < work.m_EntryCount; i++, entry++) {
        std::map<std::string, gfx::models::ExtObj*>::iterator it =
            work.m_Models.find(work.m_Frames[entry->m_Frame].m_Model);
        gfx::models::ExtObj* model = it->second;
        gfx::models::ExtObj::Instance& instance = model->m_Instances[model->m_InstanceCount];
        model->m_InstanceCount++;
        instance.m_Visible = true;
    }
}

/** Hides the characters, but those whose flag bit 2 keeps them. */
void ExtDispOff() {
    PuniScriptWork& work = g_PuniScriptWork;
    if (work.m_Models.empty()) {
        return;
    }
    for (std::map<std::string, gfx::models::ExtObj*>::iterator it = work.m_Models.begin(); it != work.m_Models.end();
         ++it) {
        it->second->m_InstanceCount = 0;
    }
    const PuniModel* entries = work.m_Entries;
    for (s32 i = 0; i < work.m_EntryCount; i++, entries++) {
        const PuniModel& entry = *entries;
        if ((entry.m_Flags & PUNI_MODEL_FLAG_KEEP) == 0) {
            continue;
        }
        std::map<std::string, gfx::models::ExtObj*>::iterator found =
            work.m_Models.find(work.m_Frames[entry.m_Frame].m_Model);
        gfx::models::ExtObj* model = found->second;
        gfx::models::ExtObj::Instance& instance = model->m_Instances[model->m_InstanceCount];
        model->m_InstanceCount++;
        instance.m_Visible = false;
    }
}

/** One frame of the Punies: runs their script, turns them to the camera and draws them. */
// FAKE: noinline: the game calls it out of line, and clang would inline it.
__attribute__((noinline)) void UpdatePuniSystem() {
    if (pouch::g_PouchData->inBattle) {
        return;
    }
    PuniScriptWork& work = g_PuniScriptWork;
    if (!(ui::hud::g_WinWork.flags & ui::hud::WIN_HIDDEN)) {
        bool opening = ui::hud::g_WinWork.openStep != ui::hud::WIN_OPEN_STEP_CLOSED &&
                       ui::hud::g_WinWork.openStep < ui::hud::WIN_OPEN_STEP_USE_ITEM;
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
    PuniModel* entries = work.m_Entries;
    f32 camDir = wld::GetCamDir();
    f32 baseAngle = -camDir;
    if (camDir <= -360.0f) {
        baseAngle = -360.0f - camDir;
    }
    s32 n = work.m_EntryCount;
    while (n-- > 0) {
        PuniModel& entry = *entries++;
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
        if (flags & PUNI_MODEL_FLAG_PERA) {
            if (!entry.m_SnapDir) {
                dispDir = dispDir + (targetDir - dispDir) * 0.25f;
            } else {
                dispDir = targetDir;
            }
            entry.m_DispDir = dispDir;
            if ((dispDir > 90.0f && dispDir <= 270.0f) || (dispDir < -90.0f && dispDir >= -270.0f)) {
                entry.m_Flags |= PUNI_MODEL_FLAG_BACK;
            } else {
                entry.m_Flags &= ~PUNI_MODEL_FLAG_BACK;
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
        // FAKE: volatile reads of the table: the game loads each value before m_Matrix.
        f32 c = const_cast<const volatile f32*>(s_SinTableDeg)[static_cast<s32>(dispDir + 90.0f)];
        reinterpret_cast<math::Vec3&>(entry.m_Matrix->_m.val[2]).set_z(c);
        f32 s = const_cast<const volatile f32*>(s_SinTableDeg)[static_cast<s32>(dispDir)];
        reinterpret_cast<math::Vec3&>(entry.m_Matrix->_m.val[0]).set_x(c);
        reinterpret_cast<math::Vec3&>(entry.m_Matrix->_m.val[2]).set_x(s);
        reinterpret_cast<math::Vec3&>(entry.m_Matrix->_m.val[0]).set_z(-s);
    }
    if (!work.m_Models.empty()) {
        for (std::map<std::string, gfx::models::ExtObj*>::iterator it = work.m_Models.begin();
             it != work.m_Models.end(); ++it) {
            it->second->m_InstanceCount = 0;
        }
        const PuniModel* list = work.m_Entries;
        for (s32 i = 0; i < work.m_EntryCount; i++, list++) {
            const PuniModel& entry = *list;
            const char* name = work.m_Frames[entry.m_Frame].m_Model;
            std::map<std::string, gfx::models::ExtObj*>::iterator found = work.m_Models.find(name);
            s32 instanceId = 0;
            for (s32 j = 0; j < entry.m_Frame; j++) {
                if (std::strcmp(name, work.m_Frames[j].m_Model) == 0) {
                    instanceId++;
                }
            }
            math::Mtx43 mtx;
            math::Mtx43::Identity();
            if (entry.m_Flags & PUNI_MODEL_FLAG_DISP) {
                math::Mtx43 flip = math::Mtx43::Identity();
                flip.SetScale(math::Vec3(1.0f, 1.0f, 1.0f));
                f32 pivotY = entry.m_PivotY;
                math::Mtx43 t1 = math::Mtx43::Identity();
                t1.SetTranslate(math::Vec3(0.0f, pivotY, 0.0f));
                f32 negY = -entry.m_PivotY;
                math::Mtx43 t2 = math::Mtx43::Identity();
                t2.SetTranslate(math::Vec3(0.0f, negY, 0.0f));
                math::Mtx43 rot;
                rot.SetRotateAxis('Z', entry.m_RotZ);
                f32 sc = entry.m_Scale;
                math::Mtx43 scale = math::Mtx43::Identity();
                scale.SetScale(math::Vec3(sc, sc, 1.0f));
                mtx = flip * (scale * (t2 * (rot * (t1 * (*entry.m_Matrix)))));
                if (entry.m_Flags & PUNI_MODEL_FLAG_BACK) {
                    mtx = math::Mtx43::MakeScale(math::Vec3(1.0f, 1.0f, -1.0f)) * mtx;
                }
            }
            gfx::models::ExtObj* model = found->second;
            s32 index = model->m_InstanceCount;
            gfx::models::ExtObj::Instance* instance = &model->m_Instances[index];
            // FAKE: the game computes the instance's address before it counts it.
            FAKE_VALUE(index);
            FAKE_VALUE(index);
            FAKE_VALUE(index);
            model->m_InstanceCount = index + 1;
            gfx::models::ExtObj::Instance& inst = *instance;
            inst.m_Mtx = mtx;
            inst.m_Set = instanceId;
            inst.m_Visible = (entry.m_Flags & PUNI_MODEL_FLAG_DISP) != 0;
        }
    }
    work.reserved_38 = -1;
}

}  // namespace mri
