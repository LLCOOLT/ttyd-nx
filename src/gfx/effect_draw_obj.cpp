// gfx::EffectDrawObj, gfx::EffectDrawObjFakeShadow.

#include "gfx/effect_draw_obj.h"

#include "gfx/manager.h"

namespace gfx {

EffectDrawObj::~EffectDrawObj() {
    m_Finalizer.finalize();
}

bool EffectDrawObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

void EffectDrawObj::calc() {}

bool EffectDrawObj::onEvent(s32 event, const void* arg) {
    return event == 0;
}

EffectDrawObjFakeShadow::~EffectDrawObjFakeShadow() {
    m_Finalizer.finalize();
}

bool EffectDrawObjFakeShadow::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

void EffectDrawObjFakeShadow::calc() {}

}  // namespace gfx
