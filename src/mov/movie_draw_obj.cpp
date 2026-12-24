// mov::MovieDrawObj, the render object that draws a movie's frames, and mov::Movie, one movie with its
// threads and decoders.

#include "mov/movie_draw_obj.h"

#include <cstddef>
#include <cstring>
#include <memory>
#include <string>

#include "fs/file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/model_obj.h"
#include "gfx/shader.h"
#include "gfx/texture.h"
#include "gfx/util/state.h"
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
static_assert(offsetof(MovieDrawObj, m_LumaTextures) == 0x6d8, "");
static_assert(offsetof(MovieDrawObj, m_Sampler) == 0xa68, "");
static_assert(offsetof(MovieDrawObj, m_Frames) == 0xb18, "");
static_assert(offsetof(MovieDrawObj, m_IsDone) == 0xb30, "");

/**
 * Sets up the shaders, the buffer a decoded frame is copied into and the two pairs of planes (luma, chroma)
 * and colour textures, for a video of `width` x `height`.
 */
MovieDrawObj::MovieDrawObj(gfx::Manager& manager, Movie* movie, s32 width, s32 height)
    : gfx::ScreenSpaceObj(manager,
                          gfx::ScreenSpaceObj::InitArg(gfx::util::BLEND_MODE_OPAQUE, false, 0, 0xff, 0xff,
                                                       nn::gfx::ComparisonFunction_Equal, false)),
      m_Movie(movie),
      m_VideoWidth(width),
      m_VideoHeight(height),
      m_FramesMutex(true) {
    // The shaders that draw to the screen, by SHADER_MASK and SHADER_GAMMA, then the one that draws into the
    // colour textures.
    m_Shaders[0] = std::make_shared<gfx::Shader>("ui", "movie");
    m_Shaders[0]->addOption("mask", 0);
    m_Shaders[0]->addOption("gamma", 0);
    m_Shaders[0]->selectProgram();
    m_Shaders[1] = std::make_shared<gfx::Shader>("ui", "movie");
    m_Shaders[1]->addOption("mask", 1);
    m_Shaders[1]->addOption("gamma", 0);
    m_Shaders[1]->selectProgram();
    m_Shaders[2] = std::make_shared<gfx::Shader>("ui", "movie");
    m_Shaders[2]->addOption("mask", 0);
    m_Shaders[2]->addOption("gamma", 1);
    m_Shaders[2]->selectProgram();
    m_Shaders[3] = std::make_shared<gfx::Shader>("ui", "movie");
    m_Shaders[3]->addOption("mask", 1);
    m_Shaders[3]->addOption("gamma", 1);
    m_Shaders[3]->selectProgram();
    m_Shaders[SHADER_TARGET] = std::make_shared<gfx::Shader>("ui", "movie");
    m_Shaders[SHADER_TARGET]->addOption("flipY", 1);
    m_Shaders[SHADER_TARGET]->addOption("gamma", m_Movie->m_Param.m_Background);
    m_Shaders[SHADER_TARGET]->selectProgram();

    // The buffer a decoded NV12 frame is copied into: the luma, then the chroma at half size.
    gfx::Manager* gfxManager = gfx::g_Manager;
    u32 bufferSize = width * height * 3 / 2;
    {
        gfx::GpuMemory::InitArg bufferArg;
        bufferArg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuUncached | nn::gfx::MemoryPoolProperty_GpuCached;
        bufferArg.m_Size = bufferSize;
        bufferArg.m_Name = "movie:buffer";
        gfx::GpuMemory* bufferMemory = new gfx::GpuMemory(gfxManager, bufferArg);
        gfxManager->addGpuMemory(bufferMemory);
        m_BufferMemory = bufferMemory;
        nn::gfx::BufferInfo info = {};
        info.SetDefault();
        info.SetSize(bufferSize);
        info.SetGpuAccessFlags(nn::gfx::GpuAccess_Read | nn::gfx::GpuAccess_Texture);
        m_Buffer.Initialize(&gfxManager->m_Device, info, &m_BufferMemory->m_Pool, 0, info.GetSize());
    }
    m_BufferSize = bufferSize;

    // The textures' memory: the two pairs of planes and the two colour textures, each aligned,
    // and 1 MB more.
    s32 halfWidth;
    s32 halfHeight;
    {
        gfx::GpuMemory::InitArg textureArg;
        textureArg.m_Name = nullptr;
        textureArg.m_PoolProperty = nn::gfx::MemoryPoolProperty_CpuInvisible | nn::gfx::MemoryPoolProperty_GpuCached |
                                    nn::gfx::MemoryPoolProperty_Compressible;
        textureArg.m_Size = 0;
        halfWidth = width / 2;
        halfHeight = height / 2;
        size_t textureSize = 0;
        for (s32 i = 0; i < PLANE_COUNT; i++) {
            textureSize = AddTextureSize(textureSize, width, height, nn::gfx::ImageFormat_R8_Unorm);
            textureSize = AddTextureSize(textureSize, halfWidth, halfHeight, nn::gfx::ImageFormat_R8_G8_Unorm);
            textureSize = AddTextureSize(textureSize, width, height, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm);
        }
        textureArg.m_Size = textureSize + 0x100000;
        textureArg.m_Name = "movie:texture";
        gfxManager = gfx::g_Manager;
        gfx::GpuMemory* textureMemory = new gfx::GpuMemory(gfxManager, textureArg);
        gfxManager->addGpuMemory(textureMemory);
        m_TextureMemory = textureMemory;
    }

    // The luma planes, the chroma planes and the colour textures, by pair.
    // FAKE: the first set of each array is reached through an integer, which decides when its address is
    // computed.
    typedef gfx::util::TextureSet TextureSet;
    uintptr_t self = reinterpret_cast<uintptr_t>(this);
    reinterpret_cast<TextureSet*>(self + offsetof(MovieDrawObj, m_LumaTextures))
        ->initialize(width, height, nn::gfx::ImageFormat_R8_Unorm, m_TextureMemory);
    reinterpret_cast<TextureSet*>(self + offsetof(MovieDrawObj, m_ChromaTextures))
        ->initialize(halfWidth, halfHeight, nn::gfx::ImageFormat_R8_G8_Unorm, m_TextureMemory);
    m_LumaTextures[1].initialize(width, height, nn::gfx::ImageFormat_R8_Unorm, m_TextureMemory);
    m_ChromaTextures[1].initialize(halfWidth, halfHeight, nn::gfx::ImageFormat_R8_G8_Unorm, m_TextureMemory);
    reinterpret_cast<TextureSet*>(self + offsetof(MovieDrawObj, m_ColorTextures))
        ->initialize(width, height, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, m_TextureMemory);
    m_ColorTextures[1].initialize(width, height, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, m_TextureMemory);
}

