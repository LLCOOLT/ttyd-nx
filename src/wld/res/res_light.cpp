// wld::res::ResLight (0x71003fa8f0).

#include "wld/res/res_light.h"

#include <string.h>

#include "fs/manager.h"
#include "fs/memory.h"

namespace wld {
namespace res {

ResLight::~ResLight() { ResLight::unload(); }

void ResLight::load(const char* path) {
    strcpy(m_Name, path);
    m_File = fs::g_Manager->open<fs::LightResFile>(path, &fs::g_Memory);
}

void ResLight::loadNow(const char* path) {
    strcpy(m_Name, path);
    m_File = fs::g_Manager->openNow<fs::LightResFile>(path, &fs::g_Memory);
}

void ResLight::unload() {
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
        m_File = nullptr;
    }
}

bool ResLight::isLoaded() const { return m_File->isFlag(fs::File::FLAG_READY); }

}  // namespace res
}  // namespace wld
