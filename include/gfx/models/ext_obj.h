#pragma once

// gfx::models::ExtObj (RTTI; derived from gfx::models::DefaultObj): a model that is also drawn
// as instances (one constant buffer of matrices per instance set) and with extra shader passes
// of its own. Only what collect's lambdas use is mapped so far; the names are invented
// (NAME_PROVENANCE.md).

#include <vector>

#include "gfx/models/default_obj.h"
#include "types.h"

namespace gfx {

class UniformBuffer;

namespace models {

class ExtObj : public DefaultObj {
public:
    // A set of instances of the model (0x90 bytes).
    struct InstanceSet {
        u8 pad_0[0x8];
        UniformBuffer* m_Matrices;  // 0x08: one 0x40-byte matrix per instance
        u8 pad_10[0x4c - 0x10];
        s32 m_First;                // 0x4c: the first instance of the set in m_Matrices
        s32 m_Count;                // 0x50
        u8 pad_54[0x90 - 0x54];
    };

    ~ExtObj() override;  // 0x7100940260

    // Adds the model's elements: the normal draw, one element per visible instance and shape,
    // and the extra passes (0x7100941844).
    bool collect(element::Manager& manager, CollectType type) const override;
    void draw(CommandBuffer& buffer) override;  // 0x710094216c

    // Draws every shape with shader `shaderType` (0x7100942cc4).
    void drawShapes(CommandBuffer& buffer, ModelShaderType shaderType) const;
    // Draws shape `shapeIndex` of instance `index` of `set` (0x7100943074).
    void drawInstance(CommandBuffer& buffer, s32 shapeIndex, const InstanceSet* set, s32 index) const;

    u8 pad_938[0xa28 - 0x938];
    std::vector<InstanceSet> m_InstanceSets;  // 0xa28
};

}  // namespace models
}  // namespace gfx
