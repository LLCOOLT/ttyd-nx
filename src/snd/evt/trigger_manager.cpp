#include "snd/evt/evt.h"

#include "snd/fnd/fast_alloc.h"

namespace snd {
namespace fnd {

template class FastAlloc<evt::TriggerSet, 0>;
template class FastAlloc<evt::Trigger, 0>;

}  // namespace fnd
}  // namespace snd
