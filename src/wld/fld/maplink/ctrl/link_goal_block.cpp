// What the links of the goals (ゴール) do (wld::fld::maplink::ctrl::LinkGoalBlock).

#include "wld/fld/maplink/ctrl/link_goal_block.h"

#include "script/game.h"
#include "wld/fld/cases/manager.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/res/res_script.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

// The hit place of a character that the case of a goal answers to.
static const s32 GOAL_HIT_TYPE = 0xb;

// FAKE: a second, kept user of GetDefaultExitFunc's switch table, so the link leaves it 8-byte pointers as in
// main (RelLookupTableConverter only converts a table with one user, as in link_door.cpp).
__attribute__((used)) static const char* DefaultExitFuncUse(s32 type) { return GetDefaultExitFunc(type); }

/** Enters the case that ends the map when the goal block is hit. */
void LinkGoalBlock::entry(LinkNode* link) {
    cases::EntryData data;
    static cases::Check_HitObjTrigger s_Check;
    data.m_Check = &s_Check;
    data.m_Param = cases::any_unique(new cases::Check_HitObjTrigger::Param());
    data.m_Flags = 0x20;
    data.m_Name = link->nameOrNull();
    data.m_Locate = link->locateOrNull();
    data.m_Func = link->getExitFunc();
    data.m_Type = GOAL_HIT_TYPE;
    as::ScriptHandle script = gmap::g_Manager->getGmap()->m_ScriptRes.getAs<res::ResScript>()->getScript();
    // FAKE: a dead store of the cached pointer before the assignment. It keeps the block after getScript() too big
    // for the first JumpThreading, so the inlined operator='s lookup is not folded by GVN, as in main.
    data.m_Script.m_Ptr = script.m_Ptr;
    data.m_Script = script;
    data.m_Callback = ExitByCase;
    g_Manager->m_CasesManager->entry(data);
}

LinkGoalBlock::~LinkGoalBlock() {}

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
