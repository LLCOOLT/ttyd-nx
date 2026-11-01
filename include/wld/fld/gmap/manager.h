#pragma once

// The field map's manager (RTTI wld::fld::gmap::Manager, a wld::chr::Manager).

#include "types.h"
#include "wld/chr/manager.h"
#include "wld/fld/gmap/gmap.h"

namespace wld {
namespace fld {
namespace gmap {

class Manager : public chr::Manager {
public:
    // The map of the field (0x71005157dc).
    Gmap* getGmap();
};

// The map manager, while a field is loaded (0x7102578e58).
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace gmap
}  // namespace fld
}  // namespace wld