/** Frees the textures and the buffer. */
MovieDrawObj::~MovieDrawObj() {
    nn::gfx::Device* device = &gfx::g_Manager->m_Device;
    m_ColorTextures[0].finalize();
    m_ColorTextures[1].finalize();
    m_LumaTextures[0].finalize();
    m_ChromaTextures[0].finalize();
    m_LumaTextures[1].finalize();
    m_ChromaTextures[1].finalize();
    m_TextureMemory->destroy();
    m_Buffer.Finalize(device);
    m_BufferMemory->destroy();
}

/** Follows the manager's screen size. */
void MovieDrawObj::calc() {
    gfx::ScreenSpaceObj::calc();
}

/** Puts the colour texture `ref` in place of the textures called `name` of the materials of `model`. */
static void BindMovieTexture(nn::g3d::ModelObj* model, const std::string& name, const nn::g3d::TextureRef& ref) {
    s32 materialCount = model->GetMaterialCount();
    for (s32 i = 0; i < materialCount; i++) {
        nn::g3d::MaterialObj* material = model->GetMaterial(i);
        s32 textureCount = material->GetResource()->GetTextureCount();
        for (s32 j = 0; j < textureCount; j++) {
            if (name.compare(material->GetResource()->GetTextureName(j)) == 0) {
                material->SetTexture(j, ref);
            }
        }
    }
}

