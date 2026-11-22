#pragma once

// gfx::DecalComponent (RTTI name, derived from gfx::ModelComponent): the model component that
// receives the decals. Only what the gfx natives call is declared; the names are invented
// (NAME_PROVENANCE.md).

#include <functional>
#include <string>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class DecalComponent : public ModelComponent {
public:
    // The key of the component in gfx::ModelObj::m_Components.
    static const u16 KIND = 2;

    // Sets how much of `index` applies to the decals tagged `tag`; `filter`, if set, picks the
    // decal kinds the rate is for (0x71003a93f4).
    void setApplyRateWithTag(s32 index, std::string tag, std::function<bool(const std::string&)> filter,
                             f32 rate);
};

}  // namespace gfx
