// The Great Tree's puni system: the crowd models of the characters it creates, their update and
// their show and hide (mri::g_PuniScriptWork). The file's name is not known; main has it after
// gfx::Task and before the mri_puni natives. Including wld/fld/map/mri.h gives it the static
// initialiser of the shared tables (0x7100a905d0).

#include <cstring>
#include <string>

#include "fs/file.h"
#include "fs/manager.h"
#include "gfx/models/ext_obj.h"
#include "script/game.h"
#include "wld/fld/map/mri.h"

namespace mri {

// The work's definition: its destructor is the one the static initialiser registers
// (0x7100a8eadc).
PuniScriptWork g_PuniScriptWork;

// Incomplete: the counting of the characters of each model name, the allocation of the entries,
// matrices and objects and the reset of the entries are written; the creation of the crowd
// models (fs::Manager::openNow of "contents:/character/tofu/%s.bfres" or the NPC model's
// "contents:/%s/%s.bfres", an ExtObj per name with an instance per character, added to the field
// scene and playing "N_Light_WaitA1" for "aud_kinopio") is not decompiled yet (the function stays
// U).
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
    work.m_Matrices = g_ScriptAllocator.Allocate(static_cast<size_t>(count) * 0x40, 0x20);
    work.m_Objects = static_cast<void**>(g_ScriptAllocator.Allocate(static_cast<size_t>(count) * 8, 0x20));
    for (s32 i = 0; i < count; i++) {
        PuniScriptWork::Entry& entry = work.m_Entries[i];
        std::memset(&entry, 0, sizeof(entry));
        entry.m_Model = -1;
    }
    // TODO: for each model name without a model in work.m_Models: open its file, keep it in
    // work.m_Files, create the ExtObj with counts[name] instances and add it.
    work.m_EntryCount = count;
    work.m_ModelNames = names;
    // TODO: which of the work's callbacks (called without arguments by UpdatePuniSystem) each of
    // `init`, `update` and `draw` becomes is not traced.
    (void)init;
    (void)update;
    (void)draw;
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
    for (s32 i = 0; i < work.m_EntryCount; i++) {
        const PuniScriptWork::Entry& entry = work.m_Entries[i];
        gfx::models::ExtObj* model = work.m_Models.find(work.m_ModelNames[entry.m_Model])->second;
        model->m_Instances[model->m_InstanceCount++].m_Visible = true;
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
    for (s32 i = 0; i < work.m_EntryCount; i++) {
        const PuniScriptWork::Entry& entry = work.m_Entries[i];
        if (((entry.m_Flags >> 2) & 1) == 0) {
            continue;
        }
        gfx::models::ExtObj* model = work.m_Models.find(work.m_ModelNames[entry.m_Model])->second;
        model->m_Instances[model->m_InstanceCount++].m_Visible = false;
    }
}

// Incomplete: the callbacks are written; the placement of every character's instance (its
// matrix from its position, direction and the camera's angle, with the instance's alpha) is not
// decompiled yet (the function stays U).
// 0x7100a8fcc0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void UpdatePuniSystem() {
    PuniScriptWork& work = g_PuniScriptWork;
    // TODO: the update callback is skipped while the game is paused (the byte at 0x49a5 of the
    // object at 0x7100f0c0f0, and the pause state at 0x710255ad60/0x710255ad84/0x710255ad88).
    if (work.m_Update != nullptr) {
        work.m_Update();
    }
    if (work.m_Draw != nullptr) {
        work.m_Draw();
    }
    // TODO: the instances of each entry (the camera angle from 0x71003ffc40, wrapped into
    // [-360, 0]), as in ExtDispOn.
}

}  // namespace mri
