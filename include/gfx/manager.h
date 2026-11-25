#pragma once

// gfx::Manager, the renderer's owner of the nn::gfx device and the shared resources (RTTI names
// the class; its layout is only mapped where decompiled code reads it).

#include <cstring>
#include <functional>
#include <list>
#include <memory>
#include <string>
#include <vector>

#include "gfx/cam/viewproj.h"
#include "gfx/light_base.h"
#include "mem/manager.h"

#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Device.h"
#include "nn/gfx/gfx_Enum.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/util/util_StringUtil.h"
#include "types.h"

namespace gfx {

class Camera;
class ColorBuffer;
class FrameBuffer;
class DepthBuffer;
namespace models {
class BatchObj;
}
class CommandBuffer;
class DelayDelete;
class RenderObj;
struct GpuMemory;
struct TextureInitArg;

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
// The effect render parameters (the renderer keeps one at 0x378). The name is invented.
class EffectParamsSet {
public:
    // Switches to the effect parameters `id` (0x71009ecf0c).
    void change(const char* id, size_t length, bool immediate, bool tryOther);

    u8 pad_0[0x40];
    std::string m_Id;  // 0x40: of the parameters in use
};

// The graphics objects (gobj) of the map (the manager keeps one at 0x5a80). Only the switches
// the gfx natives set are mapped; the name is invented.
class GobjManager {
public:
    // Removes `obj` from the batched models (0x7100926b34; DefaultObj::destroy hands back each
    // model it was given; provisional name).
    void removeBatchObj(models::BatchObj* obj);

    u8 pad_0[0x3c0];
    bool m_IsAnimePaused;  // 0x3c0
    u8 pad_3c1[0x3fc - 0x3c1];
    bool m_DrawsModel;     // 0x3fc
};

class Renderer {
public:
    // A render object the renderer draws, by name ("SSAO", "EventFilter", ...), in the order of
    // their priorities.
    struct Entry {
        // The entry of `obj` called `name` (cut to 31 characters), which `deleter` destroys.
        template <class Deleter>
        Entry(const char* name, s32 priority, RenderObj* obj, Deleter&& deleter)
            // FAKE: the name is copied in the initialiser of m_Priority, before m_Obj is made
            // (main copies it before the unique pointer's stores), and m_Obj is moved from a
            // unique pointer of the lambda, whose converting constructor builds the
            // std::function in place (main stores its vtable before its target pointer).
            : m_Priority((nn::util::Strlcpy(m_Name, name, sizeof(m_Name)), priority)),
              m_Obj(std::unique_ptr<RenderObj, Deleter>(obj, static_cast<Deleter&&>(deleter))) {}

        char m_Name[0x20];  // 0x00
        s32 m_Priority;     // 0x20
        std::unique_ptr<RenderObj, std::function<void(RenderObj*)>> m_Obj;  // 0x30
    };

    void setUsesNormalOffset(bool uses) { m_UsesNormalOffset = uses; }
    void setAppliedType(s32 type) { m_AppliedType = type; }
    void setSilhouetteType(s32 type) { m_SilhouetteType = type; }

    // The render object called `name` if it is a T, else null.
    template <class T>
    T* find(const char* name) {
        std::vector<Entry>::iterator it = m_Entries.begin();
        std::vector<Entry>::iterator end = m_Entries.end();
        for (; it != end; ++it) {
            if (strcmp(it->m_Name, name) == 0) {
                break;
            }
        }
        if (it == end) {
            return nullptr;
        }
        return dynamic_cast<T*>(it->m_Obj.get());
    }

    // The render object called `name`, or null (0x710034a1e4).
    RenderObj* findObj(const char* name);

    // Adds `obj` to the objects the renderer draws, as `name`, at draw priority `priority`
    // (0x71003496b0, named by its deleter's lambda). The renderer destroys the object when the
    // entry goes.
    void _addImpl(RenderObj* obj, const char* name, s32 priority);
    void add(RenderObj* obj, const char* name, s32 priority) { _addImpl(obj, name, priority); }
    // Moves the render object called `name` to `priority` (0x710034a248).
    void setDrawPriority(const char* name, s32 priority);
    // Loads the render parameters `id` (the "fld_default" kind of name) and applies them
    // (0x710034e1f0).
    void loadRenderParams(const std::string& id, bool apply, bool inheritProbe);
    // Drops the parameters a "begin other render params" set (0x710035226c).
    void clearOtherRenderParams();

