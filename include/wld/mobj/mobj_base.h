#pragma once

// The base of the field's and the battle's map objects (RTTI wld::mobj::MobjBase, a character).

#include "wld/chr/chr.h"

namespace wld {
namespace mobj {

/** What the map objects of the field and the battle share: a character that is updated once its model is set up. */
class MobjBase : public chr::Chr {
public:
    /** The node of MobjBase in the characters' type tree. */
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<MobjBase, chr::Chr>(); }

    /** A map object without a model yet (setupModel). */
    MobjBase(chr::Owner* owner, void* data) : chr::Chr(owner, data) {}

    /** Chr's updates, which run only once the object is set up (m_UpdateEnabled). */
    void updateModel() override;
    void updateMove() override;
    void updateHit() override;
    /**
     * Names the object, loads the model `modelId` and builds it, once (Mobj::init). `group` and `isAobj`
     * have no effect.
     */
    void setupModel(const char* name, const char* group, const char* modelId, bool isAobj);
};

}  // namespace mobj
}  // namespace wld

// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::mobj::MobjBase, wld::chr::Chr>();
