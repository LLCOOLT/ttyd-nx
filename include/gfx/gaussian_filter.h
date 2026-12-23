#pragma once

// gfx::GaussianFilter (name from its constructor's RTTI lambda): the separable Gaussian blur that
// gfx::DepthShadowObj blurs its shadow maps with: a compute shader ("filter"/"gaussianFilter_cs")
// per blur type and phase. Member names are invented (NAME_PROVENANCE.md).

#include <cmath>
#include <memory>

#include "gfx/shader.h"
#include "gfx/tile_based_obj.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/util/util_MathTypes.h"
#include "types.h"

namespace gfx {

class Manager;

class GaussianFilter {
public:
    // The "type" option values of "gaussianFilter_cs" (the blur sizes, provisional).
    static const s32 TYPE_COUNT = 6;
    // The "phase" option values the constructor builds programs for.
    static const s32 PHASE_COUNT = 3;
    static const s32 WEIGHT_COUNT = 12;

    // One program of "gaussianFilter_cs" per type (0x60 bytes; its destructor is 0x71009d496c).
    struct ShaderSet {
        std::shared_ptr<Shader> m_Shaders[TYPE_COUNT];
    };

    // The constant buffer of a pass (0x114 bytes; field names invented).
    struct Params {
        f32 m_Weights[WEIGHT_COUNT];         // 0x00
        nn::util::Float4 m_WeightVecs[WEIGHT_COUNT];  // 0x30: each weight in x
        f32 m_TexelStep[2];                  // 0xf0: one texel across the pass's direction
        f32 m_InvSize[2];                    // 0xf8
        s32 m_Spread;                        // 0x100: the sampling count
        s32 m_Radius;                        // 0x104
        f32 m_Param108;                      // 0x108
        f32 m_Param10c;                      // 0x10c
        f32 m_Scale;                         // 0x110
    };

    explicit GaussianFilter(Manager& manager);  // 0x71009d414c
    ~GaussianFilter();                          // 0x71009d4788

    // Rewrites both passes' constants for a `width` x `height` source (0x71009d4b00).
    void updateParams(f32 width, f32 height);
    // Sets the radius of the first and of the last pass, given as floats (only inlined copies exist;
    // provisional name).
    void setRadii(f32 radius, f32 lateRadius) {
        m_Radius = static_cast<s32>(radius);
        m_LateRadius = static_cast<s32>(lateRadius);
    }
    // Fills the weights: a Gaussian of height `intensity` and falloff `bias`, sampled at `count`
    // steps from the middle and scaled to a sum of 1 over both sides (only inlined copies exist;
    // provisional name).
    void setWeights(s32 count, f32 intensity, f32 bias) {
        for (s32 i = 0; i < WEIGHT_COUNT; i++) {
            m_Weights[i] = 0.0f;
        }
        m_Param3d0 = intensity;
        m_Param3d4 = bias;
        m_Spread = count;
        if (count > 0) {
            f32 sum = 0.0f;
            for (s32 i = 0; i < count; i++) {
                f32 x = bias * static_cast<f32>(i);
                f32 weight = intensity * std::exp(x * -x);
                m_Weights[i] = weight;
                sum += i == 0 ? weight : weight + weight;
            }
            f32 scale = 1.0f / sum;
            for (s32 i = 0; i < count; i++) {
                m_Weights[i] *= scale;
            }
        }
    }
    // Loads the program of the pixel shader for the option values given, in the options' order (only
    // inlined copies exist; provisional name).
    void loadProgram(CommandBuffer& buffer, s32 type, s32 phase, bool usesRangeCheck, bool usesDistanceFade,
                     bool usesHalfBlur) const;
    // Runs the compute blur of type `type` from `source` (texture 1) and `sourceB` (texture 2)
    // into the work texture, then binds the result to texture 3 of the vertex stage
    // (0x71009d4de8).
    void blur(CommandBuffer& buffer, s32 type, nn::gfx::DescriptorSlot source, nn::gfx::DescriptorSlot sourceB);

    ShaderSelector m_Selector;           // 0x000: "filter"/"gaussianFilter"
    ShaderSet m_SpareShaders;            // 0x038: not filled by the constructor
    // The shaders of each "phase" (separate members: main's destructor destroys them without an
    // array's base address).
    ShaderSet m_Phase0;                  // 0x098
    ShaderSet m_Phase1;                  // 0x0f8
    ShaderSet m_Phase2;                  // 0x158: the last one, blur's
    util::TextureSet m_Work;             // 0x1b8: 1 x 1, R16G16B16A16 float, mip images registered
    // Bound to slot 4 of the pixel and compute stages by gfx::DepthShadowObj's blur passes.
    UniformBuffer m_ParamBuffer;      // 0x250
    UniformBuffer m_LateParamBuffer;  // 0x2f0: for the last pass
    f32 m_Weights[WEIGHT_COUNT];      // 0x390
    s32 m_Spread;                     // 0x3c0: the blur sampling count its users store
    s32 m_Radius = 4;                 // 0x3c4: of the first pass
    s32 m_LateRadius = 8;             // 0x3c8: of the last pass
    f32 m_LateScale = 1.0f;           // 0x3cc
    f32 m_Param3d0;                   // 0x3d0
    f32 m_Param3d4;                   // 0x3d4
};
static_assert(sizeof(GaussianFilter) == 0x3d8, "GaussianFilter layout");
static_assert(offsetof(GaussianFilter, m_LateParamBuffer) == 0x2f0, "GaussianFilter layout");
static_assert(offsetof(GaussianFilter, m_Param3d4) == 0x3d4, "GaussianFilter layout");
static_assert(sizeof(GaussianFilter::ShaderSet) == 0x60, "GaussianFilter::ShaderSet layout");
static_assert(sizeof(GaussianFilter::Params) == 0x114, "GaussianFilter::Params layout");
static_assert(offsetof(GaussianFilter::Params, m_Scale) == 0x110, "GaussianFilter::Params layout");

}  // namespace gfx
