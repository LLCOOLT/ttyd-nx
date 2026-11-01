// The script namespace `chr`: emotion balloons ("!" and "?"), sound and effect switches and their
// labels.

#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "eft/manager.h"
#include "math/vector.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

// FAKE: kept alive until the registration records are decompiled.
#define NATIVE __attribute__((used)) static

NATIVE void SetBalloonOffset(ChrHandle handle, math::Vec3 offset) {
    math::Vec3 balloonOffset = offset;
    handle->m_TalkableIconOffset = balloonOffset;
    as::Context::current()->done();
}

NATIVE void SetVolumeFootstepSE(ChrHandle handle, f32 vol) {
    handle->m_FootstepSEVolume = vol;
    as::Context::current()->done();
}

NATIVE f32 GetVolumeFootstepSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_FootstepSEVolume;
}

NATIVE void SetLpfFootstepSE(ChrHandle handle, f32 lpf) {
    handle->m_FootstepSELpf = lpf;
    as::Context::current()->done();
}

NATIVE f32 GetLpfFootstepSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_FootstepSELpf;
}

NATIVE void EnableSE(ChrHandle handle) {
    handle->m_SE = true;
    handle->m_FootstepSE = true;
    handle->m_FootstepSESub = true;
    handle->m_LandingSE = true;
    handle->m_JumpSE = true;
    as::Context::current()->done();
}

NATIVE void DisableSE(ChrHandle handle) {
    handle->m_SE = false;
    handle->m_FootstepSE = false;
    handle->m_FootstepSESub = false;
    handle->m_LandingSE = false;
    handle->m_JumpSE = false;
    as::Context::current()->done();
}

NATIVE void EnableEffect(ChrHandle handle) {
    handle->m_FootstepEffect = true;
    handle->m_LandingEffect = true;
    handle->m_JumpEffect = true;
    handle->m_MainLoopEffect = true;
    as::Context::current()->done();
}

NATIVE void DisableEffect(ChrHandle handle) {
    handle->m_FootstepEffect = false;
    handle->m_LandingEffect = false;
    handle->m_JumpEffect = false;
    handle->m_MainLoopEffect = false;
    as::Context::current()->done();
}

NATIVE void EnableMainLoopEffect(ChrHandle handle) {
    handle->m_MainLoopEffect = true;
    as::Context::current()->done();
}

NATIVE void DisableMainLoopEffect(ChrHandle handle) {
    handle->m_MainLoopEffect = false;
    as::Context::current()->done();
}

NATIVE bool IsEnabledFootstepSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_FootstepSE;
}

NATIVE void EnableFootstepSE(ChrHandle handle) {
    handle->m_FootstepSE = true;
    handle->m_FootstepSESub = true;
    as::Context::current()->done();
}

NATIVE void DisableFootstepSE(ChrHandle handle) {
    handle->m_FootstepSE = false;
    handle->m_FootstepSESub = false;
    as::Context::current()->done();
}

NATIVE bool IsEnabledFootstepEffect(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_FootstepEffect;
}

NATIVE void EnableFootstepEffect(ChrHandle handle) {
    handle->m_FootstepEffect = true;
    as::Context::current()->done();
}

NATIVE void DisableFootstepEffect(ChrHandle handle) {
    handle->m_FootstepEffect = false;
    as::Context::current()->done();
}

NATIVE bool IsEnabledLandingSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_LandingSE;
}

NATIVE void EnableLandingSE(ChrHandle handle) {
    handle->m_LandingSE = true;
    as::Context::current()->done();
}

NATIVE void DisableLandingSE(ChrHandle handle) {
    handle->m_LandingSE = false;
    as::Context::current()->done();
}

NATIVE bool IsEnabledLandingEffect(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_LandingEffect;
}

NATIVE void EnableLandingEffect(ChrHandle handle) {
    handle->m_LandingEffect = true;
    as::Context::current()->done();
}

NATIVE void DisableLandingEffect(ChrHandle handle) {
    handle->m_LandingEffect = false;
    as::Context::current()->done();
}

NATIVE bool IsEnabledJumpSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_JumpSE;
}

NATIVE void EnableJumpSE(ChrHandle handle) {
    handle->m_JumpSE = true;
    as::Context::current()->done();
}

NATIVE void DisableJumpSE(ChrHandle handle) {
    handle->m_JumpSE = false;
    as::Context::current()->done();
}

NATIVE bool IsEnabledJumpEffect(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_JumpEffect;
}

