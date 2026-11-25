#pragma once

// nn::gfx textures and their views from the NintendoSDK (NVN build, statically linked into main).
// Only what the game calls is declared; the info layouts are read off the game's inlined setters.

#include "nn/gfx/gfx_Enum.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/gfx/gfx_Variation.h"
#include "types.h"

namespace nn {
namespace gfx {

template <class TTarget>
class TDevice;

enum ImageDimension {
    ImageDimension_1d = 0,
    ImageDimension_2d = 1,
    ImageDimension_3d = 2,
    ImageDimension_CubeMap = 3,
    ImageDimension_1dArray = 4,
    ImageDimension_2dArray = 5,
};

class TextureInfo {
public:
    void SetDefault();  // 0x71001fde48

    ImageFormat GetImageFormat() const { return static_cast<ImageFormat>(m_ImageFormat); }
    s32 GetArrayLength() const { return m_ArrayLength; }
    s32 GetWidth() const { return m_Width; }
    s32 GetHeight() const { return m_Height; }
    void SetWidth(s32 value) { m_Width = value; }
    void SetHeight(s32 value) { m_Height = value; }
    void SetDepth(s32 value) { m_Depth = value; }
    void SetArrayLength(s32 value) { m_ArrayLength = value; }
    void SetImageFormat(ImageFormat value) { m_ImageFormat = value; }
    void SetGpuAccessFlags(s32 value) { m_GpuAccessFlags = value; }
    void SetTileMode(s32 value) { m_TileMode = static_cast<u8>(value); }
    void SetMultisampleCount(s32 value) { m_MultisampleCount = static_cast<u16>(value); }

private:
    u8 m_ImageStorageDimension;  // 0x00
    u8 m_TileMode;               // 0x01
    u16 m_Swizzle;               // 0x02
    u16 m_MipCount;              // 0x04
    u16 m_MultisampleCount;      // 0x06
    u32 m_Reserved8;
    u32 m_ImageFormat;           // 0x0c
    u32 m_GpuAccessFlags;        // 0x10
    u32 m_Width;                 // 0x14
    u32 m_Height;                // 0x18
    u32 m_Depth;                 // 0x1c
    u32 m_ArrayLength;           // 0x20
    u8 m_Reserved24[0x40 - 0x24];
};

// What a color or depth view covers: a range of array layers of one mip level.
class TargetViewInfo {
public:
    void SetImageDimension(ImageDimension value) { m_ImageDimension = value; }
    void SetImageFormat(ImageFormat value) { m_ImageFormat = value; }
    void SetArrayRange(s32 baseArrayIndex, s32 arrayLength) {
        m_BaseArrayIndex = baseArrayIndex;
        m_ArrayLength = arrayLength;
    }
    void SetTexturePtr(const void* texture) { m_pTexture = texture; }

private:
    u8 m_ImageDimension;   // 0x00
    u8 m_Reserved1;
    u16 m_MipLevel;        // 0x02
    u32 m_ImageFormat;     // 0x04
    u32 m_BaseArrayIndex;  // 0x08
    u32 m_ArrayLength;     // 0x0c
    u8 m_Reserved10[8];
    const void* m_pTexture;  // 0x18
    u8 m_Reserved20[0x30 - 0x20];
};

class ColorTargetViewInfo : public TargetViewInfo {
public:
    void SetDefault();  // 0x71001fdea4
};

class DepthStencilViewInfo : public TargetViewInfo {
public:
    void SetDefault();  // 0x71001fdec4
};

// The part of a texture a copy reads or writes.
class TextureCopyRegion {
public:
    void SetDefault();  // 0x71001fdeec

    void SetWidth(s32 value) { m_Width = value; }
    void SetHeight(s32 value) { m_Height = value; }

private:
    s32 m_OffsetU = 0;        // 0x00
    s32 m_OffsetV = 0;        // 0x04
    s32 m_OffsetW = 0;        // 0x08
    s32 m_Width = 0;          // 0x0c
    s32 m_Height = 0;         // 0x10
    s32 m_Depth = 0;          // 0x14
    u16 m_MipLevel = 0;       // 0x18
    u16 m_Reserved1a = 0;
    s32 m_ArrayIndex = 0;     // 0x1c
    s32 m_ArrayLength = 0;    // 0x20
};

template <class TTarget>
class TTexture {
public:
    TTexture();   // 0x7100206e10
    ~TTexture();  // 0x7100206e4c

private:
    u8 m_Storage[0xd8];
};

template <class TTarget>
class TTextureView {
public:
    TTextureView();   // 0x7100206f58
    ~TTextureView();  // 0x7100206f70

private:
    u8 m_Storage[0x48];
};

template <class TTarget>
class TColorTargetView {
public:
    TColorTargetView();   // 0x71002070b8
    ~TColorTargetView();  // 0x71002070d0

    void Initialize(TDevice<TTarget>* device, const ColorTargetViewInfo& info);  // 0x71002070d4
    void Finalize(TDevice<TTarget>* device);                                    // 0x71002071ac

private:
    u8 m_Storage[0x48];
};

template <class TTarget>
class TDepthStencilView {
public:
    TDepthStencilView();   // 0x71002071b8
    ~TDepthStencilView();  // 0x71002071d0

    void Initialize(TDevice<TTarget>* device, const DepthStencilViewInfo& info);  // 0x71002071d4
    void Finalize(TDevice<TTarget>* device);

    // The view's data (the SDK's ToData()): the NVN texture and the NVN view of it.
    struct Data {
        void* reserved;                   // 0x00
        NVNtexture* pNvnTexture;          // 0x08
        NVNtextureView* pNvnTextureView;  // 0x10
    };
    const Data* ToData() const { return reinterpret_cast<const Data*>(m_Storage); }

private:
    u8 m_Storage[0x48];
};

typedef TTexture<DefaultApi> Texture;
typedef TTextureView<DefaultApi> TextureView;
typedef TColorTargetView<DefaultApi> ColorTargetView;
typedef TDepthStencilView<DefaultApi> DepthStencilView;

}  // namespace gfx
}  // namespace nn
