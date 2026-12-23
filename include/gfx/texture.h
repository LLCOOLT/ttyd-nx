#pragma once

// gfx::Texture and the render targets built on it (RTTI: gfx::ColorBuffer and gfx::DepthBuffer
// derive from gfx::Texture): an nn::gfx texture, its views and their descriptor slots, owned.
// Member names are invented (NAME_PROVENANCE.md).

#include <memory>
#include <vector>

#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Enum.h"
#include "nn/gfx/gfx_Texture.h"
#include "types.h"

namespace gfx {

class Manager;
struct GpuMemory;

// How a texture is created (RTTI: `std::function<void(gfx::TextureInitArg&)>`).
struct TextureInitArg {
    s32 m_Width;              // 0x00
    s32 m_Height;             // 0x04
    s32 m_Depth;              // 0x08
    s32 m_ArrayLength;        // 0x0c
    nn::gfx::ImageFormat m_Format;  // 0x10
    s32 m_GpuAccessFlags;     // 0x14
    s32 m_MemoryIndex;        // 0x18: which of the manager's GPU memories holds it, -1 for its own
    s32 m_TileMode;           // 0x1c
    s32 m_MultisampleCount;   // 0x20
};
static_assert(sizeof(TextureInitArg) == 0x24, "TextureInitArg layout");
static_assert(offsetof(TextureInitArg, m_MultisampleCount) == 0x20, "TextureInitArg layout");

class Texture {
public:
    explicit Texture(Manager* manager) : m_Manager(manager) {}
    virtual ~Texture();  // 0x7100253e2c
    // Creates and destroys the views a render target adds (slots 2 and 3; empty here,
    // 0x710025403c and 0x7100254040).
    virtual void initializeTargets() {}
    virtual void finalizeTargets() {}

    // Creates the texture from `arg` (0x710024ef48), or in `memory` (0x710024f5b8).
    void initialize(const TextureInitArg& arg);
    void initialize(const TextureInitArg& arg, GpuMemory* memory);
    // Destroys the views and the texture; with `withTargets`, the render target views too
    // (0x710024f6e0).
    void finalize(bool withTargets);
    // Creates the nn::gfx texture and its views in the texture's GPU memory at `offset` (a new
    // block for ~0) and registers their descriptor slots; returns the offset (0x710024f058).
    u64 create(u64 offset);

    // Recreates the texture and its views at a new size (the shared colour buffers' resize
    // functions; the name is invented).
    void resize(s32 width, s32 height) {
        m_Info->SetWidth(width);
        m_Info->SetHeight(height);
        finalizeTargets();
        finalize(false);
        m_GpuOffset = create(m_GpuOffset);
        initializeTargets();
    }

    // The descriptor slot of the texture's first view, invalid when it has none.
    nn::gfx::DescriptorSlot getSlot() const {
        if (m_ViewSlots.empty() || m_ViewCount < 1) {
            return nn::gfx::DescriptorSlot();
        }
        return m_ViewSlots[0];
    }

    // The descriptor slot the texture's mip level `level` is bound as an image with, invalid when
    // it has none.
    nn::gfx::DescriptorSlot getImageSlot(s32 level) const {
        if (m_ImageSlots.empty() || m_ViewCount < level + 1) {
            return nn::gfx::DescriptorSlot();
        }
        return m_ImageSlots[level];
    }

    Manager* m_Manager;                              // 0x08
    std::unique_ptr<nn::gfx::TextureInfo> m_Info;    // 0x10
    s32 m_MemoryIndex = 0;                           // 0x18
    GpuMemory* m_Memory = nullptr;                   // 0x20
    s32 m_Width = 0;                                 // 0x28
    s32 m_Height = 0;                                // 0x2c
    std::unique_ptr<nn::gfx::Texture> m_Texture;     // 0x30
    std::unique_ptr<nn::gfx::TextureView[]> m_Views;       // 0x38: one per array layer
    std::unique_ptr<nn::gfx::TextureView[]> m_ArrayViews;  // 0x40
    s32 m_TargetCount = 1;                           // 0x48
    s32 m_ViewCount = 1;                             // 0x4c
    u64 m_GpuOffset = ~0ull;                         // 0x50
    std::vector<nn::gfx::DescriptorSlot> m_ViewSlots;       // 0x58
    std::vector<nn::gfx::DescriptorSlot> m_ArrayViewSlots;  // 0x70
    std::vector<nn::gfx::DescriptorSlot> m_ImageSlots;      // 0x88
    bool m_HasImageSlots = false;                    // 0xa0: m_ImageSlots were registered
    // Given to the nn::gfx texture by create when not empty (cleared by initialize).
    char m_DebugLabel[0x20];                         // 0xa1
    u8 pad_c1[0xc8 - 0xc1];
};
static_assert(sizeof(Texture) == 0xc8, "Texture layout");
static_assert(offsetof(Texture, m_ArrayViews) == 0x40, "Texture layout");
static_assert(offsetof(Texture, m_DebugLabel) == 0xa1, "Texture layout");

class ColorBuffer : public Texture {
public:
    explicit ColorBuffer(Manager* manager) : Texture(manager) {}
    ~ColorBuffer() override;  // 0x7100915268
    void initializeTargets() override { createTargets(m_Info->GetArrayLength(), m_Info->GetImageFormat()); }
    void finalizeTargets() override;  // 0x71009151a0

    // One color view of every layer, then one per layer (0x7100914f0c).
    void createTargets(s32 arrayLength, nn::gfx::ImageFormat format);
    // Destroys the views and the texture (0x71009150cc).
    void finalize();

    std::unique_ptr<nn::gfx::ColorTargetView[]> m_Targets;  // 0xc8
};
static_assert(sizeof(ColorBuffer) == 0xd0, "ColorBuffer layout");
static_assert(offsetof(ColorBuffer, m_Targets) == 0xc8, "ColorBuffer layout");

class DepthBuffer : public Texture {
public:
    explicit DepthBuffer(Manager* manager) : Texture(manager) {}
    ~DepthBuffer() override;  // 0x71009156fc
    void initializeTargets() override { createTargets(m_Info->GetArrayLength()); }
    void finalizeTargets() override;  // 0x7100915634

    // One depth view of every layer, then one per layer (0x71009153b0).
    void createTargets(s32 arrayLength);
    // Destroys the views and the texture (0x7100915564).
    void finalize();

    std::unique_ptr<nn::gfx::DepthStencilView[]> m_Targets;  // 0xc8
};
static_assert(sizeof(DepthBuffer) == 0xd0, "DepthBuffer layout");
static_assert(offsetof(DepthBuffer, m_Targets) == 0xc8, "DepthBuffer layout");

}  // namespace gfx
