#pragma once

// gfx::DecalComponent (RTTI name, derived from gfx::ModelComponent): the model component that
// receives the decals. Only what the gfx natives call is declared; the names are invented
// (NAME_PROVENANCE.md).

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class DecalComponent : public ModelComponent {
public:
    // One decal of the model (0xe0 bytes; only what the chr natives use is mapped).
    struct Decal {
        u8 pad_0[0x30];
        f32 m_Intensity;  // 0x30 (chr::SetDecalIntensity)
        u8 pad_34[0x60 - 0x34];
        u8 m_Hidden;      // 0x60 (chr::SetDecalVisible)
        u8 pad_61[0xe0 - 0x61];
    };

    // The key of the component in gfx::ModelObj::m_Components.
    static const u16 KIND = 2;

    // Sets how much of `index` applies to the decals tagged `tag`; `filter`, if set, picks the
    // decal kinds the rate is for (0x71003a93f4).
    void setApplyRateWithTag(s32 index, std::string tag, std::function<bool(const std::string&)> filter,
                             f32 rate);
    // Moves the decals to the pass called `pass` (0x71003a95e4; chr::ChangeDecalPass).
    void changePass(std::string_view pass);

    u8 pad_8[0x10 - 0x8];
    std::vector<Decal> m_Decals;                   // 0x10
    std::map<std::string, s32> m_DecalIndices;     // 0x28: m_Decals' index of each decal name
};

}  // namespace gfx
