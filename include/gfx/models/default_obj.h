#pragma once

// gfx::models::DefaultObj, the model object most of the game shows (RTTI; derived from
// gfx::ModelObj). It holds a g3d model at 0x600 and its animations at 0x7a0. Only the virtual
// slots and the members other areas read are declared so far; their names are invented after
// what the functions do (NAME_PROVENANCE.md).

#include "gfx/anim/anim_set.h"
#include "gfx/model_obj.h"
#include "types.h"

namespace gfx {
namespace models {

class DefaultObj : public ModelObj {
public:
    ~DefaultObj() override;  // 0x7100263c28
    // Releases the model's textures, then ModelObj::destroy (0x7100264778).
    bool destroy() override;
    void calcWorld() override;                                        // 0x7100265514
    void drawShapes(CommandBuffer& buffer, s32 count) override;       // 0x7100266194
    bool collect(element::Manager& manager, CollectType type) const override;  // 0x710026747c
    void calcView(const void* view) override;                         // 0x710026a360
    bool isShapeVisible(s32 shapeIndex) const override;               // 0x710026bd48
    nn::util::MatrixRowMajor4x3fType getShapeMatrix(s32 shapeIndex) const override;  // 0x710026bd90
    const char* getShapeBoneName(s32 shapeIndex) const override;      // 0x710026bdec
    float32x4_t getShapeBoundingSphere(s32 shapeIndex) const override;  // 0x710026be38
    bool isOpaque() const override;                                   // 0x710026cfdc
    u32 getDrawFlags() const override;                                // 0x710026e55c
    s32 getShapeCount() const override;                               // 0x710026e564
    void* getResFile() const override;                                // 0x710026f1c8
    void* getG3dModel() override;                                     // 0x710026f1d0
    // RenderObj's calc and draw (slots 18-19 here, 3 and 7 of the RenderObj vtable).
    void calc() override;                     // 0x7100264828
    void draw(CommandBuffer& buffer) override;  // 0x710026618c (empty)
    // Slot 20 (false here).
    virtual bool isBatched() const { return false; }
    // The per-shape steps of drawShapes, each given the shader type and the shape (slots 21-23).
    virtual void setupShape(CommandBuffer& buffer, ModelShaderType type, s32 shapeIndex);     // 0x71002668bc
    virtual void bindMaterial(CommandBuffer& buffer, ModelShaderType type, s32 shapeIndex);   // 0x7100266adc
    virtual void bindTextures(CommandBuffer& buffer, ModelShaderType type, s32 shapeIndex);   // 0x7100266b08
    // Slot 24 (0x7100266de4).
    virtual void drawShape(CommandBuffer& buffer, ModelShaderType type, s32 shapeIndex);

    u8 pad_5d0[0x7a0 - 0x5d0];
    ModelAnimSet* m_AnimSet;  // 0x7a0: owned (deleted by the destructor)
    u8 pad_7a8[0x938 - 0x7a8];
};

}  // namespace models
}  // namespace gfx
