// The script namespace `snd`: the handle types (VoiceHandle, SlotHandle, ActorHandle,
// EventHandle), the sound data cache, the volume controls of the game's sound manager
// (snd::GogoS) and the fade constants.

#include <new>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "snd/data/data.h"
#include "snd/fnd/vec3.h"
#include "snd/gogo_s.h"
#include "snd/handle_ptr.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "util/handle.h"

// The script behaviours of the handle types.
template <class T>
static void Construct(T* self) {
    new (self) T;
}

template <class T>
static void ConstructCopy(const T& other, T* self) {
    new (self) T;
    *self = other;
}

template <class T>
static void Destruct(T* self) {
    self->~T();
}

// FAKE: the original returns after the call (a normal call, not a tail call); no source form found
// that blocks the tail call, so the attribute does.
__attribute__((disable_tail_calls)) static void ConstructVoiceHandle(const as::string& name, snd::VoiceHandle* self) {
    new (self) snd::VoiceHandle(snd::GetVoiceHandle(name.c_str()));
}

// 0x71004f0c00
// FAKE: disable_tail_calls: the original returns after the call, as ConstructVoiceHandle.
__attribute__((disable_tail_calls)) static void ConstructSlotHandle(const as::string& name, snd::SlotHandle* self) {
    new (self) snd::SlotHandle(snd::GetSlotHandle(name.c_str()));
}

// The script opEquals of the handle types: whether both name the same object. The code reads
// each handle as a util::HandleBase (serial at 0x8, index at 0x10, table at 0x14), the same body as
// the field handles' opEquals.
// FAKE: snd::Handle is laid out differently in include/snd/handle_ptr.h; the casts keep the
// original's loads until the script handle types are mapped.
namespace {
inline bool SameObject(const void* a, const void* b) {
    return static_cast<const util::HandleBase*>(a)->get() ==
           static_cast<const util::HandleBase*>(b)->get();
}
}  // namespace

// 0x71004f0b08
bool snd::VoiceHandle::operator==(const VoiceHandle& handle) const {
    return SameObject(this, &handle);
}

// 0x71004f0c48
bool snd::SlotHandle::operator==(const SlotHandle& handle) const {
    return SameObject(this, &handle);
}

// 0x71004f0d28
bool snd::ActorHandle::operator==(const ActorHandle& handle) const {
    return SameObject(this, &handle);
}

// 0x71004f0e08
bool snd::EventHandle::operator==(const EventHandle& handle) const {
    return SameObject(this, &handle);
}

static bool IsExistLabel(const as::string& label) {
    return snd::IsExistLabel(label.c_str());
}

static snd::VoiceHandle GetVoiceHandle(const as::string& name) {
    as::Context::current()->done();
    return snd::GetVoiceHandle(name.c_str());
}

static snd::SlotHandle GetSlotHandle(const as::string& name) {
    as::Context::current()->done();
    return snd::GetSlotHandle(name.c_str());
}

static void ExitField(f32 fade) {
    f32 seFade = fade;
    if (fade == 0.0f) {
        const snd::data::DefineData* data = snd::data::GetDefineData("SND_FADE_CHANGEMAP");
        fade = data != nullptr ? data->value.f : 500.0f;
        data = snd::data::GetDefineData("SND_FADE_CHANGEMAP_SE");
        seFade = data != nullptr ? data->value.f : 500.0f;
    }
    snd::ExitFieldSE(seFade);
    snd::ExitField(fade);
    as::Context::current()->done();
}

static void DisableCheckStopBGM() {
    snd::DisableCheckStopBGM();
    as::Context::current()->done();
}

static void EnableCheckStopBGM() {
    snd::EnableCheckStopBGM();
    as::Context::current()->done();
}

static void DisableMapChangeFadeSameCourceMode() {
    snd::g_GogoS->m_MapChangeFadeSameCourceMode = false;
    as::Context::current()->done();
}

static void EnableMapChangeFadeSameCourceMode() {
    snd::g_GogoS->m_MapChangeFadeSameCourceMode = true;
    as::Context::current()->done();
}

static void GetListenerPos(snd::VoiceHandle& handle, math::Vec3& pos) {
    snd::fnd::Vec3 v = snd::GetListenerPos(handle);
    pos = math::Vec3(v.x, v.y, v.z);
    as::Context::current()->done();
}

static void CacheLoadCommon(const as::string& label) {
    snd::CacheLoadCommon(label.c_str());
    as::Context::current()->done();
}

