#include "snd/manager.h"

#include "snd/fnd/fast_alloc.h"

namespace snd {
namespace fnd {

// The manager's pools. Their destructors follow snd::Manager's in main.
template class FastAlloc<Manager::PlayList, 0>;
template class FastAlloc<data::VibrationBuffer, 0>;
template class FastAlloc<data::SeqVoiceBuffer, 0>;
template class FastAlloc<data::VoiceBuffer, 0>;
template class FastAlloc<EffectSignal, 0>;
template class FastAlloc<SoundSignal, 0>;
template class FastAlloc<VibVoice, 0>;
template class FastAlloc<SeqVoice, 0>;
template class FastAlloc<Voice, 0>;
template class FastAlloc<Actor, 0>;
template class FastAlloc<Listener, 0>;
template class FastAlloc<Slot, 0>;

}  // namespace fnd
}  // namespace snd
