// The field map's Main state (wld::fld::gmap::state::Main).

#include "wld/fld/gmap/state.h"
#include "wld/fld/constants.h"
#include "wld/res/manager.h"
#include "wld/res/res_model.h"

namespace wld {
namespace fld {
namespace gmap {
namespace state {

Main::Main(const char* name, GmapStateId id) : GmapState(name, id) {}

void Main::enter(Gmap* gmap) {}

void Main::update(Gmap* gmap) {}

void Main::postCollision(Gmap* gmap) {}

void Main::exit(Gmap* gmap) {}

// The Prepare state's enter and update follow Main's methods in the game (its other methods are
// in prepare.cpp).

void Prepare::enter(Gmap* gmap) {
    gmap->m_Preparing = true;
    gmap->m_ActionScripts.run(GMAP_ACTION_PREPARE, RUN_CTRL_FIELD_ENV);
    // Starts the loads of the extra model files still to be read.
    std::vector<chr::ModelSet::Load>& loads = gmap->m_ModelLoads.m_Set->loads;
    for (chr::ModelSet::Load& load : loads) {
        if (load.extra.loadNow) {
            // The fields are read before any is stored (the assignment operator interleaves them).
            res::ResHandle handle = res::g_ResManager->load<res::ResModel>(load.extra.name.c_str());
            u64 serial = handle.m_Serial;
            u32 index = handle.m_Index;
            u32 type = handle.m_Type;
            util::HandlePtr* object = handle.m_Object;
            load.extra.handle.m_Serial = serial;
            load.extra.handle.m_Index = index;
            load.extra.handle.m_Type = type;
            load.extra.handle.m_Object = object;
        }
    }
}

/**
 * Once the "prepare" script is over and the extra textures are loaded, copies them into the model and starts
 * the map.
 */
void Prepare::update(Gmap* gmap) {
    if (gmap->m_ActionScripts.isBusy()) {
        return;
    }
    std::vector<chr::ModelSet::Load>& loads = gmap->m_ModelLoads.m_Set->loads;
    for (chr::ModelSet::Load& load : loads) {
        if (!load.extra.loadNow) {
            continue;
        }
        // Waits for every file whose load was started.
        for (chr::ModelSet::Load& waited : loads) {
            if (waited.extra.loadNow) {
                res::Res* res = waited.extra.handle.get();
                if (res != nullptr && !res->isLoaded()) {
                    return;
                }
            }
        }
        break;
    }
    gmap->m_ModelLoads.m_Set->copyExtraTextures(gmap->m_ModelLoads.m_Model.get());
    gmap->m_Preparing = false;
}

}  // namespace state
}  // namespace gmap
}  // namespace fld
}  // namespace wld
