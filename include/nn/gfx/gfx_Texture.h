#pragma once

// nn::gfx textures and their views from the NintendoSDK (NVN build, statically linked into main).
// Only what the game calls is declared; the info layouts are read off the game's inlined setters.

#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/gfx/gfx_CommandBuffer.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Enum.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/gfx/gfx_Variation.h"
#include "types.h"

namespace nn {
namespace util {
struct BinaryBlockHeader {
    size_t GetBlockSize() const;  // 0x7100abfb80
    u8 reserved[0x10];
};
}  // namespace util
namespace gfx {

template <class TTarget>
class TDevice;
template <class TTarget>
class TMemoryPool;

enum ImageDimension {
    ImageDimension_1d = 0,
    ImageDimension_2d = 1,
    ImageDimension_3d = 2,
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
    s32 GetTileMode() const { return m_TileMode; }
    s32 GetMultisampleCount() const { return m_MultisampleCount; }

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

public:
    s32 GetDepth() const { return m_Depth; }
    s32 GetMipCount() const { return m_MultisampleCount; }
    // The u16 at 0x04 (gfx::util::CopyTextureMemory compares it; see the FIXME on the names below).
    s32 GetMipCountField() const { return m_MipCount; }
};
static_assert(sizeof(TextureInfo) == 0x40, "TextureInfo layout");

// What TextureInfo's storage dimension byte holds (gfx::Texture::create reads the byte at 0x01,
// m_TileMode above, as one of these: FIXME, the TextureInfo member names may be off by one).
enum ImageStorageDimension {
    ImageStorageDimension_1d = 1,
    ImageStorageDimension_2d = 2,
    ImageStorageDimension_3d = 3,
};

// The source of each channel a texture view returns (TextureViewInfo::SetDefault: red, green,
// blue, alpha).
enum ChannelMapping {
};

// What a view of a depth-stencil texture samples.
enum DepthStencilFetchMode {
    DepthStencilFetchMode_StencilIndex = 1,
};

// The mip levels a view covers (0x10 bytes).
class TextureMipRange {
public:
    void SetMinMipLevel(s32 value) { m_MinMipLevel = static_cast<u16>(value); }
    void SetMipCount(s32 value) { m_MipCount = static_cast<u16>(value); }

private:
    u16 m_MinMipLevel;  // 0x00
    u16 m_MipCount;     // 0x02
    u8 m_Reserved4[0x10 - 0x4];
};
static_assert(sizeof(TextureMipRange) == 0x10, "TextureMipRange layout");

// The array layers a view covers (0x10 bytes).
class TextureArrayRange {
public:
    void SetBaseArrayIndex(s32 value) { m_BaseArrayIndex = value; }
    void SetArrayLength(s32 value) { m_ArrayLength = value; }

private:
    u32 m_BaseArrayIndex;  // 0x00
    u32 m_ArrayLength;     // 0x04
    u8 m_Reserved8[0x10 - 0x8];
};
static_assert(sizeof(TextureArrayRange) == 0x10, "TextureArrayRange layout");

class TextureSubresourceRange {
public:
    TextureMipRange& EditMipRange() { return m_MipRange; }
    TextureArrayRange& EditArrayRange() { return m_ArrayRange; }

private:
    TextureMipRange m_MipRange;      // 0x00
    TextureArrayRange m_ArrayRange;  // 0x10
};
static_assert(sizeof(TextureSubresourceRange) == 0x20, "TextureSubresourceRange layout");

// What a texture view is made from (0x40 bytes; the layout is read off SetDefault and
// gfx::Texture::create).
class TextureViewInfo {
public:
    void SetDefault();  // 0x71001fde78

