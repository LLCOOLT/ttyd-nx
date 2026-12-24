// The script namespace `save`: saving the game.

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "save/data/pouch.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "save/manager.h"
#include "script/game.h"

/** Saves the game in the current slot; the call ends when the save thread is done. */
static void Save() {
    if (as::Context::running()->isFirstCall()) {
        save::g_Manager->m_Pouch->save(save::data::Pouch::SLOT_CURRENT, nullptr);
    }
    bool busy = !save::g_Manager->m_Storage->m_Tasks->isIdle();
    as::Context* context = as::Context::current();
    if (busy) {
        context->wait();
    } else {
        context->done();
    }
}

/** The steps of SaveByGameover, kept in the native's work variable. */
enum SaveByGameoverStep {
    SAVE_BY_GAMEOVER_WAIT_TEMP = 0,  // the pouch is being kept in the temporary slot
    SAVE_BY_GAMEOVER_SAVE = 1,       // save the last slot read, with the flags carried over
    SAVE_BY_GAMEOVER_RESTORE = 2,    // take the pouch back from the temporary slot
    SAVE_BY_GAMEOVER_DONE = 3,
};

/** Whether the save thread has a free slot for each step. */
static inline bool IsStorageIdle() {
    return save::g_Manager->m_Storage->m_Tasks->isIdle();
}

/**
 * Saves the slot last read after a game over, keeping the flags named in `gsFlags` and `gfFlags` from the
 * current game; with `revert` the pouch of the moment is kept in the temporary slot and taken back
 * afterwards. The play time is kept.
 */
static void SaveByGameover(CScriptArray& gsFlags, CScriptArray& gfFlags, bool revert) {
    as::Context* context = as::Context::current();
    s32& step = context->m_NativeWork.refInt();
    s64& playTime = reinterpret_cast<s64&>(context->m_NativeWork2.refPointer());
    if (as::Context::current()->isFirstCall()) {
        playTime = pouch::g_PouchData->playTime;
        if (revert) {
            save::g_Manager->m_Pouch->save(save::data::Pouch::SLOT_TEMP, nullptr);
            step = SAVE_BY_GAMEOVER_WAIT_TEMP;
        } else {
            step = SAVE_BY_GAMEOVER_SAVE;
        }
    }
    switch (step) {
    case SAVE_BY_GAMEOVER_WAIT_TEMP:
        if (!IsStorageIdle()) {
            break;
        }
        step = SAVE_BY_GAMEOVER_SAVE;
        // fallthrough
    case SAVE_BY_GAMEOVER_SAVE:
        if (save::g_Manager->m_Pouch->m_IsLoaded) {
            pouch::g_Switch->keepGlobal(gsFlags, gfFlags);
            save::g_Manager->m_Pouch->revert();
            pouch::g_Switch->restoreGlobal();
            save::g_Manager->m_Pouch->save(save::data::Pouch::SLOT_CURRENT, nullptr);
            step++;
        } else {
            step = SAVE_BY_GAMEOVER_RESTORE;
        }
        break;
    case SAVE_BY_GAMEOVER_RESTORE:
        if (!IsStorageIdle()) {
            break;
        }
        if (revert) {
            save::g_Manager->m_Pouch->revertTemp();
        } else if (save::g_Manager->m_Pouch->m_HasTemp) {
            pouch::g_Switch->keepGlobal(gsFlags, gfFlags);
            save::g_Manager->m_Pouch->revertTemp();
            pouch::g_Switch->restoreGlobal();
            save::g_Manager->m_Pouch->save(save::data::Pouch::SLOT_TEMP, nullptr);
        }
        step++;
        break;
    case SAVE_BY_GAMEOVER_DONE:
        if (!IsStorageIdle()) {
            break;
        }
        pouch::g_PouchData->playTime = playTime;
        as::Context::current()->done();
        return;
    default:
        break;
    }
    as::Context::running()->wait();
}

/** Takes the pouch back to what the last save read. */
static void Revert() {
    save::g_Manager->m_Pouch->revert();
    as::Context::current()->done();
}

/** The script API. */
static as::RegisterNamespace s_Namespace("save");
static as::RegisterGlobalFunction s_Save("save", asFUNCTION(Save), "void Save()");
static as::RegisterGlobalFunction s_SaveByGameover("save", asFUNCTION(SaveByGameover), "void SaveByGameover(array<string>& gs_flags, array<string>& gf_flags, bool revert)");
static as::RegisterGlobalFunction s_Revert("save", asFUNCTION(Revert), "void Revert()");
