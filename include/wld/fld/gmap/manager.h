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

/** The manager of the loaded map's model. */
class Manager : public chr::Manager {
public:
    explicit Manager(cam::RoadData* road) : chr::Manager(road) {}
    ~Manager() override; 
    /** The map of the field. */
    Gmap* getGmap();
    /** Creates the field's map `name` from the data table's entry `dataName`. */
    GmapHandle create(const char* name, const char* dataName);
    /** The map called `name`, or null. */
    Gmap* find(const char* name);

};

/** The map called `name`. */
GmapHandle GetHandle(const char* name, GmapHandle owner);

// The map manager, while a field is loaded.
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace gmap
}  // namespace fld
}  // namespace wld
