// mov::MovieDrawObj.

#include "mov/movie_draw_obj.h"

#include <cstddef>
#include <cstring>
#include <string>

#include "fs/file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/shader.h"
#include "gfx/texture.h"
#include "mem/manager.h"
#include "mov/manager.h"
#include "mov/movie_audio_output_handler.h"
#include "movie/Buffer.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/gfx/gfx_Nvn.h"
#include "nn/os/os_LightMessageQueue.h"
#include "nn/os/os_MultiWait.h"
#include "nn/os/os_Thread.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"

namespace mov {

static_assert(offsetof(MovieDrawObj, m_Shaders) == 0x620, "");
static_assert(offsetof(MovieDrawObj, m_Buffer) == 0x680, "");
static_assert(offsetof(MovieDrawObj, m_Textures) == 0x6d8, "");
static_assert(offsetof(MovieDrawObj, m_Sampler) == 0xa68, "");
static_assert(offsetof(MovieDrawObj, m_Frames) == 0xb18, "");
static_assert(offsetof(MovieDrawObj, m_IsDone) == 0xb30, "");

// How the draw object blends: no blending, the stencil left alone.
static gfx::ScreenSpaceObj::InitArg MovieInitArg() {
    gfx::ScreenSpaceObj::InitArg arg;
    arg.m_BlendMode = 0;
    arg.m_Stencil.m_StencilTest = false;
    arg.m_Stencil.m_StencilRef = 0;
    arg.m_Stencil.m_StencilReadMask = 0xff;
    arg.m_Stencil.m_StencilWriteMask = 0xff;
    arg.m_Stencil.m_StencilFunction = static_cast<nn::gfx::ComparisonFunction>(2);
    arg.m_Stencil.m_ClearsStencil = false;
    return arg;
}

// The "ui" archive's "movie" shader with the options `name0` and `name1` (inlined into the
// constructor).
static std::shared_ptr<gfx::Shader> MovieShader(const char* name0, s32 value0, const char* name1, s32 value1) {
    std::shared_ptr<gfx::Shader> shader = std::make_shared<gfx::Shader>("ui", "movie");
    shader->addOption(name0, value0);
    shader->addOption(name1, value1);
    shader->selectProgram();
    return shader;
}

// A plane or colour texture of `width` x `height` in `format` (inlined into the constructor).
static nn::gfx::TextureInfo MovieTextureInfo(s32 width, s32 height, nn::gfx::ImageFormat format) {
    nn::gfx::TextureInfo info = {};
    info.SetDefault();
    info.SetWidth(width);
    info.SetHeight(height);
    info.SetImageFormat(format);
    info.SetArrayLength(1);
    return info;
}

// 0x7100951954
MovieDrawObj::MovieDrawObj(gfx::Manager& manager, Movie* movie, s32 width, s32 height)
    : gfx::ScreenSpaceObj(manager, MovieInitArg()), m_Movie(movie), m_VideoWidth(width), m_VideoHeight(height), m_FramesMutex(true) {
    // The screen shaders by chromakey mask (bit 0) and gamma (bit 1), then the one that draws
    // into the rendering targets' texture.
    m_Shaders[0] = MovieShader("mask", 0, "gamma", 0);
    m_Shaders[1] = MovieShader("mask", 1, "gamma", 0);
    m_Shaders[2] = MovieShader("mask", 0, "gamma", 1);
    m_Shaders[3] = MovieShader("mask", 1, "gamma", 1);
    m_Shaders[4] = MovieShader("flipY", 1, "gamma", m_Movie->m_Background);

    // The buffer a decoded NV12 frame is copied into: the luma, then the chroma at half size.
    nn::gfx::Device* device = &gfx::g_Manager->m_Device;
    size_t bufferSize = width * height * 3 / 2;
    gfx::GpuMemory::InitArg bufferArg;
    bufferArg.m_Name = "movie:buffer";
    bufferArg.m_Property = 0x22;
    bufferArg.m_Size = bufferSize;
    gfx::GpuMemory* bufferMemory = new gfx::GpuMemory(gfx::g_Manager, bufferArg);
    gfx::g_Manager->addGpuMemory(bufferMemory);
    m_BufferMemory = bufferMemory;
    nn::gfx::BufferInfo info;
    info.SetDefault();
    info.SetSize(bufferSize);
    info.SetGpuAccessFlags(0x21);
    m_Buffer.Initialize(device, info, &m_BufferMemory->m_Pool, 0, info.GetSize());
    m_BufferSize = bufferSize;

    // The textures' memory: the two pairs of planes and the two colour textures, each aligned,
    // and 1 MB more.
    s32 halfWidth = width / 2;
    s32 halfHeight = height / 2;
    const nn::gfx::TextureInfo infos[] = {
        MovieTextureInfo(width, height, nn::gfx::ImageFormat_R8_Unorm),
        MovieTextureInfo(halfWidth, halfHeight, nn::gfx::ImageFormat_R8_G8_Unorm),
        MovieTextureInfo(width, height, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm),
        MovieTextureInfo(width, height, nn::gfx::ImageFormat_R8_Unorm),
        MovieTextureInfo(halfWidth, halfHeight, nn::gfx::ImageFormat_R8_G8_Unorm),
        MovieTextureInfo(width, height, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm),
    };
    size_t textureSize = 0;
    for (const nn::gfx::TextureInfo& textureInfo : infos) {
        size_t size = nn::gfx::Texture::CalculateMipDataSize(device, textureInfo);
        size_t alignment = nn::gfx::Texture::CalculateMipDataAlignment(device, textureInfo);
        textureSize = ((textureSize + alignment - 1) & -alignment) + size;
    }
    gfx::GpuMemory::InitArg textureArg;
    textureArg.m_Name = "movie:texture";
    textureArg.m_Property = 0xa1;
    textureArg.m_Size = textureSize + 0x100000;
    gfx::GpuMemory* textureMemory = new gfx::GpuMemory(gfx::g_Manager, textureArg);
    gfx::g_Manager->addGpuMemory(textureMemory);
    m_TextureMemory = textureMemory;

    // The luma planes, the chroma planes and the colour textures, by pair.
    std::function<void(gfx::TextureInitArg&)> emptyTexFn;
    std::function<void(nn::gfx::SamplerInfo&)> emptySamplerFn;
    m_Textures[0].initialize(width, height, nn::gfx::ImageFormat_R8_Unorm, m_TextureMemory, emptyTexFn,
                             emptySamplerFn);
    m_Textures[2].initialize(halfWidth, halfHeight, nn::gfx::ImageFormat_R8_G8_Unorm, m_TextureMemory, emptyTexFn,
                             emptySamplerFn);
    m_Textures[1].initialize(width, height, nn::gfx::ImageFormat_R8_Unorm, m_TextureMemory, emptyTexFn,
                             emptySamplerFn);
    m_Textures[3].initialize(halfWidth, halfHeight, nn::gfx::ImageFormat_R8_G8_Unorm, m_TextureMemory, emptyTexFn,
                             emptySamplerFn);
    m_Textures[4].initialize(width, height, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, m_TextureMemory, emptyTexFn,
                             emptySamplerFn);
    m_Textures[5].initialize(width, height, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, m_TextureMemory, emptyTexFn,
                             emptySamplerFn);
}

MovieDrawObj::~MovieDrawObj() {
    nn::gfx::Device* device = &gfx::g_Manager->m_Device;
    m_Textures[4].finalize();
    m_Textures[5].finalize();
    m_Textures[0].finalize();
    m_Textures[2].finalize();
    m_Textures[1].finalize();
    m_Textures[3].finalize();
    m_TextureMemory->destroy();
    m_Buffer.Finalize(device);
    m_BufferMemory->destroy();
}

void MovieDrawObj::calc() {
    gfx::ScreenSpaceObj::calc();
}

// Gives the textures called `name` of the materials of `model` the colour texture `set`
// (inlined into draw).
static void BindMovieTexture(nn::g3d::ModelObj* model, const std::string& name, const gfx::util::TextureSet& set) {
    nn::g3d::TextureRef ref;
    ref.pTextureView = set.m_Texture->m_Views.get();
    ref.descriptorSlot = set.m_TextureSlot;
    for (s32 i = 0; i < model->GetMaterialCount(); i++) {
        nn::g3d::MaterialObj* material = model->GetMaterial(i);
        for (s32 j = 0; j < material->GetResource()->GetTextureCount(); j++) {
            if (name.compare(material->GetResource()->GetTextureName(j)) == 0) {
                material->SetTexture(j, ref);
            }
        }
    }
}

// The region of the decoded frame's plane at `offset` (`width` x `height`) in the buffer.
static nn::gfx::BufferTextureCopyRegion PlaneRegion(s32 offset, s32 width, s32 height) {
    nn::gfx::BufferTextureCopyRegion region;
    region.SetDefault();
    region.SetBufferOffset(offset);
    region.SetBufferImageWidth(width);
    region.SetBufferImageHeight(height);
    region.EditTextureCopyRegion().SetWidth(width);
    region.EditTextureCopyRegion().SetHeight(height);
    return region;
}

// 0x7100952664
void MovieDrawObj::draw(gfx::CommandBuffer& buffer) {
    if (m_Movie->m_Held) {
        return;
    }
    // A paused movie keeps the frame it drew.
    if (!m_Movie->m_Paused || !m_HasDrawn) {
        m_FramesMutex.Lock();
        if (m_Frames.empty()) {
            // No frame for more than three draws: the movie has ended.
            if (m_ShownIndex >= 0 && !m_IsDone && m_EmptyCount++ > 2) {
                m_EmptyCount = 0;
                m_IsDone = true;
            }
        } else {
            Frame frame = m_Frames.front();
            movie::Buffer output;
            output.SetDataAndCapacity(m_Buffer.Map(), m_BufferSize);
            output.SetRange(0, static_cast<s32>(m_BufferSize));
            s32 result = m_Movie->m_VideoDecoder->GetOutputBuffer(frame.m_Index, &output);
            m_Movie->m_VideoDecoder->ReleaseOutputBufferIndex(frame.m_Index);
            m_Frames.pop_front();
            if (result == 0) {
                m_ShownIndex = m_WriteIndex;
                m_WriteIndex = 1 - m_WriteIndex;
            }
            if (frame.m_Status == 4) {
                m_IsDone = true;
            }
        }
        m_FramesMutex.Unlock();
    }
    if (m_ShownIndex < 0) {
        return;
    }
    m_HasDrawn = true;

    // The frame's luma and chroma into the shown pair of planes.
    buffer.current().CopyBufferToImage(m_Textures[m_ShownIndex].m_Texture->m_Texture.get(), &m_Buffer,
                                       PlaneRegion(0, m_VideoWidth, m_VideoHeight));
    buffer.current().CopyBufferToImage(m_Textures[2 + m_ShownIndex].m_Texture->m_Texture.get(), &m_Buffer,
                                       PlaneRegion(m_VideoWidth * m_VideoHeight, m_VideoWidth / 2,
                                                   m_VideoHeight / 2));
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, m_Textures[m_ShownIndex].m_TextureSlot,
                                          m_Textures[m_ShownIndex].m_SamplerSlot);
    buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, m_Textures[2 + m_ShownIndex].m_TextureSlot,
                                          m_Textures[2 + m_ShownIndex].m_SamplerSlot);

    if (!m_Movie->m_HasTarget) {
        // To the screen.
        {
            std::shared_ptr<gfx::FrameBuffer> frame = gfx::g_Manager->m_SharedFrameBuffer;
            buffer.current().SetRenderTargets(frame->m_ColorCount, frame->m_ColorTargets,
                                              gfx::FrameBuffer::SelectDepthTarget(frame->m_Depth.get(),
                                                                                  frame->m_SharedDepth));
        }
        gfx::g_Manager->setScreenViewport(buffer);
        u32 shader = m_Movie->m_ChromakeyMask;
        if (m_Movie->m_Flag6) {
            shader |= 2;
        }
        m_Shaders[shader]->load(buffer.current());
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        return;
    }

    // Into the colour texture, which the targets' materials then take.
    m_Textures[4 + m_ShownIndex].setRenderTarget(buffer, true);
    m_Shaders[4]->load(buffer.current());
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);

    if (m_Movie->m_RenderingTargets.empty()) {
        if (m_Movie->m_Target != 0 && m_ShownIndex >= 0) {
            const u8* work = reinterpret_cast<const u8*>(m_Movie->m_Target);
            const u8* obj = *reinterpret_cast<const u8* const*>(work + 0xb0);
            gfx::ModelObj* renderObj = *reinterpret_cast<gfx::ModelObj* const*>(obj + 0x8);
            nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(renderObj->getG3dModel());
            BindMovieTexture(model, m_Movie->m_TargetTexture, m_Textures[4 + m_ShownIndex]);
        }
        return;
    }
    if (m_ShownIndex < 0) {
        return;
    }
    const gfx::util::TextureSet& colors = m_Textures[4 + m_ShownIndex];
    for (const RenderingTarget& target : m_Movie->m_RenderingTargets) {
        wld::chr::Chr* chr = target.m_Chr.get();
        nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(chr->m_ModelLoads.m_Model.get()->getObj()->getG3dModel());
        BindMovieTexture(model, target.m_Texture, colors);
    }
}

