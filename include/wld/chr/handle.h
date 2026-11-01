#pragma once

// The script type chr::Handle (0x20 bytes): a handle to any character. Natives take it by value.
// Its vtable (0x7100eb9b58) is defined with the character code, outside the natives.

#include "types.h"
#include "wld/chr/chr.h"
#include "wld/handle.h"

namespace wld {
namespace chr {

class ChrHandle : public Handle<Chr> {
public:
    virtual ~ChrHandle();
};

}  // namespace chr
}  // namespace wld