NATIVE void EnableJumpEffect(ChrHandle handle) {
    handle->m_JumpEffect = true;
    as::Context::current()->done();
}

NATIVE void DisableJumpEffect(ChrHandle handle) {
    handle->m_JumpEffect = false;
    as::Context::current()->done();
}

NATIVE bool IsEnabledInSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_InSE;
}

NATIVE void EnableInSE(ChrHandle handle) {
    handle->m_InSE = true;
    as::Context::current()->done();
}

NATIVE void DisableInSE(ChrHandle handle) {
    handle->m_InSE = false;
    as::Context::current()->done();
}

NATIVE bool IsEnabledInEffect(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_InEffect;
}

NATIVE void EnableInEffect(ChrHandle handle) {
    handle->m_InEffect = true;
    as::Context::current()->done();
}

NATIVE void DisableInEffect(ChrHandle handle) {
    handle->m_InEffect = false;
    as::Context::current()->done();
}

NATIVE bool IsEnabledOutSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_OutSE;
}

NATIVE void EnableOutSE(ChrHandle handle) {
    handle->m_OutSE = true;
    as::Context::current()->done();
}

NATIVE void DisableOutSE(ChrHandle handle) {
    handle->m_OutSE = false;
    as::Context::current()->done();
}

NATIVE bool IsEnabledOutEffect(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_OutEffect;
}

NATIVE void EnableOutEffect(ChrHandle handle) {
    handle->m_OutEffect = true;
    as::Context::current()->done();
}

NATIVE void DisableOutEffect(ChrHandle handle) {
    handle->m_OutEffect = false;
    as::Context::current()->done();
}

NATIVE bool IsEnabledLoopSE(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_LoopSE;
}

NATIVE void EnableLoopSE(ChrHandle handle) {
    handle->m_LoopSE = true;
    as::Context::current()->done();
}

NATIVE void DisableLoopSE(ChrHandle handle) {
    handle->m_LoopSE = false;
    as::Context::current()->done();
}

NATIVE bool IsEnabledLoopEffect(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_LoopEffect;
}

NATIVE void EnableLoopEffect(ChrHandle handle) {
    handle->m_LoopEffect = true;
    handle->m_LoopEffectSub = true;
    as::Context::current()->done();
}

NATIVE void DisableLoopEffect(ChrHandle handle) {
    handle->m_LoopEffect = false;
    handle->m_LoopEffectSub = false;
    as::Context::current()->done();
}

NATIVE void SetLandingSE(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        std::strcpy(chr->m_LandingSELabel, name);
    }
    as::Context::current()->done();
}

NATIVE void SetInSE(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        chr->m_InSELabel = name;
    }
    as::Context::current()->done();
}

NATIVE void SetOutSE(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        chr->m_OutSELabel = name;
    }
    as::Context::current()->done();
}

NATIVE void SetLoopSE(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        chr->m_LoopSELabel = name;
    }
    as::Context::current()->done();
}

NATIVE void SetLandingEffect(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        std::strcpy(chr->m_LandingEffectLabel, name);
    }
    as::Context::current()->done();
}

NATIVE void SetInEffect(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        chr->m_InEffectLabel = name;
    }
    as::Context::current()->done();
}

NATIVE void SetOutEffect(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        chr->m_OutEffectLabel = name;
    }
    as::Context::current()->done();
}

NATIVE void SetLoopEffect(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        chr->m_LoopEffectLabel = name;
    }
    as::Context::current()->done();
}

NATIVE void SetLoopStopEffect(ChrHandle handle, as::string label) {
    Chr* chr = handle.get();
    if (const char* name = label.c_str()) {
        chr->m_LoopStopEffectLabel = name;
    }
    as::Context::current()->done();
}

NATIVE void SetEffectLctName(ChrHandle handle, as::string name) {
    Chr* chr = handle.get();
    chr->m_EffectLctName = name.c_str();
    as::Context::current()->done();
}

NATIVE as::string GetHammerSE(ChrHandle handle) {
    as::Context::current()->done();
    return as::string(handle.get()->m_HammerSELabel);
}

NATIVE void EnableBomBreath(ChrHandle handle) {
    handle->m_BomBreath = true;
    as::Context::current()->done();
}

NATIVE void DisableBomBreath(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_BomBreath = false;
    if (chr->m_BomBreathEffect.isValid()) {
        eft::g_Manager->killEffect(chr->m_BomBreathEffect.m_Effect);
    }
    as::Context::current()->done();
}
