#pragma once

// The argument of wld::GfxObj's requests to the renderer's events, and the static object
// shadow request, defined inline: its native (src/script/gfx.cpp) has the argument on its own
// stack, where the stop blur requests are calls into src/wld/gfx_obj.cpp.

#include <stddef.h>
#include <string>

#include "gfx/manager.h"
#include "wld/gfx_obj.h"

namespace wld {
namespace gfx_obj_event {

// The argument of the renderer's events 4 (the static object shadows) and 0xe (the stop blur);
// 0x50 bytes, only the stop blur's members are named.
struct RenderEventArg {
    f32 m_Rate = 0.0f;       // 0x00
    f32 m_BlurLevel = 0.0f;  // 0x04
    f32 m_Frame = 0.0f;      // 0x08
    f32 m_Fade = 0.0f;       // 0x0c: 1 when the blur fades
    f32 m_AlphaTo = 0.0f;    // 0x10
    u8 pad_14[0x28 - 0x14] = {};
    s32 m_Type = 0;          // 0x28
    u8 pad_2c[4];            // 0x2c: never initialised
    u8 pad_30[0x38 - 0x30] = {};
    std::string m_Name;      // 0x38
};
static_assert(sizeof(RenderEventArg) == 0x50, "RenderEventArg layout");
static_assert(offsetof(RenderEventArg, m_Name) == 0x38, "RenderEventArg layout");

// The argument of the stop blur event (0xe): the same 0x50 bytes as RenderEventArg, but its
// tail (8 unknown bytes and a name) is built by its own constructor; main clears that 0x20
// block before the members in front of it.
struct StopBlurEventName {
    u8 pad_00[8] = {};    // 0x00
    std::string m_Name;   // 0x08
};
static_assert(offsetof(StopBlurEventName, m_Name) == 0x8, "StopBlurEventName layout");

struct StopBlurEventArg {
    f32 m_Rate = 0.0f;       // 0x00
    f32 m_BlurLevel = 0.0f;  // 0x04
    f32 m_Frame = 0.0f;      // 0x08
    f32 m_Fade = 0.0f;       // 0x0c: 1 when the blur fades
    f32 m_AlphaTo = 0.0f;    // 0x10
    u8 pad_14[0x28 - 0x14] = {};
    s32 m_Type = 0;          // 0x28
    u8 pad_2c[4];            // 0x2c: never initialised
    StopBlurEventName m_Name;  // 0x30
};
static_assert(sizeof(StopBlurEventArg) == 0x50, "StopBlurEventArg layout");
static_assert(offsetof(StopBlurEventArg, m_Name) == 0x30, "StopBlurEventArg layout");

// The renderer's events (provisional names).
const s32 EVENT_UPDATE_STATIC_OBJ_SHADOW = 4;
const s32 EVENT_STOP_BLUR = 0xe;

}  // namespace gfx_obj_event

inline void GfxObj::updateStaticObjShadow() {
    gfx::Renderer* renderer = gfx::g_Manager->m_Renderer;
    gfx_obj_event::RenderEventArg arg;
    renderer->sendEvent(gfx_obj_event::EVENT_UPDATE_STATIC_OBJ_SHADOW, &arg);
}

}  // namespace wld
