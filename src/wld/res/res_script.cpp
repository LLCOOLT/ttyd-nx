// wld::res::ResScript (0x71003fa458) and the field's common resources (wld::res::Manager::loadCommon).

#include "wld/res/res_script.h"

#include <string.h>

#include "as/context.h"
#include "as/manager.h"
#include "nn/os/os_Thread.h"
#include "nn/os/os_Tick.h"
#include "get_as.h"
#include "wld/res/manager.h"

namespace wld {
namespace res {

ResScript::~ResScript() { ResScript::unload(); }

// FAKE: noinline (docs/FAKES.md): main keeps ResScript::load and loadNow out of line from Manager::load<ResScript>.
__attribute__((noinline)) void ResScript::load(const char* path) { load(path, false, false); }

__attribute__((noinline)) void ResScript::loadNow(const char* path) {
    strcpy(m_Name, path);
    m_Script = as::g_Manager->openScriptNow(path, false, false);
    while (!as::g_Manager->buildScript(m_Script, false)) {
        nn::os::SleepThread(nn::TimeSpan::FromMilliSeconds(1));
    }
}

void ResScript::unload() {
    if (m_Script.get() != nullptr) {
        as::g_Manager->releaseScript(m_Script);
        m_Script.reset();
    }
}

bool ResScript::isLoaded() const {
    if (m_Script.get() == nullptr) {
        return false;
    }
    if (!as::g_Manager->loadScript(m_Script)) {
        return false;
    }
    if (!as::g_Manager->buildScript(m_Script, false)) {
        return false;
    }
    return m_Script->m_Built;
}

}  // namespace res

namespace btl {
namespace data {
// Loads the battle data modules (0x71004db670) and the resources of a group of the battle
// resource table (0x71004e25f0).
void LoadData();
void LoadResources(const char* group);
}  // namespace data
}  // namespace btl

namespace res {

void Manager::loadCommon() {
    if (m_CommonLoaded) {
        return;
    }
    btl::data::LoadData();
    pushCategory(8);
    btl::data::LoadResources("FieldCommon");
    g_ResManager->load<ResScript>("contents:/script/wld/fld/evt/evt_title.bin", false, true);
    popCategory();
    m_CommonLoaded = true;
}

const ResType* ResScript::getType() const { return GetResType<ResScript>(); }

template ResScript* ResHandle::getAs<ResScript>() const;

}  // namespace res
}  // namespace wld
