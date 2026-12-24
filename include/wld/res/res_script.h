#pragma once

// A script module of the world (wld::res::ResScript).

#include <stddef.h>
#include <string.h>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/script.h"
#include "wld/res/res.h"

// Kept (possibly original): instantiated in another file, as in the game.
extern template class util::Handle<wld::res::Res>;

namespace wld {
namespace res {

/** A script module. */
class ResScript : public Res {
public:
    ~ResScript() override;

    const ResType* getType() const override;
    /** The script named by the path, loaded in the background (with both flags false). */
    // FAKE: noinline: the game calls it, where the compiler would copy it into the callers.
    __attribute__((noinline)) void load(const char* path) override;
    /** The same with the script's m_Persistent and m_GlobalSearch (wld::res::Manager::load). */
    void load(const char* path, bool persistent, bool globalSearch) {
        strcpy(m_Name, path);
        m_Script = as::g_Manager->openScript(path, persistent, globalSearch);
    }
    /**
     * Reads the script `path` at once, with its m_Persistent and m_GlobalSearch, but does not build it
     * (wld::res::Manager::loadNow).
     */
    void loadNow(const char* path, bool persistent, bool globalSearch) {
        strcpy(m_Name, path);
        m_Script = as::g_Manager->openScriptNow(path, persistent, globalSearch);
    }
    /** Loads the script `path` and builds it before it returns. */
    // FAKE: noinline: the game calls it, where the compiler would copy it into the callers.
    __attribute__((noinline)) void loadNow(const char* path) override;
    /** Drops the resource's use of the script. */
    void unload() override;
    /** Loads and builds the script as far as it can; true once it is built. */
    bool isLoaded() const override;

    /** A new handle to the script. */
    as::ScriptHandle getScript() const { return as::ScriptHandle(m_Script.get()); }

    as::ScriptHandle m_Script;  // 0x128
};
static_assert(sizeof(ResScript) == 0x140, "ResScript layout");
static_assert(offsetof(ResScript, m_Script) == 0x128, "ResScript layout");

// Kept (possibly original): instantiated in src/wld/res/manager.cpp only (see res.h).
extern template const ResType* GetResType<ResScript>();

}  // namespace res
}  // namespace wld
