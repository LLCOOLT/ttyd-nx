#pragma once

// gfx::GIVolumes: the volumes of global illumination, kept in 1x1x1 volume textures that the GPU
// accumulates into, with the constant buffers that clear them. Member names are invented.

#include <memory>

#include "gfx/render_obj.h"
#include "gfx/texture.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "types.h"

namespace gfx {

/** The volume textures of the global illumination, and the shadow of the light probes. */
class GIVolumes : public RenderObj {
public:
    static const s32 VOLUME_COUNT = 4;

    explicit GIVolumes(Manager& manager);
    ~GIVolumes() override;

    /** Hands the object to the manager's delayed deletion. */
    bool destroy() override;
    /** Clears the volumes when a reset was asked for. */
    void calc() override;
    void draw(CommandBuffer& buffer) override;
    /** EVENT_RESET_SCRIPT_SETTINGS and EVENT_LIGHT_PROBES_LOADED ask for the volumes to be cleared. */
    bool onEvent(s32 event, const void* arg) override;
    /**
     * Applies the volumes' probe shadow (wld::GfxObj hands it to the "ApplyProbeShadow" and
     * "AR_ApplyProbeShadow" render objects).
     */
    void applyProbeShadow(CommandBuffer& buffer);

    u64 reserved_598[2] = {};                         // 0x598: the scene and its 3D camera; nothing reads them
    UniformBuffer m_VolumeBuffers[VOLUME_COUNT];       // 0x5a8
    std::unique_ptr<Texture> m_Volumes[VOLUME_COUNT];  // 0x828
    UniformBuffer m_WeightBuffer;                      // 0x848
    std::unique_ptr<Texture> m_Weight;                 // 0x8e8
    UniformBuffer m_DefaultWeightBuffer;               // 0x8f0: holds 1.0 (half precision)
    std::unique_ptr<Texture> m_DefaultWeight;          // 0x990
    util::Sampler m_LinearSampler;                     // 0x998
    util::Sampler m_PointSampler;                      // 0xa18
    util::Sampler m_VolumeSampler;                     // 0xa98
    s32 m_ResetRequest = 0;                            // 0xb18
    bool m_IsDirty = false;                            // 0xb1c
};
static_assert(sizeof(GIVolumes) == 0xb20, "GIVolumes layout");
static_assert(offsetof(GIVolumes, m_VolumeBuffers) == 0x5a8, "GIVolumes layout");
static_assert(offsetof(GIVolumes, m_DefaultWeight) == 0x990, "GIVolumes layout");
static_assert(offsetof(GIVolumes, m_IsDirty) == 0xb1c, "GIVolumes layout");

}  // namespace gfx
