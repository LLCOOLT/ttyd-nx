// gfx::ModelObj: the base of the render objects that show a model.

#include "gfx/model_obj.h"

#include "gfx/manager.h"
#include "gfx/scene_obj.h"

namespace gfx {

ModelObj::~ModelObj() {
    for (auto& entry : m_Components) {
        delete entry.second;
    }
    m_Components.clear();
}

/**
 * Takes the model out of its scene, or has the manager delete it when it is in none. False: it is deleted
 * later.
 */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) bool ModelObj::destroy() {
    if (m_Scene != nullptr) {
        m_Scene->removeModel(this);
    } else {
        m_Manager->delayDelete(this);
    }
    return false;
}

}  // namespace gfx
