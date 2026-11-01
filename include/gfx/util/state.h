#pragma once

// Helpers that build nn::gfx state objects: a default description, adjusted by a caller's
// function (std::function<void(nn::gfx::DepthStencilStateInfo&)> in main's RTTI), then the state.
// Only inlined copies exist; the names are invented (NAME_PROVENANCE.md).

#include <functional>

#include "gfx/manager.h"
#include "nn/gfx/gfx_DepthStencilState.h"

namespace gfx {
namespace util {

// Builds `state` from a depth test (less, with writes) changed by `setup`.
inline void InitializeDepthStencilState(nn::gfx::DepthStencilState* state,
                                        const std::function<void(nn::gfx::DepthStencilStateInfo&)>& setup) {
    nn::gfx::DepthStencilStateInfo info = {};
    info.SetDefault();
    info.SetDepthTestEnabled(true);
    info.SetDepthWriteEnabled(true);
    info.SetDepthComparisonFunction(nn::gfx::ComparisonFunction_Less);
    if (setup) {
        setup(info);
    }
    state->Initialize(&g_Manager->m_Device, info);
}

}  // namespace util
}  // namespace gfx
