#pragma once

// scene::scenes::D_GamePlay (RTTI name): the scene that runs the field and battles.

#include "scene/scene.h"

namespace scene {
namespace scenes {

class D_GamePlay : public Scene {
public:
    // Reads the map and entrance to start from the scene parameters ("mapId", "linkId"),
    // defaulting to aaa_00 (inlined into Create).
    explicit D_GamePlay(Manager* manager);
    // Ends the game the scene ran (0x710064fbd0).
    ~D_GamePlay() override;
    // Not decompiled yet (0x710064fdb8).
    bool exec() override;

    // Creates the scene under the scene manager (0x7100650184).
    static Scene* Create(Manager* manager, const char* name);
};

// The map and entrance the game starts on (0x71025a0920, 0x71025a0a20).
extern char g_MapId[0x100];
extern char g_LinkId[0x100];

}  // namespace scenes
}  // namespace scene
