// fs::BntxFile: a texture archive (.bntx), registered with the graphics code by its setup.

#include "fs/gfx_file.h"
#include "gfx/manager.h"
#include "gfx/util/texture.h"
#include "nn/gfx/gfx_CommandBuffer.h"

namespace fs {

/** A texture file called `name` that has not been read. */
BntxFile::BntxFile(Manager* manager, const char* name, nn::MemoryResource* memory)
    : GfxFile(manager, name, memory) {}

/** Takes the textures out of the graphics manager. */
BntxFile::~BntxFile() {
    if (getData() != nullptr && isFlag(FLAG_REGISTERED)) {
        nn::gfx::ResTextureFile* file = nn::gfx::ResTextureFile::ResCast(getData());
        gfx::Manager* manager = gfx::g_Manager;
        manager->unregisterTextureFile(file);
        file->Finalize(manager->getDevice());
        offFlag(FLAG_REGISTERED);
    }
}

/** Registers the textures with the graphics code. */
void BntxFile::_setupTask() {
    if (getData() != nullptr && !isFlag(FLAG_REGISTERED)) {
        gfx::util::InitializeTextureFile(nn::gfx::ResTextureFile::ResCast(getData()));
        onFlag(FLAG_REGISTERED);
    }
    onFlag(FLAG_READY);
}

}  // namespace fs
