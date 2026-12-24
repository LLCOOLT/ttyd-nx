#pragma once

// The argument of wld::GfxObj's requests to the renderer's events, and the static object shadow request.

#include <stddef.h>
#include <string>

#include "gfx/manager.h"
#include "wld/gfx_obj.h"

namespace wld {
namespace gfx_obj_event {

/**
 * The argument of gfx::Renderer::EVENT_UPDATE_STATIC_OBJ_SHADOW and EVENT_BLUR (the stop blur), laid out as a
 * gfx::SceneDrawEvent; only the stop blur's members are named.
 */
struct RenderEventArg {
    f32 m_Rate = 0.0f;       // 0x00: 1 starts the blur, any other value ends it
    f32 m_BlurLevel = 0.0f;  // 0x04
    f32 m_Frame = 0.0f;      // 0x08
    f32 m_Fade = 0.0f;       // 0x0c: 1 when the picture also fades to the fill colour
    f32 m_AlphaTo = 0.0f;    // 0x10: the opacity of that fade
    u8 pad_14[0x28 - 0x14] = {};
    s32 m_Type = 0;          // 0x28
    u8 pad_2c[4];            // 0x2c: never initialised
    u8 pad_30[0x38 - 0x30] = {};
    std::string m_Name;      // 0x38
};
static_assert(sizeof(RenderEventArg) == 0x50, "RenderEventArg layout");
static_assert(offsetof(RenderEventArg, m_Name) == 0x38, "RenderEventArg layout");

/**
 * The argument of the stop blur event: the same 0x50 bytes as RenderEventArg, but its tail (8 unknown
 * bytes and a name) is built by its own constructor.
 */
struct StopBlurEventName {
    u8 pad_00[8] = {};    // 0x00
    std::string m_Name;   // 0x08
};
static_assert(offsetof(StopBlurEventName, m_Name) == 0x8, "StopBlurEventName layout");

struct StopBlurEventArg {
    f32 m_Rate = 0.0f;       // 0x00: 1 starts the blur, any other value ends it
    f32 m_BlurLevel = 0.0f;  // 0x04
    f32 m_Frame = 0.0f;      // 0x08
    f32 m_Fade = 0.0f;       // 0x0c: 1 when the picture also fades to the fill colour
    f32 m_AlphaTo = 0.0f;    // 0x10: the opacity of that fade
    u8 pad_14[0x28 - 0x14] = {};
    s32 m_Type = 0;          // 0x28
    u8 pad_2c[4];            // 0x2c: never initialised
    StopBlurEventName m_Name;  // 0x30
};
static_assert(sizeof(StopBlurEventArg) == 0x50, "StopBlurEventArg layout");
static_assert(offsetof(StopBlurEventArg, m_Name) == 0x30, "StopBlurEventArg layout");

}  // namespace gfx_obj_event

inline void GfxObj::updateStaticObjShadow() {
    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    gfx_obj_event::RenderEventArg arg;
    renderer->sendEvent(gfx::Renderer::EVENT_UPDATE_STATIC_OBJ_SHADOW, &arg);
}

}  // namespace wld