static void CacheUnloadCommonFull() {
    snd::CacheUnloadCommonFull();
    as::Context::current()->done();
}

static void CacheLoadField(const as::string& label) {
    snd::CacheLoadField(label.c_str());
    as::Context::current()->done();
}

static void CacheUnloadFieldFull() {
    snd::CacheUnloadFieldFull();
    as::Context::current()->done();
}

static void CacheLoadBattle(const as::string& label) {
    snd::CacheLoadBattle(label.c_str());
    as::Context::current()->done();
}

static void CacheUnloadBattleFull() {
    snd::CacheUnloadBattleFull();
    as::Context::current()->done();
}

static bool IsReadyCache() {
    as::Context::current()->done();
    return snd::IsReadyCache();
}

// The volumes the talking, cinema and house silencing lower the music, ambience and sound
// effects to.
static f32 GetDefineVolume(const char* name) {
    return snd::data::GetDefineData(name)->value.f;
}

static void SilentTalkInField(f32 fade) {
    snd::GogoS::Silent& silent = snd::g_GogoS->m_SilentTalkField;
    silent.m_BGM.m_Target = GetDefineVolume("SND_VOLUME_TALKING_BGM");
    silent.m_Amb.m_Target = GetDefineVolume("SND_VOLUME_TALKING_AMB");
    silent.m_SE.m_Target = GetDefineVolume("SND_VOLUME_TALKING_SE");
    silent.Start(fade);
    as::Context::current()->done();
}

static void SilentTalkOutField(f32 fade) {
    snd::GogoS::Silent& silent = snd::g_GogoS->m_SilentTalkField;
    silent.SetTargets(1.0f);
    silent.Start(fade);
    as::Context::current()->done();
}

static void SilentTalkEnableBGM() {
    snd::g_GogoS->m_SilentTalkDisableBGM = false;
    as::Context::current()->done();
}

static void SilentTalkDisableBGM() {
    snd::g_GogoS->m_SilentTalkDisableBGM = true;
    as::Context::current()->done();
}

static void SilentTalkInBattle(f32 fade) {
    snd::GogoS::Silent& silent = snd::g_GogoS->m_SilentTalkBattle;
    silent.m_BGM.m_Target = GetDefineVolume("SND_VOLUME_TALKING_BGM");
    silent.m_Amb.m_Target = GetDefineVolume("SND_VOLUME_TALKING_AMB");
    silent.m_SE.m_Target = GetDefineVolume("SND_VOLUME_TALKING_SE");
    silent.Start(fade);
    as::Context::current()->done();
}

static void SilentTalkOutBattle(f32 fade) {
    snd::GogoS::Silent& silent = snd::g_GogoS->m_SilentTalkBattle;
    silent.SetTargets(1.0f);
    silent.Start(fade);
    as::Context::current()->done();
}

static void SilentCinemaIn(f32 fade) {
    snd::SilentCinemaIn(fade);
    as::Context::current()->done();
}

static void SilentCinemaOut(f32 fade) {
    snd::GogoS* gogo = snd::g_GogoS;
    if (!gogo->m_DisableSilentCinemaOut) {
        snd::GogoS::Silent& silent = gogo->m_SilentCinema;
        silent.SetTargets(1.0f);
        silent.Start(fade);
    }
    as::Context::current()->done();
}

static void SetDisableSilentCinemaOut(bool disable) {
    snd::g_GogoS->m_DisableSilentCinemaOut = disable;
    as::Context::current()->done();
}

static void SilentHouseIn(f32 fade) {
    snd::GogoS::Silent& silent = snd::g_GogoS->m_SilentHouse;
    silent.m_BGM.m_Target = GetDefineVolume("SND_VOLUME_HOUSE_BGM");
    silent.m_Amb.m_Target = GetDefineVolume("SND_VOLUME_HOUSE_AMB");
    silent.m_SE.m_Target = GetDefineVolume("SND_VOLUME_HOUSE_SE");
    silent.Start(fade);
    as::Context::current()->done();
}

static void SilentHouseOut(f32 fade) {
    snd::GogoS::Silent& silent = snd::g_GogoS->m_SilentHouse;
    silent.SetTargets(1.0f);
    silent.Start(fade);
    as::Context::current()->done();
}

static void LoadData(const as::string& name) {
    snd::LoadData(name.c_str());
    as::Context::current()->done();
}

