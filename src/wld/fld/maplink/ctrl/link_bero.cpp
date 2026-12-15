// What the links of the bero kinds (ベロ, 背景ベロ) do (wld::fld::maplink::ctrl::LinkBero).

#include "wld/fld/maplink/ctrl/link_bero.h"

#include "wld/fld/cases/check_bero.h"
#include "wld/fld/cases/manager.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/res/res_script.h"
#include "fake.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

// The places of a character's hit that the case of a bero answers to.
static const u32 BERO_HIT_PLACES = 0x1200c03;

// The default exit functions of types 2 to 12, as a table (main loads absolute pointers).
static const char* const s_ExitFuncs[] = {
    "mapLinkExitDefaultBeroDoor", "mapLinkExitDefaultDokan",   "mapLinkExitDefaultDokan",
    "mapLinkExitDefaultDoor",     "mapLinkExitDefaultGoal",    "mapLinkExitDefaultBero",
    "mapLinkExitDefaultEvent",    "mapLinkExitDefaultPitfall", "mapLinkExitDefaultPitfall",
    "mapLinkExitDefaultStairUp",  "mapLinkExitDefaultStairDown",
};
static inline const char* ExitFunc(LinkNode* link) {
    const char* func = link->m_ExitFunc.c_str();
    if (*func == 0) {
        s32 index = link->getType() - 2;
        if (static_cast<u32>(index) <= 10) {
            const char* const* table = s_ExitFuncs;
            // FAKE: FAKE_VALUE2 (docs/FAKES.md): keeps the table of absolute pointers and the signed index.
            FAKE_VALUE2(table, index);
            func = table[index];
        } else {
            func = "mapLinkExitDefaultBero";
        }
    }
    return func;
}

// 0x71005798d0
void LinkBero::entry(LinkNode* link) {
    cases::EntryData data;
    static cases::Check_Bero s_Check;
    data.m_Check = &s_Check;
    data.m_Flags = 0x20;
    data.m_Name = link->nameOrNull();
    data.m_Locate = link->locateOrNull();
    data.m_Func = ExitFunc(link);
    data.m_Type = 0;
    as::ScriptHandle script = g_Manager->m_GmapManager->getGmap()->m_ScriptRes.getAs<res::ResScript>()->getScript();
    // FAKE: a dead store of the cached pointer before the assignment. It keeps the block after getScript() too big
    // for the first JumpThreading, so the inlined operator='s lookup is not folded by GVN, as in main.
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

LinkBero::~LinkBero() {}

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld
