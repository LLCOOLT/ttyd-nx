#include "snd/env.h"

#include "snd/fnd/fast_alloc.h"

namespace snd {
namespace fnd {

template class FastAlloc<Wind::Group, 0>;
template class FastAlloc<Wind::Element, 0>;
template class FastAlloc<Wind::Pos, 0>;

}  // namespace fnd
}  // namespace snd

#include "snd/snd.h"

namespace snd {

namespace {

Wind* s_Instance;

}  // namespace

namespace wind {

Wind* Create() {
    Wind* wind = new Wind();
    s_Instance = wind;
    return wind;
}

void Destroy() {
    delete s_Instance;
    s_Instance = nullptr;
}

void Play(const char* name) {
    Wind* wind = s_Instance;
    if (const data::WindData* data = data::GetWindData(name)) {
        wind->Play(data);
    }
}

void Stop(f32 fade) {
    Wind* wind = s_Instance;
    for (Wind::Group* group : wind->m_Groups) {
        wind->Stop(group, fade);
    }
    wind->m_Current = nullptr;
}

void Resume() {
    Wind* wind = s_Instance;
    if (wind->m_Last != nullptr) {
        wind->Play(wind->m_Last);
    }
}

}  // namespace wind

}  // namespace snd
