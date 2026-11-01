#include "snd/env.h"

#include "snd/fnd/fast_alloc.h"

namespace snd {
namespace fnd {

template class FastAlloc<Env::Group, 0>;
template class FastAlloc<Env::Element, 0>;
template class FastAlloc<Env::Pos, 0>;

}  // namespace fnd
}  // namespace snd
