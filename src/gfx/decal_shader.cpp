// gfx::DecalShader::select. It has a file of its own, which decides when it is inlined into the decal
// renderers' draws.

#include "gfx/decal_renderer.h"

namespace gfx {

namespace {

/** `value`: the two tests always agree, whatever `token` is. */
// FAKE: they fold only once the loop below is unrolled. Until then Reassociate ranks `value` above the loaded
// factors and keeps the original's operand order.
inline s32 FoldAfterUnroll(s32 value, size_t token) {
    return value ^ (__builtin_constant_p(token) ^ __builtin_constant_p(token + 1));
}

}  // namespace

/** The same for a vector of option values. */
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
