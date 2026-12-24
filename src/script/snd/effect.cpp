// The script namespace `snd::effect`: the effect buses and the game's mono effect.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "snd/fx/fx_speaker.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"

/** Sets the return gain of the first effect. */
static void SetReturnGain(f32 gain) {
    snd::effect::SetParam(0, snd::effect::PARAM_RETURN_GAIN, gain, 0.0f);
    as::Context::current()->done();
}

/** Changes the first effect to the settings called `id`. */
static void Change(const as::string& id) {
    snd::effect::Change(id.c_str(), 0);
    as::Context::current()->done();
}

/** Changes the equalizer to the settings called `id`. */
static void ChangeFxEQ(const as::string& id) {
    snd::GogoS* gogo = snd::g_GogoS;
    gogo->ChangeFxEQ(id.c_str());
    as::Context::current()->done();
}

/** Sets up the effects of the entry called `id`. */
static void Setup(const as::string& id) {
    snd::GogoS* gogo = snd::g_GogoS;
    gogo->SetupEffect(id.c_str());
    as::Context::current()->done();
}

namespace snd {
namespace fx {
/** The mono effect a handle names, or null (src/snd/fx/fx_sample.cpp). */
FxSample* GetMonoEffect(Handle& handle);
}  // namespace fx
}  // namespace snd

/** Sets how far all sound is mixed down to mono, and the low-pass filter that goes with it. */
static void SetMonoEffectParam(f32 rate, f32 lpf_max) {
    snd::GogoS* gogo = snd::g_GogoS;
    gogo->m_Mono.m_Value = rate;
    gogo->m_Mono.m_Target = rate;
    gogo->m_Mono.m_Step = 0.0f;
    if (snd::fx::FxSample* fx = snd::fx::GetMonoEffect(gogo->m_FxMono)) {
        fx->GetMonoAux()->m_Crossfeed = rate;
        fx->GetMonoAux()->m_Wet = lpf_max;
    }
    as::Context::current()->done();
}

/** Sets how far all sound is mixed down to mono, and the low-pass filter that goes with it, over `fade`. */
static void SetMonoEffectParam(f32 rate, f32 lpf_max, f32 fade) {
    snd::GogoS* gogo = snd::g_GogoS;
    snd::fx::FxSample* fx;
    if (fade == 0.0f) {
        gogo->m_Mono.m_Value = rate;
        gogo->m_Mono.m_Target = rate;
        gogo->m_Mono.m_Step = 0.0f;
        fx = snd::fx::GetMonoEffect(gogo->m_FxMono);
        if (fx != nullptr) {
            fx->GetMonoAux()->m_Crossfeed = rate;
        }
    } else {
        // The rate moves there in GogoS::Update.
        gogo->m_Mono.m_Target = rate;
        gogo->m_Mono.m_Step = (rate - gogo->m_Mono.m_Value) / (fade / snd::GogoS::FRAME_MSEC);
        fx = snd::fx::GetMonoEffect(gogo->m_FxMono);
    }
    if (fx != nullptr) {
        fx->GetMonoAux()->m_Wet = lpf_max;
    }
    as::Context::current()->done();
}

/** Sets how far the music is mixed down to mono, and the low-pass filter that goes with it. */
static void SetMonoBgmEffectParam(f32 rate, f32 lpf_max) {
    snd::g_GogoS->SetMonoBgmEffectParam(rate, lpf_max, 0.0f);
    as::Context::current()->done();
}

/** Sets how far the music is mixed down to mono, and the low-pass filter that goes with it, over `fade`. */
static void SetMonoBgmEffectParam(f32 rate, f32 lpf_max, f32 fade) {
    snd::g_GogoS->SetMonoBgmEffectParam(rate, lpf_max, fade);
    as::Context::current()->done();
}

/**
 * The level of the speaker meter's filter `band` on channel `ch` in decibels, or -100 when the meter is
 * missing.
 */
static s32 GetFxSpeakerRMS(s32 band, s32 ch) {
    s32 level;
    if (!snd::Handle(snd::g_GogoS->m_FxSpeaker).isValid()) {
        level = -100;
    } else {
        snd::Handle handle = snd::g_GogoS->m_FxSpeaker;
        level = static_cast<s32>(handle.DynamicCast<snd::fx::FxSpeaker>()->GetLevel(band, ch));
    }
    as::Context::current()->done();
    return level;
}

static as::RegisterNamespace s_Namespace("snd::effect");
static as::RegisterGlobalFunction s_SetReturnGain("snd::effect", asFUNCTION(SetReturnGain), "void SetReturnGain(float gain)");
static as::RegisterGlobalFunction s_Change("snd::effect", asFUNCTION(Change), "void Change(const string& id)");
static as::RegisterGlobalFunction s_ChangeFxEQ("snd::effect", asFUNCTION(ChangeFxEQ), "void ChangeFxEQ(const string& id)");
static as::RegisterGlobalFunction s_Setup("snd::effect", asFUNCTION(Setup), "void Setup(const string& id)");
static as::RegisterGlobalFunction s_SetMonoEffectParam("snd::effect", asFUNCTIONPR(SetMonoEffectParam, (f32, f32), void), "void SetMonoEffectParam(as_f32 rate, as_f32 lpf_max)");
static as::RegisterGlobalFunction s_SetMonoEffectParam2("snd::effect", asFUNCTIONPR(SetMonoEffectParam, (f32, f32, f32), void), "void SetMonoEffectParam(as_f32 rate, as_f32 lpf_max, as_f32 fade)");
static as::RegisterGlobalFunction s_SetMonoBgmEffectParam("snd::effect", asFUNCTIONPR(SetMonoBgmEffectParam, (f32, f32), void), "void SetMonoBgmEffectParam(as_f32 rate, as_f32 lpf_max)");
static as::RegisterGlobalFunction s_SetMonoBgmEffectParam2("snd::effect", asFUNCTIONPR(SetMonoBgmEffectParam, (f32, f32, f32), void), "void SetMonoBgmEffectParam(as_f32 rate, as_f32 lpf_max, as_f32 fade)");
static as::RegisterGlobalFunction s_GetFxSpeakerRMS("snd::effect", asFUNCTION(GetFxSpeakerRMS), "as_s32 GetFxSpeakerRMS(as_s32 band, as_s32 ch)");
