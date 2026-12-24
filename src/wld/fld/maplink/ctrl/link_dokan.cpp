// What the links of the pipes (土管) do (wld::fld::maplink::ctrl::LinkDokan).

#include "wld/fld/maplink/ctrl/link_dokan.h"

#include <string.h>

#include "as/string.h"
#include "wld/fld/cases/check_dokan.h"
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

/** Enters the case that sends the player down the pipe. */
void LinkDokan::entry(LinkNode* link) {
    cases::Check_Dokan::Param* param = new cases::Check_Dokan::Param();
    param->m_LinkType = link->getType();
    param->m_Direction = link->getDirection();
    {
        as::string kind(link->m_Kind.c_str());
        strncpy(param->m_Kind, kind.c_str(), sizeof(param->m_Kind));
        param->m_Kind[sizeof(param->m_Kind) - 1] = 0;
    }
    cases::EntryData data;
    cases::any_unique any(param);
    static cases::Check_Dokan s_Check;
    data.m_Check = &s_Check;
    data.m_Param = static_cast<cases::any_unique&&>(any);
    data.m_Flags = cases::Obj::FLG_LOCK;
    data.m_Name = link->nameOrNull();
    data.m_Locate = link->locateOrNull();
    data.m_Func = link->getExitFunc();
    // Mario walks into a sideways pipe and stands on the others.
    data.m_Type = strcmp(param->m_Kind, "土管：横") == 0 ? collision::hit::HIT_PLACE_FRONT : collision::hit::HIT_PLACE_FOOT;
    as::ScriptHandle script = gmap::g_Manager->getGmap()->m_ScriptRes.getAs<res::ResScript>()->getScript();
    // FAKE: the assignment below sets this pointer again; without this store the compiler shortens the
    // assignment.
    data.m_Script.m_Ptr = script.m_Ptr;
    data.m_Script = script;
    data.m_Callback = ExitByCase;
    g_Manager->m_CasesManager->entry(data);
}

LinkDokan::~LinkDokan() {}

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
