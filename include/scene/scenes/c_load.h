#pragma once

// scene::scenes::C_Load (RTTI name): the file select (load) scene.

#include "scene/scene.h"

namespace scene {
namespace scenes {

class C_Load : public Scene {
public:
    // Not decompiled yet (inlined into Create).
    explicit C_Load(Manager* manager);
    // Not decompiled yet (0x7100a1aea4).
    ~C_Load() override;
    // Not decompiled yet (0x7100a1b304).
    bool exec() override;

    // Creates the scene under the scene manager (0x7100a21ce8). Not decompiled yet.
    static Scene* Create(Manager* manager, const char* name);
};

}  // namespace scenes
}  // namespace scene
