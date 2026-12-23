// The script namespace `chr`: a character's motions (changes, cross-fades, speed, frames, blend
// channels) and light animations.

#include <cmath>
#include <cstring>
#include <random>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/anim/anim_set.h"
#include "math/random.h"
#include "wld/chr/chr.h"
#include "wld/chr/model.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

// The cores behind the ChangeAnime natives (a plain change, a cross-fade and a forced one; the
// flags suppress the sound and effect signals of the motion). Names invented.

// Creates the model's sound and effect signals, or releases the ones the flags suppress
// (inlined into each core).
static inline void SetAnimeSignals(Chr* chr, bool noSoundSignal, bool noEffectSignal) {
    wld::base::Model* model = chr->m_ModelLoads.m_Model.get();
    if (!noSoundSignal && !noEffectSignal) {
        model->enableSoundSignal(true, true);
    } else {
        model->disableSoundSignal(noSoundSignal, noEffectSignal);
    }
}

// Plays an animation of a character on channel `index`, unless it is playing already. The flags
// leave out its sounds or its effects.
// 0x71005af700
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) static void ChangeAnimeCore(ChrHandle handle, const as::string& anime, s32 index, bool noSoundSignal,
                            bool noEffectSignal) {
    if (Chr* chr = handle.get()) {
        const char* name = anime.c_str();
        SetAnimeSignals(chr, noSoundSignal, noEffectSignal);
        chr->changeAnime(name, index, 0.0f, false, false);
    }
    as::Context::current()->done();
}

// Plays an animation of a character on channel `index`, blending into it over `fadeFrame` frames.
// The flags leave out its sounds or its effects.
// 0x71005af8a0
// FAKE: noinline: main calls it out of line; inlined, Context::current() is inlined late and its
// null tests are dropped.
__attribute__((noinline)) static void ChangeAnimeXFadeCore(ChrHandle handle, const as::string& anime, s32 index, bool noSoundSignal,
                                 bool noEffectSignal, f32 fadeFrame) {
    Chr* chr = handle.get();
    const char* name = anime.c_str();
    SetAnimeSignals(chr, noSoundSignal, noEffectSignal);
    chr->changeAnime(name, index, fadeFrame, false, false);
    as::Context::current()->done();
}

// Plays an animation of a character on channel `index` from the start, even if it is playing
// already. The flags leave out its sounds or its effects.
// 0x71005afa60
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) static void ChangeAnimeForceCore(ChrHandle handle, const as::string& anime, s32 index, bool noSoundSignal,
                                 bool noEffectSignal) {
    Chr* chr = handle.get();
    const char* name = anime.c_str();
    SetAnimeSignals(chr, noSoundSignal, noEffectSignal);
    chr->changeAnime(name, index, 0.0f, true, false);
    as::Context::current()->done();
}

// Plays an animation of a character, unless it is playing already. With `no_signal` it plays
// without its sounds and effects.
static void ChangeAnime(ChrHandle handle, const as::string& anime, s32 anime_index, bool no_signal) {
    ChangeAnimeCore(handle, anime, anime_index, no_signal, no_signal);
}

// Plays an animation of a character, unless it is playing already. The flags leave out its sounds
// or its effects.
static void ChangeAnime(ChrHandle handle, const as::string& anime, s32 anime_index, bool no_sound_signal,
                        bool no_effect_signal) {
    ChangeAnimeCore(handle, anime, anime_index, no_sound_signal, no_effect_signal);
}

// Plays an animation of a character, blending into it over `fadeFrame` frames. With `no_signal` it
// plays without its sounds and effects.
static void ChangeAnimeXFade(ChrHandle handle, const as::string& anime, s32 anime_index, bool no_signal,
                             f32 fadeFrame) {
    ChangeAnimeXFadeCore(handle, anime, anime_index, no_signal, no_signal, fadeFrame);
}

// Plays an animation of a character, blending into it over `fadeFrame` frames. The flags leave out
// its sounds or its effects.
static void ChangeAnimeXFade(ChrHandle handle, const as::string& anime, s32 anime_index,
                             bool no_sound_signal, bool no_effect_signal, f32 fadeFrame) {
    ChangeAnimeXFadeCore(handle, anime, anime_index, no_sound_signal, no_effect_signal, fadeFrame);
}

