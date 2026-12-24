// gfx::ExtraMaterials: the material constants the scenes' pixel shaders read from a storage buffer. The
// renderer keeps one (Renderer::m_ExtraMaterials) and updates it every frame; gfx::models::ModelMaterial
// registers its material with add.

#include "gfx/extra_materials.h"

#include <cmath>

#include "gfx/manager.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

namespace {

/** Every slot of the buffer (0x8000 bytes, cleared with one memset of that size). */
struct GpuEntries {
    ExtraMaterials::GpuEntry entries[ExtraMaterials::ENTRY_COUNT];
};

}  // namespace

ExtraMaterials::ExtraMaterials(Manager& manager, Renderer& renderer) : m_Manager(&manager), m_Renderer(&renderer) {
    m_Buffer.initialize(m_Manager->m_BufferMemory, 0x8000, nn::gfx::GpuAccess_UnorderedAccessBuffer);
    m_Buffer.clear<GpuEntries>();
    for (s32 i = 0; i < FIXED_COUNT; i++) {
        Entry& entry = m_Entries[i];
        u8 variation = static_cast<u8>(i) % 3;
        if (variation == 1) {
            entry.m_IsVariation = true;
        } else if (variation == 2) {
            entry.m_BloomMask = 1.0f;
        }
        entry.m_ColcorNo = static_cast<u8>(i) / 3;
        // FAKE: a store that is overwritten below; it decides how the type is tested.
        entry.m_TransHdr = 0.0f;
        // The last three slots are the ones of the materials that ignore the silhouette pass.
        if (i >= 27) {
            entry.m_IgnoresSilhouette = true;
            entry.m_ColcorNo = 0;
            entry.m_TransHdr = 0.0f;
        } else {
            entry.m_TransHdr = entry.m_ColcorNo >= 4 ? 1.0f : 0.0f;
        }
    }
    m_Sampler.initialize([](nn::gfx::SamplerInfo&) {});
    m_Count = 0;
}

ExtraMaterials::~ExtraMaterials() {
    m_Sampler.finalize();
    m_Buffer.finalize();
}

