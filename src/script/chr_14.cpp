// The script namespace `chr`: a character's sound effects and footsteps.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "script/game.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "snd/voice.h"
#include "wld/base/model.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

#define HIDDEN __attribute__((visibility("hidden")))

using wld::base::Model;

static snd::VoiceHandle PlaySE(ChrHandle handle, as::string flagname, f32 vol) {
    as::Context::current()->done();
    Chr* chr = handle.get();
    return chr->playSE(flagname.c_str(), vol, 0.0f);
}

static snd::VoiceHandle PlaySE(ChrHandle handle, as::string name, as::string flagname, f32 vol) {
    as::Context::current()->done();
    Chr* chr = handle.get();
    return chr->playSE(name.c_str(), flagname.c_str(), vol, 0.0f);
}

static snd::VoiceHandle PlaySE(ChrHandle handle, as::string flagname, f32 vol, f32 fade) {
    as::Context::current()->done();
    Chr* chr = handle.get();
    return chr->playSE(flagname.c_str(), vol, fade);
}

static snd::VoiceHandle PlaySE(ChrHandle handle, as::string name, as::string flagname, f32 vol, f32 fade) {
    as::Context::current()->done();
    Chr* chr = handle.get();
    return chr->playSE(name.c_str(), flagname.c_str(), vol, fade);
}

static void StopSE(ChrHandle handle) {
    as::Context::current()->done();
    if (Chr* chr = handle.get()) {
        snd::VoiceHandle voice = snd::g_Manager->GetVoiceHandle(chr->m_Name, chr->m_SoundActor);
        if (voice.isValid()) {
            voice.Get<snd::Voice>()->Stop(snd::Fade(0.0f), false);
        }
    }
}

static void StopSE(ChrHandle handle, as::string name) {
    as::Context::current()->done();
    if (Chr* chr = handle.get()) {
        chr->stopSE(name.c_str());
    }
}

static void SetVolumeSE(ChrHandle handle, f32 vol, f32 fade) {
    as::Context::current()->done();
    if (Chr* chr = handle.get()) {
        if (snd::Actor* actor = chr->m_SoundActor.Get<snd::Actor>()) {
            actor->SetVolume(vol, snd::Fade(fade));
        }
    }
}

static void SetActorVolumeSE(ChrHandle handle, f32 vol, f32 fade) {
    as::Context::current()->done();
    if (Chr* chr = handle.get()) {
        snd::Handle actor = chr->m_SoundActor;
        actor.Get<snd::Actor>()->SetVolume(vol, snd::Fade(fade));
    }
}

// The model's sound signal, when it shows a render object and has one.
static void SetSignalAddName(Chr* chr, const char* name) {
    Model* model = chr->m_ModelLoads.m_Model.operator->();
    if (model->hasCurrentObj() && model->m_SoundSignal.isValid()) {
        snd::SoundSignal::SetAddName(model->m_SoundSignal.Get<snd::SoundSignal>(), name);
    }
}

static void SetSoundSignalAddName(ChrHandle handle, as::string name) {
    if (Chr* chr = handle.get()) {
        SetSignalAddName(chr, name.c_str());
    }
    as::Context::current()->done();
}

static void SetSignalCtrlNameNoPlay(Chr* chr, const char* name, bool on) {
    Model* model = chr->m_ModelLoads.m_Model.operator->();
    if (model->hasCurrentObj() && model->m_SoundSignal.isValid()) {
        snd::SoundSignal::SetCtrlNameNoPlay(model->m_SoundSignal.Get<snd::SoundSignal>(), name, on);
    }
}

static void SetSoundSignalCtrlNameNoPlay(ChrHandle handle, as::string name, bool v) {
    if (Chr* chr = handle.get()) {
        SetSignalCtrlNameNoPlay(chr, name.c_str(), v);
    }
    as::Context::current()->done();
}

// 0x71005d9890
static void StopSoundSignal(ChrHandle handle, f32 fade) {
    if (Chr* chr = handle.get()) {
        Model* model = chr->m_ModelLoads.m_Model.operator->();
        if (model->hasCurrentObj()) {
            snd::Handle signal = model->m_SoundSignal;
            snd::SoundSignal::Stop(signal.Get<snd::SoundSignal>(), fade);
        }
    }
    as::Context::current()->done();
}

static void EnableSoundSignal(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->m_ModelLoads.m_Model->enableSoundSignal(true, true);
    }
    as::Context::current()->done();
}

static void DisableSoundSignal(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->m_ModelLoads.m_Model->disableSoundSignal(true, true);
    }
    as::Context::current()->done();
}

static void PlayJump(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->updateHitShape();
    }
    as::Context::current()->done();
}

static void PlayLanding(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->updateDispModel(true);
    }
    as::Context::current()->done();
}

static void PlayLandingSE(ChrHandle handle) {
    if (Chr* chr = handle.get()) {
        chr->setHitActive(true);
    }
    as::Context::current()->done();
}

static void EnableHidingSE(ChrHandle handle) {
    as::Context::current()->done();
    if (Chr* chr = handle.get()) {
        chr->m_HidingSE = true;
        Model* model = chr->m_ModelLoads.m_Model.operator->();
        if (model->hasCurrentObj()) {
            model->m_SoundSignalTarget->m_IsActive = true;
        }
    }
}

