#pragma once

// gfx::ExtraMaterials (the name is the one of its constructor's lambda): the material constants the
// scenes' pixel shaders read from a storage buffer (slot 3). The renderer keeps one
// (Renderer::m_ExtraMaterials) and updates it every frame; gfx::models::ModelMaterial registers its
// material with add. Member names are invented (NAME_PROVENANCE.md).

#include <string>

#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

class Manager;
class Renderer;

class ExtraMaterials {
public:
    // The fixed slots (types and their variations, then the characters'), and every slot.
    static const s32 FIXED_COUNT = 30;
    static const s32 ENTRY_COUNT = 256;
    // The bytes of the buffer in use: the fixed slots, then those added.
    static const size_t HEADER_SIZE = FIXED_COUNT * 0x80;
    static const size_t LIGHT_SIZE = 0x80;
    size_t getSize() const { return m_Count * LIGHT_SIZE + HEADER_SIZE; }

    // A material as the model gives it (0x110 bytes; ModelMaterial keeps one at 0x2d0).
    struct Entry {
        const void* m_Key = nullptr;    // 0x00: what an added slot is found again by
        // A row of its own (use_extra 2 or 3, or a SpecularIBL user data; ModelMaterial):
        // placed among the characters' slots
        bool m_IsChara = false;         // 0x08
        // Also writes the "_bs" variation into the next slot (use_extra 3)
        bool m_HasBackSide = false;     // 0x09
        // Slot 27, or 28 with m_IsVariation (ext_useIgnoreSilh > 0: the material ignores the
        // silhouette pass)
        bool m_IsCustom = false;        // 0x0a
        bool m_IsVariation = false;     // 0x0b: the shader option metal_mask "1"
        s32 m_Type = 0;                 // 0x0c: three slots per type (ext_colcorNo)
        // The light transmission: ext_transHDR, ext_transAmb, ext_transFSPow
        f32 m_Front[3] = {0.0f, 0.0f, 1.0f};  // 0x10
        f32 m_Alpha = 1.0f;             // 0x1c: ModelMaterial gives it ext_transFSPow as well
        f32 m_Scale = 1.0f;             // 0x20
        // The "_bs" variation's m_Front (ext_transHDR_back, ext_transAmb_back,
        // ext_transFSPow_back). FIXME: main's Entry leaves m_Back[0] uninitialized.
        f32 m_Back[3] = {0.0f, 0.0f, 1.0f};  // 0x24
        // Placed at the character slot m_CharaSlot (ext_auto_translucent n >= 1: slot n - 1)
        bool m_HasCharaSlot = false;    // 0x30
        s32 m_CharaSlot = 0;            // 0x34
        u8 pad_38[0x40 - 0x38];
        bool m_HasColor = false;        // 0x40: uses m_Color instead of the type's colour
        u8 pad_41[0x50 - 0x41];
        nn::util::Vector3fType m_Color = {{1.0f, 1.0f, 1.0f, 0.0f}};  // 0x50
        f32 m_Value = 0.0f;             // 0x60: with m_HasColor, instead of the type's value
        u8 pad_64[0x70 - 0x64];
        bool m_HasEmission = false;     // 0x70
        u8 pad_71[0x80 - 0x71];
        nn::util::Vector3fType m_Emission = {{1.0f, 1.0f, 1.0f, 0.0f}};  // 0x80
        f32 m_Roughness = 0.0f;         // 0x90: ext_specularMaskByAlbedo
        // ext_bloomMask; 1 with m_IsMetal (FIXME: the bloom mask, the name is the first guess)
        f32 m_Metalness = 0.0f;         // 0x94
        // The type's third slot: set by the render info apply_bloom 0 (no bloom), which also
        // makes m_Metalness 1 (FIXME: the name is the first guess)
        bool m_IsMetal = false;         // 0x98
        u8 pad_99[0x9c - 0x99];
        f32 m_Specular = 1.0f;          // 0x9c
        f32 m_Direction = -1.0f;        // 0xa0
        s32 m_Mode = 0;                 // 0xa4: written modulo 2 (ext_fishSilhouetteColorType)
        bool m_UsesMask = false;        // 0xa8
        u8 pad_a9[0xac - 0xa9];
        s32 m_Layer = 0;                // 0xac: ext_receiveCloudShadowType
        f32 m_Intensity = 1.0f;         // 0xb0
        f32 m_Threshold = 0.0f;         // 0xb4: ext_halfLambert
        f32 m_Exposure = 0.0f;          // 0xb8: written as a power of two
        bool m_NoLighting = false;      // 0xbc
        u8 pad_bd[0xc0 - 0xbd];
        f32 m_Softness = 0.0f;          // 0xc0
        s32 m_Slot = -1;                // 0xc4: a fixed slot, or below 0 to choose one
        std::string m_Texture;          // 0xc8: the SpecularIBL user data
        std::string m_MaskTexture;      // 0xe0
        // "<model>-<material>"; "_bs" is appended for the back side
        std::string m_Name;             // 0xf8
    };