// Plays an animation of a character, blending into it over the 4 frames that are usual for
// characters. The flags leave out its sounds or its effects.
static void ChangeAnimeCharaXFade(ChrHandle handle, const as::string& anime, s32 anime_index,
                                  bool no_sound_signal, bool no_effect_signal) {
    ChangeAnimeXFadeCore(handle, anime, anime_index, no_sound_signal, no_effect_signal, 4.0f);
}

// Plays an animation of a character without its sounds and effects.
static void ChangeAnimeNoSignal(ChrHandle handle, const as::string& anime, s32 anime_index) {
    ChangeAnimeCore(handle, anime, anime_index, true, true);
}

// Plays an animation of a character from the start, even if it is playing already. With `no_signal`
// it plays without its sounds and effects.
static void ChangeAnimeForce(ChrHandle handle, const as::string& anime, s32 anime_index, bool no_signal) {
    ChangeAnimeForceCore(handle, anime, anime_index, no_signal, no_signal);
}

// Plays an animation of a character from the start, even if it is playing already. The flags leave
// out its sounds or its effects.
static void ChangeAnimeForce(ChrHandle handle, const as::string& anime, s32 anime_index,
                             bool no_sound_signal, bool no_effect_signal) {
    ChangeAnimeForceCore(handle, anime, anime_index, no_sound_signal, no_effect_signal);
}

// Sets how strongly the animation of channel `anime_index` counts when several are blended.
static void SetBlendAnime(ChrHandle handle, s32 anime_index, f32 alpha) {
    gfx::ModelAnimSet* set = handle->m_ModelLoads.m_Model->getObj()->m_AnimSet;
    if (set->m_Anims[anime_index] != nullptr) {
        set->m_Alphas[anime_index] = alpha;
    }
    as::Context::current()->done();
}

// Waits until a character's animation has played through once. An animation of a single picture
// counts as ended.
// 0x71005affb0
static void WaitAnimeEnd(ChrHandle handle, s32 index) {
    gfx::ModelAnim* anim = handle.unchecked()->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    if (anim == nullptr || anim->m_FrameCtrl == nullptr || anim->m_FrameCtrl->m_EndFrame == 0.0f) {
        as::Context::current()->done();
        return;
    }
    bool end = anim->m_IsLooped;
    as::Context* context = as::Context::current();
    if (!end) {
        context->wait();
        return;
    }
    context->done();
}

// Main keeps the lookup's null path in front of the first access: the lookup and the slot's
// destruction are out of line in other units, so they are inlined only at the link.
// 0x71005b02d0
static void DestroyAnime(ChrHandle handle, s32 index) {
    as::Context::current()->done();
    Chr* chr = static_cast<Chr*>(util::GetHandleObject(handle));
    wld::chr::DestroyModelAnime(chr->m_ModelLoads, index);
}

// `other` is not read; the talk animations are always searched.
// 0x71005b0430
static bool HasAnime(ChrHandle handle, const as::string& anime, bool other) {
    Chr* chr = handle.get();
    return chr->m_ModelLoads.hasAnime(anime.c_str(), chr->m_ModelLoads.m_ModelStyle, true);
}

// The name of a character's animation on channel `index`.
static as::string GetAnimeName(ChrHandle handle, s32 index) {
    as::Context::current()->done();
    return as::string(handle->m_ModelLoads.m_AnimeNames[index].c_str());
}

// The resource name behind the animation playing on channel `index`, or the
// animation's own name when the model set has none.
// 0x71005b0620
static as::string GetAnimeMayaName(ChrHandle handle, s32 index) {
    as::Context::current()->done();
    Chr* chr = handle.unchecked();
    const std::string& anime = chr->m_ModelLoads.m_AnimeNames[index];
    const char* name = anime.c_str();
    const wld::chr::ModelCtrl::AnimeEntry* entry =
        chr->m_ModelLoads.findAnime(chr->m_ModelLoads.m_MotionName, chr->m_ModelLoads.m_ModelStyle, anime, true);
    if (entry != nullptr && !entry->name.empty()) {
        name = entry->name.c_str();
    }
    return as::string(name);
}

