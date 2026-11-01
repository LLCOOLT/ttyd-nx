#pragma once

// gfx::post::Dof, the depth of field pass, and gfx::post::EventDof, the one the events drive (RTTI
// names). Only the parameters are decompiled so far; their names come from the property set
// ("dof"), the rest of the members are not mapped yet.

#include "gfx/screen_space_obj.h"

namespace gfx {
namespace post {

class Dof : public ScreenSpaceObj {
public:
    // The "dof" parameters (0x7100913664).
    void exchangeParams(ParamArchive& archive) override;

    u8 pad_614[0x8b8 - 0x614];
    f32 m_NearStart;              // 0x8b8
    f32 m_NearEnd;                // 0x8bc
    f32 m_FarStart;               // 0x8c0
    f32 m_FarEnd;                 // 0x8c4
    f32 m_BlurSize;               // 0x8c8
    bool m_OnlyFarOptimization;   // 0x8cc
};

class EventDof : public Dof {
public:
    // Exchanges nothing (0x71009138d8).
    void exchangeParams(ParamArchive& archive) override;
};

}  // namespace post
}  // namespace gfx
