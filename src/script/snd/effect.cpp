// The script namespace `snd::effect`: the effect buses and the game's mono effect.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "snd/fx/fx_speaker.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"

static void SetReturnGain(f32 gain) {
    snd::effect::SetParam(0, snd::effect::PARAM_RETURN_GAIN, gain, 0.0f);
    as::Context::current()->done();
}

static void Change(const as::string& id) {
    snd::effect::Change(id.c_str(), 0);
    as::Context::current()->done();
}

static void ChangeFxEQ(const as::string& id) {
    snd::GogoS* gogo = snd::g_GogoS;
    gogo->ChangeFxEQ(id.c_str());
    as::Context::current()->done();
}

static void Setup(const as::string& id) {
    snd::GogoS* gogo = snd::g_GogoS;
    gogo->SetupEffect(id.c_str());
    as::Context::current()->done();
}

// The mono effect's back end parameters, or null when the handle names no mono effect.
static snd::fx::FxSample::Param* GetMonoParam(snd::Handle& handle) {
    snd::Handle copy = handle;
    snd::fx::FxSample* fx = copy.DynamicCast<snd::fx::FxSample>();
    return fx != nullptr ? fx->GetMonoTarget()->m_Param : nullptr;
}

// 0x71007e3f80
static void SetMonoEffectParam(f32 rate, f32 lpf_max) {
    snd::GogoS* gogo = snd::g_GogoS;
    gogo->m_Mono.m_Value = rate;
    gogo->m_Mono.m_Target = rate;
    gogo->m_Mono.m_Step = 0.0f;
    if (snd::fx::FxSample::Param* param = GetMonoParam(gogo->m_FxMono)) {
        param->m_Rate = rate;
        param->m_LpfMax = lpf_max;
    }
    as::Context::current()->done();
}

// 0x71007e40a0
static void SetMonoEffectParam(f32 rate, f32 lpf_max, f32 fade) {
    snd::GogoS* gogo = snd::g_GogoS;
    if (fade == 0.0f) {
        gogo->m_Mono.m_Value = rate;
        gogo->m_Mono.m_Target = rate;
        gogo->m_Mono.m_Step = 0.0f;
        if (snd::fx::FxSample::Param* param = GetMonoParam(gogo->m_FxMono)) {
            param->m_Rate = rate;
            param->m_LpfMax = lpf_max;
        }
    } else {
        // The rate moves there in GogoS::Update.
        gogo->m_Mono.m_Target = rate;
        gogo->m_Mono.m_Step = (rate - gogo->m_Mono.m_Value) / (fade / snd::GogoS::FRAME_MSEC);
        if (snd::fx::FxSample::Param* param = GetMonoParam(gogo->m_FxMono)) {
            param->m_LpfMax = lpf_max;
        }
    }
    as::Context::current()->done();
}

static void SetMonoBgmEffectParam(f32 rate, f32 lpf_max) {
    snd::g_GogoS->SetMonoBgmEffectParam(rate, lpf_max, 0.0f);
    as::Context::current()->done();
}

static void SetMonoBgmEffectParam(f32 rate, f32 lpf_max, f32 fade) {
    snd::g_GogoS->SetMonoBgmEffectParam(rate, lpf_max, fade);
    as::Context::current()->done();
}

// 0x71007e43a0
// The level of the speaker meter's filter `band` on channel `ch` in decibels, or -100 when the
// meter is missing.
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
