#include "wld/chr/handle.h"

// Kept (possibly original): the code of util::Handle<Chr> is made in this file; the others only refer to it.
template class util::Handle<wld::chr::Chr>;

namespace wld {
namespace chr {

ChrHandle::~ChrHandle() {}

// Kept (possibly original): this file holds the node (see StaticChrType).
template const ChrType* StaticChrType<Chr, NoBase>();

}  // namespace chr
}  // namespace wld