// Sets the frame of a character's animation.
static void SetAnimeFrame(ChrHandle handle, f32 frame, s32 index) {
    handle.unchecked()->m_ModelLoads.m_Model->setAnimeFrame(frame, index);
    as::Context::current()->done();
}

// Sets the frame through the animation's play policy without the model's
// sound signals.
// 0x71005b0ec0
static void SetAnimeFrameNoSetSoundSignal(ChrHandle handle, f32 frame, s32 index) {
    gfx::ModelAnim* anim = handle.unchecked()->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr) {
        gfx::AnimFrameCtrl* ctrl = anim->m_FrameCtrl;
        if (ctrl != nullptr) {
            ctrl->m_Frame = ctrl->m_PlayPolicy(frame, ctrl->m_StartFrame, ctrl->m_EndFrame, ctrl->m_UserData);
            anim->m_IsEnded = false;
            anim->m_IsLooped = false;
        }
    }
    as::Context::current()->done();
}

// A random whole frame between `start_frame` and `end_frame`, both clamped to the
// animation; an `end_frame` of 0 or less means the animation's end.
static void SetAnimeRandFrameOf(Chr* chr, f32 start_frame, f32 end_frame, s32 index) {
    f32 total = 0.0f;
    gfx::ModelAnim* anim = chr->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        total = anim->m_FrameCtrl->m_EndFrame;
    }
    f32 lo = std::fmin(std::fmax(start_frame, 0.0f), total);
    f32 hi = end_frame <= 0.0f ? total : std::fmin(std::fmax(end_frame, lo), total);
    f32 frame = std::floor(math::Randf(lo, hi));
    chr->m_ModelLoads.m_Model->setAnimeFrame(frame, index);
    as::Context::current()->done();
}

// Sets a character's animation to a random frame between the two given ones, so that characters
// side by side don't move alike.
// 0x71005b1000
static void SetAnimeRandFrame(ChrHandle handle, f32 start_frame, f32 end_frame, s32 index) {
    SetAnimeRandFrameOf(handle.get(), start_frame, end_frame, index);
}

// Changes the motion the animations follow and takes its animations again.
// 0x71005b1380
static void SetAnimeState(ChrHandle handle, const as::string& state) {
    Chr* chr = handle.get();
    const char* name = state.c_str();
    if (chr->m_ModelLoads.m_MotionSource != nullptr && std::strcmp(chr->m_ModelLoads.m_MotionName.c_str(), name) != 0) {
        chr->m_ModelLoads.m_MotionName = name;
        chr->m_ModelLoads.reload();
    }
    as::Context::current()->done();
}

// The name of the motion a character is in, such as standing or walking.
static as::string GetAnimeState(ChrHandle handle) {
    as::Context::current()->done();
    return as::string(handle->getMotionName());
}

// Sets how many animations a character can play at once.
// 0x71005b17a0
static void ResizeCh(ChrHandle handle, s32 num) {
    handle.get()->m_ModelLoads.resizeCh(num);
    as::Context::current()->done();
}

// Plays an animation of the light on a character.
static void ChangeLightAnime(ChrHandle handle, const as::string& light_anime, s32 light_index) {
    Chr* chr = handle.get();
    const char* name = light_anime.c_str();
    chr->m_ModelLoads.m_LightAnimeNames[light_index] = name;
    chr->m_ModelLoads.m_Model->changeLightAnime(name, light_index);
    as::Context::current()->done();
}

// Waits until the animation of the light on a character has ended.
// 0x71005b1c90
static void WaitLightAnimeEnd(ChrHandle handle, s32 light_index) {
    gfx::LightAnimSet* lights = handle->m_ModelLoads.m_Model->getObj()->m_LightAnim;
    bool end = true;
    if (lights != nullptr) {
        gfx::LightAnim& anim = lights->m_Anims[light_index];
        bool playing = anim.m_IsPlaying;
        bool isEnd = anim.m_IsEnd;
        end = !playing || isEnd;
    }
    as::Context* context = as::Context::current();
    if (!end) {
        context->wait();
        return;
    }
    context->done();
}


