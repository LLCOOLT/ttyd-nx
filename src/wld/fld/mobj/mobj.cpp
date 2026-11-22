// The field's map objects: wld::fld::mobj::Mobj (0x71004379d8-0x7100450200).

#include "wld/fld/mobj/mobj.h"

namespace wld {
namespace fld {
namespace mobj {

void Mobj::updateMove() {
    if (m_UpdateEnabled) {
        Chr::updateMove();
    }
}

void Mobj::updateHitAfter() {}

void Mobj::updateHit() {
    if (m_UpdateEnabled) {
        Chr::updateHit();
        if (!m_HitMapDisabled) {
            m_StateManager->postCollision();
        }
    }
}

void Mobj::onUpdateBegin() {}

void Mobj::show() {
    m_Visible = true;
    m_Hidden = false;
    m_HitShape->enabled = true;
    setCheckToHitMap(true);
}

void Mobj::hide() {
    m_Visible = false;
    m_Hidden = true;
    m_HitShape->enabled = false;
    setCheckToHitMap(false);
}

const char* Mobj::getId() {
    return m_Data->id;
}

void Mobj::onRemove() {}

void* Mobj::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

}  // namespace mobj
}  // namespace fld
}  // namespace wld
