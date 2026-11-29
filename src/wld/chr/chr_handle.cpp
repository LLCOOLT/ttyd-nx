#include "wld/chr/handle.h"

namespace wld {
namespace chr {

// 0x7100227bd0
ChrHandle::~ChrHandle() {}

// FAKE: see StaticChrType.
template const ChrType* StaticChrType<Chr, NoBase>();

}  // namespace chr
}  // namespace wld
