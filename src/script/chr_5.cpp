// The script namespace `chr`: a character's motions (changes, cross-fades, speed, frames, blend
// channels) and light animations.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/anim/anim_set.h"
#include "wld/chr/chr.h"
#include "wld/chr/model.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

#define HIDDEN __attribute__((visibility("hidden")))

// FAKE: the cores behind the ChangeAnime natives (a plain change, a cross-fade and a forced one;
// the flags suppress the sound and effect signals of the motion); not decompiled yet.
HIDDEN void ChangeAnimeCore(ChrHandle handle, const as::string& anime, s32 index, bool noSoundSignal,
                            bool noEffectSignal);  // 0x71005af700
HIDDEN void ChangeAnimeXFadeCore(ChrHandle handle, const as::string& anime, s32 index, bool noSoundSignal,
                                 bool noEffectSignal, f32 fadeFrame);  // 0x71005af8a0
HIDDEN void ChangeAnimeForceCore(ChrHandle handle, const as::string& anime, s32 index, bool noSoundSignal,
                                 bool noEffectSignal);  // 0x71005afa60

static void ChangeAnime(ChrHandle handle, const as::string& anime, s32 anime_index, bool no_signal) {
    ChangeAnimeCore(handle, anime, anime_index, no_signal, no_signal);
}

static void ChangeAnime(ChrHandle handle, const as::string& anime, s32 anime_index, bool no_sound_signal,
                        bool no_effect_signal) {
    ChangeAnimeCore(handle, anime, anime_index, no_sound_signal, no_effect_signal);
}

static void ChangeAnimeXFade(ChrHandle handle, const as::string& anime, s32 anime_index, bool no_signal,
                             f32 fadeFrame) {
    ChangeAnimeXFadeCore(handle, anime, anime_index, no_signal, no_signal, fadeFrame);
}

static void ChangeAnimeXFade(ChrHandle handle, const as::string& anime, s32 anime_index,
                             bool no_sound_signal, bool no_effect_signal, f32 fadeFrame) {
    ChangeAnimeXFadeCore(handle, anime, anime_index, no_sound_signal, no_effect_signal, fadeFrame);
}

static void ChangeAnimeCharaXFade(ChrHandle handle, const as::string& anime, s32 anime_index,
                                  bool no_sound_signal, bool no_effect_signal) {
    ChangeAnimeXFadeCore(handle, anime, anime_index, no_sound_signal, no_effect_signal, 4.0f);
}

static void ChangeAnimeNoSignal(ChrHandle handle, const as::string& anime, s32 anime_index) {
    ChangeAnimeCore(handle, anime, anime_index, true, true);
}

static void ChangeAnimeForce(ChrHandle handle, const as::string& anime, s32 anime_index, bool no_signal) {
    ChangeAnimeForceCore(handle, anime, anime_index, no_signal, no_signal);
}

static void ChangeAnimeForce(ChrHandle handle, const as::string& anime, s32 anime_index,
                             bool no_sound_signal, bool no_effect_signal) {
    ChangeAnimeForceCore(handle, anime, anime_index, no_sound_signal, no_effect_signal);
}

static void SetBlendAnime(ChrHandle handle, s32 anime_index, f32 alpha) {
    gfx::ModelAnimSet* set = handle->m_Model->getObj()->m_AnimSet;
    if (set->m_Anims[anime_index] != nullptr) {
        set->m_Alphas[anime_index] = alpha;
    }
    as::Context::current()->done();
}

static void WaitAnimeEnd(ChrHandle handle, s32 index) {
    gfx::ModelAnim* anim = handle.unchecked()->m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim == nullptr || anim->m_FrameCtrl == nullptr || anim->m_FrameCtrl->m_EndFrame == 0.0f) {
        as::Context::current()->done();
        return;
    }
    bool end = anim->m_IsLooped;
    as::Context* context = as::Context::current();
    if (end) {
        context->done();
    } else {
        context->wait();
    }
}

static void DestroyAnime(ChrHandle handle, s32 index) {
    as::Context::current()->done();
    Chr* chr = handle.get();
    std::string& name = chr->m_AnimeNames[index];
    if (!name.empty()) {
        name = "";
        chr->m_Model->destroyAnime(index);
    }
}

// FAKE: natives not decompiled yet, declared for their registration records.
HIDDEN bool HasAnime(ChrHandle, const as::string&, bool);
static as::string GetAnimeName(ChrHandle handle, s32 index) {
    as::Context::current()->done();
    return as::string(handle->m_AnimeNames[index].c_str());
}

