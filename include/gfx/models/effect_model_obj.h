#pragma once

// gfx::models::EffectModelObj, the model object an eft::ModelEmitter shows.

#include <stddef.h>

#include "gfx/models/default_obj.h"

namespace eft {
class ModelEmitter;
}

namespace gfx {
namespace models {

/** The model an eft::ModelEmitter shows. */
class EffectModelObj : public DefaultObj {
public:
    /** Makes the model of an effect. */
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
    /** The emitter calculates the model itself, so the scene's update has nothing to do. */
    void calcWorld() override {}
    void calc() override {}
    void draw(CommandBuffer& buffer) override {}

    eft::ModelEmitter* m_Emitter;  // 0x938: the emitter showing the model
};
static_assert(sizeof(EffectModelObj) == 0x940, "EffectModelObj layout");
static_assert(offsetof(EffectModelObj, m_Emitter) == 0x938, "EffectModelObj layout");

}  // namespace models
}  // namespace gfx