static void EnableCutSceneChangeVolCtrl() {
    snd::EnableCutSceneChangeVolCtrl();
    as::Context::current()->done();
}

static void DisableCutSceneChangeVolCtrl() {
    snd::DisableCutSceneChangeVolCtrl();
    as::Context::current()->done();
}

static void EnablePitchCtrlBGM() {
    snd::EnablePitchCtrlBGM();
    as::Context::current()->done();
}

static void DisablePitchCtrlBGM() {
    snd::DisablePitchCtrlBGM();
    as::Context::current()->done();
}

static void EnablePitchCtrlSE() {
    snd::EnablePitchCtrlSE();
    as::Context::current()->done();
}

static void DisablePitchCtrlSE() {
    snd::DisablePitchCtrlSE();
    as::Context::current()->done();
}

static void EnablePitchCtrlFF() {
    snd::EnablePitchCtrlFF();
    as::Context::current()->done();
}

static void DisablePitchCtrlFF() {
    snd::DisablePitchCtrlFF();
    as::Context::current()->done();
}

static void StartSkipPoint() {
    snd::StartSkipPoint();
    as::Context::current()->done();
}

static void PauseSkipPoint() {
    snd::PauseSkipPoint();
    as::Context::current()->done();
}

static void ResumeSkipPoint() {
    snd::ResumeSkipPoint();
    as::Context::current()->done();
}

static void DoneSkip() {
    snd::DoneSkip(2000.0f);
    as::Context::current()->done();
}

static void DoneSkip(f32 fade) {
    snd::DoneSkip(fade);
    as::Context::current()->done();
}

static void StopAfterSkip(f32 fade) {
    snd::g_GogoS->StopAfterSkip(fade);
    as::Context::current()->done();
}

static void PauseMenuIn(f32 fade, f32 bgm_vol) {
    snd::g_GogoS->PauseMenuIn(fade, bgm_vol);
    as::Context::current()->done();
}

static void ResumeMenuOut(f32 fade) {
    snd::g_GogoS->ResumeMenuOut(fade);
    as::Context::current()->done();
}

static void PauseWorldIn(f32 fade, f32 bgm_vol, f32 bgm_fade) {
    snd::g_GogoS->PauseWorldIn(fade, bgm_vol, bgm_fade);
    as::Context::current()->done();
}

static void ResumeWorldOut(f32 fade) {
    snd::g_GogoS->ResumeWorldOut(fade);
    as::Context::current()->done();
}

static f32 GetDefineFloat(const as::string& name) {
    f32 result = snd::GetDefineFloat(name.c_str());
    as::Context::current()->done();
    return result;
}

static s32 GetDefineInt(const as::string& name) {
    s32 result = snd::GetDefineInt(name.c_str());
    as::Context::current()->done();
    return result;
}

static void ResetSeqVoice(const as::string& label) {
    snd::ResetSeqVoice(label.c_str());
    as::Context::current()->done();
}

static void ChangeMoonToNormal() {
    snd::g_Manager->m_MoonMode = 0;
    as::Context::current()->done();
}

static void ChangeNormalToMoon() {
    snd::g_Manager->m_MoonMode = 1;
    as::Context::current()->done();
}

static void GroupCtrlPush(const as::string& ctrl_name, const as::string& group_name) {
    snd::GroupCtrlPush(ctrl_name.c_str(), group_name.c_str());
    as::Context::current()->done();
}

static void GroupCtrlPushCurrent(const as::string& group_name) {
    snd::GroupCtrlPushCurrent(group_name.c_str());
    as::Context::current()->done();
}

static void GroupCtrlPop(const as::string& ctrl_name) {
    snd::GroupCtrlPop(ctrl_name.c_str());
    as::Context::current()->done();
}

static void ChangeBadgeBGMtoPM2() {
    if (!snd::g_GogoS->m_BadgeBGMPM2) {
        snd::g_GogoS->RefreshBGMChannels();
        snd::GogoS* gogo = snd::g_GogoS;
        if (!gogo->m_BadgeBGMPM2) {
            snd::g_Manager->m_BadgeBGMMode = 1;
            gogo->ChangeBadgeBGM();
            if (snd::fx::FxMSEQ* fx = snd::GogoS::GetFxMSEQ(gogo->m_FxMSEQ)) {
                fx->SetData("FXMSEQ_PM2");
            }
            gogo->m_BadgeBGMPM2 = true;
        }
    }
    as::Context::current()->done();
}

