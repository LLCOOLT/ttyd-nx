#pragma once

// scene::scenes::A_Logo (RTTI name): the logo scene before the title.

#include "scene/scene.h"

namespace scene {
namespace scenes {

class A_Logo : public Scene {
public:
    // Not decompiled yet (inlined into Create).
    explicit A_Logo(Manager* manager);
    // Not decompiled yet (0x71003fba88).
    ~A_Logo() override;
    // Not decompiled yet (0x71003fbb80).
    bool exec() override;

    // Creates the scene under the scene manager (0x71003fc464). Not decompiled yet.
    static Scene* Create(Manager* manager, const char* name);
};

}  // namespace scenes
}  // namespace scene
