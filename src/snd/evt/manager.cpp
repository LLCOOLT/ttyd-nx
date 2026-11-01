#include "snd/evt/evt.h"

#include "snd/fnd/fast_alloc.h"

namespace snd {
namespace fnd {

template class FastAlloc<evt::Script, 0>;
template class FastAlloc<evt::EventFlag, 0>;
template class FastAlloc<evt::Event, 0>;

}  // namespace fnd
}  // namespace snd