    // Switches to the character, item and other render parameters `id` (0x7100350c78,
    // 0x7100350f40).
    void changeCharaParams(const char* id, size_t length, bool immediate, bool tryOther);
    void changeItemParams(const char* id, size_t length, bool immediate, bool other, bool tryOther);
    // Ends BeginOtherRenderParams (0x71003524dc).
    void endOtherRenderParams();
    // Blends towards the sub render parameters `id` over `sec` seconds (0x710035133c), by place
    // (0x7100351be0), or sets the blend rate directly (0x710035181c).
    void changeSubRenderParams(std::string id, s32 mode, s32 ease, f32 sec);
    void changeSubRenderParamsByPlace(std::string place, f32 sec);
    void changeSubRenderParamsDirect(std::string id, bool noFinish, f32 rate);
    // Switches the grid light probe to `id` (0x7100351fa8).
    void changeGridLightProbe(const char* id, size_t length);
    // Sets the state of the sub settings of `place` (0x7100351e3c).
    void setSubSettingPlaceState(std::string place, s32 state);
    // Passes `event` with `arg` to every render object (0x710034d214).
    void sendEvent(s32 event, const void* arg);

    u8 pad_0[0x8];
    std::vector<Entry> m_Entries;  // 0x08
    // The player's position, which the player silhouette is centred above (provisional name).
    math::Vec3 m_PlayerPosition;   // 0x20
    u8 pad_30[0x40 - 0x30];
    s32 m_LightCastShadowMode;     // 0x40: SetFixedModeForLightCastShadow
    u8 pad_44[0x60 - 0x44];
    DirectionalLight m_GlobalLight;  // 0x60
    u8 pad_80[0x24d - 0x80];
    bool m_EnablesDarkFlame;       // 0x24d
    u8 pad_24e[0x2d4 - 0x24e];
    f32 m_PeraCharaDirectSpecularScale;  // 0x2d4
    std::string m_CharaParamsId;   // 0x2d8
    std::string m_ItemParamsId;    // 0x2f0
    u8 pad_308[0x378 - 0x308];
    EffectParamsSet* m_EffectParams;  // 0x378
    // The shadow receiver's "normalOffset", "appliedType" and "silhouetteType".
    bool m_UsesNormalOffset;   // 0x380
    s32 m_AppliedType;         // 0x384
    s32 m_SilhouetteType;      // 0x388
    u8 pad_38c[0x3b0 - 0x38c];
    nn::util::Vector3fType m_LightProbeBaseOffset;  // 0x3b0
    u8 pad_3c0[0x530 - 0x3c0];
    // The views of the scenes, by pass (SceneObj::m_Pass; the count is not traced).
    cam::RenderView m_Views[35];  // 0x530
    u8 pad_2600[0x2684 - 0x2600];
    // The visible share of the silhouette's source model (DefaultObj::updateQueryResults).
    f32 m_SilhouetteVisibility;    // 0x2684
    u8 pad_2688[0x2690 - 0x2688];
    s32 m_StartDrawPriority;       // 0x2690: where the filters start (SetStartDrawPriotiryTo*)
    u8 pad_2694[0x2699 - 0x2694];
    // SceneObjAfterReflection draws only while this is set.
    bool m_EnablesAfterReflection;  // 0x2699
    u8 pad_269a;
    // Set when that scene picked something to draw (provisional name).
    bool m_HasAfterReflection;  // 0x269b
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

    // The delayed deletion's target: the object's DelayDelete part, or the object itself for a type
    // without one (gfx::MemoryPoolSet, whose DelayT stores the object's own address).
    static DelayDelete* toDelayTarget(DelayDelete* obj) { return obj; }
    static DelayDelete* toDelayTarget(void* obj) { return static_cast<DelayDelete*>(obj); }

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
        DelayDelete* target = toDelayTarget(obj);
        Delay* delay = new DelayT(obj);
        delay->m_Target = target;
        delay->m_Serial = serial;
        queue.m_List.push_back(delay);
    }

    // Calls calcPost of every render object that is not hidden (0x710030da4c, provisional name).
    void calcPostRenderObjs();