    void SetImageDimension(ImageDimension value) { m_ImageDimension = static_cast<u8>(value); }
    void SetDepthStencilTextureMode(DepthStencilFetchMode value) {
        m_DepthStencilTextureMode = static_cast<u8>(value);
    }
    void SetImageFormat(ImageFormat value) { m_ImageFormat = value; }
    void SetChannelMapping(ChannelMapping red, ChannelMapping green, ChannelMapping blue, ChannelMapping alpha) {
        m_ChannelMapping[0] = static_cast<u8>(red);
        m_ChannelMapping[1] = static_cast<u8>(green);
        m_ChannelMapping[2] = static_cast<u8>(blue);
        m_ChannelMapping[3] = static_cast<u8>(alpha);
    }
    TextureSubresourceRange& EditSubresourceRange() { return m_SubresourceRange; }
    void SetTexturePtr(const void* texture) { m_pTexture = texture; }

private:
    u8 m_ImageDimension;           // 0x00
    u8 m_DepthStencilTextureMode;  // 0x01
    u8 m_Reserved2[2];
    u32 m_ImageFormat;             // 0x04
    u8 m_ChannelMapping[4];        // 0x08
    u8 m_ReservedC[4];
    TextureSubresourceRange m_SubresourceRange;  // 0x10
    const void* m_pTexture;        // 0x30
    u8 m_Reserved38[0x40 - 0x38];
};
static_assert(sizeof(TextureViewInfo) == 0x40, "TextureViewInfo layout");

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
static_assert(sizeof(TargetViewInfo) == 0x30, "TargetViewInfo layout");

class ColorTargetViewInfo : public TargetViewInfo {
public:
    void SetDefault();  // 0x71001fdea4
};

class DepthStencilViewInfo : public TargetViewInfo {
public:
    void SetDefault();  // 0x71001fdec4
};

// A mip level and array layer of a texture (0x8 bytes).
class TextureSubresource {
public:
    void SetDefault();  // 0x71001fdee0

    void SetMipLevel(s32 value) { m_MipLevel = static_cast<u16>(value); }
    void SetArrayIndex(s32 value) { m_ArrayIndex = value; }
    s32 GetMipLevel() const { return m_MipLevel; }
    s32 GetArrayIndex() const { return m_ArrayIndex; }

private:
    u16 m_MipLevel = 0;    // 0x00
    u16 m_Reserved = 0;    // 0x02
    s32 m_ArrayIndex = 0;  // 0x04
};
static_assert(sizeof(TextureSubresource) == 0x8, "TextureSubresource layout");

// The part of a texture a copy reads or writes.
class TextureCopyRegion {
public:
    void SetDefault();  // 0x71001fdeec

    void SetWidth(s32 value) { m_Width = value; }
    void SetHeight(s32 value) { m_Height = value; }
    void SetDepth(s32 value) { m_Depth = value; }
    void SetOffsetU(s32 value) { m_OffsetU = value; }
    void SetOffsetV(s32 value) { m_OffsetV = value; }
    void SetMipLevel(s32 value) { m_Subresource.SetMipLevel(value); }
    void SetArrayIndex(s32 value) { m_Subresource.SetArrayIndex(value); }
    void SetArrayLength(s32 value) { m_ArrayLength = value; }
    TextureSubresource& EditSubresource() { return m_Subresource; }

    s32 GetOffsetU() const { return m_OffsetU; }
    s32 GetOffsetV() const { return m_OffsetV; }
    s32 GetOffsetW() const { return m_OffsetW; }
    s32 GetWidth() const { return m_Width; }
    s32 GetHeight() const { return m_Height; }
    s32 GetDepth() const { return m_Depth; }
    s32 GetMipLevel() const { return m_Subresource.GetMipLevel(); }
    s32 GetArrayIndex() const { return m_Subresource.GetArrayIndex(); }
    s32 GetArrayLength() const { return m_ArrayLength; }

private:
    s32 m_OffsetU = 0;                // 0x00
    s32 m_OffsetV = 0;                // 0x04
    s32 m_OffsetW = 0;                // 0x08
    s32 m_Width = 0;                  // 0x0c
    s32 m_Height = 0;                 // 0x10
    s32 m_Depth = 0;                  // 0x14
    TextureSubresource m_Subresource; // 0x18
    s32 m_ArrayLength = 0;            // 0x20
};

// A buffer and the part of a texture it is copied to (0x30 bytes).
class BufferTextureCopyRegion {
public:
    void SetDefault();  // 0x71001fdf08

