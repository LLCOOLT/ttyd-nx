#pragma once

// The sound effect calls of the battle UI.

#include "snd/fade.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace wld {
namespace btl {
namespace ui {
namespace se {

// FAKE: snd::se's functions declared with the fade passed by value, under the names
// include/snd/snd.h gives them (it declares the parameter as a const reference). The calling
// code is the same; a by-value temporary has no lifetime markers, which is what the stack slots
// of the displays' functions show (docs/FAKES.md).
snd::VoiceHandle Play(const char* name, const char* flag_name, snd::Fade fade, f32 dly, f32 vol, s32 mode = 0,
                      u32 flags = 0x10001, s32 id = 0) __asm__("_ZN3snd2se4PlayEPKcS2_RKNS_4FadeEffiji");
void Stop(snd::Handle& handle, snd::Fade fade) __asm__("_ZN3snd2se4StopERNS_6HandleERKNS_4FadeE");
void SetVolume(snd::Handle& handle, f32 vol, snd::Fade fade)
    __asm__("_ZN3snd2se9SetVolumeERNS_6HandleEfRKNS_4FadeE");
void SetPitch(snd::Handle& handle, f32 pitch, snd::Fade fade)
    __asm__("_ZN3snd2se8SetPitchERNS_6HandleEfRKNS_4FadeE");

}  // namespace se
}  // namespace ui
}  // namespace btl
}  // namespace wld
