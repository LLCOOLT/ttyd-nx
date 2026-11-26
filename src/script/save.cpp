// The script namespace `save`: saving the game.
//
// FAKE: SaveByGameover is not decompiled yet: it is only declared, with hidden visibility
// (HIDDEN), and data/lto_symbols.txt gives it a stand-in: the registration record takes its
// address with adrp/add, as from this file.

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "save/data/pouch.h"
#include "save/manager.h"
#include "script/game.h"

#define HIDDEN __attribute__((visibility("hidden")))

// Saves the game in the current slot; the call ends when the save thread is done.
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

HIDDEN void SaveByGameover(CScriptArray& gsFlags, CScriptArray& gfFlags, bool revert);

// Takes the pouch back to what the last save read.
static void Revert() {
    save::g_Manager->m_Pouch->revert();
    as::Context::current()->done();
}

// The script API.
static as::RegisterNamespace s_Namespace("save");
static as::RegisterGlobalFunction s_Save("save", asFUNCTION(Save), "void Save()");
static as::RegisterGlobalFunction s_SaveByGameover("save", asFUNCTION(SaveByGameover), "void SaveByGameover(array<string>& gs_flags, array<string>& gf_flags, bool revert)");
static as::RegisterGlobalFunction s_Revert("save", asFUNCTION(Revert), "void Revert()");
