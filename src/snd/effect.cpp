// snd::Effect: the effects (reverb, delay and so on) on the buses that sounds are mixed into.

#include <new>

#include "snd/data/data.h"
#include "snd/fx/fx_compressor.h"
#include "snd/fx/fx_cpu_delay.h"
#include "snd/fx/fx_cpu_i3dl2_reverb.h"
#include "snd/fx/fx_cpu_light_limiter.h"
#include "snd/fx/fx_cpu_limiter.h"
#include "snd/fx/fx_cpu_reverb.h"
#include "snd/fx/fx_delay.h"
#include "snd/fx/fx_i3dl2_reverb.h"
#include "snd/fx/fx_light_limiter.h"
#include "snd/fx/fx_multi_bridge.h"
#include "snd/fx/fx_reverb.h"
#include "snd/manager.h"
#include "snd/name.h"
#include "snd/proxy.h"
#include "snd/target/base.h"

namespace snd {

namespace {

/** The channel of an entry as the Fx makers take it: 1 to 10, anything else 0. */
inline s32 FxChannel(s32 channel) {
    return static_cast<u32>(channel - 1) < 10 ? channel : 0;
}

/** Starts moving a return volume to `value` over `fade` milliseconds (at once for 0). */
inline void SetVolume(Effect::Bus& bus, f32 value, f32 fade, s32 channel) {
    bus.m_TargetVolume = value;
    if (fade == 0.0f) {
        bus.m_Volume = value;
        bus.m_VolumeStep = 0.0f;
    } else {
        bus.m_VolumeStep = (value - bus.m_Volume) / (fade / g_Proxy->GetFrameMilliSeconds());
    }
    bus.m_Channel = channel;
}

}  // namespace

Effect* Effect::s_Instance;

/** Every bus starts without effects and at full volume. */
Effect::Effect(Manager* owner) : m_Manager(owner) {
    m_MasterSendAuxA = 0.0f;
    m_MS.Invalidate();
    m_EQ.Invalidate();
    m_MSCtrl.Invalidate();
    m_FFT.Invalidate();
    for (s32 i = 0; i < BUS_COUNT; i++) {
        Bus& bus = m_Buses[i];
        bus.m_TargetVolume = 1.0f;
        for (s32 j = 0; j < FX_MAX; j++) {
            bus.m_Fx[j].Invalidate();
        }
        bus.m_Volume = 1.0f;
        bus.m_VolumeStep = 0.0f;
    }
}

/** Has nothing to free. */
Effect::~Effect() {}

/** Makes the library's instance. */
Effect* Effect::Create(Manager* owner) {
    Effect* effect = new (Alloc(sizeof(Effect), ALLOC_ALIGNMENT)) Effect(owner);
    s_Instance = effect;
    return effect;
}

/** Moves the return volumes by the frame's time. */
void Effect::Update() {
    f32 time = g_Target->GetFrameTime() / g_Proxy->GetFrameMilliSeconds();
    for (s32 i = 0; i < BUS_COUNT; i++) {
        Bus& bus = m_Buses[i];
        // The volume moves towards its target by `time` milliseconds.
        f32 prev = bus.m_Volume;
        if (bus.m_VolumeStep != 0.0f) {
            bus.m_Volume = prev + time * bus.m_VolumeStep;
            if (bus.m_VolumeStep < 0.0f ? bus.m_Volume < bus.m_TargetVolume : bus.m_Volume > bus.m_TargetVolume) {
                bus.m_Volume = bus.m_TargetVolume;
                bus.m_VolumeStep = 0.0f;
            }
        }
        if (prev != bus.m_Volume) {
            ApplyParam(i, bus.m_Channel);
        }
    }
}

/** Passes the return volume of `bus` to its Fx on `channel`. */
void Effect::ApplyParam(s32 busIndex, s32 channel) {
    Bus& bus = m_Buses[busIndex];
    if (bus.m_Data == nullptr) {
        return;
    }
    const data::EffectEntry* entries = bus.m_Data->entries;
    for (s32 i = 0; i < bus.m_Data->entryNum; i++) {
        const data::EffectEntry& entry = entries[i];
        if (!bus.m_Fx[i].isValid() || (channel != CHANNEL_ALL && entry.channel != channel)) {
            continue;
        }
        switch (entry.type) {
        case FX_REVERB: {
            const fx::ReverbParam* param = static_cast<const fx::ReverbParam*>(entry.param);
            static_cast<fx::FxReverb*>(bus.m_Fx[i].Get<fx::FxBase>())
                ->SetParam(entry.gain * entry.rate * bus.m_Volume, param);
            break;
        }
        case FX_I3DL2_REVERB: {
            const fx::I3dl2ReverbParam* param = static_cast<const fx::I3dl2ReverbParam*>(entry.param);
            static_cast<fx::FxI3dl2Reverb*>(bus.m_Fx[i].Get<fx::FxBase>())
                ->SetParam(entry.gain * entry.rate * bus.m_Volume, param);
            break;
        }
        case FX_DELAY: {
            const fx::DelayParam* param = static_cast<const fx::DelayParam*>(entry.param);
            static_cast<fx::FxDelay*>(bus.m_Fx[i].Get<fx::FxBase>())
                ->SetParam(entry.gain * entry.rate * bus.m_Volume, param);
            break;
        }
        case FX_LIGHT_LIMITER: {
            const fx::LightLimiterParam* param = static_cast<const fx::LightLimiterParam*>(entry.param);
            static_cast<fx::FxLightLimiter*>(bus.m_Fx[i].Get<fx::FxBase>())
                ->SetParam(entry.gain * entry.rate * bus.m_Volume, param);
            break;
        }
        case FX_COMPRESSOR: {
            const fx::CompressorParam* param = static_cast<const fx::CompressorParam*>(entry.param);
            static_cast<fx::FxCompressor*>(bus.m_Fx[i].Get<fx::FxBase>())
                ->SetParam(entry.gain * entry.rate * bus.m_Volume, param);
            break;
        }
        case FX_CPU_I3DL2_REVERB: {
            const fx::I3dl2ReverbParam* param = static_cast<const fx::I3dl2ReverbParam*>(entry.param);
            static_cast<fx::FxCpuI3dl2Reverb*>(bus.m_Fx[i].Get<fx::FxBase>())
                ->SetParam(entry.gain * entry.rate * bus.m_Volume, param);
            break;
        }
        case FX_CPU_REVERB: {
            const fx::ReverbParam* param = static_cast<const fx::ReverbParam*>(entry.param);
            static_cast<fx::FxCpuReverb*>(bus.m_Fx[i].Get<fx::FxBase>())
                ->SetParam(entry.gain * entry.rate * bus.m_Volume, param);
            break;
        }
        case FX_CPU_DELAY: {
            const fx::DelayParam* param = static_cast<const fx::DelayParam*>(entry.param);
            static_cast<fx::FxCpuDelay*>(bus.m_Fx[i].Get<fx::FxBase>())
                ->SetParam(entry.gain * entry.rate * bus.m_Volume, param);
            break;
        }
        case FX_CPU_LIMITER: {
            const fx::LimiterParam* param = static_cast<const fx::LimiterParam*>(entry.param);
            static_cast<fx::FxCpuLimiter*>(bus.m_Fx[i].Get<fx::FxBase>())
                ->SetParam(entry.gain * entry.rate * bus.m_Volume, param);
            break;
        }
        case FX_CPU_LIGHT_LIMITER: {
            const fx::LightLimiterParam* param = static_cast<const fx::LightLimiterParam*>(entry.param);
            static_cast<fx::FxCpuLightLimiter*>(bus.m_Fx[i].Get<fx::FxBase>())
                ->SetParam(entry.gain * entry.rate * bus.m_Volume, param);
            break;
        }
        }
    }
}

/** Takes the effects off a bus and puts those of `data` on it. */
void Effect::SetData(s32 busIndex, const data::EffectData* data) {
    if (m_Manager->IsDisabled()) {
        return;
    }
    Bus& bus = m_Buses[busIndex];
    bus.m_PrevData = bus.m_Data;
    if (data == nullptr) {
        ReleaseData(busIndex);
        return;
    }
    if (bus.m_Data != data) {
        ReleaseData(busIndex);
        bus.m_Data = data;
        bus.m_Volume = 1.0f;
        bus.m_TargetVolume = 1.0f;
        bus.m_VolumeStep = 0.0f;
        s32 count = 0;
        const data::EffectEntry* entries = data->entries;
        for (; count < bus.m_Data->entryNum; count++) {
            const data::EffectEntry& entry = entries[count];
            Handle fx;
            bool made = true;
            s32 entryBus = entry.bus;
            switch (entry.type) {
            case FX_REVERB:
                fx = m_Manager->CreateFxReverb("Reverb", entry.option, static_cast<const fx::ReverbParam*>(entry.param),
                                               FxChannel(entry.channel), entryBus);
                break;
            case FX_I3DL2_REVERB:
                fx = m_Manager->CreateFxI3dl2Reverb("I3dl2Reverb", entry.option,
                                                    static_cast<const fx::I3dl2ReverbParam*>(entry.param),
                                                    FxChannel(entry.channel), entryBus);
                break;
            case FX_DELAY:
                fx = m_Manager->CreateFxDelay("Delay", entry.option, static_cast<const fx::DelayParam*>(entry.param),
                                              FxChannel(entry.channel), entryBus);
                break;
            case FX_LIGHT_LIMITER:
                fx = m_Manager->CreateFxLightLimiter("LightLimiter", entry.option,
                                                     static_cast<const fx::LightLimiterParam*>(entry.param),
                                                     FxChannel(entry.channel), entryBus);
                break;
            case FX_COMPRESSOR:
                fx = m_Manager->CreateFxCompressor("Compressor", entry.option,
                                                   static_cast<const fx::CompressorParam*>(entry.param),
                                                   FxChannel(entry.channel), entryBus);
                break;
            case FX_CPU_I3DL2_REVERB:
                fx = m_Manager->CreateFxCpuI3dl2Reverb("CpuI3dl2Reverb", entry.option,
                                                       static_cast<const fx::I3dl2ReverbParam*>(entry.param),
                                                       FxChannel(entry.channel), entryBus, 6, false);
                break;
            case FX_CPU_REVERB:
                fx = m_Manager->CreateFxCpuReverb("CpuReverb", entry.option,
                                                  static_cast<const fx::ReverbParam*>(entry.param),
                                                  FxChannel(entry.channel), entryBus, 6, false);
                break;
            case FX_CPU_DELAY:
                fx = m_Manager->CreateFxCpuDelay("CpuDelay", entry.option,
                                                 static_cast<const fx::DelayParam*>(entry.param),
                                                 FxChannel(entry.channel), entryBus, 6, false);
                break;
            case FX_CPU_LIMITER:
                fx = m_Manager->CreateFxCpuLimiter("CpuLimiter", entry.option,
                                                   static_cast<const fx::LimiterParam*>(entry.param),
                                                   FxChannel(entry.channel), entryBus, 6, false);
                break;
            case FX_CPU_LIGHT_LIMITER:
                fx = m_Manager->CreateFxLightLimiter("CpuLightLimiter", entry.option,
                                                     static_cast<const fx::LightLimiterParam*>(entry.param),
                                                     FxChannel(entry.channel), entryBus);
                break;
            case FX_NONE:
                fx = m_Manager->CreateFxNone("None", entry.option, FxChannel(entry.channel), entryBus, 6, false);
                break;
            default:
                made = false;
                break;
            }
            bus.m_HasFx[entryBus][static_cast<u32>(entry.channel)] = made;
            bus.m_Fx[count] = fx;
        }
        // Every bus keeps an Fx on its first two channels.
        if (!bus.m_HasFx[0][0]) {
            bus.m_Fx[count++] = m_Manager->CreateFxNone("None", 4, 0, 0, 6, false);
            bus.m_HasFx[0][0] = true;
        }
        if (!bus.m_HasFx[0][1]) {
            bus.m_Fx[count] = m_Manager->CreateFxNone("None", 4, 1, 0, 6, false);
            bus.m_HasFx[0][1] = true;
        }
    }
    ApplyParam(busIndex, CHANNEL_ALL);
}

/** Takes the effects of a bus down and remembers their set as the one before. */
void Effect::ReleaseData(s32 busIndex) {
    Bus& bus = m_Buses[busIndex];
    bus.m_PrevData = bus.m_Data;
    bus.m_Data = nullptr;
    for (s32 i = 0; i < BUS_COUNT; i++) {
        for (s32 ch = 0; ch < CHANNEL_COUNT; ch++) {
            if (bus.m_HasFx[i][ch]) {
                m_Manager->ReleaseBusFx(ch, i);
                bus.m_HasFx[i][ch] = false;
            }
        }
    }
}

/** Switches a bus to the effects of the set called `id`. */
void Effect::Change(s32 bus, const char* id) {
    SetData(bus, data::GetEffectData(id));
}

/** Sets a parameter of every bus. */
void Effect::SetParamAll(s32 channel, f32 value, f32 fade) {
    for (s32 i = 0; i < BUS_COUNT; i++) {
        SetParam(i, channel, value, fade);
    }
}

/**
 * Moves the return volume of a bus to `value` over `fade` milliseconds. `channel` picks one of its
 * effects, 0 all of them.
 */
void Effect::SetParam(s32 busIndex, s32 channel, f32 value, f32 fade) {
    Bus& bus = m_Buses[busIndex];
    f32 prev = bus.m_Volume;
    SetVolume(bus, value, fade, channel);
    if (prev != bus.m_Volume) {
        ApplyParam(busIndex, channel);
    }
}

/** Puts the return volumes of all buses back to 1. */
void Effect::ResetParams() {
    for (s32 i = 0; i < BUS_COUNT; i++) {
        m_Buses[i].m_Volume = 1.0f;
        m_Buses[i].m_TargetVolume = 1.0f;
        m_Buses[i].m_VolumeStep = 0.0f;
    }
}

/**
 * Makes the first effect of `data` on `channel` of `bus`, as a part of `parent` if that is not
 * null.
 */
Handle Effect::CreateFx(s32 channel, u32 bus, const data::EffectData* data, fx::FxBase* parent) {
    if (data == nullptr) {
        return Handle();
    }
    Handle fx;
    if (data->entryNum >= 1) {
        const data::EffectEntry& entry = data->entries[0];
        fx = Handle();
        switch (entry.type) {
        case FX_NONE: {
            bool child = parent != nullptr;
            fx = m_Manager->CreateFxNone("None", entry.option, FxChannel(channel), bus, 6, child);
            break;
        }
        case FX_REVERB:
            fx = m_Manager->CreateFxReverb("Reverb", entry.option, static_cast<const fx::ReverbParam*>(entry.param),
                                           FxChannel(channel), bus);
            break;
        case FX_I3DL2_REVERB:
            fx = m_Manager->CreateFxI3dl2Reverb("I3dl2Reverb", entry.option,
                                                static_cast<const fx::I3dl2ReverbParam*>(entry.param),
                                                FxChannel(channel), bus);
            break;
        case FX_DELAY:
            fx = m_Manager->CreateFxDelay("Delay", entry.option, static_cast<const fx::DelayParam*>(entry.param),
                                          FxChannel(channel), bus);
            break;
        case FX_LIGHT_LIMITER:
            fx = m_Manager->CreateFxLightLimiter("LightLimiter", entry.option,
                                                 static_cast<const fx::LightLimiterParam*>(entry.param),
                                                 FxChannel(channel), bus);
            break;
        case FX_COMPRESSOR:
            fx = m_Manager->CreateFxCompressor("Compressor", entry.option,
                                               static_cast<const fx::CompressorParam*>(entry.param),
                                               FxChannel(channel), bus);
            break;
        case FX_CPU_I3DL2_REVERB:
            fx = m_Manager->CreateFxCpuI3dl2Reverb("CpuI3dl2Reverb", entry.option,
                                                   static_cast<const fx::I3dl2ReverbParam*>(entry.param),
                                                   FxChannel(channel), bus, 6, false);
            break;
        case FX_CPU_REVERB:
            fx = m_Manager->CreateFxCpuReverb("CpuReverb", entry.option,
                                              static_cast<const fx::ReverbParam*>(entry.param), FxChannel(channel),
                                              bus, 6, false);
            break;
        case FX_CPU_DELAY:
            fx = m_Manager->CreateFxCpuDelay("CpuDelay", entry.option,
                                             static_cast<const fx::DelayParam*>(entry.param), FxChannel(channel), bus,
                                             6, false);
            break;
        case FX_CPU_LIMITER:
            fx = m_Manager->CreateFxCpuLimiter("CpuLimiter", entry.option,
                                               static_cast<const fx::LimiterParam*>(entry.param), FxChannel(channel),
                                               bus, 6, false);
            break;
        case FX_CPU_LIGHT_LIMITER:
            fx = m_Manager->CreateFxLightLimiter("CpuLightLimiter", entry.option,
                                                 static_cast<const fx::LightLimiterParam*>(entry.param),
                                                 FxChannel(channel), bus);
            break;
        case FX_WAVEFORM: {
            bool child = parent != nullptr;
            fx = m_Manager->CreateFxWaveform("Waveform", entry.option, FxChannel(channel), bus, 6, child);
            break;
        }
        case FX_SPECTRUM: {
            bool child = parent != nullptr;
            fx = m_Manager->CreateFxSpectrum("Spectrum", entry.option, FxChannel(channel), bus, 6, child);
            break;
        }
        case FX_MUTE: {
            bool child = parent != nullptr;
            fx = m_Manager->CreateFxMute("Mute", entry.option, FxChannel(channel), bus, 6, child);
            break;
        }
        case FX_MULTI_BRIDGE:
            fx = m_Manager->CreateFxMultiBridge("MultiBridge", entry.option, FxChannel(channel), bus, 8, 4);
            break;
        case FX_MS_CTRL: {
            bool child = parent != nullptr;
            fx = m_Manager->CreateFxMSCtrl("MSCtrl", m_MS, entry.option, FxChannel(channel), bus, 6, child);
            m_MSCtrl = fx;
            break;
        }
        case FX_MS: {
            bool child = parent != nullptr;
            fx = m_Manager->CreateFxMS("MS", entry.option, FxChannel(channel), bus, 6, child);
            m_MS = fx;
            break;
        }
        case FX_FFT: {
            bool child = parent != nullptr;
            fx = m_Manager->CreateFxFFT("FFT", m_EQ, entry.option, FxChannel(channel), bus, 6, child);
            m_FFT = fx;
            break;
        }
        case FX_EQ: {
            bool child = parent != nullptr;
            fx = m_Manager->CreateFxEQ("EQ", entry.option, FxChannel(channel), bus, 6, child);
            m_EQ = fx;
            break;
        }
        default:
            break;
        }
        if (fx.isValid() && parent != nullptr) {
            static_cast<fx::FxMultiBridge*>(parent)->Add(fx);
        }
    }
    return fx;
}

/** Takes the effects on `channel` off a bus. */
void Effect::ReleaseFx(u32 channel, s32 bus) {
    m_Manager->ReleaseBusFx(FxChannel(channel), bus);
}

}  // namespace snd