static_assert(offsetof(Movie, m_Extractor) == 0x68, "");
static_assert(offsetof(Movie, m_SeHandle) == 0xb0, "");
static_assert(offsetof(Movie, m_VideoDecoderEvent0) == 0xe0, "");
static_assert(offsetof(Movie, m_QuitEvent) == 0x240, "");

// 0x7100952dc4
Movie::Movie() {}

// 0x7100952f20
Movie::~Movie() {
    stop();
}

// Pauses the audio output and forgets the clock's times (inlined into stop and restart).
static void PauseAudio(MovieAudioOutputHandler* handler) {
    nn::os::LockMutex(&handler->m_Mutex);
    handler->m_Paused = true;
    handler->m_Clock->reset();
    nn::os::UnlockMutex(&handler->m_Mutex);
}

// Throws away the messages of `queue` (inlined into play and restart).
static void ClearQueue(MovieQueue& queue) {
    uintptr_t message;
    while (nn::os::TryReceiveLightMessageQueue(&message, &queue.m_Queue)) {
    }
}

// Waits for `thread` to end and destroys it (inlined into stop).
static void JoinThread(MovieThread& thread) {
    nn::os::WaitThread(&thread.m_Thread);
    nn::os::DestroyThread(&thread.m_Thread);
}

// Gives `material` every texture of its resource again.
static void ResetTextures(nn::g3d::MaterialObj* material) {
    s32 textureCount = material->GetResource()->GetTextureCount();
    for (s32 j = 0; j < textureCount; j++) {
        material->SetTexture(j, material->GetResource()->GetTexture(j));
    }
}

