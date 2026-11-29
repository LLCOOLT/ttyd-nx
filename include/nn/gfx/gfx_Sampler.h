#pragma once

// nn::gfx samplers from the NintendoSDK (NVN build, statically linked into main).

#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_Variation.h"
#include "types.h"

struct NVNsampler;

namespace nn {
namespace gfx {

template <class TTarget>
class TDevice;

enum TextureAddressMode {
    TextureAddressMode_Repeat = 0,
    TextureAddressMode_Mirror = 1,
    TextureAddressMode_ClampToEdge = 2,
    TextureAddressMode_ClampToBorder = 3,
    TextureAddressMode_MirrorClampToEdge = 4,
};

// Minification, magnification and mip filters, two bits each (point 1, linear 2).
enum FilterMode {
    FilterMode_MinPoint_MagPoint_MipPoint = 0x15,
    FilterMode_MinLinear_MagLinear_MipPoint = 0x29,
    FilterMode_MinLinear_MagLinear_MipLinear = 0x2a,
    FilterMode_Anisotropic = 0x6a,  // the anisotropic bit (0x40) with linear filters
};

enum TextureBorderColorType {
    TextureBorderColorType_White = 0,
    TextureBorderColorType_TransparentBlack = 1,
    TextureBorderColorType_OpaqueBlack = 2,
};

class SamplerInfo {
public:
    // Clamp to edge, linear filters, no comparison, LOD range [-1000, 1000] (0x71001fdcc8).
    void SetDefault();

    void SetAddressU(TextureAddressMode value) { m_AddressU = value; }
    void SetAddressV(TextureAddressMode value) { m_AddressV = value; }
    void SetAddressW(TextureAddressMode value) { m_AddressW = value; }
    void SetComparisonFunction(ComparisonFunction value) { m_ComparisonFunction = value; }
    void SetBorderColorType(TextureBorderColorType value) { m_BorderColorType = value; }
    void SetMaxAnisotropy(s32 value) { m_MaxAnisotropy = value; }
    void SetFilterMode(FilterMode value) { m_FilterMode = value; }
    void SetMinLod(f32 value) { m_MinLod = value; }
    void SetMaxLod(f32 value) { m_MaxLod = value; }
    void SetLodBias(f32 value) { m_LodBias = value; }

private:
    u8 m_AddressU;            // 0x00
    u8 m_AddressV;            // 0x01
    u8 m_AddressW;            // 0x02
    u8 m_ComparisonFunction;  // 0x03
    u8 m_BorderColorType;     // 0x04
    u8 m_MaxAnisotropy;       // 0x05
    u16 m_FilterMode;         // 0x06
    f32 m_MinLod;             // 0x08
    f32 m_MaxLod;             // 0x0c
    f32 m_LodBias;            // 0x10
    u8 m_Reserved[0x20 - 0x14];
};

template <class TTarget>
class TSampler {
public:
    TSampler();   // 0x7100204abc
    ~TSampler();  // 0x7100204ae0

    void Initialize(TDevice<TTarget>* device, const SamplerInfo& info);  // 0x7100204ae4
    void Finalize(TDevice<TTarget>* device);                             // 0x7100204b90

    // The sampler's data, as the SDK's ToData() gives it (NVN build; Initialize points
    // pNvnSampler at the NVN sampler that follows it).
    struct Data {
        u8 state;
        u8 flag;
        u8 reserved02[0x08 - 0x02];
        NVNsampler* pNvnSampler;  // 0x08
        u8 nvnSampler[0x60];      // 0x10
        void* userPtr;            // 0x70
    };
    Data* ToData() { return reinterpret_cast<Data*>(m_Storage); }
    const Data* ToData() const { return reinterpret_cast<const Data*>(m_Storage); }

private:
    u8 m_Storage[0x78];  // the state, the NVN sampler and its pointer, the user pointer
};

typedef TSampler<DefaultApi> Sampler;

}  // namespace gfx
}  // namespace nn
