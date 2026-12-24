#pragma once

// gfx::Texture and the render targets built on it, gfx::ColorBuffer and gfx::DepthBuffer: an nn::gfx texture,
// its views and their descriptor slots, owned. Member names are invented.

#include <memory>
#include <vector>

#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Enum.h"
#include "nn/gfx/gfx_Texture.h"
#include "types.h"

namespace gfx {

class Manager;
struct GpuMemory;

/** How a texture is created. */
struct TextureInitArg {
    /**
     * The values of m_MemoryIndex: which of the manager's GPU memories (Manager::m_Memories) holds the
     * texture.
     */
    enum Memory {
        MEMORY_OWN = -1,
        MEMORY_BUFFER = 0,
        MEMORY_CACHED = 1,
        MEMORY_INVISIBLE = 2,
    };

    s32 m_Width;              // 0x00
    s32 m_Height;             // 0x04
    s32 m_Depth;              // 0x08
    s32 m_ArrayLength;        // 0x0c
    nn::gfx::ImageFormat m_Format;  // 0x10
    s32 m_GpuAccessFlags;     // 0x14
    s32 m_MemoryIndex;        // 0x18: a Memory
    s32 m_StorageDimension;   // 0x1c: an nn::gfx::ImageStorageDimension
    s32 m_MultisampleCount;   // 0x20
};
static_assert(sizeof(TextureInitArg) == 0x24, "TextureInitArg layout");
static_assert(offsetof(TextureInitArg, m_MultisampleCount) == 0x20, "TextureInitArg layout");

/** An nn::gfx texture with its views and their descriptor slots. */
class Texture {
public:
    explicit Texture(Manager* manager) : m_Manager(manager) {}
    virtual ~Texture();
    /** Creates the views a render target adds; none here. */
    virtual void initializeTargets() {}
    virtual void finalizeTargets() {}

    /** Creates the texture from `arg`, or in `memory`. */
    void initialize(const TextureInitArg& arg);
    void initialize(const TextureInitArg& arg, GpuMemory* memory);
    /** Destroys the views and the texture; with `withTargets`, the render target views too. */
    void finalize(bool withTargets);
    /**
     * Creates the nn::gfx texture and its views in the texture's GPU memory at `offset` (a new block for ~0)
     * and registers their descriptor slots; returns the offset.
     */
    u64 create(u64 offset);

    /** Recreates the texture and its views at a new size (the shared colour buffers' resize functions). */
    void resize(s32 width, s32 height) {
        m_Info->SetWidth(width);
        m_Info->SetHeight(height);
        finalizeTargets();
        finalize(false);
        m_GpuOffset = create(m_GpuOffset);
        initializeTargets();
    }

    /** The descriptor slot of the texture's first view, invalid when it has none. */
    nn::gfx::DescriptorSlot getSlot() const {
        if (m_ViewSlots.empty() || m_ViewCount < 1) {
            return nn::gfx::DescriptorSlot();
        }
        return m_ViewSlots[0];
    }

    /**
     * The descriptor slot the texture's mip level `level` is bound as an image with, invalid when it has
     * none.
     */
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

/** A texture that colours are drawn into. */
class ColorBuffer : public Texture {
public:
    explicit ColorBuffer(Manager* manager) : Texture(manager) {}
    ~ColorBuffer() override;
    void initializeTargets() override { createTargets(m_Info->GetArrayLength(), m_Info->GetImageFormat()); }
    void finalizeTargets() override;

    /** Creates one color view of every layer, then one per layer. */
    void createTargets(s32 arrayLength, nn::gfx::ImageFormat format);
    /** Destroys the views and the texture. */
    void finalize();

    std::unique_ptr<nn::gfx::ColorTargetView[]> m_Targets;  // 0xc8
};
static_assert(sizeof(ColorBuffer) == 0xd0, "ColorBuffer layout");
static_assert(offsetof(ColorBuffer, m_Targets) == 0xc8, "ColorBuffer layout");

/** A texture that depths are drawn into. */
class DepthBuffer : public Texture {
public:
    explicit DepthBuffer(Manager* manager) : Texture(manager) {}
    ~DepthBuffer() override;
    void initializeTargets() override { createTargets(m_Info->GetArrayLength()); }
    void finalizeTargets() override;

    /** Creates one depth view of every layer, then one per layer. */
    void createTargets(s32 arrayLength);
    /** Destroys the views and the texture. */
    void finalize();

    std::unique_ptr<nn::gfx::DepthStencilView[]> m_Targets;  // 0xc8
};
static_assert(sizeof(DepthBuffer) == 0xd0, "DepthBuffer layout");
static_assert(offsetof(DepthBuffer, m_Targets) == 0xc8, "DepthBuffer layout");

}  // namespace gfx