// Gives every material of `model` the textures of its resource again: each material is reset
// once per texture it has.
static inline void RestoreTextures(nn::g3d::ModelObj* model) {
    s32 materialCount = model->GetMaterialCount();
    for (s32 i = 0; i < materialCount; i++) {
        nn::g3d::MaterialObj* material = model->GetMaterial(i);
        s32 textureCount = material->GetResource()->GetTextureCount();
        for (s32 j = 0; j < textureCount; j++) {
            ResetTextures(material);
        }
    }
}

// 0x71009531d8
void Movie::stop() {
    // The characters' textures, or else the target's.
    if (!m_RenderingTargets.empty()) {
        for (RenderingTarget& target : m_RenderingTargets) {
            wld::chr::Chr* chr = target.m_Chr.get();
            if (chr == nullptr) {
                continue;
            }
            RestoreTextures(static_cast<nn::g3d::ModelObj*>(chr->m_ModelLoads.m_Model.get()->getObj()->getG3dModel()));
        }
        m_RenderingTargets.clear();
    } else if (m_Target != 0) {
        const u8* work = reinterpret_cast<const u8*>(m_Target);
        const u8* obj = *reinterpret_cast<const u8* const*>(work + 0xb0);
        gfx::ModelObj* renderObj = *reinterpret_cast<gfx::ModelObj* const*>(obj + 0x8);
        RestoreTextures(static_cast<nn::g3d::ModelObj*>(renderObj->getG3dModel()));
        m_Target = 0;
    }
    if (m_VideoDecoder != nullptr || m_AudioDecoder != nullptr) {
        nn::os::SignalEvent(&m_QuitEvent.m_Event);
        JoinThread(m_EventThread);
        if (m_VideoDecoder != nullptr) {
            m_VideoDecoder->Stop();
            nn::os::SendLightMessageQueue(&m_VideoCommands.m_Queue, COMMAND_QUIT);
            JoinThread(m_VideoExtractorThread);
            m_DrawObj->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
            gfx::g_Manager->m_Renderer->remove(m_DrawObj->m_Name);
            m_VideoDecoder.reset();
        }
    }
    if (m_AudioDecoder != nullptr) {
        m_AudioDecoder->Stop();
        nn::os::SendLightMessageQueue(&m_AudioCommands.m_Queue, COMMAND_QUIT);
        JoinThread(m_AudioExtractorThread);
        PauseAudio(m_Sound.get());
        m_Sound->stop();
        m_Sound->close();
        m_Sound->finalize();
        m_AudioDecoder.reset();
    }
    if (m_Clock != nullptr) {
        m_Clock.reset();
    }
    if (m_Extractor != nullptr) {
        m_Extractor.reset();
    }
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
        m_File = nullptr;
    }
    snd::se::Stop(m_SeHandle, snd::Fade(0.0f));
}

