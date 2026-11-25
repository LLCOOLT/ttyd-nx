// The field's map as a character: wld::fld::gmap::Gmap (0x7100513b1c-0x710051555c).

#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/state.h"

namespace wld {
namespace fld {
namespace gmap {

void Gmap::updateBefore() {
    if (m_UpdateEnabled) {
        Chr::updateBefore();
    }
}

void Gmap::updateChildren() {
    if (m_UpdateEnabled) {
        Chr::updateChildren();
    }
}

void Gmap::updateMove() {
    if (m_UpdateEnabled) {
        Chr::updateMove();
    }
}

void Gmap::updateHit() {
    if (m_UpdateEnabled) {
        Chr::updateHit();
        m_StateManager->postCollision();
    }
}

void* Gmap::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

}  // namespace gmap
}  // namespace fld
}  // namespace wld