// Whether a character's animation has played through once. An animation of a single picture counts
// as ended.
static bool IsAnimeEnd(ChrHandle handle, s32 index) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    gfx::ModelAnim* anim = chr->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr) {
        gfx::AnimFrameCtrl* ctrl = anim->m_FrameCtrl;
        if (ctrl != nullptr) {
            if (ctrl->m_EndFrame == 0.0f) {
                return true;
            }
            return anim->m_IsLooped;
        }
    }
    return true;
}

// Whether a character has an animation on channel `anime_index`.
static bool IsPlayingAnimeAny(ChrHandle handle, s32 anime_index) {
    return handle->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[anime_index] != nullptr;
}

// The speed of a character's animation, 1 when none plays.
static f32 GetAnimeSpeed(ChrHandle handle, s32 index) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    gfx::ModelAnim* anim = chr->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    return anim != nullptr ? anim->m_Speed : 1.0f;
}

// Sets the speed of a character's animation.
static void SetAnimeSpeed(ChrHandle handle, f32 step, s32 index) {
    gfx::ModelAnim* anim = handle.unchecked()->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr) {
        anim->m_Speed = step;
    }
    as::Context::current()->done();
}

// Sets the speed of a character's animation back to 1.
static void ResetAnimeSpeed(ChrHandle handle, s32 index) {
    gfx::ModelAnim* anim = handle.unchecked()->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr) {
        anim->m_Speed = 1.0f;
    }
    as::Context::current()->done();
}

// The last frame of a character's animation.
static f32 GetTotalFrame(ChrHandle handle, s32 index) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    f32 total = 0.0f;
    gfx::ModelAnim* anim = chr->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        total = anim->m_FrameCtrl->m_EndFrame;
    }
    return total;
}

// The frame a character's animation is at.
static f32 GetAnimeFrame(ChrHandle handle, s32 index) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    f32 frame = 0.0f;
    gfx::ModelAnim* anim = chr->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        frame = anim->m_FrameCtrl->m_Frame;
    }
    return frame;
}

// Sets how strongly the animation of channel `index` counts when several are blended.
static void SetAnimeAlpha(ChrHandle handle, f32 alpha, s32 index) {
    gfx::ModelAnimSet* set = handle->m_ModelLoads.m_Model->getObj()->m_AnimSet;
    if (set->m_Anims[index] != nullptr) {
        set->m_Alphas[index] = alpha;
    }
    as::Context::current()->done();
}

// Sets the speed of the animation of the light on a character.
static void SetLightAnimeSpeed(ChrHandle handle, f32 light_speed, s32 light_index) {
    gfx::LightAnimSet* lights = handle->m_ModelLoads.m_Model->getObj()->m_LightAnim;
    if (lights != nullptr && lights->m_Anims[light_index].m_IsPlaying) {
        lights->m_Anims[light_index].m_Speed = light_speed;
    }
    as::Context::current()->done();
}

// The channel that a character's animations are blended on.
static s32 GetBlendCh(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_BlendCh;
}

// Sets the channel that a character's animations are blended on.
static void SetBlendCh(ChrHandle handle, s32 index) {
    handle->m_BlendCh = index;
    as::Context::current()->done();
}

// Sets during which pauses of the game (system flags) a character's animation stands still.
static void SetAnimeStopSystemFlag(ChrHandle handle, u32 sys_flag) {
    handle->m_SystemFlag = sys_flag;
    as::Context::current()->done();
}

// The flag's setter, inline in the original: the bool is converted where it is stored, after the
// object is loaded.
static inline void SetFixAnime(Chr* chr, bool fix) {
    chr->m_FixAnime = fix;
}

// Keeps a character in its present animation, or lets it change again.
// 0x71005b1980
static void FixAnime(ChrHandle handle, bool is_fix) {
    SetFixAnime(handle.unchecked(), is_fix);
    as::Context::current()->done();
}

