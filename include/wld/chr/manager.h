#pragma once

// The base of the field's character managers (RTTI wld::chr::Manager; the player, NPC, partner,
// item and map object managers derive from it). Only what the natives use is mapped.

#include <list>

#include "nn/util/util_IntrusiveList.h"
#include "sys/time/manager.h"
#include "types.h"
#include "wld/chr/chr.h"

namespace wld {
namespace cam {
class RoadData;
}
namespace chr {

class Manager {
public:
    // The battle's managers run on the base timer; the field's pass their road camera data.
    Manager()
        : m_Stopped(false), pad_19(0), m_DrawDebugState(false), m_DrawDebugNameState(false), m_DrawDebugName(0) {
        m_Road = reinterpret_cast<cam::RoadData*>(&sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE]);
    }
    explicit Manager(cam::RoadData* road)
        : m_Stopped(false),
          pad_19(0),
          m_DrawDebugState(false),
          m_DrawDebugNameState(false),
          m_DrawDebugName(0),
          m_Road(road) {}
    virtual ~Manager();
    // Slots 2 and 3 (0x710041fd58, 0x710041fddc): the field's update and updateLate call them on
    // every sub-manager.
    virtual void update();
    virtual void updateBefore();
    // Slot 4: unlinks `chr` and deletes it (0x710041fe7c).
    virtual void remove(Chr* chr);
    // Slots 5 and 6: the debug text over the characters, their names (0x710041ffa0) and their
    // states (0x7100420968).
    virtual void drawDebugName();
    virtual void drawDebugState();
    // Slots 7 and 8: whether the debug text is drawn at `pos` (near Mario when the field asks for
    // it; 0x710041fec4) and for `chr` (0x710041ff40).
    virtual bool isDebugDrawRange(const math::Vec3& pos);
    virtual bool isDebugDrawTarget(Chr* chr);

    // The manager's characters that are set up and not being removed (0x7100420840).
    std::list<Chr*> getChrList();

    // The manager's characters, linked through their node at Chr + 0x10.
    nn::util::IntrusiveList<Chr, nn::util::IntrusiveListBaseNodeTraits<Chr>> m_ChrList;  // 0x8
    bool m_Stopped;         // 0x18: update() does nothing
    u8 pad_19;
    bool m_DrawDebugState;      // 0x1a (drawDebugState)
    bool m_DrawDebugNameState;  // 0x1b (drawDebugName: also print State[...])
    s32 m_DrawDebugName;        // 0x1c (drawDebugName, when above 0)
    // 0x20: the field's managers keep their road camera data here (fld::Manager::setup reads it
    // through the base).
    // The battle's managers keep the base timer here instead. Not a union: clang then stores the
    // vtable in every derived destructor, which main does not.
    cam::RoadData* m_Road;
};
static_assert(sizeof(Manager) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_Road) == 0x20, "Manager layout");

// The characters' manager (0x710257a1b0, reached directly).
extern Manager* g_Manager;

}  // namespace chr
}  // namespace wld
