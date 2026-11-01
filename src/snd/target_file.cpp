#include "snd/target_file.h"

#include "snd/fnd/fast_alloc.h"

namespace snd {
namespace fnd {

template class FastAlloc<TargetFile, 32>;
template class FastAlloc<TargetVibration, 0>;

}  // namespace fnd
}  // namespace snd
