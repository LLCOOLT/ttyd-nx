#pragma once

// gfx::LasStarPlaneComponent (RTTI name): the star planes of a model playing animation "C1".
// initialize samples the "emission" of each plane's material over every frame of the animation
// into a table the shader reads with the frame; the planes draw the "Cmn_las_StarTileA1_FM"
// texture. Member names are invented (NAME_PROVENANCE.md).

#include <array>
#include <map>
#include <vector>

#include "gfx/model_component.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Sampler.h"
#include "types.h"

namespace gfx {

class LasStarPlaneComponent : public ModelComponent {
public:
    // Its key in ModelObj::m_Components (DefaultObj::_createComponents).
    static const u16 KIND = 0x3a;
    static const s32 PLANE_COUNT = 8;
    static const s32 FRAME_COUNT = 256;

    // A plane: its emission by frame (-1 past the animation), its texture and its constants.
    struct Plane {
        Plane() : m_UniformIndex(-1) {}
        f32 m_Emission[FRAME_COUNT];          // 0x000
        nn::gfx::DescriptorSlot m_Texture;    // 0x400
        s32 m_UniformIndex;                   // 0x408: of m_Uniforms
    };

    // The constants of a plane (0x414 bytes, constant buffer slot 11).
    struct Constants {
        f32 m_Emission[FRAME_COUNT / 4][4];  // 0x000: a float4 per four frames
        f32 m_Frame;                  // 0x400
        f32 m_FrameCount;             // 0x404
        f32 m_MinEmission;            // 0x408
        f32 m_MaxEmission;            // 0x40c
        f32 m_IsEnabled;              // 0x410: 1 or 0
    };

    LasStarPlaneComponent();             // 0x71009f1fd4
    ~LasStarPlaneComponent() override;   // 0x71009f21c0
    // Writes the emission table and the frame of every plane while "C1" plays (0x71009f23a0).
    void calc() override;
    // Binds the plane's texture and constants for variant 0 (0x71009f2a14).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    // Plays "C1" and samples the planes' emission over its frames (0x71009f2b34; name invented,
    // called by DefaultObj::_createComponents).
    void initialize(models::DefaultObj* model);
    // Adds shape `shapeIndex` as a plane (0x71009f365c; name invented).
    void addShape(s32 shapeIndex);

    std::vector<s32> m_Shapes;            // 0x08
    std::map<s32, Plane> m_Planes;        // 0x20: by shape index
    std::array<UniformBuffer, PLANE_COUNT> m_Uniforms;  // 0x38
    models::DefaultObj* m_Model = nullptr;  // 0x538
    util::Sampler m_Sampler;               // 0x540
    bool m_IsReady = false;    // 0x5c0: the animation, the texture and the planes were found
    bool m_IsActive = false;   // 0x5c1: ready and "C1" playing
    f32 m_FrameCount = 0.0f;   // 0x5c4
    s32 m_UniformCount = 0;    // 0x5c8: of m_Uniforms initialized
    f32 m_MinEmission;         // 0x5cc
    f32 m_MaxEmission;         // 0x5d0
};
static_assert(sizeof(LasStarPlaneComponent) == 0x5d8, "LasStarPlaneComponent layout");
static_assert(offsetof(LasStarPlaneComponent, m_Shapes) == 0x8, "LasStarPlaneComponent layout");
static_assert(offsetof(LasStarPlaneComponent, m_IsReady) == 0x5c0, "LasStarPlaneComponent layout");
static_assert(offsetof(LasStarPlaneComponent, m_MaxEmission) == 0x5d0, "LasStarPlaneComponent layout");
static_assert(sizeof(LasStarPlaneComponent::Plane) == 0x410, "LasStarPlaneComponent::Plane layout");
static_assert(offsetof(LasStarPlaneComponent::Plane, m_UniformIndex) == 0x408, "LasStarPlaneComponent::Plane layout");
static_assert(sizeof(LasStarPlaneComponent::Constants) == 0x414, "LasStarPlaneComponent::Constants layout");
static_assert(offsetof(LasStarPlaneComponent::Constants, m_IsEnabled) == 0x410,
              "LasStarPlaneComponent::Constants layout");

}  // namespace gfx
