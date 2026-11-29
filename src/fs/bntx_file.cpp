// fs::BntxFile: a texture archive (.bntx), registered with the graphics code by its setup.

#include "fs/gfx_file.h"
#include "gfx/manager.h"

namespace gfx {
// The archive's registration with the graphics code (0x7100250240) and its removal by the manager
// (0x710030d6c8).
void RegisterTextureFile(nn::gfx::ResTextureFile* file);
}  // namespace gfx

namespace fs {

// 0x7100233e94 (deleting: 0x7100233f7c)
BntxFile::~BntxFile() {
    if (getData() != nullptr && isFlag(FLAG_REGISTERED)) {
        nn::gfx::ResTextureFile* file = nn::gfx::ResTextureFile::ResCast(getData());
        gfx::g_Manager->unregisterTextureFile(file);
        // TODO: the inlined part of ResTextureFile::Finalize (each texture's view and texture, then
        // the memory pool).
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
