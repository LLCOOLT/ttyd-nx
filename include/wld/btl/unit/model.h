#pragma once

// The model of a battle unit's part (RTTI wld::btl::unit::Model, a wld::chr::Chr), and the handle
// a part keeps to it (RTTI wld::btl::unit::ModelHandle). Their members are not mapped yet.

#include "wld/chr/chr.h"
#include "wld/handle.h"

namespace wld {
namespace btl {
namespace unit {

class Model : public chr::Chr {
public:
    virtual ~Model();

    // Textures of the material `material` (btl::unit::Set*TextureForBattle; 0x71007a1bbc onward).
    void setBakeFadeSrcTexture(const char* material, const char* texture);  // 0x71007a1bbc
    void setBakeFadeDstTexture(const char* material, const char* texture);  // 0x71007a1dac
    void setDetailTexture(const char* material, const char* texture);       // 0x71007a1f9c
};

class ModelHandle : public Handle<Model> {
public:
    // The script's ModelHandle::opAssign (0x710065a2dc, member-wise).
    // FAKE: only declared, with hidden visibility, until it is written (the registration takes
    // its address with adrp/add).
    __attribute__((visibility("hidden"))) ModelHandle& operator=(const ModelHandle& other);
};

}  // namespace unit
}  // namespace btl
}  // namespace wld