    void SetBufferOffset(s32 value) { m_BufferOffset = value; }
    void SetBufferImageWidth(s32 value) { m_BufferImageWidth = value; }
    void SetBufferImageHeight(s32 value) { m_BufferImageHeight = value; }
    TextureCopyRegion& EditTextureCopyRegion() { return m_TextureCopyRegion; }

private:
    s32 m_BufferOffset = 0;                 // 0x00
    s32 m_BufferImageWidth = 0;             // 0x04
    s32 m_BufferImageHeight = 0;            // 0x08
    TextureCopyRegion m_TextureCopyRegion;  // 0x0c
};
static_assert(sizeof(BufferTextureCopyRegion) == 0x30, "BufferTextureCopyRegion layout");

namespace detail {
template <class TTarget>
class DeviceImpl;
template <class TTarget>
class MemoryPoolImpl;
template <class TTarget>
class TextureImpl {
public:
    void Initialize(DeviceImpl<TTarget>* device, const TextureInfo& info, MemoryPoolImpl<TTarget>* pool,
                    ptrdiff_t offset, size_t size);  // 0x7100206e50
};
template <class TTarget>
class TextureViewImpl {
public:
    void Initialize(DeviceImpl<TTarget>* device, const TextureViewInfo& info);  // 0x7100206f74
};
}  // namespace detail

template <class TTarget>
class TTexture {
public:
    TTexture();   // 0x7100206e10
    ~TTexture();  // 0x7100206e4c

    // The size and the alignment of the memory a texture described by `info` needs (the callers
    // call both; 0x7100206d88 returns the two at once).
    static size_t CalculateMipDataSize(TDevice<TTarget>* device, const TextureInfo& info);
    static size_t CalculateMipDataAlignment(TDevice<TTarget>* device, const TextureInfo& info);
    // Both at once (0x7100206d88; invented name, NAME_PROVENANCE.md).
    static void CalculateMipDataSizeAndAlignment(size_t* size, size_t* alignment, TDevice<TTarget>* device,
                                                 const TextureInfo& info);

    // Makes the texture in `size` bytes of `pool` at `offset` (0x7100206e50,
    // TextureImpl::Initialize), and destroys it (0x7100206f20).
    void Initialize(TDevice<TTarget>* device, const TextureInfo& info, TMemoryPool<TTarget>* pool, ptrdiff_t offset,
                    size_t size) {
        reinterpret_cast<detail::TextureImpl<TTarget>*>(this)->Initialize(
            reinterpret_cast<detail::DeviceImpl<TTarget>*>(device), info,
            reinterpret_cast<detail::MemoryPoolImpl<TTarget>*>(pool), offset, size);
    }
    void Finalize(TDevice<TTarget>* device);

    // The texture's data (the SDK's ToData()): the NVN texture it owns.
    struct Data {
        u8 reserved[0x8];
        NVNtexture* pNvnTexture;  // 0x08
    };
    Data* ToData() { return reinterpret_cast<Data*>(m_Storage); }
    void* GetUserPtr() const { return reinterpret_cast<const Data*>(m_Storage)->pUserPtr; }
    const Data* ToData() const { return reinterpret_cast<const Data*>(m_Storage); }

private:
    u8 m_Storage[0xd8];
};

template <class TTarget>
class TTextureView {
public:
    TTextureView();   // 0x7100206f58
    ~TTextureView();  // 0x7100206f70

    // Makes the view (0x7100206f74, TextureViewImpl::Initialize), and destroys it
    // (0x71002070ac).
    void Initialize(TDevice<TTarget>* device, const TextureViewInfo& info) {
        reinterpret_cast<detail::TextureViewImpl<TTarget>*>(this)->Initialize(
            reinterpret_cast<detail::DeviceImpl<TTarget>*>(device), info);
    }
    void Finalize(TDevice<TTarget>* device);

