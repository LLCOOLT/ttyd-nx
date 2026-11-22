#pragma once

// gfx::ModelReflectionComponent (RTTI name), a model component, and what its copies share,
// gfx::ModelReflectionCtrl (RTTI: the shared pointer's control block). Only the members the
// destructor finalizes are mapped.

#include <memory>

#include "gfx/finalizer.h"
#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class ModelReflectionCtrl {
public:
    Finalizer m_Finalizer;  // 0x00
};

class ModelReflectionComponent : public ModelComponent {
public:
    ~ModelReflectionComponent() override;  // 0x7100a8aa10

    Finalizer m_Finalizer;                        // 0x08
    std::shared_ptr<ModelReflectionCtrl> m_Ctrl;  // 0x20
};

}  // namespace gfx