static void ChangeBadgeBGMtoGogoS() {
    if (snd::g_GogoS->m_BadgeBGMPM2) {
        snd::g_GogoS->RefreshBGMChannels();
        snd::GogoS* gogo = snd::g_GogoS;
        if (gogo->m_BadgeBGMPM2) {
            snd::g_Manager->m_BadgeBGMMode = 0;
            gogo->ChangeBadgeBGM();
            if (snd::fx::FxMSEQ* fx = snd::GogoS::GetFxMSEQ(gogo->m_FxMSEQ)) {
                fx->SetData("FXMSEQ");
            }
            gogo->m_BadgeBGMPM2 = false;
        }
    }
    as::Context::current()->done();
}

static void SetMasterVolume(f32 vol) {
    snd::g_GogoS->m_MasterVolume = vol;
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("snd");
static as::RegisterObjectType s_VoiceHandle("snd", "VoiceHandle", 0x10, 0x1f02);
static as::RegisterObjectBehaviour s_VoiceHandle_construct("snd", "VoiceHandle", asFUNCTION(Construct<snd::VoiceHandle>), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_VoiceHandle_construct2("snd", "VoiceHandle", asFUNCTION(ConstructCopy<snd::VoiceHandle>), "void f(const VoiceHandle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_VoiceHandle_construct3("snd", "VoiceHandle", asFUNCTION(ConstructVoiceHandle), "void f(const string& name)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_VoiceHandle_destruct("snd", "VoiceHandle", asFUNCTION(Destruct<snd::VoiceHandle>), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_VoiceHandle_opAssign("snd", "VoiceHandle", asMETHODPR(snd::VoiceHandle, operator=, (const snd::VoiceHandle&), snd::VoiceHandle&), "VoiceHandle &opAssign(const VoiceHandle&)", asCALL_THISCALL);
static as::RegisterObjectMethod s_VoiceHandle_opEquals("snd", "VoiceHandle", asMETHODPR(snd::VoiceHandle, operator==, (const snd::VoiceHandle&) const, bool), "bool opEquals(const VoiceHandle&)", asCALL_THISCALL);
static as::RegisterObjectMethod s_VoiceHandle_clear("snd", "VoiceHandle", asMETHOD(snd::VoiceHandle, clear), "void clear()", asCALL_THISCALL);
static as::RegisterObjectMethod s_VoiceHandle_isValid("snd", "VoiceHandle", asMETHOD(snd::VoiceHandle, isValid), "bool isValid() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_VoiceHandle_isInvalid("snd", "VoiceHandle", asMETHOD(snd::VoiceHandle, isInvalid), "bool isInvalid() const", asCALL_THISCALL);
static as::RegisterObjectType s_SlotHandle("snd", "SlotHandle", 0x10, 0x1f02);
static as::RegisterObjectBehaviour s_SlotHandle_construct("snd", "SlotHandle", asFUNCTION(Construct<snd::SlotHandle>), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_SlotHandle_construct2("snd", "SlotHandle", asFUNCTION(ConstructCopy<snd::SlotHandle>), "void f(const SlotHandle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_SlotHandle_construct3("snd", "SlotHandle", asFUNCTION(ConstructSlotHandle), "void f(const string& name)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_SlotHandle_destruct("snd", "SlotHandle", asFUNCTION(Destruct<snd::SlotHandle>), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_SlotHandle_opAssign("snd", "SlotHandle", asMETHODPR(snd::SlotHandle, operator=, (const snd::SlotHandle&), snd::SlotHandle&), "SlotHandle &opAssign(const SlotHandle&)", asCALL_THISCALL);
static as::RegisterObjectMethod s_SlotHandle_opEquals("snd", "SlotHandle", asMETHODPR(snd::SlotHandle, operator==, (const snd::SlotHandle&) const, bool), "bool opEquals(const SlotHandle&)", asCALL_THISCALL);
static as::RegisterObjectMethod s_SlotHandle_clear("snd", "SlotHandle", asMETHOD(snd::SlotHandle, clear), "void clear()", asCALL_THISCALL);
static as::RegisterObjectMethod s_SlotHandle_isValid("snd", "SlotHandle", asMETHOD(snd::SlotHandle, isValid), "bool isValid() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_SlotHandle_isInvalid("snd", "SlotHandle", asMETHOD(snd::SlotHandle, isInvalid), "bool isInvalid() const", asCALL_THISCALL);
static as::RegisterObjectType s_ActorHandle("snd", "ActorHandle", 0x10, 0x1f02);
static as::RegisterObjectBehaviour s_ActorHandle_construct("snd", "ActorHandle", asFUNCTION(Construct<snd::ActorHandle>), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_ActorHandle_construct2("snd", "ActorHandle", asFUNCTION(ConstructCopy<snd::ActorHandle>), "void f(const ActorHandle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_ActorHandle_destruct("snd", "ActorHandle", asFUNCTION(Destruct<snd::ActorHandle>), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_ActorHandle_opAssign("snd", "ActorHandle", asMETHODPR(snd::ActorHandle, operator=, (const snd::ActorHandle&), snd::ActorHandle&), "ActorHandle &opAssign(const ActorHandle&)", asCALL_THISCALL);
static as::RegisterObjectMethod s_ActorHandle_opEquals("snd", "ActorHandle", asMETHODPR(snd::ActorHandle, operator==, (const snd::ActorHandle&) const, bool), "bool opEquals(const ActorHandle&)", asCALL_THISCALL);
static as::RegisterObjectMethod s_ActorHandle_clear("snd", "ActorHandle", asMETHOD(snd::ActorHandle, clear), "void clear()", asCALL_THISCALL);
static as::RegisterObjectMethod s_ActorHandle_isValid("snd", "ActorHandle", asMETHOD(snd::ActorHandle, isValid), "bool isValid() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_ActorHandle_isInvalid("snd", "ActorHandle", asMETHOD(snd::ActorHandle, isInvalid), "bool isInvalid() const", asCALL_THISCALL);
static as::RegisterObjectType s_EventHandle("snd", "EventHandle", 0x10, 0x1f02);
static as::RegisterObjectBehaviour s_EventHandle_construct("snd", "EventHandle", asFUNCTION(Construct<snd::EventHandle>), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_EventHandle_construct2("snd", "EventHandle", asFUNCTION(ConstructCopy<snd::EventHandle>), "void f(const EventHandle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_EventHandle_destruct("snd", "EventHandle", asFUNCTION(Destruct<snd::EventHandle>), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_EventHandle_opAssign("snd", "EventHandle", asMETHODPR(snd::EventHandle, operator=, (const snd::EventHandle&), snd::EventHandle&), "EventHandle &opAssign(const EventHandle&)", asCALL_THISCALL);
static as::RegisterObjectMethod s_EventHandle_opEquals("snd", "EventHandle", asMETHODPR(snd::EventHandle, operator==, (const snd::EventHandle&) const, bool), "bool opEquals(const EventHandle&)", asCALL_THISCALL);
static as::RegisterObjectMethod s_EventHandle_clear("snd", "EventHandle", asMETHOD(snd::EventHandle, clear), "void clear()", asCALL_THISCALL);
static as::RegisterObjectMethod s_EventHandle_isValid("snd", "EventHandle", asMETHOD(snd::EventHandle, isValid), "bool isValid() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_EventHandle_isInvalid("snd", "EventHandle", asMETHOD(snd::EventHandle, isInvalid), "bool isInvalid() const", asCALL_THISCALL);
static as::RegisterGlobalFunction s_IsExistLabel("snd", asFUNCTION(IsExistLabel), "bool IsExistLabel(const string& label)");
static as::RegisterGlobalFunction s_GetVoiceHandle("snd", asFUNCTION(GetVoiceHandle), "VoiceHandle GetVoiceHandle(const string& name)");
static as::RegisterGlobalFunction s_GetSlotHandle("snd", asFUNCTION(GetSlotHandle), "SlotHandle GetSlotHandle(const string& name)");
static as::RegisterGlobalFunction s_ExitField("snd", asFUNCTION(ExitField), "void ExitField(float fade=0.0f)");
static as::RegisterGlobalFunction s_DisableCheckStopBGM("snd", asFUNCTION(DisableCheckStopBGM), "void DisableCheckStopBGM()");
static as::RegisterGlobalFunction s_EnableCheckStopBGM("snd", asFUNCTION(EnableCheckStopBGM), "void EnableCheckStopBGM()");
static as::RegisterGlobalFunction s_DisableMapChangeFadeSameCourceMode("snd", asFUNCTION(DisableMapChangeFadeSameCourceMode), "void DisableMapChangeFadeSameCourceMode()");
static as::RegisterGlobalFunction s_EnableMapChangeFadeSameCourceMode("snd", asFUNCTION(EnableMapChangeFadeSameCourceMode), "void EnableMapChangeFadeSameCourceMode()");
static as::RegisterGlobalFunction s_GetListenerPos("snd", asFUNCTION(GetListenerPos), "void GetListenerPos(VoiceHandle& handle, math::Vec3& pos)");
static as::RegisterGlobalFunction s_CacheLoadCommon("snd", asFUNCTION(CacheLoadCommon), "void CacheLoadCommon(const string& label)");
static as::RegisterGlobalFunction s_CacheUnloadCommonFull("snd", asFUNCTION(CacheUnloadCommonFull), "void CacheUnloadCommonFull()");
static as::RegisterGlobalFunction s_CacheLoadField("snd", asFUNCTION(CacheLoadField), "void CacheLoadField(const string& label)");
static as::RegisterGlobalFunction s_CacheUnloadFieldFull("snd", asFUNCTION(CacheUnloadFieldFull), "void CacheUnloadFieldFull()");
static as::RegisterGlobalFunction s_CacheLoadBattle("snd", asFUNCTION(CacheLoadBattle), "void CacheLoadBattle(const string& label)");
static as::RegisterGlobalFunction s_CacheUnloadBattleFull("snd", asFUNCTION(CacheUnloadBattleFull), "void CacheUnloadBattleFull()");
static as::RegisterGlobalFunction s_IsReadyCache("snd", asFUNCTION(IsReadyCache), "bool IsReadyCache()");
static as::RegisterGlobalFunction s_SilentTalkInField("snd", asFUNCTION(SilentTalkInField), "void SilentTalkInField(float fade=0.0f)");
static as::RegisterGlobalFunction s_SilentTalkOutField("snd", asFUNCTION(SilentTalkOutField), "void SilentTalkOutField(float fade=0.0f)");
static as::RegisterGlobalFunction s_SilentTalkEnableBGM("snd", asFUNCTION(SilentTalkEnableBGM), "void SilentTalkEnableBGM()");
static as::RegisterGlobalFunction s_SilentTalkDisableBGM("snd", asFUNCTION(SilentTalkDisableBGM), "void SilentTalkDisableBGM()");
static as::RegisterGlobalFunction s_SilentTalkInBattle("snd", asFUNCTION(SilentTalkInBattle), "void SilentTalkInBattle(float fade=0.0f)");
static as::RegisterGlobalFunction s_SilentTalkOutBattle("snd", asFUNCTION(SilentTalkOutBattle), "void SilentTalkOutBattle(float fade=0.0f)");
static as::RegisterGlobalFunction s_SilentCinemaIn("snd", asFUNCTION(SilentCinemaIn), "void SilentCinemaIn(float fade=0.0f)");
static as::RegisterGlobalFunction s_SilentCinemaOut("snd", asFUNCTION(SilentCinemaOut), "void SilentCinemaOut(float fade=0.0f)");
static as::RegisterGlobalFunction s_SetDisableSilentCinemaOut("snd", asFUNCTION(SetDisableSilentCinemaOut), "void SetDisableSilentCinemaOut(bool disable)");
static as::RegisterGlobalFunction s_SilentHouseIn("snd", asFUNCTION(SilentHouseIn), "void SilentHouseIn(float fade=0.0f)");
static as::RegisterGlobalFunction s_SilentHouseOut("snd", asFUNCTION(SilentHouseOut), "void SilentHouseOut(float fade=0.0f)");
static as::RegisterGlobalFunction s_LoadData("snd", asFUNCTION(LoadData), "void LoadData(const string& name)");
static as::RegisterGlobalFunction s_EnableCutSceneChangeVolCtrl("snd", asFUNCTION(EnableCutSceneChangeVolCtrl), "void EnableCutSceneChangeVolCtrl()");
static as::RegisterGlobalFunction s_DisableCutSceneChangeVolCtrl("snd", asFUNCTION(DisableCutSceneChangeVolCtrl), "void DisableCutSceneChangeVolCtrl()");
static as::RegisterGlobalFunction s_EnablePitchCtrlBGM("snd", asFUNCTION(EnablePitchCtrlBGM), "void EnablePitchCtrlBGM()");
static as::RegisterGlobalFunction s_DisablePitchCtrlBGM("snd", asFUNCTION(DisablePitchCtrlBGM), "void DisablePitchCtrlBGM()");
static as::RegisterGlobalFunction s_EnablePitchCtrlSE("snd", asFUNCTION(EnablePitchCtrlSE), "void EnablePitchCtrlSE()");
static as::RegisterGlobalFunction s_DisablePitchCtrlSE("snd", asFUNCTION(DisablePitchCtrlSE), "void DisablePitchCtrlSE()");
static as::RegisterGlobalFunction s_EnablePitchCtrlFF("snd", asFUNCTION(EnablePitchCtrlFF), "void EnablePitchCtrlFF()");
static as::RegisterGlobalFunction s_DisablePitchCtrlFF("snd", asFUNCTION(DisablePitchCtrlFF), "void DisablePitchCtrlFF()");
static as::RegisterGlobalFunction s_StartSkipPoint("snd", asFUNCTION(StartSkipPoint), "void StartSkipPoint()");
static as::RegisterGlobalFunction s_PauseSkipPoint("snd", asFUNCTION(PauseSkipPoint), "void PauseSkipPoint()");
static as::RegisterGlobalFunction s_ResumeSkipPoint("snd", asFUNCTION(ResumeSkipPoint), "void ResumeSkipPoint()");
static as::RegisterGlobalFunction s_DoneSkip("snd", asFUNCTIONPR(DoneSkip, (), void), "void DoneSkip()");
static as::RegisterGlobalFunction s_DoneSkip2("snd", asFUNCTIONPR(DoneSkip, (f32), void), "void DoneSkip(as_f32 fade)");
static as::RegisterGlobalFunction s_StopAfterSkip("snd", asFUNCTION(StopAfterSkip), "void StopAfterSkip(as_f32 fade)");
static as::RegisterGlobalFunction s_PauseMenuIn("snd", asFUNCTION(PauseMenuIn), "void PauseMenuIn(float fade, float bgm_vol)");
static as::RegisterGlobalFunction s_ResumeMenuOut("snd", asFUNCTION(ResumeMenuOut), "void ResumeMenuOut(float fade)");
static as::RegisterGlobalFunction s_PauseWorldIn("snd", asFUNCTION(PauseWorldIn), "void PauseWorldIn(float fade, float bgm_vol, float bgm_fade)");
static as::RegisterGlobalFunction s_ResumeWorldOut("snd", asFUNCTION(ResumeWorldOut), "void ResumeWorldOut(float fade)");
static as::RegisterGlobalFunction s_GetDefineFloat("snd", asFUNCTION(GetDefineFloat), "as_f32 GetDefineFloat(const string& name)");
static as::RegisterGlobalFunction s_GetDefineInt("snd", asFUNCTION(GetDefineInt), "as_s32 GetDefineInt(const string& name)");
static as::RegisterGlobalFunction s_ResetSeqVoice("snd", asFUNCTION(ResetSeqVoice), "void ResetSeqVoice(const string& label)");
static as::RegisterGlobalFunction s_ChangeMoonToNormal("snd", asFUNCTION(ChangeMoonToNormal), "void ChangeMoonToNormal()");
static as::RegisterGlobalFunction s_ChangeNormalToMoon("snd", asFUNCTION(ChangeNormalToMoon), "void ChangeNormalToMoon()");
static as::RegisterGlobalFunction s_GroupCtrlPush("snd", asFUNCTION(GroupCtrlPush), "void GroupCtrlPush(const string& ctrl_name, const string& group_name)");
static as::RegisterGlobalFunction s_GroupCtrlPushCurrent("snd", asFUNCTION(GroupCtrlPushCurrent), "void GroupCtrlPushCurrent(const string& group_name)");
static as::RegisterGlobalFunction s_GroupCtrlPop("snd", asFUNCTION(GroupCtrlPop), "void GroupCtrlPop(const string& ctrl_name)");
static as::RegisterGlobalFunction s_ChangeBadgeBGMtoPM2("snd", asFUNCTION(ChangeBadgeBGMtoPM2), "void ChangeBadgeBGMtoPM2()");
static as::RegisterGlobalFunction s_ChangeBadgeBGMtoGogoS("snd", asFUNCTION(ChangeBadgeBGMtoGogoS), "void ChangeBadgeBGMtoGogoS()");
static as::RegisterGlobalFunction s_SetMasterVolume("snd", asFUNCTION(SetMasterVolume), "void SetMasterVolume(as_f32 vol)");
static as::RegisterGlobalProperty s_EVT_SND_FADE_ULTRA_SLOW("snd", "int EVT_SND_FADE_ULTRA_SLOW", &snd::SND_FADE_ULTRA_SLOW);
static as::RegisterGlobalProperty s_EVT_SND_FADE_SUPER_SLOW("snd", "int EVT_SND_FADE_SUPER_SLOW", &snd::SND_FADE_SUPER_SLOW);
static as::RegisterGlobalProperty s_EVT_SND_FADE_VERY_SLOW("snd", "int EVT_SND_FADE_VERY_SLOW", &snd::SND_FADE_VERY_SLOW);
static as::RegisterGlobalProperty s_EVT_SND_FADE_SLOW("snd", "int EVT_SND_FADE_SLOW", &snd::SND_FADE_SLOW);
static as::RegisterGlobalProperty s_EVT_SND_FADE_NORMAL("snd", "int EVT_SND_FADE_NORMAL", &snd::SND_FADE_NORMAL);
static as::RegisterGlobalProperty s_EVT_SND_FADE_FAST("snd", "int EVT_SND_FADE_FAST", &snd::SND_FADE_FAST);
static as::RegisterGlobalProperty s_EVT_SND_FADE_VERY_FAST("snd", "int EVT_SND_FADE_VERY_FAST", &snd::SND_FADE_VERY_FAST);
static as::RegisterGlobalProperty s_EVT_SND_FADE_SUPER_FAST("snd", "int EVT_SND_FADE_SUPER_FAST", &snd::SND_FADE_SUPER_FAST);
static as::RegisterGlobalProperty s_EVT_SND_FADE_ULTRA_FAST("snd", "int EVT_SND_FADE_ULTRA_FAST", &snd::SND_FADE_ULTRA_FAST);
static as::RegisterGlobalProperty s_EVT_SND_PITCH_NOTE("snd", "int EVT_SND_PITCH_NOTE", &snd::EVT_SND_PITCH_NOTE);
static as::RegisterGlobalProperty s_SND_FADE_ULTRA_SLOW("snd", "int SND_FADE_ULTRA_SLOW", &snd::SND_FADE_ULTRA_SLOW);
static as::RegisterGlobalProperty s_SND_FADE_SUPER_SLOW("snd", "int SND_FADE_SUPER_SLOW", &snd::SND_FADE_SUPER_SLOW);
static as::RegisterGlobalProperty s_SND_FADE_VERY_SLOW("snd", "int SND_FADE_VERY_SLOW", &snd::SND_FADE_VERY_SLOW);
static as::RegisterGlobalProperty s_SND_FADE_SLOW("snd", "int SND_FADE_SLOW", &snd::SND_FADE_SLOW);
static as::RegisterGlobalProperty s_SND_FADE_NORMAL("snd", "int SND_FADE_NORMAL", &snd::SND_FADE_NORMAL);
static as::RegisterGlobalProperty s_SND_FADE_FAST("snd", "int SND_FADE_FAST", &snd::SND_FADE_FAST);
static as::RegisterGlobalProperty s_SND_FADE_VERY_FAST("snd", "int SND_FADE_VERY_FAST", &snd::SND_FADE_VERY_FAST);
static as::RegisterGlobalProperty s_SND_FADE_SUPER_FAST("snd", "int SND_FADE_SUPER_FAST", &snd::SND_FADE_SUPER_FAST);
static as::RegisterGlobalProperty s_SND_FADE_ULTRA_FAST("snd", "int SND_FADE_ULTRA_FAST", &snd::SND_FADE_ULTRA_FAST);
static as::RegisterGlobalProperty s_SND_FADE_CHANGEMAP("snd", "int SND_FADE_CHANGEMAP", &snd::SND_FADE_CHANGEMAP);
static as::RegisterGlobalProperty s_SND_FADE_BATTLE_IN("snd", "int SND_FADE_BATTLE_IN", &snd::SND_FADE_BATTLE_IN);
static as::RegisterGlobalProperty s_SND_FADE_BATTLE_OUT("snd", "int SND_FADE_BATTLE_OUT", &snd::SND_FADE_BATTLE_OUT);
static as::RegisterGlobalProperty s_SND_VOLUME_UROURO_FOOTSTEP("snd", "float SND_VOLUME_UROURO_FOOTSTEP", &snd::SND_VOLUME_UROURO_FOOTSTEP);