static void DisableHidingSE(ChrHandle handle) {
    as::Context::current()->done();
    if (Chr* chr = handle.get()) {
        chr->m_HidingSE = false;
        Model* model = chr->m_ModelLoads.m_Model.operator->();
        if (model->hasCurrentObj()) {
            model->m_SoundSignalTarget->m_IsActive = false;
        }
    }
}

static void StopAllSE(ChrHandle handle, f32 fade) {
    as::Context::current()->done();
    if (handle.get() != nullptr) {
        snd::g_Manager->StopAllSE(snd::Fade(fade), handle->m_SoundActor);
    }
}

static void SoundTriggerSetString(ChrHandle handle, as::string str) {
    Chr* chr = handle.get();
    const char* s = str.c_str();
    snd::Handle* trigger = &chr->m_SoundTrigger;
    if (trigger->isValid()) {
        snd::SoundTriggerSetString(*trigger, s);
    }
    as::Context::current()->done();
}

static bool IsFootstepsTiming(ChrHandle handle) {
    as::Context::current()->done();
    return handle->isFootstepsTiming();
}

static as::RegisterGlobalFunction s_PlaySE("chr", asFUNCTIONPR(PlaySE, (ChrHandle, as::string, f32), snd::VoiceHandle), "snd::VoiceHandle PlaySE(Handle handle, ::string flagname, f32 vol=1.0f)");
static as::RegisterGlobalFunction s_PlaySE2("chr", asFUNCTIONPR(PlaySE, (ChrHandle, as::string, as::string, f32), snd::VoiceHandle), "snd::VoiceHandle PlaySE(Handle handle, ::string name, ::string flagname, f32 vol=1.0f)");
static as::RegisterGlobalFunction s_PlaySE3("chr", asFUNCTIONPR(PlaySE, (ChrHandle, as::string, f32, f32), snd::VoiceHandle), "snd::VoiceHandle PlaySE(Handle handle, ::string flagname, f32 vol, f32 fade)");
static as::RegisterGlobalFunction s_PlaySE4("chr", asFUNCTIONPR(PlaySE, (ChrHandle, as::string, as::string, f32, f32), snd::VoiceHandle), "snd::VoiceHandle PlaySE(Handle handle, ::string name, ::string flagname, f32 vol, f32 fade)");
static as::RegisterGlobalFunction s_StopSE("chr", asFUNCTIONPR(StopSE, (ChrHandle), void), "void StopSE(Handle handle)");
static as::RegisterGlobalFunction s_StopSE2("chr", asFUNCTIONPR(StopSE, (ChrHandle, as::string), void), "void StopSE(Handle handle, ::string name)");
static as::RegisterGlobalFunction s_SetVolumeSE("chr", asFUNCTION(SetVolumeSE), "void SetVolumeSE(Handle handle, float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetActorVolumeSE("chr", asFUNCTION(SetActorVolumeSE), "void SetActorVolumeSE(Handle handle, float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetSoundSignalAddName("chr", asFUNCTION(SetSoundSignalAddName), "void SetSoundSignalAddName(Handle handle, ::string name)");
static as::RegisterGlobalFunction s_SetSoundSignalCtrlNameNoPlay("chr", asFUNCTION(SetSoundSignalCtrlNameNoPlay), "void SetSoundSignalCtrlNameNoPlay(Handle handle, ::string name, bool v)");
static as::RegisterGlobalFunction s_StopSoundSignal("chr", asFUNCTION(StopSoundSignal), "void StopSoundSignal(Handle handle, float fade)");
static as::RegisterGlobalFunction s_EnableSoundSignal("chr", asFUNCTION(EnableSoundSignal), "void EnableSoundSignal(Handle handle)");
static as::RegisterGlobalFunction s_DisableSoundSignal("chr", asFUNCTION(DisableSoundSignal), "void DisableSoundSignal(Handle handle)");
static as::RegisterGlobalFunction s_PlayJump("chr", asFUNCTION(PlayJump), "void PlayJump(Handle handle)");
static as::RegisterGlobalFunction s_PlayLanding("chr", asFUNCTION(PlayLanding), "void PlayLanding(Handle handle)");
static as::RegisterGlobalFunction s_PlayLandingSE("chr", asFUNCTION(PlayLandingSE), "void PlayLandingSE(Handle handle)");
static as::RegisterGlobalFunction s_EnableHidingSE("chr", asFUNCTION(EnableHidingSE), "void EnableHidingSE(Handle handle)");
static as::RegisterGlobalFunction s_DisableHidingSE("chr", asFUNCTION(DisableHidingSE), "void DisableHidingSE(Handle handle)");
static as::RegisterGlobalFunction s_StopAllSE("chr", asFUNCTION(StopAllSE), "void StopAllSE(Handle handle, float fade)");
static as::RegisterGlobalFunction s_SoundTriggerSetString("chr", asFUNCTION(SoundTriggerSetString), "void SoundTriggerSetString(Handle handle, ::string str)");
static as::RegisterGlobalFunction s_IsFootstepsTiming("chr", asFUNCTION(IsFootstepsTiming), "bool IsFootstepsTiming(Handle handle)");
