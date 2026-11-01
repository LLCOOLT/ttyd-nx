#pragma once

// gfx::Manager, the renderer's owner of the nn::gfx device and the shared resources (RTTI names
// the class; its layout is only mapped where decompiled code reads it).

#include <list>
#include <vector>

#include "mem/manager.h"

#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Device.h"
#include "nn/gfx/gfx_Sampler.h"
#include "types.h"

namespace gfx {

class CommandBuffer;
class DelayDelete;
struct GpuMemory;

// The textures the game's resource archives provide (the manager keeps one at 0x5a78). Not
// mapped yet; the name is invented.
class TextureLibrary {
public:
    // The descriptor slot of texture `name` in group `group`, invalid if none (0x710024bf2c).
    nn::gfx::DescriptorSlot findTexture(s32 group, const char* name);
};

// What draws the render objects (the manager keeps one at 0x5a88; 0x710034d214 passes an event to
// every object). Only the settings the render objects' parameters write are mapped; the name is
// invented.
class Renderer {
public:
    void setUsesNormalOffset(bool uses) { m_UsesNormalOffset = uses; }
    void setAppliedType(s32 type) { m_AppliedType = type; }
    void setSilhouetteType(s32 type) { m_SilhouetteType = type; }

    u8 pad_0[0x380];
    // The shadow receiver's "normalOffset", "appliedType" and "silhouetteType".
    bool m_UsesNormalOffset;   // 0x380
    s32 m_AppliedType;         // 0x384
    s32 m_SilhouetteType;      // 0x388
};

class Manager {
public:
    // The heap the delayed work and the graphics objects' own allocations come from.
    static const s32 HEAP = 3;
    // Frames the manager waits before running delayed work (the GPU may still use the object).
    static const s32 DELAY_FRAMES = 2;

    // Work run a few frames later (RTTI gfx::Manager::Delay). Subclasses: fs::FileDeleter,
    // destroyColorBuffer's DelayCleanup and delayDelete's DelayT.
    class Delay {
    public:
        virtual ~Delay() {}  // 0x71002594c4 (one copy for every subclass)
        virtual void exec() = 0;

        static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, HEAP); }
        static void operator delete(void* ptr) { mem::g_Manager->GetAllocator(HEAP)->Free(ptr); }

        s32 m_Frames = DELAY_FRAMES;  // 0x08
        DelayDelete* m_Target;  // 0x10
        s64 m_Serial;           // 0x18: the manager's count when the work was queued
    };

    // Deletes `obj` once the GPU can no longer be using it. Only inlined copies exist; each
    // instance has its own DelayT (RTTI `gfx::Manager::delayDelete<gfx::Camera>(gfx::Camera*)::DelayT`).
    template <class T>
    void delayDelete(T* obj) {
        class DelayT : public Delay {
        public:
            explicit DelayT(T* obj) : m_Obj(obj) {}
            void exec() override { delete m_Obj; }

            T* m_Obj;  // 0x20
        };
        DelayQueue& queue = m_DelayQueue;
        s64 serial = queue.m_Serial++;
        if (queue.m_Serial < 0) {
            queue.m_Serial = 0;
        }
        DelayDelete* target = obj;
        Delay* delay = new DelayT(obj);
        delay->m_Target = target;
        delay->m_Serial = serial;
        queue.m_List.push_back(delay);
    }

    // Removes the command buffer from the manager's list and deletes it (0x710030bb00).
    void destroyCommandBuffer(CommandBuffer* buffer);

    // Gives the sampler a slot in the sampler descriptor pool, or the slot of an equal sampler
    // already there (0x710030c0e8).
    nn::gfx::DescriptorSlot registerSampler(const nn::gfx::Sampler* sampler);

    nn::gfx::Device m_Device;  // 0x0000
    // The GPU memory the render objects' constant buffers are carved from.
    GpuMemory* m_BufferMemory;  // 0x3018
    u8 pad_3020[0x3088 - 0x3020];
    s32 m_Width;   // 0x3088: of the screen the render objects draw to
    s32 m_Height;  // 0x308c
    u8 pad_3090[0x5a78 - 0x3090];
    TextureLibrary* m_TextureLibrary;  // 0x5a78
    u8 pad_5a80[0x5a88 - 0x5a80];
    Renderer* m_Renderer;              // 0x5a88
    u8 pad_5a90[0x7408 - 0x5a90];
    std::vector<CommandBuffer*> m_CommandBuffers;  // 0x7408: every command buffer created
    // The delayed work and the count of works queued.
    struct DelayQueue {
        std::list<Delay*> m_List;  // 0x00
        s64 m_Serial;              // 0x18
    };

    DelayQueue m_DelayQueue;                       // 0x7420
};

// The manager in use (0x7102504d88). Defined in a unit not decompiled yet.
extern Manager* g_Manager;

}  // namespace gfx
