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

void CtrlBase::setupEnter(as::ContextHandle context, LinkNode* link) {
    if (context.get() != nullptr) {
        as::string name(link->nameOrNull());
        context.get()->m_LocalWork[LW_LINK_NAME] = name;
    }
}

void CtrlBase::setupExit(as::ContextHandle context, LinkNode* link) {
    if (context.get() != nullptr) {
        as::string name(link->nameOrNull());
        context.get()->m_LocalWork[LW_LINK_NAME] = name;
    }
}

// 0x7100579718
void ExitByCase(cases::Obj* obj) {
    g_Instance->exit(obj->m_Name, true);
    Manager* manager = g_Instance;
    manager->m_ExitContext = as::ContextHandle(obj->m_Running.get());
    LinkNode* link = manager->find(obj->m_Name);
    g_Manager->m_MaplinkManager->startExit(&obj->m_Running, link);
}

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
