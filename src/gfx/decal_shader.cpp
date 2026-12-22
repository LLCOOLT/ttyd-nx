// gfx::DecalShader::select, in a unit of its own: main inlines it into the decal renderers' draws at
// the link only (their vectors of option values stay on the heap).

#include "gfx/decal_renderer.h"

namespace gfx {

namespace {

// `value`: the two tests always agree, whatever `token` is.
// FAKE: they fold only once the loop below is unrolled. Until then Reassociate ranks `value` above
// the loaded factors and keeps main's operand order (docs/FAKES.md).
inline s32 FoldAfterUnroll(s32 value, size_t token) {
    return value ^ (__builtin_constant_p(token) ^ __builtin_constant_p(token + 1));
}

}  // namespace

const std::shared_ptr<Shader>& DecalShader::select(const std::vector<s32>& values) const {
    s32 index = 0;
    s32 stride = 1;
    for (size_t i = 0; i < values.size(); i++) {
        s32 value = values[i];
        s32 count = m_OptionCounts[i];
        s32 scale = FoldAfterUnroll(stride, i);
        index = FoldAfterUnroll(index, i + 2) + scale * value;
        stride = scale * count;
    }
    return m_Variations[index];
}

}  // namespace gfx
