#include "snd/env.h"

#include "snd/fnd/fast_alloc.h"

namespace snd {
namespace fnd {

template class FastAlloc<EnvBGM::Group, 0>;
template class FastAlloc<EnvBGM::Element, 0>;
template class FastAlloc<EnvBGM::Pos, 0>;

}  // namespace fnd
}  // namespace snd
