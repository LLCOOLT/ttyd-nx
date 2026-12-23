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
static_assert(offsetof(ModelReflectionRect, m_ImageSlot) == 0x130, "ModelReflectionRect layout");
struct ModelReflectionSource {
    void* pad_00;
    ModelReflectionRect* m_Rect;  // 0x08
};
static_assert(sizeof(ModelReflectionSource) == 0x10, "ModelReflectionSource layout");
static_assert(offsetof(ModelReflectionSource, m_Rect) == 0x8, "ModelReflectionSource layout");

class ModelReflectionCtrl {
public:
    ModelReflectionCtrl() {
        float32x4_t* rows = reinterpret_cast<float32x4_t*>(m_ScreenMatrix);
        rows[0] = float32x4_t{1.0f, 0.0f, 0.0f, 0.0f};
        rows[1] = float32x4_t{0.0f, 1.0f, 0.0f, 0.0f};
        rows[2] = float32x4_t{0.0f, 0.0f, 1.0f, 0.0f};
        rows[3] = float32x4_t{0.0f, 0.0f, 0.0f, 0.0f};
    }
    ~ModelReflectionCtrl() { m_Finalizer.finalize(); }

    // What ModelReflectionComponent::attach is given (only the source is read).
    struct InitArg {
        // Not read by attach; Party::init passes 1, 1, 1.0, 1.0 and null (names provisional).
        s32 m_Counts[2];  // 0x00
        f32 m_Scale[2];   // 0x08
        void* m_Target;   // 0x10
        const ModelReflectionSource* m_Source;  // 0x18
    };

    Finalizer m_Finalizer;                            // 0x00
    const ModelReflectionSource* m_Source = nullptr;  // 0x18
    // 0 fits the rectangle to the model's bounds every frame.
    s32 m_FitMode = 1;                                // 0x20
    u8 pad_24[0x30 - 0x24];
    // The model's world matrix in the screen rectangle (calc).
    alignas(16) f32 m_ScreenMatrix[4][4];  // 0x30
    s32 m_UpdatedFrame = 0;                           // 0x70: the frame counter of the last calc
    s32 m_Reserved74 = 0;                             // 0x74: cleared by the constructor, not used
    s32 m_Reserved78 = 0;                             // 0x78
    u8 pad_7c[0x80 - 0x7c];
    util::TextureSet m_Target;                        // 0x80
    bool m_Enable = false;                            // 0x118
};
static_assert(sizeof(ModelReflectionCtrl) == 0x120, "ModelReflectionCtrl layout");
static_assert(offsetof(ModelReflectionCtrl, m_Enable) == 0x118, "ModelReflectionCtrl layout");
static_assert(offsetof(ModelReflectionCtrl::InitArg, m_Source) == 0x18, "ModelReflectionCtrl::InitArg layout");

class ModelReflectionComponent : public ModelComponent {
public:
    static const u16 KIND = 8;

    // FAKE: defaulted out of line in src/gfx/model_reflection_component.cpp: an implicit inline
    // constructor gives Party::init's unit an available_externally vtable.
    ModelReflectionComponent();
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
static_assert(sizeof(ModelReflectionComponent) == 0x38, "ModelReflectionComponent layout");
static_assert(offsetof(ModelReflectionComponent, m_Finalizer) == 0x8, "ModelReflectionComponent layout");
static_assert(offsetof(ModelReflectionComponent, m_Model) == 0x30, "ModelReflectionComponent layout");

}  // namespace gfx