bool Movie::isPlaying() const {
    MovieDrawObj* draw = m_DrawObj;
    if (draw != nullptr && !draw->m_IsDone) {
        return true;
    }
    MovieSound* sound = m_Sound.get();
    return sound != nullptr && !sound->m_EndOfStream;
}

// 0x7100953738
void Movie::restart() {
    if (m_Sound != nullptr) {
        PauseAudio(m_Sound.get());
        m_Sound->stop();
        m_Sound->close();
        m_Sound->finalize();
    }
    if (m_VideoDecoder != nullptr) {
        m_VideoDecoder->Flush();
    }
    if (m_AudioDecoder != nullptr) {
        m_AudioDecoder->Flush();
    }
    if (m_Extractor != nullptr) {
        m_Extractor->SeekTo(0);
    }
    if (m_Clock != nullptr) {
        m_Clock->reset();
    }
    if (m_DrawObj != nullptr) {
        nn::os::Mutex& mutex = m_DrawObj->m_FramesMutex;
        mutex.Lock();
        m_DrawObj->m_IsDone = false;
        m_DrawObj->m_Frames.clear();
        mutex.Unlock();
    }
    m_IsEnded = false;
    ClearQueue(m_VideoCommands);
    ClearQueue(m_AudioCommands);
    ClearQueue(m_VideoInputBuffers);
    ClearQueue(m_AudioInputBuffers);
    if (m_Sound != nullptr) {
        m_Sound->initialize(m_Clock.get(), nullptr);
        m_Sound->open(m_AudioDecoder.get(), m_SampleRate, m_ChannelCount, 0, 0);
        m_Sound->start();
    }
    if (m_VideoDecoder != nullptr) {
        m_VideoDecoder->Start();
    }
    if (m_AudioDecoder != nullptr) {
        m_AudioDecoder->Start();
    }
}

// Creates `thread` running `function` on the movie with a new stack, on any core, and starts it
// (inlined into play).
// Inline hint (325 > its cost 275): main has no copy and inlines its three calls in play.
inline static void StartMovieThread(MovieThread& thread, nn::os::ThreadFunction function, Movie* movie, const char* name) {
    thread.m_Stack.reset(static_cast<u8*>(mem::g_Manager->Alloc(Movie::THREAD_STACK_SIZE, 0x1000, 0)));
    nn::os::CreateThread(&thread.m_Thread, function, movie, thread.m_Stack.get(), Movie::THREAD_STACK_SIZE, 0x10);
    nn::os::SetThreadCoreMask(&thread.m_Thread, -1, nn::os::GetThreadAvailableCoreMask());
    nn::os::SetThreadName(&thread.m_Thread, name);
    nn::os::StartThread(&thread.m_Thread);
}

// What play reads of a track's description.
struct TrackInfo {
    const char* m_Mime = nullptr;
    s32 m_BitRate = 0;
    s32 m_FrameRate = 0;
    s32 m_ChannelCount = 0;
    s32 m_SampleRate = 0;
    s32 m_Width = 0;
    s32 m_Height = 0;
};

// Reads the track's description (inlined into play, twice per track).
static void ReadTrackInfo(const movie::MediaData& data, TrackInfo* info) {
    data.FindString("mime", &info->m_Mime);
    data.FindInt32("bit-rate", &info->m_BitRate);
    data.FindInt32("frame-rate", &info->m_FrameRate);
    data.FindInt32("channel-count", &info->m_ChannelCount);
    data.FindInt32("sample-rate", &info->m_SampleRate);
    data.FindInt32("width", &info->m_Width);
    data.FindInt32("height", &info->m_Height);
}

