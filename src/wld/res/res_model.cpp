// wld::res::ResModel, a model file.

#include "wld/res/res_model.h"

#include <string.h>

#include "fs/manager.h"
#include "fs/memory.h"

namespace wld {
namespace res {

ResModel::~ResModel() {
    ResModel::unload();
}

// FAKE: noinline: the game calls it, where the compiler would copy it into the callers.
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

bool ResModel::isLoaded() const {
    return m_File->isFlag(fs::File::FLAG_READY);
}

}  // namespace res
}  // namespace wld
