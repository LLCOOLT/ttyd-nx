// gfx::CaptureFloor.

#include "gfx/capture_floor.h"

#include "gfx/manager.h"

namespace gfx {

static_assert(offsetof(CaptureFloor, m_Colors) == 0x5c0, "");
static_assert(offsetof(CaptureFloor, m_ThirdColors) == 0x950, "");

// Incomplete: the members set up after the textures are not mapped yet (the function stays U).
CaptureFloor::CaptureFloor(Manager& manager) : RenderObj(manager) {
    for (s32 i = 0; i < BUFFER_COUNT; i++) {
        m_Colors[i].initialize(128, 128, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, nullptr, [](TextureInitArg& arg) {
            arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture;
            arg.m_MemoryIndex = 1;
        });
        m_Finalizer += &m_Colors[i];
        m_Masks[i].initialize(128, 128, nn::gfx::ImageFormat_R8_G8_Unorm, nullptr, [](TextureInitArg& arg) {
            arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture;
            arg.m_MemoryIndex = 1;
        });
        m_Finalizer += &m_Masks[i];
        m_SecondColors[i].initialize(128, 128, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, nullptr,
                                     [](TextureInitArg& arg) {
                                         arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture;
                                         arg.m_MemoryIndex = 1;
                                     });
        m_Finalizer += &m_SecondColors[i];
        m_ThirdColors[i].initialize(128, 128, nn::gfx::ImageFormat_R8_G8_B8_A8_Unorm, nullptr,
                                    [](TextureInitArg& arg) {
                                        arg.m_GpuAccessFlags = nn::gfx::GpuAccess_Texture;
                                        arg.m_MemoryIndex = 1;
                                    });
        m_Finalizer += &m_ThirdColors[i];
    }
}

CaptureFloor::~CaptureFloor() {
    m_Finalizer.finalize();
}

bool CaptureFloor::destroy() {
    return true;
}

}  // namespace gfx
