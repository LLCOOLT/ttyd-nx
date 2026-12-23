#pragma once

// The field map's manager (RTTI wld::fld::gmap::Manager, a wld::chr::Manager).

#include "types.h"
#include "wld/chr/manager.h"
#include "wld/fld/gmap/gmap.h"

namespace wld {
namespace cam {
class RoadData;
}  // namespace cam
namespace fld {
namespace gmap {

class Manager : public chr::Manager {
public:
    explicit Manager(cam::RoadData* road) : chr::Manager(road) {}
    ~Manager() override;  // 0x7100515558 (deleting 0x710051555c)
    // The map of the field (0x71005157dc).
    Gmap* getGmap();
    // Creates the field's map `name` from the data table's entry `dataName` (0x710051569c).
    GmapHandle create(const char* name, const char* dataName);
    // The map called `name`, or null (0x7100515584).
    Gmap* find(const char* name);

};

// The map called `name` (0x71003f8600).
GmapHandle GetHandle(const char* name, GmapHandle owner);

// The map manager, while a field is loaded (0x7102578e58).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace gmap
}  // namespace fld
}  // namespace wld