static void InitAudioOutputHandler(MovieAudioOutputHandler* handler) {
    handler->m_OutputSampleRate = 48000;
    handler->m_ChannelCount = 2;
    handler->m_SampleRate = -1;
    handler->m_InputChannelCount = -1;
    handler->m_FrameSize = 0;
    handler->m_PresentationTime = 0;
    handler->m_ThreadStackSize = 0x20000;
    handler->m_ThreadStack = nullptr;
    handler->m_ThreadPriority = 0x10;
    handler->m_ChunkMemory = nullptr;
    handler->m_ChunkMemorySize = 0x20000;
    handler->m_ChunkCount = 0x10;
    handler->m_ChunkCapacity = 0x2000;
    handler->m_ChunkSize = 0x1000;
    handler->m_Accumulate = false;
    handler->m_SleepTime = 0x1047;
    handler->m_AudioBufferSize = 0x8000;
    handler->m_EndOfStream = false;
    handler->m_Clock = nullptr;
    handler->m_StartPts = -1;
    handler->m_StartTime = 0;
    handler->m_PlayedSamples = 0;
    handler->m_Paused = false;
    handler->m_Upmix = false;
    handler->m_UpmixBuffer = nullptr;
    handler->m_LastPts = 0;
    handler->m_ChunkCountPlayed = 0;
    handler->m_ChannelLayout = 0;
    handler->m_LastFlags = 0;
    for (s32 i = 0; i < 6; i++) {
        handler->m_ChannelMap[i] = i;
    }
}

// 0x7100953968
// Opens the file, picks the first VP9 or AVC track and the first Vorbis track (unless the audio
// is disabled), creates their decoders and extractor threads, the draw object of the video and
// the audio output, then the event thread, and starts the decoders.
void Movie::play(const char* path, const PlayParam& param) {
    m_Path = path;
    m_HasTarget = param.m_HasTarget;
    m_DisableAudio = param.m_DisableAudio;
    m_ChromakeyMask = param.m_ChromakeyMask;
    m_Held = param.m_Flag5;
    m_Flag6 = param.m_Loop;
    m_Background = param.m_Background;
    m_Paused = param.m_Flag8;
    m_RenderingTargets = param.m_RenderingTargets;
    m_Target = param.m_Target;
    m_TargetTexture = param.m_TargetTexture;
    m_IsEnded = false;
    ClearQueue(m_VideoCommands);
    ClearQueue(m_AudioCommands);
    ClearQueue(m_VideoInputBuffers);
    ClearQueue(m_AudioInputBuffers);

    m_File = fs::g_Manager->openNow<fs::File>(path, &fs::g_Memory);
    movie::ContainerType container =
        strstr(path, ".mp4") != nullptr ? movie::ContainerType_Mpeg4 : movie::ContainerType_WebM;
    m_Extractor.reset(new movie::Extractor(container, movie::CacheSize_Default));
    m_Extractor->SetDataSource(m_File->getData(), m_File->getSize());
    m_VideoEvents.m_InputAvailableEvent = &m_VideoDecoderEvent0.m_Event;
    m_VideoEvents.m_OutputAvailableEvent = &m_VideoDecoderEvent1.m_Event;
    m_VideoEvents.m_FormatChangedEvent = &m_VideoDecoderEvent2.m_Event;
    m_VideoEvents.m_ErrorEvent = &m_VideoDecoderEvent3.m_Event;
    m_AudioEvents.m_InputAvailableEvent = &m_AudioDecoderEvent0.m_Event;
    m_AudioEvents.m_OutputAvailableEvent = &m_AudioDecoderEvent1.m_Event;
    m_AudioEvents.m_FormatChangedEvent = &m_AudioDecoderEvent2.m_Event;
    m_AudioEvents.m_ErrorEvent = &m_AudioDecoderEvent3.m_Event;

    s32 trackCount;
    m_Extractor->GetTrackCount(&trackCount);
    for (s32 i = 0; i < trackCount; i++) {
        movie::MediaData data;
        m_Extractor->GetTrackConfiguration(i, &data);
        const char* mime = nullptr;
        s32 bitRate = 0;
        s32 frameRate = 0;
        s32 channelCount = 0;
        s32 sampleRate = 0;
        s32 width = 0;
        s32 height = 0;
        data.FindString("mime", &mime);
        data.FindInt32("bit-rate", &bitRate);
        data.FindInt32("frame-rate", &frameRate);
        data.FindInt32("channel-count", &channelCount);
        data.FindInt32("sample-rate", &sampleRate);
        data.FindInt32("width", &width);
        data.FindInt32("height", &height);
        TrackInfo info;
        ReadTrackInfo(data, &info);
        if ((strstr(info.m_Mime, "video/x-vnd.on2.vp9") != nullptr || strstr(info.m_Mime, "video/avc") != nullptr) &&
            m_VideoDecoder == nullptr) {
            movie::DecoderType type =
                strstr(info.m_Mime, "video/avc") != nullptr ? movie::DecoderType_VideoAvc : movie::DecoderType_VideoVp9;
            m_VideoTrack = i;
            m_Extractor->SelectTrack(i);
            m_VideoDecoder.reset(new movie::Decoder(type, movie::DecoderOutputFormat_VideoColorNv12,
                                                    movie::DecoderMode_Cpu, movie::GetThreadPriority()));
            m_VideoDecoder->RegisterClientEvents(&m_VideoEvents);
            m_VideoDecoder->Configure(&data);
            StartMovieThread(m_VideoExtractorThread, videoExtractorThread, this, "VideoExtractor");

            // The draw object takes the first free name of "movie_0" to "movie_9".
            gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
            std::string name;
            for (s32 index = 0; index <= 9; index++) {
                name = "movie_" + std::to_string(index);
                if (renderer->findObj(name.c_str()) == nullptr) {
                    break;
                }
            }
            MovieDrawObj* drawObj;
            if (!param.m_RenderingTargets.empty()) {
                drawObj = new MovieDrawObj(*gfx::g_Manager, this, info.m_Width, info.m_Height);
                renderer->add(drawObj, name.c_str(), 0);
            } else {
                drawObj = new MovieDrawObj(*gfx::g_Manager, this, info.m_Width, info.m_Height);
                renderer->add(drawObj, name.c_str(), param.m_Target != 0 ? 0 : 0xd1);
            }
            m_DrawObj = drawObj;
        } else if (strstr(info.m_Mime, "audio/vorbis") != nullptr && m_AudioDecoder == nullptr &&
                   !param.m_DisableAudio) {
            m_AudioTrack = i;
            m_Extractor->SelectTrack(i);
            m_AudioDecoder.reset(new movie::Decoder(static_cast<movie::DecoderType>(5),
                                                    static_cast<movie::DecoderOutputFormat>(1), movie::DecoderMode_Cpu,
                                                    movie::GetThreadPriority()));
            m_AudioDecoder->RegisterClientEvents(&m_AudioEvents);
            m_AudioDecoder->Configure(&data);
            StartMovieThread(m_AudioExtractorThread, audioExtractorThread, this, "AudioExtractor");
            m_Clock.reset(new MovieClock());
            m_Clock->m_MediaTime = -1;
            m_Clock->m_SystemTime = -1;
            m_Clock->m_LastPts = 0x7fffffffffffffffLL;
            m_Clock->m_StartPts = -1;
            m_Clock->reset();
            m_Sound.reset(new MovieAudioOutputHandler());
            InitAudioOutputHandler(m_Sound.get());
            m_SampleRate = info.m_SampleRate;
            m_ChannelCount = info.m_ChannelCount;
            m_Sound->initialize(m_Clock.get(), nullptr);
            m_Sound->open(m_AudioDecoder.get(), m_SampleRate, m_ChannelCount, 0, 0);
            m_Volume = 1.0f;
            m_PlayVolume = 1.0f;
            m_Sound->start();
        }
    }

    StartMovieThread(m_EventThread, eventThread, this, "Event");
    if (m_VideoDecoder != nullptr) {
        m_VideoDecoder->Start();
    }
    if (m_AudioDecoder != nullptr) {
        m_AudioDecoder->Start();
    }
}

