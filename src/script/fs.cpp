// The script namespace `fs`: file preloading and the file cache.

#include <functional>
#include <mutex>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "script/game.h"
#include "wld/fld/manager.h"

// The field leaves the CPU boost off.
static void DisableCpuBoost() {
    wld::fld::g_Manager->m_DisableCpuBoost = true;
    as::Context::current()->done();
}

// The maps linked to the current one are no longer loaded ahead.
static void DisableAutoPreLoad() {
    fs::g_Manager->m_AutoPreLoad = false;
    as::Context::current()->done();
}

static void EnableAutoPreLoad() {
    fs::g_Manager->m_AutoPreLoad = true;
    as::Context::current()->done();
}

// Loads the files of the map `mapId` ahead of use, with its object placements.
static void PreLoad(const as::string& mapId) {
    fs::g_Manager->preLoad(mapId.c_str(), true, false, false);
    as::Context::current()->done();
}

static void PreLoadDetail(const as::string& mapId, bool cludeDispos, bool cludeScript, bool decomped) {
    fs::g_Manager->preLoad(mapId.c_str(), cludeDispos, cludeScript, decomped);
    as::Context::current()->done();
}

// Loads the file `path` ahead of use.
static void PreLoadFile(const as::string& path) {
    fs::g_Manager->preLoadFile(path.c_str(), std::function<void(fs::CacheFile*)>(), &fs::g_Memory);
    as::Context::current()->done();
}

static void PreLoadFileDecomped(const as::string& path) {
    fs::g_Manager->preLoadFileDecomped(path.c_str(), std::function<void(fs::CacheFile*)>(), &fs::g_Memory);
    as::Context::current()->done();
}

// Turns the file cache off or on; the cache starts over either way.
static void DisableCache() {
    {
        fs::Manager* manager = fs::g_Manager;
        std::lock_guard<nn::os::ReaderWriterLock> lock(manager->m_CacheLock);
        manager->m_CacheEnabled = false;
    }
    fs::g_Manager->resetCache();
    as::Context::current()->done();
}

static void EnableCache() {
    {
        fs::Manager* manager = fs::g_Manager;
        std::lock_guard<nn::os::ReaderWriterLock> lock(manager->m_CacheLock);
        manager->m_CacheEnabled = true;
    }
    fs::g_Manager->resetCache();
    as::Context::current()->done();
}

// The script API.
static as::RegisterNamespace s_Namespace("fs");
static as::RegisterGlobalFunction s_DisableCpuBoost("fs", asFUNCTION(DisableCpuBoost), "void DisableCpuBoost()");
static as::RegisterGlobalFunction s_DisableAutoPreLoad("fs", asFUNCTION(DisableAutoPreLoad), "void DisableAutoPreLoad()");
static as::RegisterGlobalFunction s_EnableAutoPreLoad("fs", asFUNCTION(EnableAutoPreLoad), "void EnableAutoPreLoad()");
static as::RegisterGlobalFunction s_PreLoad("fs", asFUNCTION(PreLoad), "void PreLoad(const string& map_id)");
static as::RegisterGlobalFunction s_PreLoadDetail("fs", asFUNCTION(PreLoadDetail), "void PreLoadDetail(const string& map_id, bool include_dispos, bool include_script, bool decomped)");
static as::RegisterGlobalFunction s_PreLoadFile("fs", asFUNCTION(PreLoadFile), "void PreLoadFile(const string& path)");
static as::RegisterGlobalFunction s_PreLoadFileDecomped("fs", asFUNCTION(PreLoadFileDecomped), "void PreLoadFileDecomped(const string& path)");
static as::RegisterGlobalFunction s_DisableCache("fs", asFUNCTION(DisableCache), "void DisableCache()");
static as::RegisterGlobalFunction s_EnableCache("fs", asFUNCTION(EnableCache), "void EnableCache()");
