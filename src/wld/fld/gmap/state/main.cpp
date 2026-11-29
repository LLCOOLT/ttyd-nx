// The field map's Main state (wld::fld::gmap::state::Main).

#include "wld/fld/gmap/state.h"
#include "wld/res/manager.h"
#include "wld/res/res_model.h"

namespace wld {
namespace fld {
namespace gmap {
namespace state {

Main::Main(const char* name, GmapStateId id) : State(name, id) {}

void Main::enter(Gmap* gmap) {}

void Main::update(Gmap* gmap) {}

void Main::postCollision(Gmap* gmap) {}

void Main::exit(Gmap* gmap) {}

// The Prepare state's enter and update follow Main's methods in the game (its other methods are
// in prepare.cpp).

// 0x71005138c0
void Prepare::enter(Gmap* gmap) {
    gmap->m_Preparing = true;
    gmap->m_ActionScripts.run(0, 0x10);
    // Starts the loads of the extra model files still to be read.
    std::vector<chr::ModelSet::Load>& loads = gmap->m_ModelLoads.m_Set->loads;
    for (chr::ModelSet::Load& load : loads) {
        if (load.extra.loadNow) {
            load.extra.handle = res::g_ResManager->load<res::ResModel>(load.extra.name.c_str());
        }
    }
}

// 0x7100513974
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
