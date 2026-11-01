#pragma once

// gfx::Manager, the renderer's owner of the nn::gfx device and the shared resources (RTTI names
// the class; its layout is only mapped where decompiled code reads it).

#include "nn/gfx/gfx_Device.h"
#include "types.h"

namespace gfx {

class Manager {
public:
    nn::gfx::Device m_Device;  // 0x0000
};

// The manager in use (0x7102504d88). Defined in a unit not decompiled yet.
extern Manager* g_Manager;

}  // namespace gfx