    // The view's data (the SDK's ToData()); gfx::Manager clears the user pointer when it gives
    // the view a descriptor slot.
    struct Data {
        u8 reserved[0x40];
        void* pUserPtr;  // 0x40
    };
    Data* ToData() { return reinterpret_cast<Data*>(m_Storage); }
    void* GetUserPtr() const { return reinterpret_cast<const Data*>(m_Storage)->pUserPtr; }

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

// A texture of a texture archive (.bntx), once its file is set up: the texture and view
// Initialize builds and the descriptor slot the archive's setup made for the view. The view and
// slot are public under their SDK data names (gfx::Manager reads them as ResTextureData's).
class ResTexture {
    friend class ResTextureFile;

public:
    TextureView* GetTextureView() const { return pTextureView; }
    DescriptorSlot GetUserDescriptorSlot() const { return userDescriptorSlot; }
    const TextureInfo& GetTextureInfo() const { return m_Info; }
    const char* GetName() const { return m_pName->chars; }
    const nn::g3d::ResDic* GetUserDataDic() const { return m_pUserDataDic; }
    u32 GetDataSize() const { return m_DataSize; }
    Texture* GetTexture() const { return m_pTexture; }

private:
    u8 m_Reserved00[0x10];
    TextureInfo m_Info;                 // 0x10
    u32 m_DataSize;                     // 0x50
    u8 m_Reserved54[0x58 - 0x54];
    u8 m_ChannelMapping[4];             // 0x58
    u8 m_ImageDimension;                // 0x5c
    u8 m_Reserved5d[0x60 - 0x5d];
    const nn::util::BinString* m_pName;  // 0x60
    struct ResTexturePool {
        u8 m_Reserved00[0x10];
        void* m_pPoolMemory;             // 0x10
        u8 m_Reserved18[0x28 - 0x18];
        TMemoryPool<DefaultApi>* m_pMemoryPool;  // 0x28
        u32 m_DataOffset;                // 0x30
    };
    ResTexturePool* m_pTexturePool;     // 0x68
    void* const* m_pMipOffsets;         // 0x70
    u8 m_Reserved78[0x80 - 0x78];
    Texture* m_pTexture;                // 0x80

public:
    TextureView* pTextureView;          // 0x88
    DescriptorSlot userDescriptorSlot;  // 0x90

private:
    const nn::g3d::ResDic* m_pUserDataDic;  // 0x98
};
static_assert(sizeof(ResTexture) == 0xa0, "ResTexture layout");
static_assert(offsetof(ResTexture, userDescriptorSlot) == 0x90, "ResTexture layout");
// The SDK's name for the texture's data (gfx::Manager::registerTextureFile).
typedef ResTexture ResTextureData;

// A texture archive's header: its textures and the dictionary of their names.
class ResTextureFile {
public:
    // The file at `ptr`, relocated on first use (0x71001fdc94).
    static ResTextureFile* ResCast(void* ptr);

