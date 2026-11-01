#include "snd/target/base_nx.h"

#include "snd/fnd/fast_alloc.h"

namespace snd {
namespace fnd {

template class FastAlloc<target::SoundVoiceNX, 0>;
template class FastAlloc<target::Sound3DActorNX, 0>;
template class FastAlloc<target::Sound3DListenerNX, 0>;
template class FastAlloc<target::SoundHandleNX, 0>;
template class FastAlloc<target::StartInfoNX, 0>;

}  // namespace fnd
}  // namespace snd
