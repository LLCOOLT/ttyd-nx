// gfx::Manager, the owner of the nn::gfx device, the memory, the descriptor pools and the frame buffers that
// everything drawn shares.

#include "gfx/manager.h"

#include <algorithm>
#include <list>
#include <mutex>
#include <string>
#include <typeinfo>

#include "gfx/camera.h"
#include "gfx/command_buffer.h"
#include "gfx/final_obj.h"
#include "gfx/frame_buffer.h"
#include "gfx/grass/grass_model.h"
#include "gfx/texture.h"
#include "nn/gfx/gfx_Initialize.h"
#include "nv/nv_Graphics.h"
#include "gfx/render_obj.h"
#include "gfx/task.h"

namespace gfx {

inline GobjManager::GobjManager(Manager* manager) : m_Manager(manager) {}

namespace {

/** Gives `f` back. */
// FAKE: a template that does nothing; it keeps the numbering of the file's lambdas.
template <class F>
auto StandIn(F f) {
    return f;
}

/** The test the list removals pass to std::remove_if: whether an entry is `target`. */
template <class T>
struct Is {
    T* target;
    bool operator()(T* entry) const { return entry == target; }
};

}  // namespace

/** What nvnDeviceGetInteger is asked for, by the graphics library's own names. */
const s32 NVN_DEVICE_INFO_RESERVED_TEXTURE_DESCRIPTORS = 0x11;
const s32 NVN_DEVICE_INFO_RESERVED_SAMPLER_DESCRIPTORS = 0x12;
const s32 NVN_DEVICE_INFO_QUEUE_COMMAND_MEMORY_MIN_SIZE = 0x52;

/** The allocation functions given to NVN: heap 3 of the game's memory manager. */
static void* NvAllocate(size_t size, size_t alignment, void*) {
    return mem::g_Manager->Alloc(size, alignment, Manager::HEAP);
}

/** Frees a block of the graphics driver. */
static void NvFree(void* address, void*) {
    if (address != nullptr) {
        mem::g_Manager->GetAllocator(Manager::HEAP)->Free(address);
    }
}

/** Changes the size of a block of the graphics driver. */
static void* NvReallocate(void* address, size_t size, void*) {
    if (address == nullptr) {
        return mem::g_Manager->Alloc(size, 0x10, 0);
    }
    return mem::g_Manager->GetAllocator(Manager::HEAP)->Reallocate(address, size);
}

/** Sets g_Manager. */
ManagerSelf::ManagerSelf(Manager* manager) {
    g_Manager = manager;
}

/** Clears the members and starts the worker threads; initialize does the rest. */
Manager::Manager() : ManagerSelf(this), m_DescriptorMutex(true) {
    m_DrawThreads[0] = nullptr;
    m_DrawThreads[1] = nullptr;
    m_DrawThreads[2] = nullptr;
    nn::util::VectorZero(&m_ClearColor);
    // As the boot scene does before it starts the renderer (scene::A_Boot). The renderer is still null here.
    m_UpdateFlags |= UPDATE_ALL;
    Renderer* renderer = m_Renderer;
    if (renderer != nullptr) {
        renderer->m_EnablesLights = true;
        renderer->m_EnablesPostEffects = true;
        renderer->m_LocalShadowMode = Renderer::LOCAL_SHADOW_MODE_VSM;
    }
    m_TaskManager.reset(new TaskManager);
    m_TaskManager->startThreads();
}

/** Notes how much the three GPU memories have handed out, for popMemoryOffsets. */
void Manager::pushMemoryOffsets() {
    m_BufferMemory->m_SavedOffsets.push_back(m_BufferMemory->m_Offset);
    m_CachedMemory->m_SavedOffsets.push_back(m_CachedMemory->m_Offset);
    m_InvisibleMemory->m_SavedOffsets.push_back(m_InvisibleMemory->m_Offset);
}

/** Forgets the last saved offset. */
static inline void PopBackSavedOffset(std::deque<ptrdiff_t>& savedOffsets) {
    savedOffsets.pop_back();
}

/** Gives back what the GPU memories have handed out since the last push. */
void Manager::popMemoryOffsets() {
    GpuMemory* buf = m_BufferMemory;
    buf->m_Offset = buf->m_SavedOffsets.back();
    PopBackSavedOffset(buf->m_SavedOffsets);
    GpuMemory* cached = m_CachedMemory;
    cached->m_Offset = cached->m_SavedOffsets.back();
    PopBackSavedOffset(cached->m_SavedOffsets);
    GpuMemory* invis = m_InvisibleMemory;
    invis->m_Offset = invis->m_SavedOffsets.back();
    PopBackSavedOffset(invis->m_SavedOffsets);
}

/** The format of a colour buffer that is not used. */
static const nn::gfx::ImageFormat FORMAT_NONE = static_cast<nn::gfx::ImageFormat>(0);

/**
 * Registers the image views of `texture`, if it has none yet, so that a compute pass can write it.
 */
static void EnableImageSlots(Texture* texture) {
    texture->m_HasImageSlots = true;
    if (texture->m_ImageSlots.empty() && texture->m_ViewCount != 0) {
        texture->m_ImageSlots.resize(texture->m_ViewCount);
        for (s32 i = 0; i < texture->m_ViewCount; i++) {
            texture->m_ImageSlots[i] = texture->m_Manager->registerImage(&texture->m_Views[i]);
        }
    }
}

/** Sets the colour that clearColors clears the first colour buffer of `frame` to. */
static void SetClearColor(FrameBuffer* frame, f32 r, f32 g, f32 b, f32 a) {
    frame->m_ClearColor[0] = r;
    frame->m_ClearColor[1] = g;
    frame->m_ClearColor[2] = b;
    frame->m_ClearColor[3] = a;
}

/** Describes a frame buffer with `count` colour buffers (`color0` to `color2`). */
static FrameBuffer::Info MakeFrameBufferInfo(s32 width, s32 height, s32 count, nn::gfx::ImageFormat color0,
                                             nn::gfx::ImageFormat color1, nn::gfx::ImageFormat color2,
                                             nn::gfx::ImageFormat depthFormat, bool hasDepth) {
    FrameBuffer::Info info;
    info.m_Width = width;
    info.m_Height = height;
    std::memset(info.m_ColorFormats, 0, sizeof(info.m_ColorFormats));
    info.m_DepthFormat = depthFormat;
    info.m_HasColor = true;
    info.m_HasDepth = hasDepth;
    std::memset(info.m_MipCounts, 0, sizeof(info.m_MipCounts));
    info.m_MipCounts[0] = 1;
    info.m_ColorFormats[0] = color0;
    if (count > 1) {
        info.m_ColorFormats[1] = color1;
    }
    if (count > 2) {
        info.m_ColorFormats[2] = color2;
    }
    info.m_ColorCount = count;
    info.m_ArrayLength = 1;
    return info;
}

/** Takes `words` as the bits of `count` slots, all free. */
static void InitializeSlotBits(Manager::SlotBits& bits, u64* words, s32 count) {
    bits.m_Words = words;
    bits.m_Count = count;
    bits.reset();
}

/** Has `frame` draw with the depth buffer of `other`. */
static void ShareDepth(FrameBuffer* frame, const FrameBuffer& other) {
    frame->m_SharedDepth = other.m_SharedDepth == nullptr ? other.m_Depth.get() : other.m_SharedDepth;
}

/**
 * Creates the shared depth buffer `name` in the first free slot. `resize` is called when the screen size
 * changes.
 */
void CreateDepthBuffer(Manager* manager, const char* name, s32 width, s32 height, nn::gfx::ImageFormat format,
                              const std::function<void(DepthBuffer*, s32, s32)>& resize) {
    for (Manager::GeneralBuffer<DepthBuffer>& general : manager->m_GeneralDepthBuffers) {
        if (general.m_Buffer != nullptr) {
            continue;
        }
        general.m_Name = name;
        general.m_Buffer.reset(new DepthBuffer(manager));
        TextureInitArg arg;
        arg.m_Width = width;
        arg.m_Height = height;
        arg.m_Depth = 1;
        arg.m_ArrayLength = 1;
        arg.m_StorageDimension = nn::gfx::ImageStorageDimension_2d;
        arg.m_MemoryIndex = TextureInitArg::MEMORY_INVISIBLE;
        arg.m_MultisampleCount = 1;
        arg.m_Format = format;
        arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture | nn::gfx::GpuAccess_DepthStencil;
        DepthBuffer* buffer = general.m_Buffer.get();
        buffer->initialize(arg);
        buffer->createTargets(arg.m_ArrayLength);
        general.m_Resize = resize;
        return;
    }
}

/**
 * Sets the graphics up when the game starts: the device and the display, the GPU memories, the frame's
 * command buffer, the descriptor pools, the four frame buffers every scene draws into, the general buffers,
 * the shader and texture libraries, the renderer and its "Final" pass.
 */
void Manager::initialize() {
    // NVN takes its memory from the graphics heap: 25 MB to start with.
    nv::SetGraphicsAllocator(NvAllocate, NvFree, NvReallocate, nullptr);
    void* graphicsMemory = mem::g_Manager->Alloc(0x1900000, 0x1000, HEAP);
    nv::InitializeGraphics(graphicsMemory, 0x1900000);
    // The default display and a layer on it.
    nn::vi::Initialize();
    nn::vi::OpenDefaultDisplay(&m_Display);
    m_Width = 1600;
    m_Height = 900;
    m_RequestedWidth = 1600;
    m_RequestedHeight = 900;
    m_ShadowMapSizeSetChanged = false;
    nn::vi::CreateLayer(&m_Layer, m_Display);
    nn::gfx::Initialize();
    {
        nn::gfx::DeviceInfo deviceInfo;
        deviceInfo.SetDefault();
        deviceInfo.SetDebugMode(0);
        m_Device.Initialize(deviceInfo);
        nvnDeviceSetDepthMode(m_Device.ToNvnDevice(), 1);
    }
    {
        GpuMemory::InitArg arg;
        arg.m_Name = "Pool_Uncached";
        arg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
        arg.m_Size = 0x3d00000;
        m_BufferMemory = createGpuMemory(arg);
        arg.m_Name = "Pool_Cached";
        arg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuCached | nn::gfx::MemoryPoolProperty_GpuCached;
        arg.m_Size = 0x80000;
        m_CachedMemory = createGpuMemory(arg);
        arg.m_Name = "Pool_Invisible";
        arg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuInvisible | nn::gfx::MemoryPoolProperty_GpuCached |
                             nn::gfx::MemoryPoolProperty_Compressible;
        arg.m_Size = 0x14180000;
        m_InvisibleMemory = createGpuMemory(arg);
    }

    // The swap chain on the layer: two 1920x1080 R8G8B8A8 scan buffers carved from m_InvisibleMemory.
    {
        nn::gfx::SwapChainInfo swapChainInfo;
        swapChainInfo.SetDefault();
        swapChainInfo.SetHeight(1080);
        swapChainInfo.SetLayer(m_Layer);
        swapChainInfo.SetFormat(nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm);
        swapChainInfo.SetWidth(1920);
        swapChainInfo.SetBufferCount(2);
        size_t scanBufferSize = nn::gfx::SwapChain::CalculateScanBufferSize(&m_Device, swapChainInfo);
        size_t scanBufferAlignment = nn::gfx::SwapChain::CalculateScanBufferAlignment(&m_Device, swapChainInfo);
        GpuMemory* invisibleMemory = m_InvisibleMemory;
        ptrdiff_t scanBufferOffset = invisibleMemory->allocate(scanBufferAlignment, scanBufferSize);
        m_SwapChain.Initialize(&m_Device, swapChainInfo, &invisibleMemory->m_Pool, scanBufferOffset, scanBufferSize);
        m_SwapChain.GetScanBuffers(m_ScanBuffers, 2);
        m_SwapChain.GetScanBufferViews(m_ScanBufferViews, 2);
    }

    // The queue, made by hand: twice the device's minimum command memory, and the same as the flush threshold.
    nn::gfx::Queue::Data* queue = m_Queue.ToData();
    queue->pDevice = &m_Device;
    queue->pNvnQueue = queue->nvnQueue;
    {
        NVNqueueBuilder queueBuilder;
        nvnQueueBuilderSetDevice(&queueBuilder, m_Device.ToNvnDevice());
        nvnQueueBuilderSetDefaults(&queueBuilder);
        int minCommandMemory = 0;
        nvnDeviceGetInteger(m_Device.ToNvnDevice(), NVN_DEVICE_INFO_QUEUE_COMMAND_MEMORY_MIN_SIZE, &minCommandMemory);
        nvnQueueBuilderSetCommandMemorySize(&queueBuilder, minCommandMemory * 2L);
        nvnQueueBuilderSetCommandFlushThreshold(&queueBuilder, minCommandMemory * 2L);
        size_t queueMemorySize = nvnQueueBuilderGetQueueMemorySize(&queueBuilder);
        m_QueueMemory = mem::g_Manager->Alloc(queueMemorySize, 0x1000, HEAP);
        nvnQueueBuilderSetQueueMemory(&queueBuilder, m_QueueMemory, queueMemorySize);
        nvnQueueInitialize(static_cast<NVNqueue*>(queue->pNvnQueue), &queueBuilder);
        queue->state = 1;
        queue->flags &= ~1;
    }

    // The fences the frame waits on and the semaphores the swap chain signals.
    {
        nn::gfx::FenceInfo fenceInfo;
        fenceInfo.SetDefault();
        m_SubmitFences[0].Initialize(&m_Device, fenceInfo);
        m_SubmitFences[1].Initialize(&m_Device, fenceInfo);
        m_AcquireFences[0].Initialize(&m_Device, fenceInfo);
        m_AcquireFences[1].Initialize(&m_Device, fenceInfo);
        nn::gfx::SemaphoreInfo semaphoreInfo;
        semaphoreInfo.SetDefault();
        m_AcquireSemaphores[0].Initialize(&m_Device, semaphoreInfo);
        m_AcquireSemaphores[1].Initialize(&m_Device, semaphoreInfo);
    }

    // The command buffer every frame is recorded into.
    {
        CommandBuffer::InitArg commandArg;
        commandArg.m_Name = "main";
        commandArg.m_Type = nn::gfx::CommandBufferType_Direct;
        commandArg.m_CommandSize = 0x100000;
        commandArg.m_ControlSize = 0xc000;
        CommandBuffer* commandBuffer = new CommandBuffer(this, commandArg);
        m_CommandBuffers.push_back(commandBuffer);
        m_CommandBuffer = commandBuffer;
    }

    // The descriptor pools: 256 samplers and 32768 textures after the slots NVN reserves.
    nvnDeviceGetInteger(m_Device.ToNvnDevice(), NVN_DEVICE_INFO_RESERVED_SAMPLER_DESCRIPTORS, &m_SamplerSlotBase);
    nvnDeviceGetInteger(m_Device.ToNvnDevice(), NVN_DEVICE_INFO_RESERVED_TEXTURE_DESCRIPTORS, &m_TextureSlotBase);
    InitializeSlotBits(m_SamplerSlotBits, m_SamplerSlotWords, SAMPLER_SLOT_COUNT);
    m_SamplerSlotBits.reset();
    {
        nn::gfx::DescriptorPoolInfo info;
        info.SetDefault();
        info.SetDescriptorPoolType(nn::gfx::DescriptorPoolType_Sampler);
        info.SetSlotCount(m_SamplerSlotBase + SAMPLER_SLOT_COUNT);
        size_t size = nn::gfx::DescriptorPool::GetDescriptorPoolMemorySize(&m_Device, info);
        size_t alignment = nn::gfx::DescriptorPool::GetDescriptorPoolMemoryAlignment(&m_Device, info);
        GpuMemory* bufferMemory = m_BufferMemory;
        ptrdiff_t offset = bufferMemory->allocate(alignment, size);
        m_SamplerPool.Initialize(&m_Device, info, &bufferMemory->m_Pool, offset, size);
    }
    InitializeSlotBits(m_TextureSlotBits, m_TextureSlotWords, TEXTURE_SLOT_COUNT);
    m_TextureSlotBits.reset();
    {
        nn::gfx::DescriptorPoolInfo info;
        info.SetDefault();
        info.SetDescriptorPoolType(nn::gfx::DescriptorPoolType_TextureView);
        info.SetSlotCount(m_TextureSlotBase + TEXTURE_SLOT_COUNT);
        size_t size = nn::gfx::DescriptorPool::GetDescriptorPoolMemorySize(&m_Device, info);
        size_t alignment = nn::gfx::DescriptorPool::GetDescriptorPoolMemoryAlignment(&m_Device, info);
        GpuMemory* bufferMemory = m_BufferMemory;
        ptrdiff_t offset = bufferMemory->allocate(alignment, size);
        m_TexturePool.Initialize(&m_Device, info, &bufferMemory->m_Pool, offset, size);
    }

    // The frame buffers every scene draws into; all start at 1600x900 and Manager::main resizes them. The
    // G-buffer: albedo (RGBA8), normal (RGB10A2), material parameters (RGBA8), D24S8 depth.
    {
        FrameBuffer::Info info =
            MakeFrameBufferInfo(1600, 900, 3, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm,
                                nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, nn::gfx::ImageFormat_D24_Unorm_S8_Uint, true);
        m_GBuffer = std::make_shared<FrameBuffer>(this);
        m_GBuffer->initialize(info, nullptr);
        SetClearColor(m_GBuffer.get(), 0.5f, 0.5f, 0.5f, 1.0f);
    }
    // The shared targets (one RGB10A2 colour, D24S8 depth).
    {
        FrameBuffer::Info info = MakeFrameBufferInfo(1600, 900, 1, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm, FORMAT_NONE, FORMAT_NONE,
                                                     nn::gfx::ImageFormat_D24_Unorm_S8_Uint, true);
        m_SharedFrameBuffer = std::make_shared<FrameBuffer>(this);
        m_SharedFrameBuffer->initialize(info, nullptr);
        SetClearColor(m_SharedFrameBuffer.get(), 0.5f, 0.5f, 0.5f, 1.0f);
    }
    // The lit scene: HDR colour (R11G11B10 float) and RGBA8, no depth of its own: it uses the
    // G-buffer's. Both colours can be written as images (the tiled deferred shading's compute).
    {
        FrameBuffer::Info info = MakeFrameBufferInfo(1600, 900, 2, nn::gfx::ImageFormat_R11_G11_B10_Float,
                                                     nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, FORMAT_NONE,
                                                     nn::gfx::ImageFormat_D32_Float, false);
        m_FrameBuffer = std::make_shared<FrameBuffer>(this);
        m_FrameBuffer->initialize(info, nullptr);
        SetClearColor(m_FrameBuffer.get(), 0.0f, 0.0f, 0.0f, 1.0f);
        ShareDepth(m_FrameBuffer.get(), *m_GBuffer);
        EnableImageSlots(m_FrameBuffer->m_Colors[0].get());
        EnableImageSlots(m_FrameBuffer->m_Colors[1].get());
    }
    // The output-size scene buffer (1920x1080 RGB10A2, D16 depth): the 2D layers and the final
    // pass, which copies it to the display.
    {
        FrameBuffer::Info info = MakeFrameBufferInfo(1920, 1080, 1, nn::gfx::ImageFormat_R10_G10_B10_A2_Unorm, FORMAT_NONE, FORMAT_NONE,
                                                     nn::gfx::ImageFormat_D16_Unorm, true);
        m_SceneFrameBuffer = std::make_shared<FrameBuffer>(this);
        m_SceneFrameBuffer->initialize(info, nullptr);
        SetClearColor(m_SceneFrameBuffer.get(), 0.5f, 0.5f, 0.5f, 1.0f);
    }
    // The colours and the depth the device is to clear fast, by format.
    {
        const f32 black0[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        nvnDeviceRegisterFastClearColor(m_Device.ToNvnDevice(), black0, 0x29);
        const f32 gray0[4] = {0.5f, 0.5f, 0.5f, 1.0f};
        nvnDeviceRegisterFastClearColor(m_Device.ToNvnDevice(), gray0, 0x29);
        const f32 white0[4] = {1.0f, 1.0f, 1.0f, 0.0f};
        nvnDeviceRegisterFastClearColor(m_Device.ToNvnDevice(), white0, 0x3f);
        const f32 black1[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        nvnDeviceRegisterFastClearColor(m_Device.ToNvnDevice(), black1, 0x3f);
        const f32 gray1[4] = {0.5f, 0.5f, 0.5f, 1.0f};
        nvnDeviceRegisterFastClearColor(m_Device.ToNvnDevice(), gray1, 0x25);
        const f32 black2[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        nvnDeviceRegisterFastClearColor(m_Device.ToNvnDevice(), black2, 0x25);
        const f32 yellow0[4] = {0.5f, 0.5f, 0.0f, 1.0f};
        nvnDeviceRegisterFastClearColor(m_Device.ToNvnDevice(), yellow0, 0x3d);
        const f32 gray2[4] = {0.5f, 0.5f, 0.5f, 1.0f};
        nvnDeviceRegisterFastClearColor(m_Device.ToNvnDevice(), gray2, 0x3d);
    }
    nvnDeviceRegisterFastClearDepth(m_Device.ToNvnDevice(), 1.0f);

    _initializeGeneralBuffer();

    // The viewport-scissor states of the three draw threads: scissor on, one viewport and one
    // scissor of the screen's size.
    nn::gfx::ViewportScissorStateInfo viewportScissorInfo{};
    viewportScissorInfo.SetDefault();
    viewportScissorInfo.SetScissorEnabled(true);
    nn::gfx::ViewportStateInfo viewportInfo{};
    viewportInfo.SetDefault();
    viewportInfo.SetWidth(static_cast<f32>(m_Width));
    viewportInfo.SetHeight(static_cast<f32>(m_Height));
    nn::gfx::ScissorStateInfo scissorInfo{};
    scissorInfo.SetDefault();
    scissorInfo.SetWidth(m_Width);
    scissorInfo.SetHeight(m_Height);
    viewportScissorInfo.SetViewportStateInfoArray(&viewportInfo, 1);
    viewportScissorInfo.SetScissorStateInfoArray(&scissorInfo, 1);
    for (s32 i = 0; i < 3; i++) {
        u8* memory = m_ViewportStates[i].m_Memory;
        size_t size = nn::gfx::ViewportScissorState::GetRequiredMemorySize(viewportScissorInfo);
        m_ViewportStates[i].m_State.SetMemory(memory, size);
        m_ViewportStates[i].m_State.Initialize(&m_Device, viewportScissorInfo);
    }
    m_FenceTimeout = nn::TimeSpan::FromNanoSeconds(1000000000);
    m_FrameIndex = 0;

    // The shader archives (all of the game's list), the texture library, the renderer and the
    // graphics objects of the maps; each replaces (and destroys) an earlier one.
    ShaderLibrary* shaders = new ShaderLibrary();
    ShaderLibrary* oldShaders = m_ShaderLibrary;
    m_ShaderLibrary = shaders;
    delete oldShaders;
    m_ShaderLibrary->load(nullptr);
    TextureLibrary* textures = new TextureLibrary(this);
    TextureLibrary* oldTextures = m_TextureLibrary;
    m_TextureLibrary = textures;
    delete oldTextures;
    Renderer* renderer = new Renderer(*this);
    Renderer* oldRenderer = m_Renderer;
    m_Renderer = renderer;
    delete oldRenderer;
    m_Renderer->initialize();
    GobjManager* newGobj = new GobjManager(this);
    GobjManager* oldGobj = m_GobjManager;
    m_GobjManager = newGobj;
    delete oldGobj;
    GobjManager* gobj = m_GobjManager;
    gobj->m_RestoreFrames = 0x1e0;
    static const f32 INFLUENCE_FILL[2] = {0.9f, 0.7f};
    std::memcpy(gobj->m_InfluenceFill, INFLUENCE_FILL, sizeof(INFLUENCE_FILL));
    gobj->m_TiltsBySway = true;
    gobj->m_IsAnimePaused = false;
    gobj->m_SwayScale = 0.01f;
    gobj->m_BatchRadius = 4.0f;
    gobj->m_AnimFrameOffset = 16.0f;
    for (s32 i = 0; i < 9; i++) {
        gobj->m_MapParams[i] = 1.5f;
    }
    gobj->m_InfluenceReach = -1.25f;
    // The map's light probes.
    m_LightProbes = std::make_shared<LightProbeManager>(this);

    // The last pass: the finished picture into the display's scan buffer.
    Renderer* finalRenderer = m_Renderer;
    FinalObj* final = new FinalObj(*finalRenderer->m_Manager);
    finalRenderer->add(final, "Final", 0xff);
    final->m_HideFlags &= ~RenderObj::HIDE_BY_SCRIPT;
}

/** Creates the shared buffers that every pass may use; they follow the size the scenes are drawn at. */
void Manager::_initializeGeneralBuffer() {
    // FAKE: function objects that do nothing; they keep the numbering of the file's lambdas.
    [[maybe_unused]] auto standIn0 = StandIn([] {});
    [[maybe_unused]] auto standIn1 = StandIn([] {});
    [[maybe_unused]] auto standIn2 = StandIn([] {});
    [[maybe_unused]] auto standIn3 = StandIn([] {});
    [[maybe_unused]] auto standIn4 = StandIn([] {});
    [[maybe_unused]] auto standIn5 = StandIn([] {});
    createColorBuffer("full_r11g11b10", 1600, 900, nn::gfx::ImageFormat_R11_G11_B10_Float,
                      [](ColorBuffer* buffer, s32 width, s32 height) { buffer->resize(width, height); },
                      std::function<void(TextureInitArg&)>(),
                      std::function<bool(ColorBuffer*, s32, s32, CommandBuffer&, s32)>());
    createColorBuffer("full_r8g8b8a8", 1600, 900, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm,
                      [](ColorBuffer* buffer, s32 width, s32 height) { buffer->resize(width, height); },
                      std::function<void(TextureInitArg&)>(),
                      std::function<bool(ColorBuffer*, s32, s32, CommandBuffer&, s32)>());
    CreateDepthBuffer(this, "full_d24s8", 1600, 900, nn::gfx::ImageFormat_D24_Unorm_S8_Uint,
                      [](DepthBuffer* buffer, s32 width, s32 height) { buffer->resize(width, height); });
}

/** Adds `camera` to the manager's camera list. */
void Manager::addCamera(Camera* camera) { m_Cameras.push_back(camera); }

/** Adds a GPU memory to the manager's list. */
void Manager::addGpuMemory(GpuMemory* memory) { m_GpuMemories.push_back(memory); }

/** Adds a command buffer to the ones the manager flips each frame. */
void Manager::addCommandBuffer(CommandBuffer* buffer) { m_CommandBuffers.push_back(buffer); }

/** Takes `camera` off the manager's cameras. */
void Manager::removeCamera(Camera* camera) {
    m_Cameras.erase(std::remove_if(m_Cameras.begin(), m_Cameras.end(), Is<Camera>{camera}), m_Cameras.end());
    delayDelete(camera);
}

/** Takes `memory` off the manager's list and deletes it. */
void Manager::removeGpuMemory(GpuMemory* memory) {
    m_GpuMemories.erase(std::remove_if(m_GpuMemories.begin(), m_GpuMemories.end(), Is<GpuMemory>{memory}),
                        m_GpuMemories.end());
    delete memory;
}

/** Makes a GPU memory that the manager owns. */
GpuMemory* Manager::createGpuMemory(const GpuMemory::InitArg& arg) {
    GpuMemory* memory = new GpuMemory(this, arg);
    m_GpuMemories.push_back(memory);
    return memory;
}

extern NVNboolean (*pfnc_nvnSamplerCompare)(const NVNsampler* sampler1, const NVNsampler* sampler2);
/** Whether two samplers are the same. */
inline NVNboolean nvnSamplerCompare(const NVNsampler* sampler1, const NVNsampler* sampler2) {
    return pfnc_nvnSamplerCompare(sampler1, sampler2);
}
extern void (*pfnc_nvnSamplerPoolRegisterSampler)(const void* samplerPool, int id, const NVNsampler* sampler);
/** Puts `sampler` into the sampler pool under `id`. */
inline void nvnSamplerPoolRegisterSampler(const void* samplerPool, int id, const NVNsampler* sampler) {
    pfnc_nvnSamplerPoolRegisterSampler(samplerPool, id, sampler);
}

/** Registers `sampler` in the sampler pool and returns its descriptor slot. */
nn::gfx::DescriptorSlot Manager::registerNvnSampler(NVNsampler* sampler) {
    std::lock_guard<nn::os::Mutex> lock(m_DescriptorMutex);
    nn::gfx::DescriptorSlot result;
    for (std::unordered_map<NVNsampler*, s32>::iterator it = m_SamplerSlots.begin(); it != m_SamplerSlots.end();
         ++it) {
        if (nvnSamplerCompare(it->first, sampler)) {
            m_SamplerPool.GetDescriptorSlot(&result, it->second);
            return result;
        }
    }
    s32 slot;
    {
        std::lock_guard<nn::os::Mutex> bitsLock(m_DescriptorMutex);
        slot = m_SamplerSlotBits.acquire(m_SamplerSlotBase);
    }
    NVNsampler* copy = static_cast<NVNsampler*>(mem::g_Manager->Alloc(0x40, 0x10, 0));
    NVNsamplerBuilder builder;
    nvnSamplerBuilderSetDefaults(&builder);
    nvnSamplerBuilderSetDevice(&builder, m_Device.ToNvnDevice());
    {
        NVNminFilter minFilter;
        NVNmagFilter magFilter;
        nvnSamplerGetMinMagFilter(sampler, &minFilter, &magFilter);
        nvnSamplerBuilderSetMinMagFilter(&builder, minFilter, magFilter);
    }
    {
        NVNwrapMode wrapS, wrapT, wrapR;
        nvnSamplerGetWrapMode(sampler, &wrapS, &wrapT, &wrapR);
        nvnSamplerBuilderSetWrapMode(&builder, wrapS, wrapT, wrapR);
    }
    {
        f32 minLod, maxLod;
        nvnSamplerGetLodClamp(sampler, &minLod, &maxLod);
        nvnSamplerBuilderSetLodClamp(&builder, minLod, maxLod);
    }
    nvnSamplerBuilderSetLodBias(&builder, nvnSamplerGetLodBias(sampler));
    {
        NVNcompareMode compareMode;
        NVNcompareFunc compareFunc;
        nvnSamplerGetCompare(sampler, &compareMode, &compareFunc);
        nvnSamplerBuilderSetCompare(&builder, compareMode, compareFunc);
    }
    {
        f32 borderColor[4] = {};
        nvnSamplerGetBorderColor(sampler, borderColor);
        nvnSamplerBuilderSetBorderColor(&builder, borderColor);
    }
    nvnSamplerBuilderSetMaxAnisotropy(&builder, nvnSamplerGetMaxAnisotropy(sampler));
    nvnSamplerBuilderSetReductionFilter(&builder, nvnSamplerGetReductionFilter(sampler));
    nvnSamplerInitialize(copy, &builder);
    m_SamplerSlots[copy] = slot;
    m_SamplerPool.BeginUpdate();
    nvnSamplerPoolRegisterSampler(m_SamplerPool.ToData()->pNvnPool, slot, copy);
    m_SamplerPool.EndUpdate();
    m_SamplerPool.GetDescriptorSlot(&result, slot);
    return result;
}

/** Gives a texture view a descriptor slot, remembered by the view. */
nn::gfx::DescriptorSlot Manager::registerTextureView(nn::gfx::TextureView* view) {
    std::lock_guard<nn::os::Mutex> lock(m_DescriptorMutex);
    nn::gfx::DescriptorSlot result;
    s32 slot;
    {
        std::lock_guard<nn::os::Mutex> bitsLock(m_DescriptorMutex);
        slot = m_TextureSlotBits.acquire(m_TextureSlotBase);
    }
    m_TextureViewSlots[view] = slot;
    view->ToData()->pUserPtr = nullptr;
    m_TexturePool.BeginUpdate();
    m_TexturePool.SetTextureView(slot, view);
    m_TexturePool.EndUpdate();
    m_TexturePool.GetDescriptorSlot(&result, slot);
    return result;
}

/** Gives the descriptor slot of a texture view back. */
void Manager::unregisterTextureView(nn::gfx::TextureView* view) {
    std::lock_guard<nn::os::Mutex> lock(m_DescriptorMutex);
    std::unordered_map<nn::gfx::TextureView*, s32>::iterator it = m_TextureViewSlots.find(view);
    if (it != m_TextureViewSlots.end()) {
        s32 slot = it->second;
        {
            std::lock_guard<nn::os::Mutex> bitsLock(m_DescriptorMutex);
            m_TextureSlotBits.release(slot - m_TextureSlotBase);
        }
        m_TextureViewSlots.erase(it);
    }
}

/** Gives every texture of a texture file a descriptor slot. */
void Manager::registerTextureFile(nn::gfx::ResTextureFile* file) {
    std::lock_guard<nn::os::Mutex> lock(m_DescriptorMutex);
    m_TexturePool.BeginUpdate();
    s32 count = file->GetTextureCount();
    for (s32 i = 0; i < count; i++) {
        nn::gfx::ResTextureData* texture = file->GetResTexture(i);
        nn::gfx::TextureView* view = texture->pTextureView;
        s32 slot;
        {
            std::lock_guard<nn::os::Mutex> bitsLock(m_DescriptorMutex);
            // SlotBits::acquire written out.
            s32 index;
            bool found = m_TextureSlotBits.tryAcquire(&index);
            // Kept (possibly original): the branch weight decides how the choice is compiled.
            s32 base = m_TextureSlotBase;
            slot = __builtin_expect(found, 1) ? base + index : base;
        }
        m_TextureViewSlots[view] = slot;
        view->ToData()->pUserPtr = texture;
        m_TexturePool.SetTextureView(slot, view);
        nn::gfx::DescriptorSlot result;
        m_TexturePool.GetDescriptorSlot(&result, slot);
        texture->userDescriptorSlot = result;
    }
    m_TexturePool.EndUpdate();
}

/** Gives the descriptor slots of a texture file's textures back. */
void Manager::unregisterTextureFile(nn::gfx::ResTextureFile* file) {
    std::lock_guard<nn::os::Mutex> lock(m_DescriptorMutex);
    s32 count = file->GetTextureCount();
    for (s32 i = 0; i < count; i++) {
        nn::gfx::TextureView* view = file->GetResTexture(i)->pTextureView;
        std::unordered_map<nn::gfx::TextureView*, s32>::iterator it = m_TextureViewSlots.find(view);
        if (it != m_TextureViewSlots.end()) {
            s32 slot = it->second;
            {
                std::lock_guard<nn::os::Mutex> bitsLock(m_DescriptorMutex);
                m_TextureSlotBits.release(slot - m_TextureSlotBase);
            }
            m_TextureViewSlots.erase(it);
        }
    }
}

/** Gives a texture view a descriptor slot as an image, which shaders can write to. */
nn::gfx::DescriptorSlot Manager::registerImage(nn::gfx::TextureView* view) {
    std::lock_guard<nn::os::Mutex> lock(m_DescriptorMutex);
    nn::gfx::DescriptorSlot result;
    s32 slot;
    {
        std::lock_guard<nn::os::Mutex> bitsLock(m_DescriptorMutex);
        slot = m_TextureSlotBits.acquire(m_TextureSlotBase);
    }
    view->ToData()->pUserPtr = nullptr;
    m_TexturePool.BeginUpdate();
    m_TexturePool.SetImage(slot, view);
    m_TexturePool.EndUpdate();
    m_TexturePool.GetDescriptorSlot(&result, slot);
    return result;
}

/**
 * Runs the delayed work, updates the cameras and the renderer, records and submits the frame and applies a
 * new screen size.
 */
void Manager::calc() {
    m_HasScreenCapture = false;
    m_TextureLibrary->update();
    // The delayed work runs once its frames have passed.
    m_RunsDelay = true;
    for (std::list<std::unique_ptr<Delay>>::iterator it = m_DelayQueue.m_List.begin(); it != m_DelayQueue.m_List.end();) {
        Delay* delay = it->get();
        if (delay->m_Frames == 0) {
            delay->exec();
            it = m_DelayQueue.m_List.erase(it);
            continue;
        }
        delay->m_Frames--;
        ++it;
    }
    m_RunsDelay = false;
    for (Camera* camera : m_Cameras) {
        if (!camera->m_IsCalcedByOwner) {
            camera->calc();
        }
    }
    m_Renderer->calc();
}

/**
 * The shader scratch memory each frame gets, after the end of what the invisible pool has given out (two such
 * areas, one per frame in flight).
 */
static const size_t SHADER_SCRATCH_SIZE = 0x600000;

/**
 * One frame on the GPU: acquire a scan buffer, record the frame into the main command buffer (the clears of
 * the shared targets, then every render object through Renderer::draw), submit it and present.
 */
void Manager::draw() {
    ptrdiff_t scratchBase = m_InvisibleMemory->m_Offset;
    m_FrameIndex = 1 - m_FrameIndex;
    {
        s32 scanIndex = 0;
        m_SwapChain.AcquireNextScanBufferIndex(&scanIndex, &m_AcquireSemaphores[m_FrameIndex],
                                               &m_AcquireFences[m_FrameIndex]);
        // gfx::FinalObj draws the finished frame into this target.
        m_ScanBuffer = m_ScanBuffers[scanIndex];
        m_DisplayTarget = m_ScanBufferViews[scanIndex];
    }
    s32 frame = m_FrameIndex;
    m_Queue.SyncSemaphore(&m_AcquireSemaphores[frame]);
    m_Queue.Flush();

    CommandBuffer* buffer = m_CommandBuffer;
    buffer->reset();
    buffer->current().Begin();
    buffer->current().SetDescriptorPool(&m_TexturePool);
    buffer->current().SetDescriptorPool(&m_SamplerPool);

    // The G-buffer: colour 0 to opaque black, colour 1 to (0.5, 0.5, 0, 1) (a flat encoded
    // normal), colour 2 to zero.
    {
        FrameBuffer* gbuffer = m_GBuffer.get();
        s32 index = buffer->m_Current;
        buffer->m_Buffers[index].ClearColor(const_cast<nn::gfx::ColorTargetView*>(gbuffer->m_ColorTargets[0]),
                                            0.0f, 0.0f, 0.0f, 1.0f, nullptr);
    }
    {
        FrameBuffer* gbuffer = m_GBuffer.get();
        s32 index = buffer->m_Current;
        buffer->m_Buffers[index].ClearColor(const_cast<nn::gfx::ColorTargetView*>(gbuffer->m_ColorTargets[1]),
                                            0.5f, 0.5f, 0.0f, 1.0f, nullptr);
    }
    {
        FrameBuffer* gbuffer = m_GBuffer.get();
        s32 index = buffer->m_Current;
        buffer->m_Buffers[index].ClearColor(const_cast<nn::gfx::ColorTargetView*>(gbuffer->m_ColorTargets[2]),
                                            0.0f, 0.0f, 0.0f, 0.0f, nullptr);
    }
    // The lit scene's targets to opaque black, the shared targets to their clear colour, and the
    // output-size scene buffer unless a screen capture keeps last frame's picture in it.
    f32* clearColor = m_FrameBuffer->m_ClearColor;
    clearColor[0] = 0.0f;
    clearColor[1] = 0.0f;
    clearColor[2] = 0.0f;
    clearColor[3] = 1.0f;
    m_FrameBuffer->clearColors(*buffer);
    m_SharedFrameBuffer->clearColors(*buffer);
    if (!m_HasScreenCapture) {
        m_SceneFrameBuffer->clearColors(*buffer);
    }
    // The depth buffers to 1 and their stencil to 0 (the lit scene shares the G-buffer's depth).
    if (nn::gfx::DepthStencilView* depth = m_GBuffer->getDepthTarget()) {
        buffer->current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
    }
    if (nn::gfx::DepthStencilView* depth = m_SharedFrameBuffer->getDepthTarget()) {
        buffer->current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
    }
    if (nn::gfx::DepthStencilView* depth = m_SceneFrameBuffer->getDepthTarget()) {
        buffer->current().ClearDepthStencil(depth, 1.0f, 0, nn::gfx::DepthStencilClearMode_DepthStencil, nullptr);
    }

    s32 current = buffer->m_Current;
    ptrdiff_t scratch[2];
    scratch[0] = (scratchBase + 0xfff) & ~static_cast<ptrdiff_t>(0xfff);
    scratch[1] = (scratch[0] + SHADER_SCRATCH_SIZE + 0xfff) & ~static_cast<ptrdiff_t>(0xfff);
    nvnCommandBufferSetShaderScratchMemory(buffer->m_NvnBuffers[current], m_InvisibleMemory->m_Pool.GetNvnMemoryPool(),
                                           scratch[m_FrameIndex], SHADER_SCRATCH_SIZE);

    m_Renderer->draw(*buffer);

    buffer->current().End();
    m_Queue.ExecuteCommand(&m_CommandBuffer->current(), &m_SubmitFences[m_FrameIndex]);
    m_Queue.Present(&m_SwapChain, m_PresentInterval);
    // Two frames are in flight: wait for this frame's scan buffer and for the previous frame.
    m_AcquireFences[m_FrameIndex].Sync(m_FenceTimeout);
    if (m_HasSubmittedFrame) {
        m_SubmitFences[1 - m_FrameIndex].Sync(m_FenceTimeout);
    } else {
        m_HasSubmittedFrame = true;
    }
}

/** How much setScreenViewport cuts off at the top and the bottom, in lines of a 480-line screen. */
f32 s_ScreenMarginTop;
f32 s_ScreenMarginBottom;

/**
 * Sets the viewport to the size the scenes are drawn at and the scissor rectangle to it without the margins.
 */
void Manager::setScreenViewport(CommandBuffer& buffer) {
    s32 index = getDrawThreadIndex();
    f32 width = static_cast<f32>(m_Width);
    f32 marginTop = s_ScreenMarginTop;
    f32 height = static_cast<f32>(m_Height);
    // The margins are given in lines of a 480-line screen.
    f32 top = (marginTop * height) / 480.0f;
    f32 bottom = (s_ScreenMarginBottom * height) / 480.0f;
    f32 x = (width - width) * 0.5f;
    nn::gfx::ViewportScissorState& state = m_ViewportStates[index].m_State;
    nn::gfx::ViewportScissorState::Data* data = state.ToData();
    data->depthRange[0] = 0.0;
    data->viewport[0] = x;
    data->viewport[1] = 0.0f;
    data->viewport[2] = width;
    data->viewport[3] = height;
    data->scissor[0] = static_cast<s32>(x + 0.0f);
    data->depthRange[1] = 1.0;
    data->scissor[1] = static_cast<s32>(top);
    data->scissor[2] = static_cast<s32>(width);
    data->scissor[3] = m_Height - static_cast<s32>(top + bottom);
    buffer.current().SetViewportScissorState(&state);
}

/**
 * Calls `func` with the screen size: 3840x2160 when the render size is that, else 1920x1080 docked or
 * 1280x720 in the hand.
 */
template <class Func>
static inline void WithScreenSize(const Manager* manager, Func func) {
    if (manager->m_Width == 3840 && manager->m_Height == 2160) {
        func(3840, 2160);
    } else if (manager->m_IsDocked) {
        func(1920, 1080);
    } else {
        func(1280, 720);
    }
}

/** The argument of Renderer::EVENT_RESIZE: the size the scenes are drawn at. */
inline SceneDrawEvent RenderSizeEvent(const Manager* manager) {
    SceneDrawEvent event;
    event.m_Width = static_cast<f32>(manager->m_Width);
    event.m_Height = static_cast<f32>(manager->m_Height);
    event.m_ParamCount = 2;
    return event;
}

/**
 * Applies the render resolution setHandheldMode/setDockedMode asked for (and a new shadow map size set): the
 * GPU is drained, the internal-resolution targets and the output-size scene buffer are rebuilt, the render
 * objects get EVENT_RESIZE with the new size, the general buffers follow, and the display crop is set to the
 * output size.
 */
void Manager::main() {
    bool resized = false;
    if (m_Width != m_RequestedWidth || m_Height != m_RequestedHeight) {
        resized = true;
    }

    // A new shadow map size set rebuilds the targets too.
    if (m_ShadowMapSizeSetChanged) {
        m_ShadowMapSizeSetChanged = false;
        resized = true;
    }
    m_Width = m_RequestedWidth;
    m_Height = m_RequestedHeight;
    if (resized) {
        m_Queue.Sync();
        // The G-buffer, the lit scene and the shared targets are drawn at the render resolution.
        m_GBuffer->resize(m_Width, m_Height);
        m_FrameBuffer->resize(m_Width, m_Height);
        m_SharedFrameBuffer->resize(m_Width, m_Height);
        // The scene buffer the 2D and the final passes use is at the output size.
        WithScreenSize(this, [this](s32 width, s32 height) { m_SceneFrameBuffer->resize(width, height); });

        SceneDrawEvent event = static_cast<const SceneDrawEvent&>(RenderSizeEvent(this));
        m_Renderer->sendEvent(Renderer::EVENT_RESIZE, &event);

        // The buffers without a copy function are resized directly; the others are rebuilt by
        // their copy function, which records as many passes as it asks for, each submitted and
        // waited for (wld::GfxObj's capture buffers keep their picture this way).
        resizeGeneralColorBuffers(m_Width, m_Height, true);
        resizeGeneralDepthBuffers(m_Width, m_Height);
        bool hasCopies = false;
        for (GeneralBuffer<ColorBuffer>& general : m_GeneralColorBuffers) {
            if (general.m_Buffer != nullptr && general.m_Copy) {
                hasCopies = true;
                break;
            }
        }
        if (hasCopies) {
            s32 width = m_Width;
            s32 height = m_Height;
            CommandBuffer* buffer = m_CommandBuffer;
            for (GeneralBuffer<ColorBuffer>& general : m_GeneralColorBuffers) {
                if (general.m_Buffer == nullptr || !general.m_Copy) {
                    continue;
                }
                s32 pass = 0;
                bool more;
                do {
                    buffer->current().Begin();
                    more = general.m_Copy(general.m_Buffer.get(), width, height, *buffer, pass);
                    buffer->current().End();
                    m_Queue.ExecuteCommand(&m_CommandBuffer->current(), nullptr);
                    m_Queue.Sync();
                    pass++;
                } while (more);
            }
        }
    }
    WithScreenSize(this, [this](s32 width, s32 height) {
        nvnWindowSetCrop(m_SwapChain.GetNvnWindow(), 0, 0, width, height);
    });
}

/**
 * Resizes the shared colour buffers that follow the screen size. With `skipCopied` the buffers that have a
 * copy function are left to Manager::main.
 */
void Manager::resizeGeneralColorBuffers(s32 width, s32 height, bool skipCopied) {
    for (s32 i = 0; i < GENERAL_BUFFER_COUNT; i++) {
        GeneralBuffer<ColorBuffer>& general = m_GeneralColorBuffers[i];
        if (general.m_Buffer != nullptr && general.m_Resize && (!skipCopied || !general.m_Copy)) {
            general.m_Resize(general.m_Buffer.get(), width, height);
        }
    }
}

/** Resizes the shared depth buffers that follow the screen size. */
void Manager::resizeGeneralDepthBuffers(s32 width, s32 height) {
    for (s32 i = 0; i < GENERAL_BUFFER_COUNT; i++) {
        GeneralBuffer<DepthBuffer>& general = m_GeneralDepthBuffers[i];
        if (general.m_Buffer != nullptr && general.m_Resize) {
            general.m_Resize(general.m_Buffer.get(), width, height);
        }
    }
}

/**
 * Gives the size the scenes are drawn at, docked or in the hand. The optimization settings of a room can lower
 * it, once any are loaded.
 */
static void PickScreenSize(const Renderer* renderer, bool docked, s32* width, s32* height) {
    union RawString {
        std::string str;
        RawString() {}
        ~RawString() {}
    } raw;
    new (&raw.str) std::string(renderer->m_OptimizationId);
    s32 w;
    s32 h;
    if (!raw.str.empty()) {
        u64 flags = renderer->m_OptimizationFlags;
        raw.str.~basic_string();
        bool reduced = (flags & (docked ? Renderer::OPTIMIZATION_SMALL_SCREEN_DOCKED
                                        : Renderer::OPTIMIZATION_SMALL_SCREEN_HANDHELD)) != 0;
        if (docked) {
            w = reduced ? 1536 : 1600;
            // FAKE: FAKE_VALUE has no effect, here and below; it keeps the choices apart.
            FAKE_VALUE(w);
            h = reduced ? 864 : 900;
        } else {
            w = reduced ? 1024 : 1152;
            FAKE_VALUE(w);
            h = reduced ? 576 : 648;
        }
    } else {
        raw.str.~basic_string();
        if (docked) {
            h = 900;
            FAKE_VALUE_VOLATILE(h);
            w = 1600;
            FAKE_VALUE_VOLATILE(w);
        } else {
            h = 648;
            FAKE_VALUE_VOLATILE(h);
            w = 1152;
            FAKE_VALUE_VOLATILE(w);
        }
    }
    *width = w;
    *height = h;
}

/** Asks for the screen size of the console in the hand. */
void Manager::setHandheldMode() {
    PickScreenSize(m_Renderer, false, &m_RequestedWidth, &m_RequestedHeight);
    m_IsDocked = false;
}

/** Switches to the screen size of the docked console. */
void Manager::setDockedMode() {
    PickScreenSize(m_Renderer, true, &m_RequestedWidth, &m_RequestedHeight);
    m_IsDocked = true;
}

/** Asks for the screen size that fits how the console is used, docked or in the hand. */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) void Manager::startup() {
    if (m_IsDocked) {
        PickScreenSize(m_Renderer, true, &m_RequestedWidth, &m_RequestedHeight);
    } else {
        PickScreenSize(m_Renderer, false, &m_RequestedWidth, &m_RequestedHeight);
    }
}

/** Makes the shared frame buffer the render targets and sets the screen's viewport. */
void Manager::setSharedFrameBufferView(CommandBuffer& buffer) {
    FrameBuffer* frameBuffer = m_SharedFrameBuffer.get();
    const nn::gfx::DepthStencilView* depth =
        FrameBuffer::SelectDepthTarget(frameBuffer->m_Depth.get(), frameBuffer->m_SharedDepth);
    const nn::gfx::ColorTargetView* const* targets = frameBuffer->m_ColorTargets;
    s32 count = frameBuffer->m_ColorCount;
    buffer.current().SetRenderTargets(count, targets, depth);
    setViewport(buffer, static_cast<f32>(m_Width), static_cast<f32>(m_Height));
}

/** Makes the scene's frame buffer the render target with the screen's viewport. */
void Manager::setFrameBufferView(CommandBuffer& buffer) {
    FrameBuffer* frameBuffer = m_FrameBuffer.get();
    frameBuffer->setRenderTarget(buffer, 0);
    setViewport(buffer, static_cast<f32>(m_Width), static_cast<f32>(m_Height));
}

/** Sets the viewport and the scissor to `width` x `height`. */
// FAKE: Manager::setViewport again, in this file so that ReflectionObj::draw only gets it inlined at the
// link.
void SetManagerViewport(Manager* manager, CommandBuffer& buffer, f32 width, f32 height) {
    manager->setViewport(buffer, width, height);
}

/** Destroys the shared colour buffer `name` once the GPU is done with it. */
void Manager::destroyColorBuffer(const char* name) {
    /** Frees the buffer when its frames have passed. */
    class DelayCleanup : public Delay {
    public:
        explicit DelayCleanup(ColorBuffer* buffer) : m_Buffer(buffer) {}
        void exec() override {
            m_Buffer->finalize();
            delete m_Buffer;
        }

        ColorBuffer* m_Buffer;  // 0x20
    };

    for (GeneralBuffer<ColorBuffer>& general : m_GeneralColorBuffers) {
        if (general.m_Buffer == nullptr || general.m_Name != name) {
            continue;
        }
        ColorBuffer* buffer = general.m_Buffer.release();
        DelayQueue& queue = m_DelayQueue;
        std::unique_ptr<Delay>& delay = queue.m_List.emplace_back(new DelayCleanup(buffer));
        delay->m_Target = toDelayTarget(static_cast<void*>(buffer));
        Delay* target = delay.get();
        s64 serial = queue.m_Serial;
        queue.m_Serial = serial + 1;
        if (queue.m_Serial < 0) {
            queue.m_Serial = 0;
        }
        target->m_Serial = serial;
        return;
    }
}

/** Sets the viewport and the scissor to the size of the display: 1920x1080 docked, 1280x720 in the hand. */
void Manager::setSceneViewport(CommandBuffer& buffer) {
    nn::gfx::ViewportScissorState& state = m_ViewportStates[getDrawThreadIndex()].m_State;
    nn::gfx::ViewportScissorState::Data* data = state.ToData();
    data->viewport[0] = 0.0f;
    data->viewport[1] = 0.0f;
    s32 height;
    s32 width;
    if (m_Width == 3840 && m_Height == 2160) {
        data->viewport[2] = 3840.0f;
        data->viewport[3] = 2160.0f;
        height = 2160;
        width = 3840;
    } else if (m_IsDocked) {
        data->viewport[2] = 1920.0f;
        data->viewport[3] = 1080.0f;
        height = 1080;
        width = 1920;
    } else {
        data->viewport[2] = 1280.0f;
        data->viewport[3] = 720.0f;
        height = 720;
        width = 1280;
    }
    data->depthRange[0] = 0.0;
    data->depthRange[1] = 1.0;
    data->scissor[0] = 0;
    data->scissor[1] = 0;
    data->scissor[2] = width;
    data->scissor[3] = height;
    buffer.current().SetViewportScissorState(&state);
}

/** The shared colour buffer called `name` ("pre_hud", "full_r11g11b10", ...), or null. */
ColorBuffer* Manager::findColorBuffer(const char* name) {
    GeneralBuffer<ColorBuffer>* found = nullptr;
    for (GeneralBuffer<ColorBuffer>& general : m_GeneralColorBuffers) {
        if (general.m_Buffer != nullptr && general.m_Name == name) {
            found = &general;
            break;
        }
    }
    return found != nullptr ? found->m_Buffer.get() : nullptr;
}

/** The shared depth buffer called `name` ("full_d24s8", ...), or null. */
DepthBuffer* Manager::findDepthBuffer(const char* name) {
    GeneralBuffer<DepthBuffer>* found = nullptr;
    for (GeneralBuffer<DepthBuffer>& general : m_GeneralDepthBuffers) {
        if (general.m_Buffer != nullptr && general.m_Name == name) {
            found = &general;
            break;
        }
    }
    return found != nullptr ? found->m_Buffer.get() : nullptr;
}

/**
 * Creates the shared colour buffer `name`. `resize` is called when the screen size changes, `setup` adjusts
 * the texture before it is created and `copy` copies it (wld::GfxObj's capture buffers).
 */
bool Manager::createColorBuffer(const char* name, s32 width, s32 height, nn::gfx::ImageFormat format,
                                const std::function<void(ColorBuffer*, s32, s32)>& resize,
                                const std::function<void(TextureInitArg&)>& setup,
                                const std::function<bool(ColorBuffer*, s32, s32, CommandBuffer&, s32)>& copy) {
    for (GeneralBuffer<ColorBuffer>& general : m_GeneralColorBuffers) {
        if (general.m_Buffer != nullptr) {
            continue;
        }
        general.m_Name = name;
        general.m_Buffer.reset(new ColorBuffer(this));
        TextureInitArg arg;
        arg.m_Width = width;
        arg.m_Height = height;
        arg.m_Depth = 1;
        arg.m_ArrayLength = 1;
        arg.m_Format = format;
        arg.m_StorageDimension = nn::gfx::ImageStorageDimension_2d;
        arg.m_MultisampleCount = 1;
        arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture | nn::gfx::GpuAccess_ColorBuffer;
        arg.m_MemoryIndex = TextureInitArg::MEMORY_INVISIBLE;
        if (setup) {
            setup(arg);
        }
        ColorBuffer* buffer = general.m_Buffer.get();
        buffer->initialize(arg);
        buffer->createTargets(arg.m_ArrayLength, arg.m_Format);
        general.m_Resize = resize;
        general.m_Copy = copy;
        return true;
    }
    return false;
}

/**
 * The descriptor slot of `sampler`. An equal sampler that is known already is shared, else a copy is
 * registered.
 */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) nn::gfx::DescriptorSlot Manager::registerSampler(const nn::gfx::Sampler* sampler) {
    std::lock_guard<nn::os::Mutex> lock(m_DescriptorMutex);
    nn::gfx::DescriptorSlot result;
    for (std::unordered_map<NVNsampler*, s32>::iterator it = m_SamplerSlots.begin(); it != m_SamplerSlots.end();
         ++it) {
        if (nvnSamplerCompare(it->first, sampler->ToData()->pNvnSampler)) {
            m_SamplerPool.GetDescriptorSlot(&result, it->second);
            return result;
        }
    }
    s32 slot;
    {
        std::lock_guard<nn::os::Mutex> bitsLock(m_DescriptorMutex);
        slot = m_SamplerSlotBits.acquire(m_SamplerSlotBase);
    }
    const NVNsampler* src = sampler->ToData()->pNvnSampler;
    NVNsampler* copy = static_cast<NVNsampler*>(mem::g_Manager->Alloc(0x40, 0x10, 0));
    NVNsamplerBuilder builder;
    nvnSamplerBuilderSetDefaults(&builder);
    nvnSamplerBuilderSetDevice(&builder, m_Device.ToNvnDevice());
    {
        NVNminFilter minFilter;
        NVNmagFilter magFilter;
        nvnSamplerGetMinMagFilter(src, &minFilter, &magFilter);
        nvnSamplerBuilderSetMinMagFilter(&builder, minFilter, magFilter);
    }
    {
        NVNwrapMode wrapS, wrapT, wrapR;
        nvnSamplerGetWrapMode(src, &wrapS, &wrapT, &wrapR);
        nvnSamplerBuilderSetWrapMode(&builder, wrapS, wrapT, wrapR);
    }
    {
        f32 minLod, maxLod;
        nvnSamplerGetLodClamp(src, &minLod, &maxLod);
        nvnSamplerBuilderSetLodClamp(&builder, minLod, maxLod);
    }
    nvnSamplerBuilderSetLodBias(&builder, nvnSamplerGetLodBias(src));
    {
        NVNcompareMode compareMode;
        NVNcompareFunc compareFunc;
        nvnSamplerGetCompare(src, &compareMode, &compareFunc);
        nvnSamplerBuilderSetCompare(&builder, compareMode, compareFunc);
    }
    {
        f32 borderColor[4] = {};
        nvnSamplerGetBorderColor(src, borderColor);
        nvnSamplerBuilderSetBorderColor(&builder, borderColor);
    }
    nvnSamplerBuilderSetMaxAnisotropy(&builder, nvnSamplerGetMaxAnisotropy(src));
    nvnSamplerBuilderSetReductionFilter(&builder, nvnSamplerGetReductionFilter(src));
    nvnSamplerInitialize(copy, &builder);
    m_SamplerSlots[copy] = slot;
    m_SamplerPool.BeginUpdate();
    nvnSamplerPoolRegisterSampler(m_SamplerPool.ToData()->pNvnPool, slot, copy);
    m_SamplerPool.EndUpdate();
    m_SamplerPool.GetDescriptorSlot(&result, slot);
    return result;
}

/** The members release what they hold. */
TextureLibrary::~TextureLibrary() {
}

/** The members release what they hold. */
GobjManager::~GobjManager() {
}

/** Calls calcPost of every render object that is not hidden. */
void Manager::calcPostRenderObjs() {
    for (Renderer::Entry& entry : m_Renderer->m_Entries) {
        RenderObj* obj = entry.m_Obj.get();
        if (!obj->isHidden()) {
            obj->calcPost();
        }
    }
}

/** Removes the command buffer from the manager's list and deletes it. */
void Manager::destroyCommandBuffer(CommandBuffer* buffer) {
    m_CommandBuffers.erase(std::remove_if(m_CommandBuffers.begin(), m_CommandBuffers.end(), Is<CommandBuffer>{buffer}),
                           m_CommandBuffers.end());
    delete buffer;
}

/** The graphics device. */
// FAKE: an invented function for Finalizer (src/gfx/finalizer.cpp), in this file so that it is only inlined
// at the link.
nn::gfx::Device* GetManagerDevice() {
    return &g_Manager->m_Device;
}

}  // namespace gfx
