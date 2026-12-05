#pragma once

// The effects of a character's paper models (wld::chr::pera_model, named after the lambdas of
// its functions).

#include <functional>

#include "gfx/models/pera_chara.h"
#include "types.h"

namespace wld {
namespace chr {

// FIXME: the lambdas' mangled names call the object at Chr + 0x740 wld::chr::ModelCtrl; it is
// mapped as ModelLoads (wld/chr/chr.h). The functions below take that type, as in the mangled
// names; the overloads taking ModelLoads are the ones the callers use.
class ModelCtrl;
class ModelLoads;

namespace pera_model {

// Calls `func` with each render object of the control's model that is a paper character
// (0x7100a7fed0).
void ForEachPeraChara(ModelCtrl* ctrl, const std::function<void(gfx::models::PeraChara*)>& func);

// Switches effect `type` of the paper models on or off, except on the models that keep their
// yflip bits (the lambda is 0x7100a800a4; main
// reaches it through the callers, which ThinLTO inlines it into).
void SetEffectEnable(ModelCtrl* ctrl, gfx::models::PeraChara::EffectType type, bool enable);
inline void SetEffectEnable(ModelLoads* loads, gfx::models::PeraChara::EffectType type, bool enable) {
    SetEffectEnable(reinterpret_cast<ModelCtrl*>(loads), type, enable);
}

// Sets the effect parameter (param_0f) of the paper models (the lambda is
// 0x7100a801b0).
void SetEffectParam(ModelCtrl* ctrl, f32 param);
inline void SetEffectParam(ModelLoads* loads, f32 param) {
    SetEffectParam(reinterpret_cast<ModelCtrl*>(loads), param);
}

}  // namespace pera_model
}  // namespace chr
}  // namespace wld
