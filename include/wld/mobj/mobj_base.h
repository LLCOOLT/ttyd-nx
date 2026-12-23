#pragma once

// The base of the field's and the battle's map objects (RTTI wld::mobj::MobjBase, a character).
// Only its node in the characters' type tree is mapped.

#include "wld/chr/chr.h"

namespace wld {
namespace mobj {

class MobjBase : public chr::Chr {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<MobjBase, chr::Chr>(); }

    // Inlined into the field's and the battle's map object constructors (no model data).
    MobjBase(chr::Owner* owner, void* data) : chr::Chr(owner, data) {}

    // The base updates run only while m_UpdateEnabled is set (0x71005135dc, 0x71005135ec,
    // 0x71005135fc).
    void updateChildren() override;
    void updateMove() override;
    void updateHit() override;
    // Names the object and loads the model `modelId` once (Mobj::init; 0x710051360c).
    // `isAobj` is passed on to data::FindModelMobj.
    void setupModel(const char* name, const char* group, const char* modelId, bool isAobj);
};

}  // namespace mobj
}  // namespace wld

// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::mobj::MobjBase, wld::chr::Chr>();