HIDDEN as::string GetAnimeMayaName(ChrHandle, s32);
static void SetAnimeFrame(ChrHandle handle, f32 frame, s32 index) {
    handle.unchecked()->m_Model->setAnimeFrame(frame, index);
    as::Context::current()->done();
}

HIDDEN void SetAnimeFrameNoSetSoundSignal(ChrHandle, f32, s32);
HIDDEN void SetAnimeRandFrame(ChrHandle, f32, f32, s32);
HIDDEN void SetAnimeState(ChrHandle, const as::string&);
static as::string GetAnimeState(ChrHandle handle) {
    as::Context::current()->done();
    return as::string(handle->getMotionName());
}

HIDDEN void ResizeCh(ChrHandle, s32);
static void ChangeLightAnime(ChrHandle handle, const as::string& light_anime, s32 light_index) {
    Chr* chr = handle.get();
    const char* name = light_anime.c_str();
    chr->m_LightAnimeNames[light_index] = name;
    chr->m_Model->changeLightAnime(name, light_index);
    as::Context::current()->done();
}

static void WaitLightAnimeEnd(ChrHandle handle, s32 light_index) {
    gfx::LightAnimSet* lights = handle->m_Model->getObj()->m_LightAnim;
    bool end = true;
    if (lights != nullptr) {
        gfx::LightAnim& anim = lights->m_Anims[light_index];
        end = !anim.m_IsPlaying || anim.m_IsEnd;
    }
    as::Context* context = as::Context::current();
    if (end) {
        context->done();
    } else {
        context->wait();
    }
}


static bool IsAnimeEnd(ChrHandle handle, s32 index) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    gfx::ModelAnim* anim = chr->m_Model->getObj()->m_AnimSet->m_Anims[index];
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

static bool IsPlayingAnimeAny(ChrHandle handle, s32 anime_index) {
    return handle->m_Model->getObj()->m_AnimSet->m_Anims[anime_index] != nullptr;
}

static f32 GetAnimeSpeed(ChrHandle handle, s32 index) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    gfx::ModelAnim* anim = chr->m_Model->getObj()->m_AnimSet->m_Anims[index];
    return anim != nullptr ? anim->m_Speed : 1.0f;
}

static void SetAnimeSpeed(ChrHandle handle, f32 step, s32 index) {
    gfx::ModelAnim* anim = handle.unchecked()->m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr) {
        anim->m_Speed = step;
    }
    as::Context::current()->done();
}

static void ResetAnimeSpeed(ChrHandle handle, s32 index) {
    gfx::ModelAnim* anim = handle.unchecked()->m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr) {
        anim->m_Speed = 1.0f;
    }
    as::Context::current()->done();
}

static f32 GetTotalFrame(ChrHandle handle, s32 index) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    f32 total = 0.0f;
    gfx::ModelAnim* anim = chr->m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        total = anim->m_FrameCtrl->m_EndFrame;
    }
    return total;
}

static f32 GetAnimeFrame(ChrHandle handle, s32 index) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    f32 frame = 0.0f;
    gfx::ModelAnim* anim = chr->m_Model->getObj()->m_AnimSet->m_Anims[index];
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        frame = anim->m_FrameCtrl->m_Frame;
    }
    return frame;
}

static void SetAnimeAlpha(ChrHandle handle, f32 alpha, s32 index) {
    gfx::ModelAnimSet* set = handle->m_Model->getObj()->m_AnimSet;
    if (set->m_Anims[index] != nullptr) {
        set->m_Alphas[index] = alpha;
    }
    as::Context::current()->done();
}

static void SetLightAnimeSpeed(ChrHandle handle, f32 light_speed, s32 light_index) {
    gfx::LightAnimSet* lights = handle->m_Model->getObj()->m_LightAnim;
    if (lights != nullptr && lights->m_Anims[light_index].m_IsPlaying) {
        lights->m_Anims[light_index].m_Speed = light_speed;
    }
    as::Context::current()->done();
}

static s32 GetBlendCh(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_BlendCh;
}

static void SetBlendCh(ChrHandle handle, s32 index) {
    handle->m_BlendCh = index;
    as::Context::current()->done();
}

static void SetAnimeStopSystemFlag(ChrHandle handle, u32 sys_flag) {
    handle->m_SystemFlag = sys_flag;
    as::Context::current()->done();
}

static void FixAnime(ChrHandle handle, bool is_fix) {
    handle.unchecked()->m_FixAnime = is_fix;
    as::Context::current()->done();
}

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
