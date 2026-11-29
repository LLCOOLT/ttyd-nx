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

// The places of a character's hit that the link's case answers to (as a bero's).
static const u32 BERO_HIT_PLACES = 0x1200c03;

// 0x710057b064
void LinkStairUp::entry(LinkNode* link) {
    cases::EntryData data;
    static cases::Check_Bero s_Check;
    data.m_Check = &s_Check;
    data.m_Flags = 0x20;
    data.m_Name = link->nameOrNull();
    data.m_Locate = link->locateOrNull();
    data.m_Func = link->getExitFunc();
    data.m_Type = 0;
    data.m_Script = gmap::g_Manager->getGmap()->m_ScriptRes.getAs<res::ResScript>()->getScript();
    data.m_Callback = ExitByCase;
    g_Manager->m_CasesManager->entry(data);
    cases::Obj* obj = g_Manager->m_CasesManager->find(data.m_Name, data.m_Arg, data.m_Func);
    if (obj != nullptr) {
        obj->m_TypeMask |= BERO_HIT_PLACES;
    }
}

LinkStairUp::~LinkStairUp() {}

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
