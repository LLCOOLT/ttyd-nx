#include "wld/chr/handle.h"

// Kept (possibly original): util::Handle<Chr>'s vtable is main's copy in this unit (its D0 0x7100227ba8 sits here); the
// other units, the battle model natives included, reach it through the GOT.
template class util::Handle<wld::chr::Chr>;

namespace wld {
namespace chr {

// 0x7100227bd0
ChrHandle::~ChrHandle() {}

// Kept (possibly original): this file holds the node (see StaticChrType).
template const ChrType* StaticChrType<Chr, NoBase>();

}  // namespace chr
}  // namespace wld
