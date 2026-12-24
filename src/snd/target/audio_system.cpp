// The destructor of snd::target::AudioSystem, in a file of its own as GetInstance reaches it through a pointer.

#include "snd/target/audio_system.h"

namespace snd {
namespace target {

/** the members only, last to first. */
AudioSystem::~AudioSystem() {}

}  // namespace target
}  // namespace snd
