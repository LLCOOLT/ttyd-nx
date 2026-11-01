#pragma once

// gfx::models::EffectModelObj, the model object an eft::ModelEmitter shows (RTTI; derived from
// gfx::models::DefaultObj). Its functions are in the effect library's units (constructor
// 0x710092f698, deleting destructor 0x7100930a8c); the member name is invented
// (NAME_PROVENANCE.md).

#include "gfx/models/default_obj.h"

namespace eft {
class ModelEmitter;
}

namespace gfx {
namespace models {

class EffectModelObj : public DefaultObj {
public:
    // Slots 4, 18 and 19 are empty overrides (0x7100930ad0, 0x7100930ad4, 0x7100930ad8).
    void calcWorld() override {}
    void calc() override {}
    void draw(CommandBuffer& buffer) override {}

    eft::ModelEmitter* m_Emitter;  // 0x938: the emitter showing the model
};

}  // namespace models
}  // namespace gfx
