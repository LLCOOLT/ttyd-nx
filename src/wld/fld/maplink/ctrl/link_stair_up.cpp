// What the links of the stairs up (階段：上り) do (wld::fld::maplink::ctrl::LinkStairUp).

#include "wld/fld/maplink/ctrl/link_stair_up.h"

#include "wld/fld/cases/check_bero.h"
#include "wld/fld/cases/manager.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/res/res_script.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

// FAKE: a second, kept user of the table of GetDefaultExitFunc (as in link_door.cpp).
__attribute__((used)) static const char* DefaultExitFuncUse(s32 type) {
    return GetDefaultExitFunc(type);
}

/** Enters the case that sends the player up the stairs. */
void LinkStairUp::entry(LinkNode* link) {
    cases::EntryData data;
    static cases::Check_Bero s_Check;
    data.m_Check = &s_Check;
    data.m_Flags = cases::Obj::FLG_LOCK;
    data.m_Name = link->nameOrNull();
    data.m_Locate = link->locateOrNull();
    data.m_Func = link->getExitFunc();
    data.m_Type = collision::hit::HIT_PLACE_FOOT;
    as::ScriptHandle script = gmap::g_Manager->getGmap()->m_ScriptRes.getAs<res::ResScript>()->getScript();
    // FAKE: the assignment below sets this pointer again; without this store the compiler shortens the
    // assignment.
    data.m_Script.m_Ptr = script.m_Ptr;
    data.m_Script = script;
    data.m_Callback = ExitByCase;
    g_Manager->m_CasesManager->entry(data);
    const void* arg = data.m_Arg;
    const char* name = data.m_Name;
    const char* func = data.m_Func;
    cases::Obj* obj = g_Manager->m_CasesManager->find(name, arg, func);
    if (obj != nullptr) {
        obj->m_TypeMask |= BERO_HIT_PLACES;
    }
}

LinkStairUp::~LinkStairUp() {}

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