// Hands each free input buffer of `decoder` in `inputs` back as the end of the stream (inlined
// into the extractor threads).
static void SendEndOfStream(movie::Decoder* decoder, MovieQueue& inputs) {
    uintptr_t index;
    while (nn::os::TryReceiveLightMessageQueue(&index, &inputs.m_Queue)) {
        movie::Buffer buffer;
        decoder->GetInputBuffer(static_cast<s32>(index), &buffer);
        decoder->SendInputBufferForDecode(static_cast<s32>(index), 0, 0, 0, movie::BufferFlag_EndOfStream);
    }
}

// The body of an extractor thread (inlined into both): on each read command, copies the next
// sample of `track` into a free input buffer of `decoder`; a sample of the other track wakes the
// other thread once its decoder has a free buffer.
template <bool IsVideo>
static inline __attribute__((always_inline)) void RunExtractor(Movie* movie) {
    MovieQueue& commands = IsVideo ? movie->m_VideoCommands : movie->m_AudioCommands;
    MovieQueue& inputs = IsVideo ? movie->m_VideoInputBuffers : movie->m_AudioInputBuffers;
    MovieQueue& otherInputs = IsVideo ? movie->m_AudioInputBuffers : movie->m_VideoInputBuffers;
    MovieQueue& otherCommands = IsVideo ? movie->m_AudioCommands : movie->m_VideoCommands;
    for (;;) {
        uintptr_t command;
        nn::os::ReceiveLightMessageQueue(&command, &commands.m_Queue);
        if (command != Movie::COMMAND_READ) {
            if (command == Movie::COMMAND_QUIT) {
                return;
            }
            continue;
        }
        int64_t trackIndex = -1;
        if (movie->m_Extractor->GetTrackIndexForAvailableData(&trackIndex) != 0) {
            uintptr_t eosIndex;
            while (nn::os::TryReceiveLightMessageQueue(&eosIndex, &movie->m_VideoInputBuffers.m_Queue)) {
                s32 bufIndex = static_cast<s32>(eosIndex);
                movie::Buffer eosBuffer;
                movie->m_VideoDecoder->GetInputBuffer(bufIndex, &eosBuffer);
                movie->m_VideoDecoder->SendInputBufferForDecode(bufIndex, 0, 0, 0, movie::BufferFlag_EndOfStream);
            }
            while (nn::os::TryReceiveLightMessageQueue(&eosIndex, &movie->m_AudioInputBuffers.m_Queue)) {
                s32 bufIndex = static_cast<s32>(eosIndex);
                movie::Buffer eosBuffer;
                movie->m_AudioDecoder->GetInputBuffer(bufIndex, &eosBuffer);
                movie->m_AudioDecoder->SendInputBufferForDecode(bufIndex, 0, 0, 0, movie::BufferFlag_EndOfStream);
            }
            continue;
        }
        if (trackIndex != (IsVideo ? movie->m_VideoTrack : movie->m_AudioTrack)) {
            uintptr_t peekIndex;
            if (nn::os::TryPeekLightMessageQueue(&peekIndex, &otherInputs.m_Queue)) {
                nn::os::SendLightMessageQueue(&otherCommands.m_Queue, Movie::COMMAND_READ);
            }
            continue;
        }
        uintptr_t index;
        nn::os::ReceiveLightMessageQueue(&index, &inputs.m_Queue);
        s32 bufIndex = static_cast<s32>(index);
        movie::Buffer buffer;
        int64_t time = 0;
        movie::Decoder* decoder = IsVideo ? movie->m_VideoDecoder.get() : movie->m_AudioDecoder.get();
        if (decoder->GetInputBuffer(bufIndex, &buffer) != 0) {
            continue;
        }
        buffer.SetRange(0, 0);
        uint32_t flags = 0;
        if (movie->m_Extractor->Read(&buffer) != 0 || buffer.Size() <= 0) {
            flags = movie::BufferFlag_EndOfStream;
        }
        movie->m_Extractor->GetSampleTime(&time);
        (IsVideo ? movie->m_VideoDecoder.get() : movie->m_AudioDecoder.get())
            ->SendInputBufferForDecode(bufIndex, buffer.Offset(), buffer.Size(), time, flags);
        movie->m_Extractor->Advance();
    }
}

// 0x7100954458
void Movie::videoExtractorThread(void* arg) {
    RunExtractor<true>(static_cast<Movie*>(arg));
}

// 0x71009546d4
void Movie::audioExtractorThread(void* arg) {
    RunExtractor<false>(static_cast<Movie*>(arg));
}

// Queues the free input buffers of `decoder` and has the extractor thread fill them (inlined
// into eventThread).
static inline __attribute__((always_inline)) void TakeInputBuffers(movie::Decoder* decoder, MovieQueue& inputs,
                                                                   MovieQueue& commands) {
    s32 index = 0;
    s32 remaining = 0;
    if (decoder->DequeueInputBuffer(&index, &remaining) != 0) {
        return;
    }
    nn::os::SendLightMessageQueue(&inputs.m_Queue, index);
    nn::os::SendLightMessageQueue(&commands.m_Queue, Movie::COMMAND_READ);
    for (s32 i = 0; i < remaining; i++) {
        s32 dummy = 0;
        if (decoder->DequeueInputBuffer(&index, &dummy) == 0) {
            nn::os::SendLightMessageQueue(&inputs.m_Queue, index);
            nn::os::SendLightMessageQueue(&commands.m_Queue, Movie::COMMAND_READ);
        }
    }
}

// Adds a decoded frame to the draw object's list (inlined into eventThread).
static void AddFrame(MovieDrawObj* drawObj, s32 index, s64 time, u32 flags) {
    drawObj->m_FramesMutex.Lock();
    MovieDrawObj::Frame frame;
    frame.m_Index = index;
    frame.m_Time = time;
    frame.m_Status = flags;
    drawObj->m_Frames.push_back(frame);
    drawObj->m_FramesMutex.Unlock();
}

// Reads the output format of `decoder` (inlined into eventThread; nothing is kept).
__attribute__((always_inline)) static void ReadOutputFormat(movie::Decoder* decoder) {
    movie::MediaData data;
    decoder->GetOutputFormat(&data);
    // The values are read into locals of their own and dropped (the mime one uninitialised).
    const char* mime;
    s32 bitRate = 0;
    s32 frameRate = 0;
    s32 channelCount = 0;
    s32 sampleRate = 0;
    s32 width = 0;
    s32 height = 0;
    data.FindString("mime", &mime);
    data.FindInt32("bit-rate", &bitRate);
    data.FindInt32("frame-rate", &frameRate);
    data.FindInt32("channel-count", &channelCount);
    data.FindInt32("sample-rate", &sampleRate);
    data.FindInt32("width", &width);
    data.FindInt32("height", &height);
}

