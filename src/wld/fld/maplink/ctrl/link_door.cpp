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
static const s32 DOOR_HIT_PLACE = collision::hit::HIT_PLACE_BUTTON;

// FAKE: a second user of the table of GetDefaultExitFunc, so that it stays one of pointers; with one user the
// compiler would store it as offsets.
__attribute__((used)) static const char* DefaultExitFuncUse(s32 type) {
    return GetDefaultExitFunc(type);
}

/** Enters the case that opens the door when it is pushed. */
void LinkDoor::entry(LinkNode* link) {
    cases::Check_Door::Param* param = new cases::Check_Door::Param;
    cases::EntryData data;
    cases::any_unique any(param);
    static cases::Check_Door s_Check;
    data.m_Check = &s_Check;
    data.m_Param = static_cast<cases::any_unique&&>(any);
    data.m_Flags = cases::Obj::FLG_LOCK;
    data.m_Name = link->nameOrNull();
    data.m_Locate = link->locateOrNull();
    data.m_Func = link->getExitFunc();
    data.m_Type = DOOR_HIT_PLACE;
    as::ScriptHandle script = gmap::g_Manager->getGmap()->m_ScriptRes.getAs<res::ResScript>()->getScript();
    // FAKE: the assignment below sets this pointer again; without this store the compiler shortens the
    // assignment.
    data.m_Script.m_Ptr = script.m_Ptr;
    data.m_Script = script;
    data.m_Callback = ExitByCase;
    g_Manager->m_CasesManager->entry(data);
}

/** Hands the link's name to the script of the arrival. */
void LinkDoor::setupEnter(as::ContextHandle context, LinkNode* link) {
    CtrlBase::setupEnter(as::ContextHandle(context.get()), link);
}

/** Hands the link's name to the script of the exit. */
void LinkDoor::setupExit(as::ContextHandle context, LinkNode* link) {
    CtrlBase::setupEnter(as::ContextHandle(context.get()), link);
}

LinkDoor::~LinkDoor() {}

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
