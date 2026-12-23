#pragma once

// A second form of nn::g3d::ResShaderArchive::FindShadingModel for the shader loaders.

#include "nn/g3d/g3d_ResShader.h"
#include "types.h"

namespace gfx {

// FAKE: main inlines the out-of-line ResShaderArchive::FindShadingModel (0x710024fdc8,
// default_obj.cpp), whose array load stays behind the index test. The header's const inline lets
// SimplifyCFG hoist it (a dereferenceable `this`), and MachineCSE then shares the zero-length
// compare. This copy reads the archive through a mirror of its first fields.
struct ShaderArchiveFields {
    u8 m_Reserved00[0x10];
    nn::g3d::ResShadingModel* m_pShadingModelArray;  // 0x10
    const nn::util::ResDic* m_pShadingModelDic;      // 0x18
};
static_assert(sizeof(ShaderArchiveFields) == 0x20, "ShaderArchiveFields layout");
static_assert(offsetof(ShaderArchiveFields, m_pShadingModelDic) == 0x18, "ShaderArchiveFields layout");
// The shading model called `name` in a shader archive, null when there is none.
static inline nn::g3d::ResShadingModel* FindShadingModelOutOfLine(const nn::g3d::ResShaderArchive* archive,
                                                                  const char* name) {
    const ShaderArchiveFields* fields = reinterpret_cast<const ShaderArchiveFields*>(archive);
    if (fields->m_pShadingModelDic == nullptr) {
        return nullptr;
    }
    int index = fields->m_pShadingModelDic->FindIndex(name);
    if (index == -1) {
        return nullptr;
    }
    return &fields->m_pShadingModelArray[index];
}

}  // namespace gfx
