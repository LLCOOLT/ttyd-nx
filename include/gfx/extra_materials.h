#pragma once

// gfx::ExtraMaterials: the material constants that the scenes' pixel shaders read from a storage buffer (slot
// 3). The renderer keeps one (Renderer::m_ExtraMaterials) and updates it every frame;
// gfx::models::ModelMaterial registers its material with add. Members that a render info of the material
// sets have its name (m_HalfLambert: ext_halfLambert); the others are invented.

#include <string>

#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

class Manager;
class Renderer;

/** The table of material constants that the scenes' pixel shaders read. */
class ExtraMaterials {
public:
    // The fixed slots (types and their variations, then the characters'), and every slot.
    static const s32 FIXED_COUNT = 30;
    static const s32 ENTRY_COUNT = 256;
    // The bytes of the buffer in use: the fixed slots, then those added.
    static const size_t HEADER_SIZE = FIXED_COUNT * 0x80;
    static const size_t LIGHT_SIZE = 0x80;
    size_t getSize() const { return m_Count * LIGHT_SIZE + HEADER_SIZE; }

    /** A material as the model gives it (0x110 bytes; ModelMaterial keeps one at 0x2d0). */
    struct Entry {
        const void* m_Key = nullptr;    // 0x00: what an added slot is found again by
        // A row of its own (use_extra 2 or 3, or a SpecularIBL user data; ModelMaterial):
        // placed among the characters' slots
        bool m_IsChara = false;         // 0x08
        // Also writes the "_bs" variation into the next slot (use_extra 3)
        bool m_HasBackSide = false;     // 0x09
        // ext_useIgnoreSilh > 0: the material ignores the silhouette pass; it gets slot 27, or 28 with
        // m_IsVariation
        bool m_IgnoresSilhouette = false;  // 0x0a
        bool m_IsVariation = false;     // 0x0b: the shader option metal_mask "1"
        s32 m_ColcorNo = 0;             // 0x0c: ext_colcorNo, the type of the material; three slots per type
        // The light transmission. Renderer::calc gives the characters' slots m_PeraCharaDirectIntensity as
        // m_TransFsPow and m_PeraCharaDirectSpecularScale as m_Alpha.
        f32 m_TransHdr = 0.0f;          // 0x10: ext_transHDR
        f32 m_TransAmb = 0.0f;          // 0x14: ext_transAmb
        f32 m_TransFsPow = 1.0f;        // 0x18: ext_transFSPow
        f32 m_Alpha = 1.0f;             // 0x1c: ModelMaterial gives it ext_transFSPow as well
        f32 m_Scale = 1.0f;             // 0x20
        // The light transmission of the "_bs" variation.
        f32 m_TransHdrBack = 0.0f;      // 0x24: ext_transHDR_back
        f32 m_TransAmbBack = 0.0f;      // 0x28: ext_transAmb_back
        f32 m_TransFsPowBack = 1.0f;    // 0x2c: ext_transFSPow_back
        // ext_auto_translucent n >= 1: placed at a slot of its own, 21 + 2 * m_AutoTranslucentSlot (n - 1)
        bool m_HasAutoTranslucentSlot = false;  // 0x30
        s32 m_AutoTranslucentSlot = 0;  // 0x34
        u8 pad_38[0x40 - 0x38];
        bool m_HasColor = false;        // 0x40: uses m_Color and m_ToGray instead of the type's
        u8 pad_41[0x50 - 0x41];
        nn::util::Vector3fType m_Color = {{1.0f, 1.0f, 1.0f, 0.0f}};  // 0x50: the IBL's intensity
        f32 m_ToGray = 0.0f;            // 0x60: how grey the IBL is made (0 to 1)
        u8 pad_64[0x70 - 0x64];
        bool m_HasEmission = false;     // 0x70
        u8 pad_71[0x80 - 0x71];
        nn::util::Vector3fType m_Emission = {{1.0f, 1.0f, 1.0f, 0.0f}};  // 0x80
        f32 m_SpecularMaskByAlbedo = 0.0f;         // 0x90: ext_specularMaskByAlbedo
        // ext_bloomMask; 1 with m_HasNoBloom
        f32 m_BloomMask = 0.0f;         // 0x94
        // The type's third slot: set by the render info apply_bloom 0 (no bloom), which also
        // makes the bloom mask 1
        bool m_HasNoBloom = false;         // 0x98
        u8 pad_99[0x9c - 0x99];
        f32 m_Specular = 1.0f;          // 0x9c: the characters' m_PeraCharaIndirectIntensity
        f32 m_Direction = -1.0f;        // 0xa0: the characters' m_PeraCharaDirection
        s32 m_FishSilhouetteColorType = 0;  // 0xa4: ext_fishSilhouetteColorType, written modulo 2
        bool m_UsesMask = false;        // 0xa8
        u8 pad_a9[0xac - 0xa9];
        s32 m_ReceiveCloudShadowType = 0;  // 0xac: ext_receiveCloudShadowType
        f32 m_Intensity = 1.0f;         // 0xb0
        f32 m_HalfLambert = 0.0f;       // 0xb4: ext_halfLambert; the characters' m_PeraCharaShadingType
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

    /** What update writes for each slot (0x80 bytes). */
    struct GpuEntry {
        f32 m_IsVariation;   // 0x00
        f32 m_TakesBakedSunShadow;  // 0x04: 0 with light transmission and a negative m_Direction
        f32 m_BloomMask;     // 0x08
        f32 m_ReceiveCloudShadowType;  // 0x0c
        f32 m_TransAmb;      // 0x10
        f32 m_TransHdr;      // 0x14
        f32 m_TransFsPow;    // 0x18
        f32 m_Alpha;         // 0x1c
        f32 m_Scale;         // 0x20
        f32 m_Intensity;     // 0x24
        f32 m_Exposure;      // 0x28
        f32 m_HalfLambert;   // 0x2c
        nn::util::Float3 m_Color;  // 0x30
        f32 m_Specular;      // 0x3c
        f32 m_FishSilhouetteColorType;  // 0x40: and 2 with m_UsesMask
        f32 m_ToGray;        // 0x44
        f32 m_SpecularMaskByAlbedo;     // 0x48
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

    ExtraMaterials(Manager& manager, Renderer& renderer);
    ~ExtraMaterials();

    /** Writes every slot in use into the buffer for this frame. */
    void update();
    /** Puts `entry` in its slot and returns the slot. */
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
static_assert(offsetof(ExtraMaterials::Entry, m_SpecularMaskByAlbedo) == 0x90, "ExtraMaterials::Entry layout");
static_assert(offsetof(ExtraMaterials::Entry, m_Intensity) == 0xb0, "ExtraMaterials::Entry layout");
static_assert(offsetof(ExtraMaterials::Entry, m_Name) == 0xf8, "ExtraMaterials::Entry layout");
static_assert(sizeof(ExtraMaterials::GpuEntry) == 0x80, "ExtraMaterials::GpuEntry layout");
static_assert(offsetof(ExtraMaterials::GpuEntry, m_TransFsPow) == 0x18, "ExtraMaterials::GpuEntry layout");
static_assert(offsetof(ExtraMaterials::GpuEntry, m_Specular) == 0x3c, "ExtraMaterials::GpuEntry layout");
static_assert(offsetof(ExtraMaterials::GpuEntry, m_MaskTextureHandle) == 0x78, "ExtraMaterials::GpuEntry layout");

}  // namespace gfx