    // Sets the viewport and the scissor rectangle of the screen (0x710030e064; provisional name).
    void setScreenViewport(CommandBuffer& buffer);

    // Removes the command buffer from the manager's list and deletes it (0x710030bb00).
    void destroyCommandBuffer(CommandBuffer* buffer);

    // Gives the sampler a slot in the sampler descriptor pool, or the slot of an equal sampler
    // already there (0x710030c0e8).
    nn::gfx::DescriptorSlot registerSampler(const nn::gfx::Sampler* sampler);

    // Creates the shared colour buffer `name`. `resize` is called when the screen size changes,
    // `setup` adjusts the texture before it is created and `copy` copies it (wld::GfxObj's
    // capture buffers) (0x710030bc00).
    ColorBuffer* createColorBuffer(const char* name, s32 width, s32 height, nn::gfx::ImageFormat format,
                                   std::function<void(ColorBuffer*, s32, s32)> resize,
                                   std::function<void(TextureInitArg&)> setup,
                                   std::function<bool(ColorBuffer*, s32, s32, CommandBuffer&, s32)> copy);
    // The shared colour buffer called `name` ("pre_hud", "full_r11g11b10", ...) (0x710030f408).
    ColorBuffer* findColorBuffer(const char* name);
    // The shared depth buffer called `name` ("full_d24s8", ...), or null (0x710030f6b0).
    DepthBuffer* findDepthBuffer(const char* name);

    nn::gfx::Device m_Device;  // 0x0000
    // The GPU memory the render objects' constant buffers are carved from.
    GpuMemory* m_BufferMemory;  // 0x3018
    u8 pad_3020[0x3040 - 0x3020];
    // The frame buffer the scene is drawn into (gfx::TracingPaperObj lights its layers into it).
    std::shared_ptr<FrameBuffer> m_FrameBuffer;  // 0x3040
    u8 pad_3050[0x3088 - 0x3050];
    s32 m_Width;   // 0x3088: of the screen the render objects draw to
    s32 m_Height;  // 0x308c
    u8 pad_3090[0x5950 - 0x3090];
    nn::util::Vector3fType m_ClearColor;  // 0x5950
    u8 pad_5960[0x5a78 - 0x5960];
    TextureLibrary* m_TextureLibrary;  // 0x5a78
    GobjManager* m_GobjManager;        // 0x5a80
    Renderer* m_Renderer;              // 0x5a88
    u8 pad_5a90[0x73d8 - 0x5a90];
    std::vector<Camera*> m_Cameras;  // 0x73d8: every camera created
    u8 pad_73f0[0x7408 - 0x73f0];
    std::vector<CommandBuffer*> m_CommandBuffers;  // 0x7408: every command buffer created
    // The delayed work and the count of works queued.
    struct DelayQueue {
        std::list<Delay*> m_List;  // 0x00
        s64 m_Serial;              // 0x18
    };

    DelayQueue m_DelayQueue;                       // 0x7420
    u8 pad_7440[0x7450 - 0x7440];
    // Switches of the scenes' update (provisional name): bit 0 keeps it serial, bits 2 and 3 run
    // the objects' calc and the models' calcWorld on the worker pool, bit 11 skips the
    // calcWorld of hidden models.
    u64 m_UpdateFlags;  // 0x7450
    // The screen is 1920x1080 rather than 1280x720 (provisional name; Fxaa::calc picks its texel size by it).
    bool m_IsDocked;  // 0x7458

    // The size scenes are drawn at: 3840x2160 when the screen has that size, else 1920x1080 or
    // 1280x720. Only inlined copies exist.
    s32 getScreenWidth() const {
        s32 screenWidth = m_Width;
        s32 screenHeight = m_Height;
        s32 width = m_IsDocked ? 1920 : 1280;
        if (screenWidth == 3840 && screenHeight == 2160) {
            width = 3840;
        }
        return width;
    }
    s32 getScreenHeight() const {
        s32 screenWidth = m_Width;
        s32 screenHeight = m_Height;
        s32 height = m_IsDocked ? 1080 : 720;
        if (screenWidth == 3840 && screenHeight == 2160) {
            height = 2160;
        }
        return height;
    }
};

// The manager in use (0x7102504d88). Defined in a unit not decompiled yet.
extern Manager* g_Manager;

}  // namespace gfx
