// wld::chr::pera_model::ForEachPeraChara, in a unit of its own.
//
// FAKE (docs/FAKES.md): main has it in pera_model.cpp. With the current object read through
// chr.cpp's out-of-line getter it is small enough that the pre-link compile of pera_model.cpp
// inlines it into SetEffectEnable, and DisableGoldColor (which inlines SetEffectEnable) then has
// no call to it, where main calls it at all 19 sites. Here it is only a declaration to
// SetEffectEnable and SetEffectParam, and still importable (noinline would stop the import, and
// the import keeps unit::Model::setModelFadeModeToOriginalOpacity matched).

#include "wld/chr/pera_model.h"

#include <functional>

#include "util/handle.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"

namespace wld {
namespace chr {
// The model's current render object when it is a paper character, or null (chr.cpp, out of line
// and inlined at link time, as ForEachModel's getters; see docs/FAKES.md).
gfx::models::PeraChara* ForEachPeraCharaGetObj(base::Model* model);

namespace pera_model {

// 0x7100a808c0. The index is size_t so the bound test is the 32-bit `cmp w22, w10` of main.
void ForEachPeraChara(ModelCtrl* ctrl, const std::function<void(gfx::models::PeraChara*)>& func) {
    if (ctrl == nullptr || ctrl->m_ModelKind != 1) {
        return;
    }
    base::Model* model = static_cast<base::Model*>(util::GetHandleObject(ctrl->m_Model));
    s32 current = model->m_CurrentObj;
    for (size_t i = 0; (s32)i < (s32)model->m_Objs.size(); i++) {
        model->m_CurrentObj = i;
        gfx::models::PeraChara* chara = ForEachPeraCharaGetObj(model);
        if (chara != nullptr) {
            func(chara);
        }
    }
    model->m_CurrentObj = current;
}


}  // namespace pera_model
}  // namespace chr
}  // namespace wld
