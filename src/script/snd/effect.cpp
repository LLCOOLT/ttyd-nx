// The script namespace `snd::effect`: the effect buses and the game's mono effect.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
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

// FAKE: the SetMonoEffectParam natives and GetFxSpeakerRMS reach effect objects that are not
// declared yet. They are declared hidden, and data/lto_symbols.txt gives them stand-ins, so that
// the registration below takes their addresses with adrp/add as it does the file-local natives.
// Make them `static` and drop the lto_symbols lines once they are written.
__attribute__((visibility("hidden"))) void SetMonoEffectParam(f32 rate, f32 lpf_max);
__attribute__((visibility("hidden"))) void SetMonoEffectParam(f32 rate, f32 lpf_max, f32 fade);

static void SetMonoBgmEffectParam(f32 rate, f32 lpf_max) {
    snd::g_GogoS->SetMonoBgmEffectParam(rate, lpf_max, 0.0f);
    as::Context::current()->done();
}

static void SetMonoBgmEffectParam(f32 rate, f32 lpf_max, f32 fade) {
    snd::g_GogoS->SetMonoBgmEffectParam(rate, lpf_max, fade);
    as::Context::current()->done();
}

__attribute__((visibility("hidden"))) s32 GetFxSpeakerRMS(s32 band, s32 ch);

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
