#pragma once

// gfx::util's access to the shader parameters of a material.

#include "nn/g3d/g3d_MaterialObj.h"
#include "types.h"

namespace gfx {
namespace util {

/** The value of shader parameter `index` of `material`, as the material holds it for the shader. */
template <class T>
inline const T& GetSourceParam(nn::g3d::MaterialObj* material, s32 index) {
    const nn::g3d::ResShaderParam* param = material->GetResource()->GetShaderParam(index);
    return *reinterpret_cast<const T*>(static_cast<const u8*>(material->GetSrcParam()) + param->GetSrcOffset());
}

}  // namespace util
}  // namespace gfx
