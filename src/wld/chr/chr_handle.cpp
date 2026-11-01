#include "wld/chr/handle.h"

namespace wld {
namespace chr {

ChrHandle::~ChrHandle() {}

// FAKE: see StaticChrType.
template const ChrType* StaticChrType<Chr, NoBase>();

}  // namespace chr
}  // namespace wld
