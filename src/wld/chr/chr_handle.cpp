#include "wld/chr/handle.h"

// FAKE: util::Handle<Chr>'s vtable is main's copy in this unit (its D0 0x7100227ba8 sits here); the
// other units, the battle model natives included, reach it through the GOT (data/link_order.txt).
template class util::Handle<wld::chr::Chr>;

namespace wld {
namespace chr {

// 0x7100227bd0
ChrHandle::~ChrHandle() {}

// FAKE: see StaticChrType.
template const ChrType* StaticChrType<Chr, NoBase>();

}  // namespace chr
}  // namespace wld
