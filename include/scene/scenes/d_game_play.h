#pragma once

// scene::scenes::D_GamePlay (RTTI name): the scene that runs the field and battles.

#include "scene/scene.h"

namespace scene {
namespace scenes {

class D_GamePlay : public Scene {
public:
    // Reads the map and entrance to start from the scene parameters ("mapId", "linkId"),
    // defaulting to aaa_00. Not decompiled yet (inlined into Create).
    explicit D_GamePlay(Manager* manager);
    ~D_GamePlay() override;
    // Not decompiled yet (0x710064fdb8).
    bool exec() override;

    // Creates the scene under the scene manager (0x7100650184). Not decompiled yet.
    static Scene* Create(Manager* manager, const char* name);
};

}  // namespace scenes
}  // namespace scene
