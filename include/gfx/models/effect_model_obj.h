#pragma once

// gfx::models::EffectModelObj (RTTI; derived from gfx::models::DefaultObj), the model object an
// eft::ModelEmitter shows.

#include <stddef.h>

#include "gfx/models/default_obj.h"

namespace eft {
class ModelEmitter;
}

namespace gfx {
namespace models {

class EffectModelObj : public DefaultObj {
public:
    /** Inlined into eft::ModelEmitter's constructor. */
    EffectModelObj(Manager& manager, SceneObj* scene, const CreateArg& arg) : DefaultObj(manager, scene, arg) {}
    /**
     * Runs the animations and attachments once, as the emitter's constructor does after adding the model to
     * its scene.
     */
    void prepare() {
        m_CollectCount = 0;
        if (!m_SkipsAnim) {
            calcAnim();
        }
        m_SkipsAnim = false;
        calcAttachments();
        m_IsWorldCalculated = false;
    }
    /** Slots 4, 18 and 19 are empty overrides. */
    void calcWorld() override {}
    void calc() override {}
    void draw(CommandBuffer& buffer) override {}

    eft::ModelEmitter* m_Emitter;  // 0x938: the emitter showing the model
};
static_assert(sizeof(EffectModelObj) == 0x940, "EffectModelObj layout");
static_assert(offsetof(EffectModelObj, m_Emitter) == 0x938, "EffectModelObj layout");

}  // namespace models
}  // namespace gfx
