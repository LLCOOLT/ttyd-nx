#pragma once

// mov::MovieDrawObj: the render object that draws the frames of a movie. The members' names are
// invented.

#include <list>
#include <memory>

#include "gfx/command_buffer.h"
#include "gfx/screen_space_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "nn/gfx/gfx_State.h"
#include "nn/gfx/gfx_Texture.h"
#include "nn/os/os_Mutex.h"
#include "types.h"

namespace gfx {
class Shader;
}  // namespace gfx

namespace mov {

class Movie;

/** `offset` aligned for a texture of `width` x `height` in `format`, plus the memory it needs. */
size_t AddTextureSize(size_t offset, s32 width, s32 height, nn::gfx::ImageFormat format);

/**
 * Draws a movie: takes the decoded frames from the movie's event thread and draws the current one over the
 * screen, or into a texture that materials of characters or of a layout then show.
 */
class MovieDrawObj : public gfx::ScreenSpaceObj {
public:
    /** A decoded frame waiting to be drawn. */
    struct Frame {
        s32 m_Index;  // 0x00: of the decoder's buffer that holds it
        u8 pad_04[0x08 - 0x04];
        s64 m_Time;   // 0x08: the presentation time
        s32 m_Flags;  // 0x10: movie::BufferFlag_EndOfStream for the last frame
    };

    // The planes are double-buffered.
    static const s32 PLANE_COUNT = 2;
    // The shaders in m_Shaders: one for each sum of SHADER_MASK (the chromakey mask) and SHADER_GAMMA, which
    // draw to the screen, and the one that draws into the colour textures.
    static const s32 SHADER_MASK = 1;
    static const s32 SHADER_GAMMA = 2;
    static const s32 SHADER_TARGET = 4;
    static const s32 SHADER_COUNT = 5;

    /**
     * The draw object of `movie`'s video of `width` x `height`: the shaders, the buffer a decoded frame is
     * copied into and the two pairs of planes (luma, chroma) and colour textures.
     */
    MovieDrawObj(gfx::Manager& manager, Movie* movie, s32 width, s32 height);
    /** Frees the textures and the buffer. */
    ~MovieDrawObj() override;
    /** Follows the manager's screen size. */
    void calc() override;
    /**
     * Copies the next decoded frame into its planes and draws it to the screen, or into the colour texture
     * the rendering targets' materials take.
     */
    void draw(gfx::CommandBuffer& buffer) override;

    Movie* m_Movie;  // 0x618
    std::shared_ptr<gfx::Shader> m_Shaders[SHADER_COUNT];  // 0x620
    // The size of the video.
    s32 m_VideoWidth;   // 0x670
    s32 m_VideoHeight;  // 0x674
    // The memory of m_Buffer, the buffer the frames are copied into, and the memory of the
    // textures.
    gfx::GpuMemory* m_BufferMemory;   // 0x678
    nn::gfx::Buffer m_Buffer;         // 0x680
    size_t m_BufferSize;              // 0x6c8
    gfx::GpuMemory* m_TextureMemory;  // 0x6d0
    // The luma and chroma planes of the frames, and the colour textures the rendering targets'
    // materials take.
    gfx::util::TextureSet m_LumaTextures[PLANE_COUNT];    // 0x6d8
    gfx::util::TextureSet m_ChromaTextures[PLANE_COUNT];  // 0x808
    gfx::util::TextureSet m_ColorTextures[PLANE_COUNT];   // 0x938
    gfx::util::Sampler m_Sampler;                     // 0xa68
    // The pair of planes the next frame is copied into (0 or 1).
    s32 m_WriteIndex = 0;  // 0xae8
    // 0xaec: negative until a frame can be shown (mov::CanStartRendering); then the pair of planes shown.
    s32 m_ShownIndex = -1;
    // Frames drawn since the frame list ran empty; past 3 the movie is taken to be done.
    s32 m_EmptyCount = 0;  // 0xaf0
    // Set once a frame was drawn (a paused movie keeps showing it).
    bool m_HasDrawn = false;  // 0xaf4
    u8 pad_af5[0xaf8 - 0xaf5];
    nn::os::Mutex m_FramesMutex;  // 0xaf8
    std::list<Frame> m_Frames;    // 0xb18
    // Set once the last frame was drawn.
    bool m_IsDone = false;  // 0xb30
};
static_assert(sizeof(MovieDrawObj) == 0xb40, "MovieDrawObj layout");
static_assert(offsetof(MovieDrawObj, m_Movie) == 0x618, "MovieDrawObj layout");
static_assert(offsetof(MovieDrawObj, m_ChromaTextures) == 0x808, "MovieDrawObj layout");
static_assert(offsetof(MovieDrawObj, m_IsDone) == 0xb30, "MovieDrawObj layout");
static_assert(sizeof(MovieDrawObj::Frame) == 0x18, "MovieDrawObj::Frame layout");
static_assert(offsetof(MovieDrawObj::Frame, m_Flags) == 0x10, "MovieDrawObj::Frame layout");

}  // namespace mov