// 0x7100954950
// Waits for any of the decoders' events or the quit event and handles it: free input buffers
// go to the extractor threads, decoded video frames to the draw object and decoded audio to the
// audio output.
void Movie::eventThread(void* arg) {
    Movie* movie = static_cast<Movie*>(arg);
    static const s32 QUIT = 8;
    for (;;) {
        // The multi-wait lives only until the signalled event is known.
        s32 which = -1;
        {
            // One holder each (not an array): main gives each its own stack slot.
            nn::os::MultiWaitType multiWait;
            nn::os::MultiWaitHolderType videoInput;
            nn::os::MultiWaitHolderType videoOutput;
            nn::os::MultiWaitHolderType videoFormat;
            nn::os::MultiWaitHolderType videoError;
            nn::os::MultiWaitHolderType audioInput;
            nn::os::MultiWaitHolderType audioOutput;
            nn::os::MultiWaitHolderType audioFormat;
            nn::os::MultiWaitHolderType audioError;
            nn::os::MultiWaitHolderType quit;
            nn::os::InitializeMultiWait(&multiWait);
            nn::os::InitializeMultiWaitHolder(&videoInput, &movie->m_VideoDecoderEvent0.m_Event);
            nn::os::LinkMultiWaitHolder(&multiWait, &videoInput);
            nn::os::InitializeMultiWaitHolder(&videoOutput, &movie->m_VideoDecoderEvent1.m_Event);
            nn::os::LinkMultiWaitHolder(&multiWait, &videoOutput);
            nn::os::InitializeMultiWaitHolder(&videoFormat, &movie->m_VideoDecoderEvent2.m_Event);
            nn::os::LinkMultiWaitHolder(&multiWait, &videoFormat);
            nn::os::InitializeMultiWaitHolder(&videoError, &movie->m_VideoDecoderEvent3.m_Event);
            nn::os::LinkMultiWaitHolder(&multiWait, &videoError);
            nn::os::InitializeMultiWaitHolder(&audioInput, &movie->m_AudioDecoderEvent0.m_Event);
            nn::os::LinkMultiWaitHolder(&multiWait, &audioInput);
            nn::os::InitializeMultiWaitHolder(&audioOutput, &movie->m_AudioDecoderEvent1.m_Event);
            nn::os::LinkMultiWaitHolder(&multiWait, &audioOutput);
            nn::os::InitializeMultiWaitHolder(&audioFormat, &movie->m_AudioDecoderEvent2.m_Event);
            nn::os::LinkMultiWaitHolder(&multiWait, &audioFormat);
            nn::os::InitializeMultiWaitHolder(&audioError, &movie->m_AudioDecoderEvent3.m_Event);
            nn::os::LinkMultiWaitHolder(&multiWait, &audioError);
            nn::os::InitializeMultiWaitHolder(&quit, &movie->m_QuitEvent.m_Event);
            nn::os::LinkMultiWaitHolder(&multiWait, &quit);
            nn::os::MultiWaitHolderType* signalled = nn::os::WaitAny(&multiWait);
            if (signalled == &quit) {
                which = 8;
                signalled = nullptr;
            }
            nn::os::UnlinkMultiWaitHolder(&quit);
            nn::os::FinalizeMultiWaitHolder(&quit);
            if (signalled == &audioError) {
                which = 7;
                signalled = nullptr;
            }
            nn::os::UnlinkMultiWaitHolder(&audioError);
            nn::os::FinalizeMultiWaitHolder(&audioError);
            if (signalled == &audioFormat) {
                which = 6;
                signalled = nullptr;
            }
            nn::os::UnlinkMultiWaitHolder(&audioFormat);
            nn::os::FinalizeMultiWaitHolder(&audioFormat);
            if (signalled == &audioOutput) {
                which = 5;
                signalled = nullptr;
            }
            nn::os::UnlinkMultiWaitHolder(&audioOutput);
            nn::os::FinalizeMultiWaitHolder(&audioOutput);
            if (signalled == &audioInput) {
                which = 4;
                signalled = nullptr;
            }
            nn::os::UnlinkMultiWaitHolder(&audioInput);
            nn::os::FinalizeMultiWaitHolder(&audioInput);
            if (signalled == &videoError) {
                which = 3;
                signalled = nullptr;
            }
            nn::os::UnlinkMultiWaitHolder(&videoError);
            nn::os::FinalizeMultiWaitHolder(&videoError);
            if (signalled == &videoFormat) {
                which = 2;
                signalled = nullptr;
            }
            nn::os::UnlinkMultiWaitHolder(&videoFormat);
            nn::os::FinalizeMultiWaitHolder(&videoFormat);
            if (signalled == &videoOutput) {
                which = 1;
                signalled = nullptr;
            }
            nn::os::UnlinkMultiWaitHolder(&videoOutput);
            nn::os::FinalizeMultiWaitHolder(&videoOutput);
            if (signalled == &videoInput) {
                which = 0;
                signalled = nullptr;
            }
            nn::os::UnlinkMultiWaitHolder(&videoInput);
            nn::os::FinalizeMultiWaitHolder(&videoInput);
            nn::os::FinalizeMultiWait(&multiWait);
        }

        movie::Decoder* video = movie->m_VideoDecoder.get();
        movie::Decoder* audio = movie->m_AudioDecoder.get();
        s32 index = -1;
        s64 time = 0;
        u32 flags = 0;
        s32 remaining = 0;
        switch (which) {
        case 0:
            TakeInputBuffers(video, movie->m_VideoInputBuffers, movie->m_VideoCommands);
            nn::os::ClearEvent(&movie->m_VideoDecoderEvent0.m_Event);
            break;
        case 1:
            if (video->DequeueOutputBuffer(&index, &time, &flags, &remaining) == 0) {
                AddFrame(movie->m_DrawObj, index, time, flags);
                for (s32 i = 0; i < remaining; i++) {
                    s32 dummy = 0;
                    if (video->DequeueOutputBuffer(&index, &time, &flags, &dummy) == 0) {
                        AddFrame(movie->m_DrawObj, index, time, flags);
                    }
                }
            }
            nn::os::ClearEvent(&movie->m_VideoDecoderEvent1.m_Event);
            break;
        case 2:
            ReadOutputFormat(video);
            nn::os::ClearEvent(&movie->m_VideoDecoderEvent2.m_Event);
            break;
        case 3:
            if (video->GetErrorStatus() != 0) {
                movie->m_IsEnded = true;
            }
            nn::os::ClearEvent(&movie->m_VideoDecoderEvent3.m_Event);
            break;
        case 4:
            TakeInputBuffers(audio, movie->m_AudioInputBuffers, movie->m_AudioCommands);
            nn::os::ClearEvent(&movie->m_AudioDecoderEvent0.m_Event);
            break;
        case 5:
            if (audio->DequeueOutputBuffer(&index, &time, &flags, &remaining) == 0) {
                movie->m_Sound->onOutputBufferAvailable(index, time, flags);
                for (s32 i = 0; i < remaining; i++) {
                    s32 dummy = 0;
                    if (audio->DequeueOutputBuffer(&index, &time, &flags, &dummy) == 0) {
                        movie->m_Sound->onOutputBufferAvailable(index, time, flags);
                    }
                }
            }
            nn::os::ClearEvent(&movie->m_AudioDecoderEvent1.m_Event);
            break;
        case 6:
            ReadOutputFormat(audio);
            nn::os::ClearEvent(&movie->m_AudioDecoderEvent2.m_Event);
            break;
        case 7:
            if (audio->GetErrorStatus() != 0) {
                movie->m_IsEnded = true;
            }
            nn::os::ClearEvent(&movie->m_AudioDecoderEvent3.m_Event);
            break;
        case QUIT:
            nn::os::ClearEvent(&movie->m_QuitEvent.m_Event);
            return;
        default:
            break;
        }
    }
}

}  // namespace mov
