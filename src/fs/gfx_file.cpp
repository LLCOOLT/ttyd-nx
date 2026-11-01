#include "fs/gfx_file.h"

namespace fs {

GfxFile::~GfxFile() {}

bool GfxFile::_isGpuResource() { return true; }

bool GfxFile::_needsSetup() { return true; }

}  // namespace fs
