#pragma once

// The effects of a character's paper models (wld::chr::pera_model, named after the lambdas of
// its functions).

#include <functional>

#include "gfx/models/pera_chara.h"
#include "types.h"

namespace wld {
namespace chr {

/** The object at Chr + 0x740 (wld/chr/chr.h). */
class ModelCtrl;

namespace pera_model {

/** Calls `func` with each render object of the control's model that is a paper character. */
void ForEachPeraChara(ModelCtrl* ctrl, const std::function<void(gfx::models::PeraChara*)>& func);

/** Switches effect `type` of the paper models on or off, except on the models that keep their yflip bits. */
void SetEffectEnable(ModelCtrl* ctrl, gfx::models::PeraChara::EffectType type, bool enable);

/** Sets the effect parameter (param_0f) of the paper models. */
void SetEffectParam(ModelCtrl* ctrl, f32 param);

}  // namespace pera_model
}  // namespace chr
}  // namespace wld
