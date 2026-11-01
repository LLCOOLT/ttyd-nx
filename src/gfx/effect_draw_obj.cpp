// gfx::EffectDrawObj, gfx::EffectDrawObjFakeShadow.

#include "gfx/effect_draw_obj.h"

#include "gfx/manager.h"

namespace gfx {

bool EffectDrawObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

bool EffectDrawObjFakeShadow::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

}  // namespace gfx