    // What update writes for each slot (0x80 bytes).
    struct GpuEntry {
        f32 m_IsVariation;   // 0x00
        f32 m_FacesFront;    // 0x04
        f32 m_Metalness;     // 0x08
        f32 m_Layer;         // 0x0c
        f32 m_Front[2];      // 0x10: swapped
        f32 m_FrontZ;        // 0x18
        f32 m_Alpha;         // 0x1c
        f32 m_Scale;         // 0x20
        f32 m_Intensity;     // 0x24
        f32 m_Exposure;      // 0x28
        f32 m_Threshold;     // 0x2c
        nn::util::Float3 m_Color;  // 0x30
        f32 m_Specular;      // 0x3c
        f32 m_Mode;          // 0x40
        f32 m_Value;         // 0x44
        f32 m_Roughness;     // 0x48
        f32 m_IsLit;         // 0x4c
        f32 m_Softness;      // 0x50
        u8 pad_54[0x58 - 0x54];
        f32 m_Direction;     // 0x58
        u8 pad_5c[0x60 - 0x5c];
        nn::util::Float3 m_Emission;  // 0x60
        u8 pad_6c[0x70 - 0x6c];
        u64 m_TextureHandle;      // 0x70
        u64 m_MaskTextureHandle;  // 0x78
    };

    ExtraMaterials(Manager& manager, Renderer& renderer);  // 0x71003816dc
    ~ExtraMaterials();                                     // 0x7100381a38

    // Writes every slot in use into the buffer for this frame (0x7100381b68).
    void update();
    // Puts `entry` in its slot and returns the slot (0x7100381e9c).
    s32 add(const Entry& entry);

    Manager* m_Manager;                  // 0x00
    Renderer* m_Renderer;                // 0x08
    UniformBuffer m_Buffer;              // 0x10: a storage buffer
    Entry m_Entries[ENTRY_COUNT];        // 0xb0
    // The slots added after the fixed ones; also where the next one goes, modulo 226.
    s32 m_Count = 0;                     // 0x110b0
    util::Sampler m_Sampler;             // 0x110b8: the texture handles are made with it
};
static_assert(sizeof(ExtraMaterials) == 0x11140, "ExtraMaterials layout");
static_assert(offsetof(ExtraMaterials, m_Sampler) == 0x110b8, "ExtraMaterials layout");
static_assert(sizeof(ExtraMaterials::Entry) == 0x110, "ExtraMaterials::Entry layout");
static_assert(offsetof(ExtraMaterials::Entry, m_Alpha) == 0x1c, "ExtraMaterials::Entry layout");
static_assert(offsetof(ExtraMaterials::Entry, m_Roughness) == 0x90, "ExtraMaterials::Entry layout");
static_assert(offsetof(ExtraMaterials::Entry, m_Intensity) == 0xb0, "ExtraMaterials::Entry layout");
static_assert(offsetof(ExtraMaterials::Entry, m_Name) == 0xf8, "ExtraMaterials::Entry layout");
static_assert(sizeof(ExtraMaterials::GpuEntry) == 0x80, "ExtraMaterials::GpuEntry layout");
static_assert(offsetof(ExtraMaterials::GpuEntry, m_FrontZ) == 0x18, "ExtraMaterials::GpuEntry layout");
static_assert(offsetof(ExtraMaterials::GpuEntry, m_Specular) == 0x3c, "ExtraMaterials::GpuEntry layout");
static_assert(offsetof(ExtraMaterials::GpuEntry, m_MaskTextureHandle) == 0x78, "ExtraMaterials::GpuEntry layout");

}  // namespace gfx
