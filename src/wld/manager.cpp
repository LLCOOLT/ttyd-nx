// wld::Manager, the world (0x71002f1560-0x71002f2f8c): its managers and their globals.

#include "wld/manager.h"

#include "collision/hit/shape_obj_manager.h"
#include "wld/fld/manager.h"
#include "wld/gfx_obj.h"
#include "wld/res/manager.h"

// The globals the initialisation (0x71002f179c, not written yet) fills are defined with it; until
// then data/lto_symbols.txt gives them hidden definitions, so that nothing here assumes them null.

namespace wld {

Manager::~Manager() {
    if (m_Initialized) {
        delete collision::hit::g_ShapeObjManager;
        collision::hit::g_ShapeObjManager = nullptr;
        m_ShapeObjManager = nullptr;
        m_FldManager->finalize();
        delete fld::g_Instance;
        m_FldManager = nullptr;
        fld::g_Instance = nullptr;
        if (m_ResManager->m_Enabled) {
            m_ResManager->m_Enabled = false;
        }
        delete res::g_Manager;
        res::g_Manager = nullptr;
        m_ResManager = nullptr;
        delete g_GfxObj;
        g_GfxObj = nullptr;
        m_GfxObj = nullptr;
        m_Initialized = false;
    }
    m_NodeAlloc.Finalize();
}

// FAKE: see include/wld/res/res.h.
res::ResHandle::~ResHandle() {}

}  // namespace wld
