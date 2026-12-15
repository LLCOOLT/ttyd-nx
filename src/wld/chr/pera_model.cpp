// wld::chr::pera_model: the effects of a character's paper models.

#include "wld/chr/pera_model.h"

#include <typeinfo>
#include <vector>

#include "util/handle.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"

namespace wld {
namespace chr {
namespace pera_model {

// FAKE: always_inline (docs/FAKES.md): main has no out-of-line copy and inlines it at every call
// site (BTLUNIT::disp has six), which ThinLTO does not do on its own.
__attribute__((always_inline)) void SetEffectEnable(ModelCtrl* ctrl, gfx::models::PeraChara::EffectType type, bool enable) {
    s32 index = type;
    u8 on = enable;
    ForEachPeraChara(ctrl, [index, on](gfx::models::PeraChara* chara) {
        if (!chara->m_KeepsYFlipBits) {
            chara->m_YFlipBits[index] = on != 0;
        }
    });
}

void SetEffectParam(ModelCtrl* ctrl, f32 param) {
    ForEachPeraChara(ctrl, [param](gfx::models::PeraChara* chara) { chara->m_Param0f = param; });
}

}  // namespace pera_model
}  // namespace chr
}  // namespace wld