// Whether a character is kept in its present animation.
static bool IsFixAnime(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_FixAnime;
}

static as::RegisterGlobalFunction s_ChangeAnime("chr", asFUNCTIONPR(ChangeAnime, (ChrHandle, const as::string&, s32, bool), void), "void ChangeAnime(Handle handle, const string& anime, as_s32 anime_index=0, bool no_signal = false)");
static as::RegisterGlobalFunction s_ChangeAnime2("chr", asFUNCTIONPR(ChangeAnime, (ChrHandle, const as::string&, s32, bool, bool), void), "void ChangeAnime(Handle handle, const string& anime, as_s32 anime_index, bool no_sound_signal, bool no_effect_signal)");
static as::RegisterGlobalFunction s_ChangeAnimeXFade("chr", asFUNCTIONPR(ChangeAnimeXFade, (ChrHandle, const as::string&, s32, bool, f32), void), "void ChangeAnimeXFade(Handle handle, const string& anime, as_s32 anime_index=0, bool no_signal = false, f32 fadeFrame = 30.0f)");
static as::RegisterGlobalFunction s_ChangeAnimeXFade2("chr", asFUNCTIONPR(ChangeAnimeXFade, (ChrHandle, const as::string&, s32, bool, bool, f32), void), "void ChangeAnimeXFade(Handle handle, const string& anime, as_s32 anime_index, bool no_sound_signal, bool no_effect_signal, f32 fadeFrame = 30.0f)");
static as::RegisterGlobalFunction s_ChangeAnimeCharaXFade("chr", asFUNCTION(ChangeAnimeCharaXFade), "void ChangeAnimeCharaXFade(Handle handle, const string& anime, as_s32 anime_index=0, bool no_sound_signal=false, bool no_effect_signal=false)");
static as::RegisterGlobalFunction s_ChangeAnimeNoSignal("chr", asFUNCTION(ChangeAnimeNoSignal), "void ChangeAnimeNoSignal(Handle handle, const string& anime, as_s32 anime_index=0)");
static as::RegisterGlobalFunction s_ChangeAnimeForce("chr", asFUNCTIONPR(ChangeAnimeForce, (ChrHandle, const as::string&, s32, bool), void), "void ChangeAnimeForce(Handle handle, const string& anime, as_s32 anime_index=0, bool no_signal = false)");
static as::RegisterGlobalFunction s_ChangeAnimeForce2("chr", asFUNCTIONPR(ChangeAnimeForce, (ChrHandle, const as::string&, s32, bool, bool), void), "void ChangeAnimeForce(Handle handle, const string& anime, as_s32 anime_index, bool no_sound_signal, bool no_effect_signal)");
static as::RegisterGlobalFunction s_SetBlendAnime("chr", asFUNCTION(SetBlendAnime), "void SetBlendAnime(Handle handle, as_s32 anime_index, f32 alpha)");
static as::RegisterGlobalFunction s_WaitAnimeEnd("chr", asFUNCTION(WaitAnimeEnd), "void WaitAnimeEnd(Handle handle, as_s32 index = 0)");
static as::RegisterGlobalFunction s_IsAnimeEnd("chr", asFUNCTION(IsAnimeEnd), "bool IsAnimeEnd(Handle handle, as_s32 index = 0)");
static as::RegisterGlobalFunction s_DestroyAnime("chr", asFUNCTION(DestroyAnime), "void DestroyAnime(Handle handle, as_s32 anime_index=0)");
static as::RegisterGlobalFunction s_HasAnime("chr", asFUNCTION(HasAnime), "bool HasAnime(Handle handle, const string& anime, bool other=true)");
static as::RegisterGlobalFunction s_IsPlayingAnimeAny("chr", asFUNCTION(IsPlayingAnimeAny), "bool IsPlayingAnimeAny(Handle handle, int anime_index=0)");
static as::RegisterGlobalFunction s_GetAnimeName("chr", asFUNCTION(GetAnimeName), "::string GetAnimeName(Handle handle, int ch = 0)");
static as::RegisterGlobalFunction s_GetAnimeMayaName("chr", asFUNCTION(GetAnimeMayaName), "::string GetAnimeMayaName(Handle handle, int ch = 0)");
static as::RegisterGlobalFunction s_GetAnimeSpeed("chr", asFUNCTION(GetAnimeSpeed), "float GetAnimeSpeed(Handle handle, as_s32 index=0)");
static as::RegisterGlobalFunction s_SetAnimeSpeed("chr", asFUNCTION(SetAnimeSpeed), "void SetAnimeSpeed(Handle handle, float step, as_s32 index=0)");
static as::RegisterGlobalFunction s_ResetAnimeSpeed("chr", asFUNCTION(ResetAnimeSpeed), "void ResetAnimeSpeed(Handle handle, as_s32 index=0)");
static as::RegisterGlobalFunction s_GetTotalFrame("chr", asFUNCTION(GetTotalFrame), "float GetTotalFrame(Handle handle,as_s32 index=0)");
static as::RegisterGlobalFunction s_GetAnimeFrame("chr", asFUNCTION(GetAnimeFrame), "float GetAnimeFrame(Handle handle,as_s32 index=0)");
static as::RegisterGlobalFunction s_SetAnimeFrame("chr", asFUNCTION(SetAnimeFrame), "void SetAnimeFrame(Handle handle, float frame, as_s32 index=0)");
static as::RegisterGlobalFunction s_SetAnimeFrameNoSetSoundSignal("chr", asFUNCTION(SetAnimeFrameNoSetSoundSignal), "void SetAnimeFrameNoSetSoundSignal(Handle handle, float frame, as_s32 index=0)");
static as::RegisterGlobalFunction s_SetAnimeRandFrame("chr", asFUNCTION(SetAnimeRandFrame), "void SetAnimeRandFrame(Handle handle, float start_frame=0.0f, float end_frame=0.0f, as_s32 index=0)");
static as::RegisterGlobalFunction s_SetAnimeAlpha("chr", asFUNCTION(SetAnimeAlpha), "void SetAnimeAlpha(Handle handle, float alpha, as_s32 index=0)");
static as::RegisterGlobalFunction s_SetAnimeState("chr", asFUNCTION(SetAnimeState), "void SetAnimeState(Handle handle, const string& state)");
static as::RegisterGlobalFunction s_GetAnimeState("chr", asFUNCTION(GetAnimeState), "::string GetAnimeState(Handle handle)");
static as::RegisterGlobalFunction s_GetBlendCh("chr", asFUNCTION(GetBlendCh), "int GetBlendCh(Handle handle)");
static as::RegisterGlobalFunction s_SetBlendCh("chr", asFUNCTION(SetBlendCh), "void SetBlendCh(Handle handle, int index)");
static as::RegisterGlobalFunction s_ResizeCh("chr", asFUNCTION(ResizeCh), "void ResizeCh(Handle handle, int num)");
static as::RegisterGlobalFunction s_SetAnimeStopSystemFlag("chr", asFUNCTION(SetAnimeStopSystemFlag), "void SetAnimeStopSystemFlag(Handle handle, as_u32 sys_flag=0xfffffffe)");
static as::RegisterGlobalFunction s_FixAnime("chr", asFUNCTION(FixAnime), "void FixAnime(Handle handle, bool is_fix)");
static as::RegisterGlobalFunction s_IsFixAnime("chr", asFUNCTION(IsFixAnime), "bool IsFixAnime(Handle handle)");
static as::RegisterGlobalFunction s_ChangeLightAnime("chr", asFUNCTION(ChangeLightAnime), "void ChangeLightAnime(Handle handle, const string& anime, int light_index = 0)");
static as::RegisterGlobalFunction s_WaitLightAnimeEnd("chr", asFUNCTION(WaitLightAnimeEnd), "void WaitLightAnimeEnd(Handle handle, int light_index = 0)");
static as::RegisterGlobalFunction s_SetLightAnimeSpeed("chr", asFUNCTION(SetLightAnimeSpeed), "void SetLightAnimeSpeed(Handle handle, f32 light_speed, int light_index = 0)");
