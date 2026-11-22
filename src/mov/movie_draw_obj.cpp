// mov::MovieDrawObj.

#include "mov/movie_draw_obj.h"

#include <cstddef>

#include "gfx/manager.h"
#include "gfx/shader.h"
#include "gfx/texture.h"

namespace mov {

static_assert(offsetof(MovieDrawObj, m_Shaders) == 0x620, "");
static_assert(offsetof(MovieDrawObj, m_Buffer) == 0x680, "");
static_assert(offsetof(MovieDrawObj, m_Textures) == 0x6d8, "");
static_assert(offsetof(MovieDrawObj, m_Sampler) == 0xa68, "");
static_assert(offsetof(MovieDrawObj, m_Frames) == 0xb18, "");
static_assert(offsetof(MovieDrawObj, m_IsDone) == 0xb30, "");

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

}  // namespace mov
