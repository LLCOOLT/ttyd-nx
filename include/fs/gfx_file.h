#pragma once

// fs::GfxFile: a file whose data the GPU reads (textures, models, shaders). It is ready only after
// _setupTask has registered it with the graphics code on the main thread, and releasing it waits
// until the GPU is done with the frame. Subclasses: fs::BntxFile, fs::ResFile, fs::LightResFile.

#include "fs/file.h"

namespace fs {

class GfxFile : public File {
public:
    GfxFile(Manager* manager, const char* name, nn::MemoryResource* memory) : File(manager, name, memory) {}
    ~GfxFile() override;  // 0x7100234040 (deleting); the complete destructor is File's

    bool _isGpuResource() override;  // 0x7100234030
    bool _needsSetup() override;     // 0x7100234038
};

}  // namespace fs
