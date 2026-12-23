#pragma once

// gfx::Env2dObj (RTTI names): the environment constants of the 2D layers, three sets in the
// layout of gfx::EnvObj's, each with its IBL textures. Member names are invented after EnvObj's
// (NAME_PROVENANCE.md).

#include <stddef.h>
#include <string>

#include "gfx/env_obj.h"
#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/util/util_MathTypes.h"
#include "gfx/util/sampler.h"
#include "nn/util/util_VectorApi.h"

namespace gfx {

class EnvObj;

class Env2dObj : public RenderObj {
public:
    static const s32 ENV_COUNT = 3;
    static const s32 IBL_COUNT = 3;

    // One set of environment constants (0xa0 bytes).
    struct Env {
        // The defaults (the light from the south-east, white, unit intensities) are member
        // initializers: main stores them in member order, before the names.
        f32 m_LightAltitude = 45.0f;  // 0x00
        f32 m_LightAzimuth = 170.0f;  // 0x04
        f32 m_ExposureBias = 0.0f;    // 0x08: written as its power of two
        u8 pad_0c[0x10 - 0x0c];
        nn::util::Vector3fType m_LightColor = nn::util::MakeVector3fType(1.0f, 1.0f, 1.0f);  // 0x10: written times pi
        // The ambient (x), metal specular ambient (y) and diffuse IBL (z) intensities, each
        // written to all three channels of its constant.
        nn::util::Vector3fType m_Intensities = nn::util::MakeVector3fType(1.0f, 1.0f, 1.0f);  // 0x20
        nn::util::Float4 m_Params = {0.0f, 0.0f, 0.0f, 0.0f};  // 0x30: copied to the constants as they are (not traced)
        std::string m_IblNames[IBL_COUNT];  // 0x40: as EnvObj's
        nn::gfx::DescriptorSlot m_IblSlots[IBL_COUNT];  // 0x88
    };

    // The constants of an environment: EnvObj's (0x1e0 bytes).
    using Constants = EnvObj::Constants;

    explicit Env2dObj(Manager& manager);  // 0x71009ef2b4
    ~Env2dObj() override;                 // 0x71009ef9f0
    // Hands the object to the manager's delayed deletion (0x71009f0258).
    bool destroy() override;
    // Writes the three environments (0x71009efd48).
    void calc() override;
    // Binds the first environment's constants and textures (0x71009effec).
    void draw(CommandBuffer& buffer) override;
    // Events 2 and 8 look the IBL textures up again, 9 clears their names (0x71009f0658).
    bool onEvent(s32 event, const void* arg) override;

    // Writes environment `index` into its constants, over a copy of m_Base's when there is one
    // (0x71009efd8c).
    void apply(s32 index, const Env& env);
    // Binds the IBL textures of `env` to slots 13, 30 and 28 (0x71009f011c; also
    // Env2dComponent's).
    void setTextures(CommandBuffer& buffer, const Env& env);
    // Binds the constants of environment `index` at slot 0 of every stage (inlined everywhere;
    // Env2dComponent's copies are inlined at link time, after their tail calls were marked).
    void bindConstants(CommandBuffer& buffer, s32 index) const;
    // Looks IBL texture `index` of `env` up by its name; an empty name takes the specular one's,
    // the diffuse one with "Diffuse-CC" for "Specular-CC" (0x71009f0320; as
    // EnvObj::setIblTexture).
    void setIblTexture(Env& env, s32 index);

    EnvObj* m_Base;                         // 0x598: whose constants each environment starts from
    UniformBuffer m_Uniforms[ENV_COUNT];    // 0x5a0: Constants
    Env m_Envs[ENV_COUNT];                  // 0x780
    nn::util::Vector3fType m_LightDirection;  // 0x960: of the environment written last
    u8 pad_970[0x980 - 0x970];
    util::Sampler m_Sampler;                 // 0x980
    nn::gfx::DescriptorSlot m_PreDfgSlot;    // 0xa00: the "PreDFG" texture, bound to slot 31
    nn::gfx::Sampler m_SecondSampler;        // 0xa08: not initialized by the constructor
    nn::gfx::DescriptorSlot m_SecondSamplerSlot;  // 0xa80
};
static_assert(sizeof(Env2dObj) == 0xa90, "Env2dObj layout");
static_assert(offsetof(Env2dObj, m_Base) == 0x598, "Env2dObj layout");
static_assert(offsetof(Env2dObj, m_SecondSamplerSlot) == 0xa80, "Env2dObj layout");
static_assert(sizeof(Env2dObj::Env) == 0xa0, "Env2dObj::Env layout");
static_assert(offsetof(Env2dObj::Env, m_IblSlots) == 0x88, "Env2dObj::Env layout");

}  // namespace gfx
