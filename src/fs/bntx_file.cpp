// fs::BntxFile: a texture archive (.bntx), registered with the graphics code by its setup.

#include "fs/gfx_file.h"
#include "gfx/manager.h"
#include "nn/gfx/gfx_CommandBuffer.h"

namespace gfx {
// The archive's registration with the graphics code (0x7100250240) and its removal by the manager
// (0x710030d6c8).
void RegisterTextureFile(nn::gfx::ResTextureFile* file);
}  // namespace gfx

namespace fs {

BntxFile::BntxFile(Manager* manager, const char* name, nn::MemoryResource* memory)
    : GfxFile(manager, name, memory) {}

// 0x7100233e94 (deleting: 0x7100233f7c)
BntxFile::~BntxFile() {
    if (getData() != nullptr && isFlag(FLAG_REGISTERED)) {
        nn::gfx::ResTextureFile* file = nn::gfx::ResTextureFile::ResCast(getData());
        gfx::Manager* manager = gfx::g_Manager;
        manager->unregisterTextureFile(file);
        file->Finalize(manager->getDevice());
        offFlag(FLAG_REGISTERED);
    }
}

// 0x7100233fc0
void BntxFile::_setupTask() {
    if (getData() != nullptr && !isFlag(FLAG_REGISTERED)) {
        gfx::RegisterTextureFile(nn::gfx::ResTextureFile::ResCast(getData()));
        onFlag(FLAG_REGISTERED);
    }
    onFlag(FLAG_READY);
}

}  // namespace fs
