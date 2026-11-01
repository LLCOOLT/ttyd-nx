#include "snd/evt/evt.h"

#include "snd/fnd/fast_alloc.h"

namespace snd {
namespace fnd {

template class FastAlloc<evt::ActionSet, 0>;
template class FastAlloc<evt::Action, 0>;

}  // namespace fnd
}  // namespace snd
