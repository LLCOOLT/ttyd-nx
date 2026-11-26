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
    // Starts the game, waits for the field to ask to leave, ends the game and moves on to the
    // game over, the title or the staff credits (0x710064fdb8).
    bool exec() override;

    // The steps of exec().
    enum Step {
        STEP_INIT = 0,
        STEP_START = 1,
        STEP_PLAY = 2,
        STEP_END = 1000,       // the fade out is done: end the battle
        STEP_EXIT_MAP = 1001,  // the scripts are built: leave the map
        STEP_NEXT = 1002,      // pick the next scene
        STEP_RESTART = 1003,   // nothing to go to: stay
        STEP_GAME_OVER = 1004,
        STEP_TITLE = 1005,
        STEP_STAFF_CREDIT = 1006,
    };

    // Creates the scene under the scene manager (0x7100650184).
    static Scene* Create(Manager* manager, const char* name);
};

// The map and entrance the game starts on (0x71025a0920, 0x71025a0a20).
extern char g_MapId[0x100];
extern char g_LinkId[0x100];

}  // namespace scenes
}  // namespace scene
