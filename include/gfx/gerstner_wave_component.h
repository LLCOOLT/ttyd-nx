#pragma once

// gfx::GerstnerWaveComponent: moves the vertices of a model's water shapes with a sum of four Gerstner waves.
// Each shape gets its own uniform buffer, and its bone's "WaveHeightFog" and "WaveMeshFog" user values.
// Member names are invented.

#include <vector>

#include "gfx/model_component.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "types.h"

namespace gfx {

/** Moves the water shapes of a model with a sum of four Gerstner waves. */
class GerstnerWaveComponent : public ModelComponent {
public:
    // Its key in ModelObj::m_Components.
    static const u16 KIND = 0x31;
    static const s32 WAVE_COUNT = 4;
    // The size of a shape's constants.
    static const size_t CONSTANTS_SIZE = 0xa4;

    /** A direction of the water's surface. */
    struct Direction {
        f32 m_X;
        f32 m_Y;
    };

    /**
     * One wave, as the map's "wave<n>" parameters give it ("amp", "freq", "steep", "speed", "dir_x", "dir_y",
     * "noise").
     */
    struct Wave {
        f32 m_Amplitude;       // 0x00: amp
        f32 m_Frequency;       // 0x04: freq
        f32 m_Steepness;       // 0x08: steep
        f32 m_Speed;           // 0x0c: speed
        Direction m_Direction; // 0x10: dir_x, dir_y
        f32 m_Weight;          // 0x18: noise
    };

    /** A shape that moves with the waves (added by addShape). */
    struct Shape {
        s32 m_ShapeIndex;          // 0x00
        UniformBuffer* m_Uniform;  // 0x08: owned
        // "WaveHeightFog" (7 values): values 4-6 and 3, then the colour (values 0-2).
        f32 m_HeightFog[4];        // 0x10
        f32 m_HeightFogColor[4];   // 0x20
        // "WaveMeshFog" (5 values): values 3 and 4, then the colour (values 0-2).
        f32 m_MeshFog[2];          // 0x30
        u8 pad_38[0x40 - 0x38];
        f32 m_MeshFogColor[4];     // 0x40
    };

    /** A shape's constants (CONSTANTS_SIZE bytes). */
    struct Constants {
        /** A wave at the 0x20-byte step the shader reads them with. */
        struct PaddedWave {
            Wave m_Wave;
            u8 pad_1c[0x20 - 0x1c];
        };
        PaddedWave m_Waves[WAVE_COUNT];  // 0x00
        f32 m_HeightFog[4];              // 0x80: end / range, -1 / range, value 6, 0
        f32 m_HeightFogColor[4];         // 0x90
        s32 m_WaveCount;                 // 0xa0
    };

    GerstnerWaveComponent();
    ~GerstnerWaveComponent() override;

    /**
     * Adds shape `shapeIndex` of `model` (the model the component is first given) with the fog values of the
     * shape's bone, and reads the waves from the map's parameters.
     */
    void addShape(models::DefaultObj* model, s32 shapeIndex);
    /** Writes the waves and the fogs into each shape's constants and its draw's parameters. */
    void calc() override;
    /** Binds the shape's constants and the scene's depth for the draws of COLLECT_TYPE_DEFAULT. */
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    models::DefaultObj* m_Model = nullptr;  // 0x08
    s32 m_WaveCount = WAVE_COUNT;           // 0x10
    Wave m_Waves[WAVE_COUNT] = {
        {0.1f, 0.5f, 0.1f, 1.5f, {0.35f, 0.31f}, 1.0f},
        {0.11f, 0.6f, 0.2f, 2.0f, {0.08f, 0.6f}, 1.0f},
        {0.12f, 0.7f, 0.3f, 2.5f, {-0.95f, -0.74f}, 1.0f},
        {0.13f, 0.8f, 0.4f, 3.0f, {0.7f, -0.5f}, 1.0f},
    };  // 0x14
    std::vector<Shape> m_Shapes;  // 0x88
    util::Sampler m_Sampler;      // 0xa0
};
static_assert(sizeof(GerstnerWaveComponent) == 0x120, "GerstnerWaveComponent layout");
static_assert(offsetof(GerstnerWaveComponent, m_Model) == 0x8, "GerstnerWaveComponent layout");
static_assert(offsetof(GerstnerWaveComponent, m_Sampler) == 0xa0, "GerstnerWaveComponent layout");
static_assert(sizeof(GerstnerWaveComponent::Wave) == 0x1c, "GerstnerWaveComponent::Wave layout");
static_assert(offsetof(GerstnerWaveComponent::Wave, m_Weight) == 0x18, "GerstnerWaveComponent::Wave layout");
static_assert(sizeof(GerstnerWaveComponent::Shape) == 0x50, "GerstnerWaveComponent::Shape layout");
static_assert(offsetof(GerstnerWaveComponent::Shape, m_MeshFogColor) == 0x40, "GerstnerWaveComponent::Shape layout");
static_assert(sizeof(GerstnerWaveComponent::Constants) == 0xa4, "GerstnerWaveComponent::Constants layout");
static_assert(offsetof(GerstnerWaveComponent::Constants, m_WaveCount) == 0xa0,
              "GerstnerWaveComponent::Constants layout");

}  // namespace gfx