    // Builds the file's memory pool, textures and views on `device`, and destroys them (only
    // inlined copies exist).
    // FAKE: always_inline, so that it is inlined at every use, as in main.
    __attribute__((always_inline)) void Initialize(TDevice<DefaultApi>* device) {
        {
            MemoryPoolInfo info = {};
            info.SetMemoryPoolProperty(MemoryPoolProperty_CpuInvisible | MemoryPoolProperty_GpuCached);
            void* poolMemory = reinterpret_cast<u8*>(m_pMemoryPoolBlock) + sizeof(nn::util::BinaryBlockHeader);
            size_t poolSize = m_pMemoryPoolBlock->GetBlockSize() - sizeof(nn::util::BinaryBlockHeader);
            info.SetPoolMemory(poolMemory, poolSize);
            m_pOwnedMemoryPool->Initialize(device, info);
        }
        m_pMemoryPool = m_pOwnedMemoryPool;
        m_InitializedCount = 0;

        int count = GetTextureCount();
        for (int i = 0; i < count; i++) {
            ResTexture* texture = GetResTexture(i);
            ResTexture::ResTexturePool* pool = texture->m_pTexturePool;
            ptrdiff_t offset = pool->m_DataOffset - reinterpret_cast<uintptr_t>(pool->m_pPoolMemory) +
                               reinterpret_cast<uintptr_t>(texture->m_pMipOffsets[0]) -
                               sizeof(nn::util::BinaryBlockHeader);
            texture->GetTexture()->Initialize(device, texture->GetTextureInfo(), pool->m_pMemoryPool, offset,
                                              texture->GetDataSize());

            TextureViewInfo viewInfo = {};
            viewInfo.SetDefault();
            viewInfo.SetImageDimension(static_cast<ImageDimension>(texture->m_ImageDimension));
            viewInfo.SetChannelMapping(static_cast<ChannelMapping>(texture->m_ChannelMapping[0]),
                                       static_cast<ChannelMapping>(texture->m_ChannelMapping[1]),
                                       static_cast<ChannelMapping>(texture->m_ChannelMapping[2]),
                                       static_cast<ChannelMapping>(texture->m_ChannelMapping[3]));
            viewInfo.SetImageFormat(texture->GetTextureInfo().GetImageFormat());
            viewInfo.SetTexturePtr(texture->GetTexture());
            viewInfo.EditSubresourceRange().EditArrayRange().SetArrayLength(texture->GetTextureInfo().GetArrayLength());
            viewInfo.EditSubresourceRange().EditMipRange().SetMipCount(texture->GetTextureInfo().GetMipCount());
            texture->GetTextureView()->Initialize(device, viewInfo);
        }
    }
    void Finalize(TDevice<DefaultApi>* device) {
        int count = GetTextureCount();
        for (int i = 0; i < count; i++) {
            ResTexture* texture = GetResTexture(i);
            texture->GetTexture()->Finalize(device);
            texture->GetTextureView()->Finalize(device);
        }
        if (m_pMemoryPool == m_pOwnedMemoryPool) {
            m_pMemoryPool->Finalize(device);
        }
        m_pMemoryPool = nullptr;
    }
    // FAKE: Finalize as gfx::util::FinalizeTextureFile inlines it (0x71002509e0): the texture
    // count is read again on every pass; fs::BntxFile's destructor has the hoisted count above.
    void FinalizeEachPass(TDevice<DefaultApi>* device) {
        for (int i = 0; i < GetTextureCount(); i++) {
            ResTexture* texture = GetResTexture(i);
            texture->GetTexture()->Finalize(device);
            texture->GetTextureView()->Finalize(device);
        }
        if (m_pMemoryPool == m_pOwnedMemoryPool) {
            m_pMemoryPool->Finalize(device);
        }
        m_pMemoryPool = nullptr;
    }

    int GetTextureCount() const { return m_pTextureDic->GetCount(); }
    ResTexture* GetResTexture(int index) const { return m_pTextureArray[index]; }
    const g3d::ResDic* GetTextureDic() const { return m_pTextureDic; }
    // The index of the texture called `name`, or -1.
    // FAKE: always_inline: main inlines it into every caller.
    __attribute__((always_inline)) int FindTextureIndex(const char* name) const {
        return m_pTextureDic->FindIndex(name);
    }
    // The name of texture `index`.
    const char* GetTextureName(int index) const { return m_pTextureDic->GetKeyString(index); }

private:
    u8 m_Reserved00[0x28];
    ResTexture** m_pTextureArray;      // 0x28
    nn::util::BinaryBlockHeader* m_pMemoryPoolBlock;  // 0x30
    const g3d::ResDic* m_pTextureDic;       // 0x38
    TMemoryPool<DefaultApi>* m_pOwnedMemoryPool;  // 0x40
    TMemoryPool<DefaultApi>* m_pMemoryPool;       // 0x48
    u32 m_InitializedCount;                       // 0x50
};
static_assert(sizeof(ResTextureFile) == 0x58, "ResTextureFile layout");

}  // namespace gfx
}  // namespace nn
