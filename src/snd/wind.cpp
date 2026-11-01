#include "snd/env.h"

#include "snd/fnd/fast_alloc.h"

namespace snd {
namespace fnd {

template class FastAlloc<Wind::Group, 0>;
template class FastAlloc<Wind::Element, 0>;
template class FastAlloc<Wind::Pos, 0>;

}  // namespace fnd
}  // namespace snd
