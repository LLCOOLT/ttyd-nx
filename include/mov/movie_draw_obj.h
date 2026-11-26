#pragma once

// mov::MovieDrawObj (RTTI name): the render object that draws the frames of a movie. Only the
// members its destructor, calc and draw's first steps use are mapped; their names are invented
// (NAME_PROVENANCE.md).

#include <list>
#include <memory>

#include "gfx/command_buffer.h"
#include "gfx/screen_space_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "nn/gfx/gfx_State.h"
#include "nn/os/os_Mutex.h"
#include "types.h"

namespace gfx {
class Shader;
}  // namespace gfx

namespace mov {

class MovieDrawObj : public gfx::ScreenSpaceObj {
public:
    // A decoded frame waiting to be drawn.
    struct Frame {
        s32 m_Index;  // 0x00: of the decoder's buffer that holds it
        u8 pad_04[0x10 - 0x04];
        s32 m_Status;  // 0x10: 4 for the last frame
    };

    static const s32 TEXTURE_COUNT = 6;
    static const s32 SHADER_COUNT = 5;

    ~MovieDrawObj() override;  // 0x7100952264
    // Follows the manager's screen size (0x710095262c).
    void calc() override;
    void draw(gfx::CommandBuffer& buffer) override;  // 0x7100952664

    u8 pad_618[0x620 - 0x618];
    std::shared_ptr<gfx::Shader> m_Shaders[SHADER_COUNT];  // 0x620
    u8 pad_670[0x678 - 0x670];
    // The memory of m_Buffer, the buffer the frames are copied into, and the memory of the
    // textures.
    gfx::GpuMemory* m_BufferMemory;   // 0x678
    nn::gfx::Buffer m_Buffer;         // 0x680
    size_t m_BufferSize;              // 0x6c8
    gfx::GpuMemory* m_TextureMemory;  // 0x6d0
    // The planes of the frames; the destructor finalizes them in the order 4, 5, 0, 2, 1, 3.
    gfx::util::TextureSet m_Textures[TEXTURE_COUNT];  // 0x6d8
    gfx::util::Sampler m_Sampler;                     // 0xa68
    u8 pad_ae8[0xaec - 0xae8];
    // 0xaec: negative until a frame can be shown (mov::CanStartRendering).
    s32 m_ShownIndex;
    u8 pad_af0[0xaf8 - 0xaf0];
    nn::os::Mutex m_FramesMutex;  // 0xaf8
    std::list<Frame> m_Frames;    // 0xb18
    // Set once the last frame was drawn.
    bool m_IsDone;  // 0xb30
};

}  // namespace mov
