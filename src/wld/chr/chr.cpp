// wld::chr::Chr: members the chr natives call that the game inlined into them at link time; it
// has no out-of-line copies.

#include "wld/chr/chr.h"

namespace wld {
namespace chr {

void Chr::setImageFlip(bool flip) {
    m_ImageFlip = flip;
}

}  // namespace chr
}  // namespace wld
