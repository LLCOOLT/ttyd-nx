// wld::chr::pera_model::ForEachPeraChara, for pera_model.cpp.
//
// FAKE: it is in a file of its own, so that pera_model.cpp's functions call it as in the original.

#include "wld/chr/pera_model.h"

#include <functional>

#include "util/handle.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"

namespace wld {
namespace chr {
/** The model's current render object when it is a paper character, or null (chr.cpp). */
gfx::models::PeraChara* ForEachPeraCharaGetObj(base::Model* model);

namespace pera_model {

void ForEachPeraChara(ModelCtrl* ctrl, const std::function<void(gfx::models::PeraChara*)>& func) {
    if (ctrl == nullptr || ctrl->m_ModelKind != ModelCtrl::KIND_PAPER) {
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
