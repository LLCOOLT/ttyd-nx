// What the links of the doors (ドア) do (wld::fld::maplink::ctrl::LinkDoor).

#include "wld/fld/maplink/ctrl/link_door.h"

#include "as/context.h"
#include "wld/fld/cases/check_door.h"
#include "wld/fld/cases/manager.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/res/res_script.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

// The hit place of a character that the case of a door answers to.
static const s32 DOOR_HIT_TYPE = 0xd;

// 0x710057a0a0
void LinkDoor::entry(LinkNode* link) {
    cases::Check_Door::Param* param = new cases::Check_Door::Param();
    cases::EntryData data;
    cases::any_unique any(param);
    static cases::Check_Door s_Check;
    data.m_Check = &s_Check;
    data.m_Param = static_cast<cases::any_unique&&>(any);
    data.m_Flags = 0x20;
    data.m_Name = link->nameOrNull();
    data.m_Locate = link->locateOrNull();
    data.m_Func = link->getExitFunc();
    data.m_Type = DOOR_HIT_TYPE;
    data.m_Script = gmap::g_Manager->getGmap()->m_ScriptRes.getAs<res::ResScript>()->getScript();
    data.m_Callback = ExitByCase;
    g_Manager->m_CasesManager->entry(data);
}

// 0x710057a358
void LinkDoor::setupEnter(as::ContextHandle context, LinkNode* link) {
    CtrlBase::setupEnter(as::ContextHandle(context.get()), link);
}

// 0x710057a400
void LinkDoor::setupExit(as::ContextHandle context, LinkNode* link) {
    CtrlBase::setupEnter(as::ContextHandle(context.get()), link);
}

LinkDoor::~LinkDoor() {}

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
