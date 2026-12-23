#pragma once

// The bake fades of the battle data ("wld::btl::data::s_blendMMData"), which the BlendMM natives of
// btl::mobj and btl::unit run.

#include "types.h"
#include "wld/res/res.h"

/**
 * One step of a bake fade: at the model's animation frames `start` to `end` the material `material`
 * fades from texture `src` to `dst`. `anime` names the animation the step waits for.
 */
struct BlendMMStep {
    const char* anime;     // 0x00
    const char* material;  // 0x08
    const char* src;       // 0x10
    const char* dst;       // 0x18
    f32 start;             // 0x20
    f32 end;               // 0x24
};
static_assert(sizeof(BlendMMStep) == 0x28, "BlendMMStep layout");
static_assert(offsetof(BlendMMStep, end) == 0x24, "BlendMMStep layout");

/** An entry of the table (ended by a null id). */
struct BlendMMData {
    const char* id;            // 0x00
    const BlendMMStep* steps;  // 0x08
    s32 count;                 // 0x10
};
static_assert(sizeof(BlendMMData) == 0x18, "BlendMMData layout");
static_assert(offsetof(BlendMMData, count) == 0x10, "BlendMMData layout");

/** The steps of a bake fade a BlendMM native is at (the native's work variables between calls). */
enum BlendMMState {
    BLEND_MM_STATE_WAIT_ANIME = 0,  // waits for the step's animation (ten frames at most)
    BLEND_MM_STATE_FADE = 1,        // fades between the step's frames
    BLEND_MM_STATE_NEXT = 2,        // the step is done once its end frame has passed
};

// Kept (possibly original): the battle data module the blend tables are read from. It is only declared here; `direct` in
// data/lto_symbols.txt gives it a stand-in.
extern __attribute__((visibility("hidden"))) wld::res::ResHandle g_BlendMMDataRes;
