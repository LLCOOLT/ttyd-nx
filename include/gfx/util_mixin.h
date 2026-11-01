#pragma once

// gfx::UtilMixin (RTTI name): a private base of many render objects and model components (RTTI:
// `gfx::VatComponent : gfx::ModelComponent, private gfx::UtilMixin`) that holds the finalizer
// for the graphics objects they create. Member names are invented (NAME_PROVENANCE.md).

#include "gfx/finalizer.h"

namespace gfx {

class UtilMixin {
protected:
    Finalizer m_Finalizer;  // 0x00
};

}  // namespace gfx