/**
 * Copies the next decoded frame into its planes and draws it to the screen, or into the colour texture the
 * rendering targets' materials take.
 */
void MovieDrawObj::draw(gfx::CommandBuffer& buffer) {
    if (m_Movie->m_Param.m_Held) {
        return;
    }
    // A paused movie keeps the frame it drew.
    if (!m_Movie->m_Param.m_Paused || !m_HasDrawn) {
        m_FramesMutex.Lock();
        if (m_Frames.empty()) {
            // No frame for more than three draws: the movie has ended.
            if (m_ShownIndex >= 0 && !m_IsDone && m_EmptyCount++ > 2) {
                m_EmptyCount = 0;
                m_IsDone = true;
            }
        } else {
            const Frame& frame = m_Frames.front();
            s32 flags = frame.m_Flags;
            s32 index = frame.m_Index;
            movie::Buffer output;
            output.SetDataAndCapacity(m_Buffer.Map(), m_BufferSize);
            output.SetRange(0, static_cast<s32>(m_BufferSize));
            s32 result = m_Movie->m_VideoDecoder->GetOutputBuffer(index, &output);
            m_Movie->m_VideoDecoder->ReleaseOutputBufferIndex(index);
            m_Frames.pop_front();
            if (result == 0) {
                m_ShownIndex = m_WriteIndex;
                m_WriteIndex = 1 - m_WriteIndex;
            }
            if (flags == movie::BufferFlag_EndOfStream) {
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
    nn::gfx::BufferTextureCopyRegion region;
    region.SetDefault();
    region.SetBufferOffset(0);
    region.SetBufferImageWidth(m_VideoWidth);
    region.EditTextureCopyRegion().SetWidth(m_VideoWidth);
    region.EditTextureCopyRegion().SetHeight(m_VideoHeight);
    region.SetBufferImageHeight(m_VideoHeight);
    {
        gfx::Texture* luma = m_LumaTextures[m_ShownIndex].m_Texture.get();
        buffer.current().CopyBufferToImage(luma->m_Texture.get(), &m_Buffer, region);
    }
    region.SetDefault();
    s32 halfWidth = m_VideoWidth / 2;
    s32 halfHeight = m_VideoHeight / 2;
    region.SetBufferOffset(m_VideoWidth * m_VideoHeight);
    region.SetBufferImageWidth(halfWidth);
    region.EditTextureCopyRegion().SetWidth(halfWidth);
    region.EditTextureCopyRegion().SetHeight(halfHeight);
    region.SetBufferImageHeight(halfHeight);
    {
        gfx::Texture* chroma = m_ChromaTextures[m_ShownIndex].m_Texture.get();
        buffer.current().CopyBufferToImage(chroma->m_Texture.get(), &m_Buffer, region);
    }
    {
        const gfx::util::TextureSet& luma = m_LumaTextures[m_ShownIndex];
        buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, luma.m_TextureSlot, luma.m_SamplerSlot);
    }
    {
        const gfx::util::TextureSet& chroma = m_ChromaTextures[m_ShownIndex];
        buffer.current().SetTextureAndSampler(1, nn::gfx::ShaderStage_Pixel, chroma.m_TextureSlot,
                                              chroma.m_SamplerSlot);
    }

    if (!m_Movie->m_Param.m_HasTarget) {
        // To the screen.
        std::shared_ptr<gfx::FrameBuffer>(gfx::g_Manager->m_SharedFrameBuffer)->setRenderTargets(buffer);
        gfx::g_Manager->setScreenViewport(buffer);
        u32 shader = m_Movie->m_Param.m_ChromakeyMask;
        if (m_Movie->m_Param.m_Gamma) {
            shader |= SHADER_GAMMA;
        }
        m_Shaders[shader]->m_Program->Load(&buffer.current());
        buffer.current().SetBlendState(&m_Blend);
        buffer.current().SetDepthStencilState(&m_DepthStencil);
        buffer.current().SetRasterizerState(&m_Rasterizer);
        nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
        return;
    }

    // Into the colour texture, which the targets' materials then take.
    m_ColorTextures[m_ShownIndex].setRenderTarget(buffer, true);
    m_Shaders[SHADER_TARGET]->m_Program->Load(&buffer.current());
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);

    if (m_Movie->m_Param.m_RenderingTargets.empty()) {
        if (m_Movie->m_Param.m_Target != 0 && m_ShownIndex >= 0) {
            const gfx::util::TextureSet& colors = m_ColorTextures[m_ShownIndex];
            nn::g3d::TextureRef ref;
            ref.pTextureView = colors.m_Texture->m_Views.get();
            ref.descriptorSlot = colors.m_TextureSlot;
            // The target is a ui::hud::Model: 0xb0 is its layout's model, whose render object is at 0x8.
            const u8* work = reinterpret_cast<const u8*>(m_Movie->m_Param.m_Target);
            const u8* obj = *reinterpret_cast<const u8* const*>(work + 0xb0);
            gfx::ModelObj* renderObj = *reinterpret_cast<gfx::ModelObj* const*>(obj + 0x8);
            nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(renderObj->getG3dModel());
            s32 materialCount = model->GetMaterialCount();
            for (s32 i = 0; i < materialCount; i++) {
                nn::g3d::MaterialObj* material = model->GetMaterial(i);
                s32 textureCount = material->GetResource()->GetTextureCount();
                for (s32 j = 0; j < textureCount; j++) {
                    const char* name = material->GetResource()->GetTextureName(j);
                    if (m_Movie->m_Param.m_TargetTexture.compare(name) == 0) {
                        material->SetTexture(j, ref);
                    }
                }
            }
        }
        return;
    }
    if (m_ShownIndex < 0) {
        return;
    }
    const gfx::util::TextureSet& colors = m_ColorTextures[m_ShownIndex];
    nn::g3d::TextureRef ref;
    ref.pTextureView = colors.m_Texture->m_Views.get();
    ref.descriptorSlot = colors.m_TextureSlot;
    for (const RenderingTarget& target : m_Movie->m_Param.m_RenderingTargets) {
        wld::chr::Chr* chr = target.m_Chr.get();
        nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(chr->m_ModelLoads.m_Model.get()->getObj()->getG3dModel());
        BindMovieTexture(model, target.m_Texture, ref);
    }
}

static_assert(offsetof(Movie, m_Extractor) == 0x68, "");
static_assert(offsetof(Movie, m_SeHandle) == 0xb0, "");
static_assert(offsetof(Movie, m_VideoInputEvent) == 0xe0, "");
static_assert(offsetof(Movie, m_QuitEvent) == 0x240, "");

/** A movie that plays nothing yet. */
Movie::Movie() {}

/** Stops the movie. */
Movie::~Movie() {
    stop();
}

/** Pauses the audio output and forgets the clock's times. */
static void PauseAudio(MovieAudioOutputHandler* handler) {
    nn::os::LockMutex(&handler->m_Mutex);
    handler->m_Paused = true;
    handler->m_Clock->reset();
    nn::os::UnlockMutex(&handler->m_Mutex);
}

/** Throws away the messages of `queue`. */
static void ClearQueue(MovieQueue& queue) {
    uintptr_t message;
    while (nn::os::TryReceiveLightMessageQueue(&message, &queue.m_Queue)) {
    }
}

/** Waits for `thread` to end and destroys it. */
static void JoinThread(MovieThread& thread) {
    nn::os::WaitThread(&thread.m_Thread);
    nn::os::DestroyThread(&thread.m_Thread);
}

/** Gives `material` every texture of its resource again. */
static void ResetTextures(nn::g3d::MaterialObj* material) {
    s32 textureCount = material->GetResource()->GetTextureCount();
    for (s32 j = 0; j < textureCount; j++) {
        material->SetTexture(j, material->GetResource()->GetTexture(j));
    }
}

/**
 * Gives every material of `model` the textures of its resource again: each material is reset once per texture
 * it has.
 */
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

/** Stops the threads and the decoders, gives the targets their textures back and releases the file. */
void Movie::stop() {
    // The characters' textures, or else the target's.
    if (!m_Param.m_RenderingTargets.empty()) {
        for (RenderingTarget& target : m_Param.m_RenderingTargets) {
            wld::chr::Chr* chr = target.m_Chr.get();
            if (chr == nullptr) {
                continue;
            }
            RestoreTextures(static_cast<nn::g3d::ModelObj*>(chr->m_ModelLoads.m_Model.get()->getObj()->getG3dModel()));
        }
        m_Param.m_RenderingTargets.clear();
    } else if (m_Param.m_Target != 0) {
        // The target is a ui::hud::Model: 0xb0 is its layout's model, whose render object is at 0x8.
        const u8* work = reinterpret_cast<const u8*>(m_Param.m_Target);
        const u8* obj = *reinterpret_cast<const u8* const*>(work + 0xb0);
        gfx::ModelObj* renderObj = *reinterpret_cast<gfx::ModelObj* const*>(obj + 0x8);
        RestoreTextures(static_cast<nn::g3d::ModelObj*>(renderObj->getG3dModel()));
        m_Param.m_Target = 0;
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

/** Whether the picture or the sound is still playing. */
bool Movie::isPlaying() const {
    MovieDrawObj* draw = m_DrawObj;
    if (draw != nullptr && !draw->m_IsDone) {
        return true;
    }
    MovieAudioOutputHandler* sound = m_Sound.get();
    return sound != nullptr && !sound->m_EndOfStream;
}

/** Plays the movie again from its start once it has ended. */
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

/** Creates `thread` running `function` on the movie with a new stack, on any core, and starts it. */
inline static void StartMovieThread(MovieThread& thread, nn::os::ThreadFunction function, Movie* movie, const char* name) {
    thread.m_Stack.reset(static_cast<u8*>(mem::g_Manager->Alloc(Movie::THREAD_STACK_SIZE, 0x1000, 0)));
    nn::os::CreateThread(&thread.m_Thread, function, movie, thread.m_Stack.get(), Movie::THREAD_STACK_SIZE, 0x10);
    nn::os::SetThreadCoreMask(&thread.m_Thread, -1, nn::os::GetThreadAvailableCoreMask());
    nn::os::SetThreadName(&thread.m_Thread, name);
    nn::os::StartThread(&thread.m_Thread);
}

/** Points `events` at the four events its decoder signals. */
static inline void SetDecoderEvents(movie::DecoderEvents* events, MovieEvent& input, MovieEvent& output,
                                    MovieEvent& format, MovieEvent& error) {
    events->m_InputAvailableEvent = &input.m_Event;
    events->m_OutputAvailableEvent = &output.m_Event;
    events->m_FormatChangedEvent = &format.m_Event;
    events->m_ErrorEvent = &error.m_Event;
}

/**
 * Reads what a track's description or a decoder's output format says and drops it (what is left of a debug
 * print). Each value is cleared just before it is looked for; the mime type is not.
 */
// FAKE: always_inline, so that it is inlined at every use.
static inline __attribute__((always_inline)) void ReadMediaData(const movie::MediaData& data) {
    const char* mime;
    data.FindString("mime", &mime);
    s32 bitRate = 0;
    data.FindInt32("bit-rate", &bitRate);
    s32 frameRate = 0;
    data.FindInt32("frame-rate", &frameRate);
    s32 channelCount = 0;
    data.FindInt32("channel-count", &channelCount);
    s32 sampleRate = 0;
    data.FindInt32("sample-rate", &sampleRate);
    s32 width = 0;
    data.FindInt32("width", &width);
    s32 height = 0;
    data.FindInt32("height", &height);
}

/** Makes the draw object of `movie` and has the renderer draw it as `name` at `priority`. */
static inline MovieDrawObj* AddMovieDrawObj(gfx::Renderer* renderer, const char* name, s32 priority, Movie* movie,
                                            const s32& width, const s32& height) {
    // FAKE: the object is made in memory allocated here instead of with `new`, which only moves the reading of
    // `width` and `height` after the allocation.
    MovieDrawObj* obj = new (mem::g_Manager->Alloc(sizeof(MovieDrawObj), 0x10, 0))
        MovieDrawObj(*renderer->m_Manager, movie, width, height);
    renderer->add(obj, name, priority);
    return obj;
}

/**
 * Opens the file, picks the first VP9 or AVC track and the first Vorbis track (unless the audio is disabled),
 * creates their decoders and extractor threads, the draw object of the video and the audio output, then the
 * event thread, and starts the decoders.
 */
void Movie::play(const char* path, const PlayParam& param) {
    m_Path = path;
    m_Param = param;
    m_IsEnded = false;
    m_SampleRate = 0;
    m_ChannelCount = 0;
    m_VideoTrack = -1;
    m_AudioTrack = -1;
    uintptr_t message;
    while (nn::os::TryReceiveLightMessageQueue(&message, &m_VideoCommands.m_Queue)) {
    }
    while (nn::os::TryReceiveLightMessageQueue(&message, &m_AudioCommands.m_Queue)) {
    }
    while (nn::os::TryReceiveLightMessageQueue(&message, &m_VideoInputBuffers.m_Queue)) {
    }
    while (nn::os::TryReceiveLightMessageQueue(&message, &m_AudioInputBuffers.m_Queue)) {
    }

    m_File = fs::g_Manager->openNow<fs::File>(path, &fs::g_Memory);
    movie::ContainerType container =
        strstr(path, ".mp4") != nullptr ? movie::ContainerType_Mpeg4 : movie::ContainerType_WebM;
    m_Extractor.reset(new movie::Extractor(container, movie::CacheSize_Default));
    m_Extractor->SetDataSource(m_File->getData(), m_File->getSize());
    SetDecoderEvents(&m_VideoEvents, m_VideoInputEvent, m_VideoOutputEvent, m_VideoFormatEvent,
                     m_VideoErrorEvent);
    SetDecoderEvents(&m_AudioEvents, m_AudioInputEvent, m_AudioOutputEvent, m_AudioFormatEvent,
                     m_AudioErrorEvent);

    s32 trackCount;
    m_Extractor->GetTrackCount(&trackCount);
    for (s32 i = 0; i < trackCount; i++) {
        movie::MediaData data;
        m_Extractor->GetTrackConfiguration(i, &data);
        ReadMediaData(data);
        // The values play uses.
        const char* mime = "";
        s32 frameRate = 0;
        s32 channelCount = 0;
        s32 sampleRate = 0;
        s32 width = 0;
        s32 height = 0;
        data.FindString("mime", &mime);
        data.FindInt32("frame-rate", &frameRate);
        data.FindInt32("channel-count", &channelCount);
        data.FindInt32("sample-rate", &sampleRate);
        data.FindInt32("width", &width);
        data.FindInt32("height", &height);
        if ((strstr(mime, "video/x-vnd.on2.vp9") != nullptr || strstr(mime, "video/avc") != nullptr) &&
            m_VideoDecoder == nullptr) {
            movie::DecoderType type =
                strstr(mime, "video/avc") != nullptr ? movie::DecoderType_VideoAvc : movie::DecoderType_VideoVp9;
            m_VideoTrack = i;
            m_Extractor->SelectTrack(i);
            m_VideoDecoder.reset(new movie::Decoder(type, movie::DecoderOutputFormat_VideoColorNv12,
                                                    movie::DecoderMode_Cpu, movie::GetThreadPriority()));
            m_VideoDecoder->RegisterClientEvents(&m_VideoEvents);
            m_VideoDecoder->Configure(&data);
            StartMovieThread(m_VideoExtractorThread, videoExtractorThread, this, "VideoExtractor");

            // The draw object takes the first free name of "movie_0" to "movie_9".
            std::string name = "";
            for (s32 index = 0; index < 10; index++) {
                name = "movie_" + std::to_string(index);
                if (gfx::g_Manager->m_Renderer->findObj(name.c_str()) == nullptr) {
                    break;
                }
            }
            // On the characters' or the target's textures (priority 0), or over the screen.
            MovieDrawObj* drawObj;
            if (!param.m_RenderingTargets.empty()) {
                drawObj = AddMovieDrawObj(gfx::g_Manager->m_Renderer, name.c_str(), 0, this, width, height);
            } else if (param.m_Target != 0) {
                drawObj = AddMovieDrawObj(gfx::g_Manager->m_Renderer, name.c_str(), 0, this, width, height);
            } else {
                drawObj =
                    AddMovieDrawObj(gfx::g_Manager->m_Renderer, name.c_str(), 0xd1, this, width, height);
            }
            m_DrawObj = drawObj;
        }
        if (strstr(mime, "audio/vorbis") != nullptr && m_AudioDecoder == nullptr && !param.m_DisableAudio) {
            m_AudioTrack = i;
            m_Extractor->SelectTrack(i);
            m_AudioDecoder.reset(new movie::Decoder(movie::DecoderType_AudioVorbis,
                                                    movie::DecoderOutputFormat_AudioPcm16, movie::DecoderMode_Cpu,
                                                    movie::GetThreadPriority()));
            m_AudioDecoder->RegisterClientEvents(&m_AudioEvents);
            m_AudioDecoder->Configure(&data);
            StartMovieThread(m_AudioExtractorThread, audioExtractorThread, this, "AudioExtractor");
            m_SampleRate = sampleRate;
            m_ChannelCount = channelCount;
            m_Clock.reset(new MovieClock());
            m_Clock->reset();
            m_Sound.reset(new MovieAudioOutputHandler());
            m_Sound->initialize(m_Clock.get(), nullptr);
            m_Sound->open(m_AudioDecoder.get(), m_SampleRate, m_ChannelCount, 0, 0);
            m_Volume = 1.0f;
            reserved_1884 = 1.0f;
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

/** Hands each free input buffer of `decoder` in `inputs` back as the end of the stream. */
static void SendEndOfStream(movie::Decoder* decoder, MovieQueue& inputs) {
    uintptr_t index;
    while (nn::os::TryReceiveLightMessageQueue(&index, &inputs.m_Queue)) {
        movie::Buffer buffer;
        decoder->GetInputBuffer(static_cast<s32>(index), &buffer);
        decoder->SendInputBufferForDecode(static_cast<s32>(index), 0, 0, 0, movie::BufferFlag_EndOfStream);
    }
}

/**
 * The body of an extractor thread: on each read command, copies the next sample of `track` into a free input
 * buffer of `decoder`; a sample of the other track wakes the other thread once its decoder has a free buffer.
 */
// FAKE: always_inline, so that it is inlined at every use.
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

/** The thread that hands the picture samples to the decoder (`arg` is the movie). */
void Movie::videoExtractorThread(void* arg) {
    RunExtractor<true>(static_cast<Movie*>(arg));
}

/** The thread that hands the sound samples to the decoder (`arg` is the movie). */
void Movie::audioExtractorThread(void* arg) {
    RunExtractor<false>(static_cast<Movie*>(arg));
}

/** Queues the free input buffers of `decoder` and has the extractor thread fill them. */
// FAKE: always_inline, so that it is inlined at every use.
static inline __attribute__((always_inline)) void TakeInputBuffers(
    const std::unique_ptr<movie::Decoder>& decoder, MovieQueue& inputs, MovieQueue& commands) {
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

/** Adds a decoded frame to the draw object's list. */
static void AddFrame(MovieDrawObj* drawObj, s32 index, s64 time, u32 flags) {
    drawObj->m_FramesMutex.Lock();
    MovieDrawObj::Frame frame;
    frame.m_Index = index;
    frame.m_Time = time;
    frame.m_Flags = flags;
    drawObj->m_Frames.push_back(frame);
    drawObj->m_FramesMutex.Unlock();
}

/** Reads the output format of `decoder`. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static void ReadOutputFormat(const std::unique_ptr<movie::Decoder>& decoder) {
    movie::MediaData data;
    decoder->GetOutputFormat(&data);
    ReadMediaData(data);
}

/**
 * Waits for any of the decoders' events or the quit event and handles it: free input buffers go to the
 * extractor threads, decoded video frames to the draw object and decoded audio to the audio output.
 */
void Movie::eventThread(void* arg) {
    Movie* movie = static_cast<Movie*>(arg);
    for (;;) {
        switch (nn::os::WaitAny(&movie->m_VideoInputEvent.m_Event, &movie->m_VideoOutputEvent.m_Event,
                                &movie->m_VideoFormatEvent.m_Event, &movie->m_VideoErrorEvent.m_Event,
                                &movie->m_AudioInputEvent.m_Event, &movie->m_AudioOutputEvent.m_Event,
                                &movie->m_AudioFormatEvent.m_Event, &movie->m_AudioErrorEvent.m_Event,
                                &movie->m_QuitEvent.m_Event)) {
        case 0:  // the video decoder has a free input buffer
            TakeInputBuffers(movie->m_VideoDecoder, movie->m_VideoInputBuffers, movie->m_VideoCommands);
            nn::os::ClearEvent(&movie->m_VideoInputEvent.m_Event);
            break;
        case 1: {  // the video decoder has decoded a frame
            s32 index = -1;
            s64 time = 0;
            u32 flags = 0;
            s32 remaining = 0;
            if (movie->m_VideoDecoder->DequeueOutputBuffer(&index, &time, &flags, &remaining) == 0) {
                AddFrame(movie->m_DrawObj, index, time, flags);
                for (s32 i = 0; i < remaining; i++) {
                    s32 dummy = 0;
                    if (movie->m_VideoDecoder->DequeueOutputBuffer(&index, &time, &flags, &dummy) == 0) {
                        AddFrame(movie->m_DrawObj, index, time, flags);
                    }
                }
            }
            nn::os::ClearEvent(&movie->m_VideoOutputEvent.m_Event);
            break;
        }
        case 2:  // the format of the video is known
            ReadOutputFormat(movie->m_VideoDecoder);
            nn::os::ClearEvent(&movie->m_VideoFormatEvent.m_Event);
            break;
        case 3:  // the video decoder has an error
            // FAKE: nomerge keeps the two calls of ClearEvent apart, which the compiler would join.
            if (movie->m_VideoDecoder->GetErrorStatus() != 0) {
                movie->m_IsEnded = true;
                [[clang::nomerge]] nn::os::ClearEvent(&movie->m_VideoErrorEvent.m_Event);
                break;
            }
            nn::os::ClearEvent(&movie->m_VideoErrorEvent.m_Event);
            break;
        case 4:  // the audio decoder has a free input buffer
            TakeInputBuffers(movie->m_AudioDecoder, movie->m_AudioInputBuffers, movie->m_AudioCommands);
            nn::os::ClearEvent(&movie->m_AudioInputEvent.m_Event);
            break;
        case 5: {  // the audio decoder has decoded a buffer
            s32 index = -1;
            s64 time = 0;
            u32 flags = 0;
            s32 remaining = 0;
            if (movie->m_AudioDecoder->DequeueOutputBuffer(&index, &time, &flags, &remaining) == 0) {
                movie->m_Sound->onOutputBufferAvailable(index, time, flags);
                for (s32 i = 0; i < remaining; i++) {
                    s32 dummy = 0;
                    if (movie->m_AudioDecoder->DequeueOutputBuffer(&index, &time, &flags, &dummy) == 0) {
                        movie->m_Sound->onOutputBufferAvailable(index, time, flags);
                    }
                }
            }
            nn::os::ClearEvent(&movie->m_AudioOutputEvent.m_Event);
            break;
        }
        case 6:  // the format of the audio is known
            ReadOutputFormat(movie->m_AudioDecoder);
            nn::os::ClearEvent(&movie->m_AudioFormatEvent.m_Event);
            break;
        case 7:  // the audio decoder has an error
            if (movie->m_AudioDecoder->GetErrorStatus() != 0) {
                movie->m_IsEnded = true;
            }
            nn::os::ClearEvent(&movie->m_AudioErrorEvent.m_Event);
            break;
        case 8:  // the movie is stopped
            nn::os::ClearEvent(&movie->m_QuitEvent.m_Event);
            return;
        }
    }
}

}  // namespace mov
