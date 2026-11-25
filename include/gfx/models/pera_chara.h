#pragma once

// gfx::models::PeraChara (RTTI; derived from gfx::models::DefaultObj): a paper character's model.
// It is drawn batched and binds textures of its own. Only the destructor's members are mapped so
// far; the names are invented (NAME_PROVENANCE.md).

#include <vector>

#include "gfx/models/default_obj.h"
#include "types.h"

namespace gfx {
namespace models {

class PeraChara : public DefaultObj {
public:
    ~PeraChara() override;  // 0x710036fbc0
    void calc() override;   // 0x710036ff40
    // Slot 20 (0x71003709b4).
    bool isBatched() const override { return true; }
    void bindTextures(CommandBuffer& buffer, ModelShaderType type, s32 shapeIndex) override;  // 0x71003704f8

    u8 pad_938[0x950 - 0x938];
    std::vector<std::vector<f32>> m_Tables;  // 0x950: the inner element type is not traced yet (any 4-byte trivial type gives the destructor)
};

}  // namespace models
}  // namespace gfx