/** Writes every slot in use into the buffer for this frame. */
void ExtraMaterials::update() {
    Manager* manager = m_Manager;
    TextureLibrary* library = manager->m_TextureLibrary;
    GpuEntry* out = m_Buffer.map<GpuEntry>();
    for (s32 i = 0; i < m_Count + FIXED_COUNT; i++, out++) {
        const Entry& entry = m_Entries[i];
        out->m_TransHdr = entry.m_TransHdr;
        out->m_TransAmb = entry.m_TransAmb;
        out->m_TransFsPow = entry.m_TransFsPow;
        out->m_Alpha = entry.m_Alpha;
        out->m_Scale = entry.m_Scale;
        // FAKE: the sum is taken before the test, where nothing needs it yet.
        f32 transSum = entry.m_TransHdr + entry.m_TransAmb;
        out->m_BloomMask = entry.m_BloomMask;
        out->m_IsVariation = entry.m_IsVariation ? 1.0f : 0.0f;
        out->m_TakesBakedSunShadow = (entry.m_Direction < 0.0f) & (transSum > 0.0f) ? 0.0f : 1.0f;
        out->m_Intensity = entry.m_Intensity;
        out->m_HalfLambert = entry.m_HalfLambert;
        out->m_Specular = entry.m_Specular;
        out->m_Direction = entry.m_Direction;
        out->m_FishSilhouetteColorType = static_cast<f32>(entry.m_UsesMask << 1 | entry.m_FishSilhouetteColorType % 2);
        out->m_ReceiveCloudShadowType = static_cast<f32>(entry.m_ReceiveCloudShadowType);
        f32 value;
        if (entry.m_HasColor) {
            nn::util::Vector3fType color = entry.m_Color;
            nn::util::VectorStore(&out->m_Color, color);
            value = entry.m_ToGray;
        } else {
            u32 type = entry.m_ColcorNo % 4;
            f32 color = 1.0f;
            if (type < 4) {
                color = m_Renderer->m_SpecularGroupIntensity[type];
            }
            // The fixed slots of type 0 keep white unless they are variations.
            f32 white = entry.m_IsVariation ? color : 1.0f;
            color = (i < FIXED_COUNT && type == 0) ? white : color;
            nn::util::Vector3f c;
            nn::util::VectorSet(&c, color, color, color);
            nn::util::VectorStore(&out->m_Color, c);
            value = 0.0f;
            if (type < 4) {
                value = m_Renderer->m_SpecularGroupToGray[type];
            }
        }
        out->m_ToGray = value;
        out->m_SpecularMaskByAlbedo = entry.m_SpecularMaskByAlbedo;
        out->m_Exposure = exp2f(entry.m_Exposure);
        f32 lit = entry.m_NoLighting ? 0.0f : 1.0f;
        out->m_IsLit = lit;
        if (entry.m_IgnoresSilhouette) {
            lit = 0.0f;
        }
        out->m_IsLit = lit;
        out->m_Softness = entry.m_Softness;
        nn::util::Vector3fType emission = entry.m_HasEmission ? entry.m_Emission
                                                              : static_cast<const nn::util::Vector3fType&>(
                                                                    nn::util::Vector3f::ConstantZero);
        nn::util::VectorStore(&out->m_Emission, emission);
        out->m_TextureHandle = 0;
        out->m_MaskTextureHandle = 0;
        if (!entry.m_Texture.empty()) {
            nn::gfx::DescriptorSlot slot = library->findTexture(1, entry.m_Texture.c_str());
            if (slot.IsValid()) {
                out->m_TextureHandle = nvnDeviceGetTextureHandle(manager->m_Device.ToNvnDevice(), slot.GetIndex(),
                                                                 m_Sampler.m_Slot.GetIndex());
            }
        }
        if (!entry.m_MaskTexture.empty()) {
            nn::gfx::DescriptorSlot slot = library->findTexture(1, entry.m_MaskTexture.c_str());
            if (slot.IsValid()) {
                out->m_MaskTextureHandle = nvnDeviceGetTextureHandle(
                    manager->m_Device.ToNvnDevice(), slot.GetIndex(), m_Sampler.m_Slot.GetIndex());
            }
        }
    }
    m_Buffer.unmap();
}

/** Puts `entry` in its slot and returns the slot. */
s32 ExtraMaterials::add(const Entry& entry) {
    s32 slot = entry.m_Slot;
    bool found = true;
    if (slot < 0) {
        if (entry.m_IgnoresSilhouette) {
            return entry.m_IsVariation ? 28 : 27;
        }
        if (!entry.m_IsChara) {
            s32 variation = entry.m_IsVariation ? 1 : (entry.m_HasNoBloom ? 2 : 0);
            slot = variation + entry.m_ColcorNo * 3;
        } else if (entry.m_HasAutoTranslucentSlot) {
            slot = entry.m_AutoTranslucentSlot * 2 + 21;
        } else {
            // A slot after the fixed ones: the one this key had, else the next one.
            found = false;
            for (u32 i = 0; static_cast<s32>(i) < m_Count; i++) {
                if (m_Entries[FIXED_COUNT + static_cast<u64>(i)].m_Key == entry.m_Key) {
                    slot = FIXED_COUNT + i;
                    found = true;
                    break;
                }
            }
            if (!found) {
                slot = m_Count + FIXED_COUNT;
                m_Count = (m_Count + 1) % (ENTRY_COUNT - FIXED_COUNT);
            }
        }
    }
    if (slot < FIXED_COUNT) {
        return slot;
    }
    m_Entries[slot] = entry;
    if (entry.m_HasBackSide) {
        s32 backSlot = slot + 1;
        if (!found) {
            m_Count = (m_Count + 1) % (ENTRY_COUNT - FIXED_COUNT);
        }
        Entry& back = m_Entries[backSlot];
        back = entry;
        back.m_Name.append("_bs");
        back.m_TransHdr = entry.m_TransHdrBack;
        back.m_TransAmb = entry.m_TransAmbBack;
        back.m_TransFsPow = entry.m_TransFsPowBack;
        back.m_Alpha = entry.m_Alpha;
        back.m_Scale = entry.m_Scale;
    }
    return slot;
}

}  // namespace gfx
