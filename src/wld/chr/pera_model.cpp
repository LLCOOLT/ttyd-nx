// wld::chr::pera_model: the effects of a character's paper models.

#include "wld/chr/pera_model.h"

#include <typeinfo>
#include <vector>

#include "util/handle.h"

namespace wld {
namespace chr {
namespace pera_model {

namespace {

// A render object of a model set with its dynamic type (the class is not mapped).
struct TypedObj {
    void* object;                // 0x0
    const std::type_info* type;  // 0x8
};

// The model set a ModelCtrl's handle names (the class is not mapped; only what this reads).
struct ModelSetView {
    u8 pad_0[0xf8];
    s32 currentObj;                // 0xf8: the render object in use
    u8 pad_fc[0x100 - 0xfc];
    std::vector<TypedObj*> objs;   // 0x100
};

// The part of a ModelCtrl this reads (FIXME: ModelCtrl in wld/chr/chr.h maps only 0x18 bytes).
struct ModelCtrlView {
    u8 pad_0[0x90];
    util::HandleBase modelSet;  // 0x90
    s32 state;                  // 0xb0: 1 once the models are loaded
};

const s32 MODEL_CTRL_READY = 1;

}  // namespace

// 0x7100a7fed0
void ForEachPeraChara(ModelCtrl* ctrl, const std::function<void(gfx::models::PeraChara*)>& func) {
    const ModelCtrlView* view = reinterpret_cast<const ModelCtrlView*>(ctrl);
    if (view == nullptr || view->state != MODEL_CTRL_READY) {
        return;
    }
    ModelSetView* set = reinterpret_cast<ModelSetView*>(view->modelSet.get());
    s32 saved = set->currentObj;
    for (s32 i = 0; i < static_cast<s32>(set->objs.size()); i++) {
        set->currentObj = i;
        if (set->objs.empty()) {
            continue;
        }
        TypedObj* obj = set->objs[i];
        gfx::models::PeraChara* chara = static_cast<gfx::models::PeraChara*>(obj->object);
        if (*obj->type == typeid(gfx::models::PeraChara) && chara != nullptr) {
            func(chara);
        }
    }
    set->currentObj = saved;
}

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
