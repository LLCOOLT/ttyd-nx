#pragma once

// gfx::GerstnerWaveComponent: moves the vertices of a model's water shapes with a sum of four
// Gerstner waves (RTTI name). Each shape gets its own uniform buffer, and its materials' "WaveHeightFog"
// and "WaveMeshFog" user values. Member names are invented (NAME_PROVENANCE.md).

#include <vector>

#include "gfx/model_component.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "types.h"

namespace gfx {

class GerstnerWaveComponent : public ModelComponent {
public:
    static const s32 WAVE_COUNT = 4;

    // One wave, as the shader takes it (slot 2 copies the seven values into each shape's
    // uniform block).
    struct Wave {
        f32 m_Params[4];    // 0x00: not traced further
        f32 m_Direction[2]; // 0x10
        f32 m_Weight;       // 0x18
    };

    // A shape that moves with the waves (added by 0x71009554cc).
    struct Shape {
        s32 m_ShapeIndex;          // 0x00
        UniformBuffer* m_Uniform;  // 0x08: owned
        f32 m_HeightFog[7];        // 0x10: the "WaveHeightFog" values
        u8 pad_2c[0x30 - 0x2c];
        f32 m_MeshFog[5];          // 0x30: the "WaveMeshFog" values
        u8 pad_44[0x50 - 0x44];
    };

    GerstnerWaveComponent();            // 0x7100955204
    ~GerstnerWaveComponent() override;  // 0x7100955348

    // Not decompiled yet: 0x71009554cc adds a shape, slot 2 (0x7100955c10) writes the waves into
    // each shape's uniform buffer, slot 3 (0x7100955e4c) binds them.

    models::DefaultObj* m_Model = nullptr;  // 0x08
    s32 m_WaveCount = WAVE_COUNT;           // 0x10
    Wave m_Waves[WAVE_COUNT] = {
        {{0.1f, 0.5f, 0.1f, 1.5f}, {0.35f, 0.31f}, 1.0f},
        {{0.11f, 0.6f, 0.2f, 2.0f}, {0.08f, 0.6f}, 1.0f},
        {{0.12f, 0.7f, 0.3f, 2.5f}, {-0.95f, -0.74f}, 1.0f},
        {{0.13f, 0.8f, 0.4f, 3.0f}, {0.7f, -0.5f}, 1.0f},
    };  // 0x14
    std::vector<Shape> m_Shapes;  // 0x88
    util::Sampler m_Sampler;      // 0xa0
};

}  // namespace gfx
