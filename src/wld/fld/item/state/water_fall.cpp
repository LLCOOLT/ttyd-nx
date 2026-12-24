// A field item's WaterFall state (wld::fld::item::state::WaterFall).

#include "wld/fld/item/state.h"

#include <cmath>

#include "eft/manager.h"
#include "math/vector.h"
#include "sys/system.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

WaterFall::WaterFall(const char* name, s32 id) : ItemState(name, id), m_StartY(0.0f) {}

/** The item falls into the water with a splash. */
void WaterFall::enter(Item* item) {
    item->setCheckMapWaterSurface(true);
    m_StartY = item->m_Position.get_y();
    eft::g_Manager->entryByMap("Eff_CMN_FLD_Water_Drop", math::Vec3(item->m_Position),
                               nn::util::Vector3f::ConstantZero, 1.0f, false);
}

/** The item sinks and is removed after five units. */
void WaterFall::update(Item* item) {
    if ((sys::GetActiveSystemFlags() & item->m_SystemFlag) != 0) {
        return;
    }
    item->moveForward();
    if (std::fabs(item->m_Position.get_y() - m_StartY) > 5.0f) {
        item->m_StatusFlags |= chr::STATUS_REMOVABLE;
    }
}

void WaterFall::postCollision(Item* item) {}

/** The item no longer looks for water. */
void WaterFall::exit(Item* item) {
    item->setCheckMapWaterSurface(false);
}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
