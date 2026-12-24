// wld::res::ResLight, the light settings of a map or map object, and the type nodes of all resource classes.

#include "wld/res/res_light.h"
#include "get_as.h"
#include "wld/res/res_file.h"
#include "wld/res/res_model.h"
#include "wld/res/res_script.h"
#include "wld/res/res_texture.h"

#include <string.h>

#include "fs/manager.h"
#include "fs/memory.h"

namespace wld {
namespace res {

ResLight::~ResLight() {
    ResLight::unload();
}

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

bool ResLight::isLoaded() const {
    return m_File->isFlag(fs::File::FLAG_READY);
}

/** The classes' nodes in the type tree. */
const ResType* ResFile::getType() const {
    return GetResType<ResFile>();
}
const ResType* ResModel::getType() const {
    return GetResType<ResModel>();
}
const ResType* ResTexture::getType() const {
    return GetResType<ResTexture>();
}
const ResType* ResElf::getType() const {
    return GetResType<ResElf>();
}
const ResType* ResScript::getType() const {
    return GetResType<ResScript>();
}
const ResType* ResLight::getType() const {
    return GetResType<ResLight>();
}

// The handle's typed lookup for the classes but ResScript (res_script.cpp).
// Kept (possibly original): instantiated here, where the game has the code.
template ResModel* ResHandle::getAs<ResModel>() const;
template ResTexture* ResHandle::getAs<ResTexture>() const;
template ResLight* ResHandle::getAs<ResLight>() const;
template ResElf* ResHandle::getAs<ResElf>() const;
template ResFile* ResHandle::getAs<ResFile>() const;

}  // namespace res
}  // namespace wld
