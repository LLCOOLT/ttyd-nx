#pragma once

// scene::scenes::E_StaffCredit (RTTI name): the staff credits.

#include "scene/scene.h"

namespace scene {
namespace scenes {

class E_StaffCredit : public Scene {
public:
    // Not decompiled yet (inlined into Create).
    explicit E_StaffCredit(Manager* manager);
    // Not decompiled yet (0x71008c5204).
    ~E_StaffCredit() override;
    // Not decompiled yet (0x71008c55d8).
    bool exec() override;

    // Creates the scene under the scene manager (0x71008c5f44). Not decompiled yet.
    static Scene* Create(Manager* manager, const char* name);

    u64 pad_68;
    ScriptThread m_Thread;
};

}  // namespace scenes
}  // namespace scene
