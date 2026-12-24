#include <new>

#include "snd/fx/fx_base.h"
#include "snd/fx/fx_multi_bridge.h"
#include "snd/manager.h"
#include "snd/name.h"
#include "snd/proxy.h"

namespace snd {

Bus* Bus::s_Instance;

Bus::Bus(Manager* owner) : m_Owner(owner) {}

Bus::~Bus() {}

/** Makes the bus set-up and keeps it in s_Instance. */
Bus* Bus::Create(Manager* owner) {
    Bus* bus = new (snd::Alloc(sizeof(Bus), ALLOC_ALIGNMENT)) Bus(owner);
    s_Instance = bus;
    return bus;
}

void Bus::Initialize() {}

void Bus::Change(s32 mode, const data::BusData* data) {
    if (!m_Owner->IsDisabled()) {
        Mode& state = m_Modes[mode];
        const data::BusData* current = state.m_Data;
        state.m_PrevData = current;
        if (data != nullptr) {
            if (current == data) {
                return;
            }
            state.m_PrevData = current;
            state.m_Data = nullptr;
            if (current != nullptr) {
                const data::BusData::Line* line = current->lines;
                // BUG: m_Data was cleared above; the count meant is `current`'s.
                for (s32 i = 0; i < state.m_Data->lineCount; line++) {
                    m_Owner->m_Effect->ReleaseFx(line->bus, line->type);
                }
            }
            state.m_Data = data;
            Handle last;
            fx::FxBase* prev = nullptr;
            const data::BusData::Line* line = data->lines;
            for (s32 i = 0; i < state.m_Data->lineCount; i++, line++) {
                u32 bus = line->bus;
                s32 type = line->type;
                for (s32 j = 0; j < 5; j++) {
                    if (line->effects[j] == nullptr) {
                        continue;
                    }
                    auto effectData = data::GetEffectData(line->effects[j]);
                    Handle fx = m_Owner->m_Effect->CreateFx(bus, type, effectData, prev);
                    m_Modes[mode].m_Effects[bus][j] = fx;
                    last = fx;
                }
                // Each line's effects follow the last effect made so far.
                if (last.DynamicCast<fx::FxMultiBridge>() != nullptr) {
                    prev = last.DynamicCast<fx::FxMultiBridge>();
                }
            }
        } else {
            state.m_PrevData = current;
            state.m_Data = nullptr;
            if (current != nullptr) {
                const data::BusData::Line* line = current->lines;
                // BUG: m_Data was cleared above; the count meant is `current`'s.
                for (s32 i = 0; i < state.m_Data->lineCount; line++) {
                    m_Owner->m_Effect->ReleaseFx(line->bus, line->type);
                }
            }
        }
    }
}

/**
 * Switches to the set-up `id` or `data`: removes the effects of the current data of `mode` and
 * makes the new data's effects on their buses.
 */
void Bus::Change(s32 mode, const char* id) { Change(mode, data::GetAuxBusData(id)); }

}  // namespace snd
