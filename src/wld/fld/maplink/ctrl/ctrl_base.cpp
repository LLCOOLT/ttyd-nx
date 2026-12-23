// What the links of every type share (wld::fld::maplink::ctrl::CtrlBase).

#include "as/context.h"
#include "as/variable.h"
#include "script/game.h"
#include "wld/fld/manager.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

// The script threads of a link's enter and exit functions find the link's name in their local
// work variable 2.
static const s32 LW_LINK_NAME = 2;

/** Hands the link's name to the script of the arrival. */
void CtrlBase::setupEnter(as::ContextHandle context, LinkNode* link) {
    if (context.get() != nullptr) {
        as::string name(link->nameOrNull());
        context.get()->m_LocalWork[LW_LINK_NAME] = name;
    }
}

/** Hands the link's name to the script of the exit. */
void CtrlBase::setupExit(as::ContextHandle context, LinkNode* link) {
    if (context.get() != nullptr) {
        as::string name(link->nameOrNull());
        context.get()->m_LocalWork[LW_LINK_NAME] = name;
    }
}

/**
 * The callback of the links' cases: leaves the map by the link the case is named after and hands it to the
 * running script.
 */
void ExitByCase(cases::Obj* obj) {
    const char* name = obj->m_Name;
    g_Instance->exit(name, true);
    as::ContextHandle* running = &obj->m_Running;
    Manager* manager = g_Instance;
    manager->m_ExitContext = as::ContextHandle(running->get());
    LinkNode* link = manager->find(name);
    g_Manager->m_MaplinkManager->startExit(running, link);
}

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
