#pragma once

// gfx::ModelReflectionComponent (RTTI name), a model component, and what its copies share,
// gfx::ModelReflectionCtrl (RTTI: the shared pointer's control block). Only the members the
// destructor finalizes are mapped.

#include <memory>

#include "gfx/finalizer.h"
#include "gfx/model_component.h"
#include "gfx/uniform_buffer.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "types.h"

namespace gfx {

namespace models {
class DefaultObj;
}

// The screen rectangle a reflection is fitted to by default (only its scale and offset are
// mapped; the owner's object, from wld::fld::party::Party::init and player::Player::init).
struct ModelReflectionRect {
    u8 pad_00[0x38];
    f32 m_Scale[2];   // 0x38
    f32 m_Offset[2];  // 0x40
    u8 pad_48[0x130 - 0x48];
    // The texture of the reflection (ReflectionObj::calc gives it to the rays), invalid while
    // there is none.
    nn::gfx::DescriptorSlot m_ImageSlot;  // 0x130
};
struct ModelReflectionSource {
    void* pad_00;
    ModelReflectionRect* m_Rect;  // 0x08
};

class ModelReflectionCtrl {
public:
    ~ModelReflectionCtrl() { m_Finalizer.finalize(); }

    // What ModelReflectionComponent::attach is given (only the source is read).
    struct InitArg {
        u8 pad_00[0x18];
        const ModelReflectionSource* m_Source;  // 0x18
    };

    Finalizer m_Finalizer;                            // 0x00
    const ModelReflectionSource* m_Source = nullptr;  // 0x18
    // 0 fits the rectangle to the model's bounds every frame.
    s32 m_FitMode = 1;                                // 0x20
    u8 pad_24[0x30 - 0x24];
    // The model's world matrix in the screen rectangle (calc).
    alignas(16) f32 m_ScreenMatrix[4][4] = {{1.0f}, {0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}, {}};  // 0x30
    s32 m_UpdatedFrame = 0;                           // 0x70: the frame counter of the last calc
    u8 pad_74[0x80 - 0x74];
    util::TextureSet m_Target;                        // 0x80
    bool m_Enable = false;                            // 0x118
};

class ModelReflectionComponent : public ModelComponent {
public:
    static const u16 KIND = 8;

    ~ModelReflectionComponent() override;  // 0x7100a8aa10

    // Binds the component to `model`, sharing `source`'s settings or making new ones from `arg`
    // (0x7100a8ad30; Party::init and Player::init).
    void attach(models::DefaultObj* model, const ModelReflectionComponent* source,
                const ModelReflectionCtrl::InitArg& arg);
    // Fits the screen matrix to the model once a frame (slot 2, 0x7100a8aea8).
    void calc() override;

    Finalizer m_Finalizer;                        // 0x08
    std::shared_ptr<ModelReflectionCtrl> m_Ctrl;  // 0x20
    models::DefaultObj* m_Model = nullptr;        // 0x30
};

}  // namespace gfx
