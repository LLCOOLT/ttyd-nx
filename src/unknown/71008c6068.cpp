// The positions the script gives to the "EXBB_" bounding shapes of a map (0x71008c6068-0x71008c63ec):
// pouch::BoundingShapePositions, kept in the pouch so that they last across map changes.

#include <string.h>

#include <algorithm>

#include "pouch/pouch.h"
#include "math/vector.h"

namespace pouch {

// Whether `shapeName` is one of the shapes the script places ("EXBB_...").
static inline bool IsScriptShape(const char* shapeName) { return strncmp(shapeName, "EXBB_", 4) == 0; }

// Sets the position of shape `shapeName` in map `mapName`, adding an entry for it the first time;
// false for a shape the script does not place.
// 0x71008c6068
bool BoundingShapePositions::set(const char* mapName, const char* shapeName, const math::Vec3& pos) {
    if (!IsScriptShape(shapeName)) {
        return false;
    }
    std::vector<Entry>::iterator it =
        std::find_if(m_Entries.begin(), m_Entries.end(), [mapName, shapeName](const Entry& entry) {
            return strcmp(entry.mapName, mapName) == 0 && strcmp(entry.shapeName, shapeName) == 0;
        });
    if (it != m_Entries.end()) {
        it->pos[0] = pos.get_x();
        it->pos[1] = pos.get_y();
        it->pos[2] = pos.get_z();
    } else {
        Entry entry = {};
        strncpy(entry.mapName, mapName, sizeof(entry.mapName) - 1);
        strncpy(entry.shapeName, shapeName, sizeof(entry.shapeName) - 1);
        entry.pos[0] = pos.get_x();
        entry.pos[1] = pos.get_y();
        entry.pos[2] = pos.get_z();
        m_Entries.push_back(entry);
    }
    return true;
}

// Removes the entry of shape `shapeName` in map `mapName`; false when there is none.
// 0x71008c62c4
bool BoundingShapePositions::unset(const char* mapName, const char* shapeName) {
    if (!IsScriptShape(shapeName)) {
        return false;
    }
    std::vector<Entry>::iterator end =
        std::remove_if(m_Entries.begin(), m_Entries.end(), [mapName, shapeName](const Entry& entry) {
            return strcmp(entry.mapName, mapName) == 0 && strcmp(entry.shapeName, shapeName) == 0;
        });
    if (end == m_Entries.end()) {
        return false;
    }
    m_Entries.erase(end, m_Entries.end());
    return true;
}

}  // namespace pouch
