// wld::res::ResTexture, a texture file.

#include "wld/res/res_texture.h"

#include <string.h>

#include "fs/manager.h"
#include "fs/memory.h"

namespace wld {
namespace res {

ResTexture::~ResTexture() {
    ResTexture::unload();
}

void ResTexture::load(const char* path) {
    strcpy(m_Name, path);
    m_File = fs::g_Manager->open<fs::BntxFile>(path, &fs::g_Memory);
}

void ResTexture::loadNow(const char* path) {
    strcpy(m_Name, path);
    m_File = fs::g_Manager->openNow<fs::BntxFile>(path, &fs::g_Memory);
}

void ResTexture::unload() {
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
        m_File = nullptr;
    }
}

bool ResTexture::isLoaded() const {
    return m_File->isFlag(fs::File::FLAG_READY);
}

}  // namespace res
}  // namespace wld
