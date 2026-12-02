#include <new>

#include "snd/fx/fx_base.h"
#include "snd/fx/fx_multi_bridge.h"
#include "snd/manager.h"
#include "snd/name.h"
#include "snd/proxy.h"

namespace snd {

Bus* Bus::s_Instance;

// 0x7100097adc
Bus::Bus(Manager* owner) : m_Owner(owner) {
    for (s32 mode = 0; mode < MODE_COUNT; mode++) {
        m_Modes[mode].m_Data = nullptr;
        m_Modes[mode].m_PrevData = nullptr;
    }
}

// 0x7100097dd0
Bus::~Bus() {}

// 0x7100097dd8
Bus* Bus::Create(Manager* owner) {
    Bus* bus = new (snd::Alloc(sizeof(Bus), ALLOC_ALIGNMENT)) Bus(owner);
    s_Instance = bus;
    return bus;
}

// 0x7100097e2c
void Bus::Initialize() {}

// 0x7100097e30
void Bus::Change(s32 mode, const data::BusData* data) {
    if (m_Owner->IsFinalizing()) {
        return;
    }
    Mode& state = m_Modes[mode];
    const data::BusData* current = state.m_Data;
    state.m_PrevData = current;
    if (data != nullptr && current == data) {
        return;
    }
    state.m_Data = nullptr;
    if (current != nullptr) {
        for (s32 i = 0; i < current->lineCount; i++) {
            m_Owner->m_Effect->ReleaseFx(current->lines[i].bus, current->lines[i].type);
        }
    }
    if (data == nullptr) {
        return;
    }
    state.m_Data = data;
    Handle last;
    fx::FxBase* prev = nullptr;
    for (s32 i = 0; i < data->lineCount; i++) {
        const data::BusData::Line& line = data->lines[i];
        for (s32 j = 0; j < 5; j++) {
            if (line.effects[j] == nullptr) {
                continue;
            }
            last = m_Owner->m_Effect->CreateFx(line.bus, line.type, data::GetEffectData(line.effects[j]), prev);
            state.m_Effects[line.bus][j] = last;
        }
        // Each line's effects follow the last effect made so far.
        if (last.DynamicCast<fx::FxMultiBridge>() != nullptr) {
            prev = last.DynamicCast<fx::FxMultiBridge>();
        }
    }
}

// 0x7100098128
void Bus::Change(s32 mode, const char* id) { Change(mode, data::GetAuxBusData(id)); }

}  // namespace snd
