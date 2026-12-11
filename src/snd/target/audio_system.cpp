// snd::target::AudioSystem's destructor. GetInstance (0x71003c03c0, inline in the header) reaches
// it through the GOT, so it is defined outside the units that call GetInstance.

#include "snd/target/audio_system.h"

namespace snd {
namespace target {

// 0x71003c0438: the members only, last to first.
AudioSystem::~AudioSystem() {}

}  // namespace target
}  // namespace snd
