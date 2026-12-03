// wld::res::ResModel (0x71003f9b20).

#include "wld/res/res_model.h"

#include <string.h>

#include "fs/manager.h"
#include "fs/memory.h"

namespace wld {
namespace res {

ResModel::~ResModel() { ResModel::unload(); }

// FAKE: noinline (docs/FAKES.md): main calls it out of line from Res::Manager::load<ResModel> and loadModels.
__attribute__((noinline)) void ResModel::load(const char* path) {
    strcpy(m_Name, path);
    m_File = fs::g_Manager->open(path, &fs::g_Memory);
}

void ResModel::loadNow(const char* path) {
    strcpy(m_Name, path);
    m_File = fs::g_Manager->openNow(path, &fs::g_Memory);
}

void ResModel::unload() {
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
        m_File = nullptr;
    }
}

bool ResModel::isLoaded() const { return m_File->isFlag(fs::File::FLAG_READY); }

}  // namespace res
}  // namespace wld
