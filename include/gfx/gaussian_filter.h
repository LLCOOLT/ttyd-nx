#pragma once

// gfx::GaussianFilter (name from its constructor's RTTI lambda): the separable Gaussian blur that
// gfx::DepthShadowObj blurs its shadow maps with. Not decompiled yet; only the constant buffer
// its users bind is mapped (NAME_PROVENANCE.md).

#include "gfx/uniform_buffer.h"
#include "types.h"

namespace gfx {

class Manager;

class GaussianFilter {
public:
    explicit GaussianFilter(Manager& manager);  // 0x71009d414c
    ~GaussianFilter();                          // 0x71009d4788

    u8 pad_000[0x250];
    // Bound to slot 4 of the pixel and compute stages by gfx::DepthShadowObj's blur passes.
    UniformBuffer m_ParamBuffer;      // 0x250
    UniformBuffer m_LateParamBuffer;  // 0x2f0: for the last pass
    u8 pad_390[0x3d8 - 0x390];
};

}  // namespace gfx
