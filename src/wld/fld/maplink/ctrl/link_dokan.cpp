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

// 0x7100579c20
void LinkDokan::entry(LinkNode* link) {
    cases::Check_Dokan::Param* param = new cases::Check_Dokan::Param();
    param->m_LinkType = link->getType();
    param->m_Direction = link->getDirection();
    strncpy(param->m_Kind, as::string(link->m_Kind.c_str()).c_str(), sizeof(param->m_Kind));
    param->m_Kind[sizeof(param->m_Kind) - 1] = 0;
    cases::EntryData data;
    cases::any_unique any(param);
    static cases::Check_Dokan s_Check;
    data.m_Check = &s_Check;
    data.m_Param = static_cast<cases::any_unique&&>(any);
    data.m_Flags = 0x20;
    data.m_Name = link->nameOrNull();
    data.m_Locate = link->locateOrNull();
    data.m_Func = link->getExitFunc();
    // The hit place: 1 for a sideways pipe, 0 (the feet) for the others.
    data.m_Type = strcmp(param->m_Kind, "土管：横") == 0;
    data.m_Script = gmap::g_Manager->getGmap()->m_ScriptRes.getAs<res::ResScript>()->getScript();
    data.m_Callback = ExitByCase;
    g_Manager->m_CasesManager->entry(data);
}

LinkDokan::~LinkDokan() {}

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
