// What the links of the stairs down (階段：下り) do (wld::fld::maplink::ctrl::LinkStairDown).

#include "wld/fld/maplink/ctrl/link_stair_down.h"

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

// The places of a character's hit that the link's case answers to (as a bero's).
static const u32 BERO_HIT_PLACES = 0x1200c03;

// FAKE: a second, kept user of GetDefaultExitFunc's switch table (as in link_door.cpp).
__attribute__((used)) static const char* DefaultExitFuncUse(s32 type) { return GetDefaultExitFunc(type); }

// 0x710057ad14
void LinkStairDown::entry(LinkNode* link) {
    cases::EntryData data;
    static cases::Check_Bero s_Check;
    data.m_Check = &s_Check;
    data.m_Flags = 0x20;
    data.m_Name = link->nameOrNull();
    data.m_Locate = link->locateOrNull();
    data.m_Func = link->getExitFunc();
    data.m_Type = 0;
    as::ScriptHandle script = gmap::g_Manager->getGmap()->m_ScriptRes.getAs<res::ResScript>()->getScript();
    // FAKE: dead store of the cached pointer before the assignment.
    data.m_Script.m_Ptr = script.m_Ptr;
    data.m_Script = script;
    data.m_Callback = ExitByCase;
    g_Manager->m_CasesManager->entry(data);
    // The search keys read into locals, the argument first (main's reload order after entry()).
    const void* arg = data.m_Arg;
    const char* name = data.m_Name;
    const char* func = data.m_Func;
    cases::Obj* obj = g_Manager->m_CasesManager->find(name, arg, func);
    if (obj != nullptr) {
        obj->m_TypeMask |= BERO_HIT_PLACES;
    }
}

LinkStairDown::~LinkStairDown() {}

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
