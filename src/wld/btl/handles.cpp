// The audience data lookup of the audience kinds' set-up (src/wld/btl/data/data.cpp).

#include <cstdio>
#include <cstring>

#include "fake.h"
#include "pouch/pouch.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/handle.h"
#include "wld/btl/mobj/manager.h"
#include "wld/btl/mobj/mobj.h"
#include "wld/btl/stage.h"
#include "wld/chr/chr.h"

namespace wld {
namespace btl {

/** Whether the chr is in the scene and ready (not removed). */
static inline bool IsLive(const chr::Chr& obj) {
    return obj.m_ExistState != chr::EXIST_STATE_REMOVED && obj.m_StateReady;
}

// FAKE: the home is a guess: any unit but work.cpp, whose StageWork::init inlines it at the link only.
mobj::Mobj* FindStageMobj(const char* name) {
    for (chr::Chr& chr : g_BattleWork->m_MobjManager->m_ChrList) {
        mobj::Mobj* found = chr::DynamicCast<mobj::Mobj>(&chr);
        if (IsLive(*found) && std::strcmp(found->m_Name, name) == 0) {
            return found;
        }
    }
    return nullptr;
}

extern const char* const s_AudienceKindNames[AUDIENCE_KIND_NUM];
extern const char* const s_AudienceStageSetSuffix[];

/** The audience data called `name`, or null. */
static const AudienceData* FindAudienceData(const char* name) {
    const AudienceData* data = static_cast<const AudienceData*>(
        data::g_AudienceDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_data"));
    for (; strcmp(data->m_Name, "NULL") != 0; data++) {
        if (strcmp(data->m_Name, name) == 0) {
            return data;
        }
    }
    return nullptr;
}

// FAKE: defined out of line here and inlined at link time (--lto-O2) so per-unit -O3
// SimpleLoopUnswitch does not unswitch SetupAudienceKindParams on `baseOnly`.
// FAKE_VALUE(data) sits on the null fallback so LTO preserves the fallback loop's "NULL"
// check without injecting inline asm into the post-search join block (which shifts scheduling).
/**
 * The data of the audience kind `kind`: that of the stage set, else the plain one; `baseOnly` takes the plain
 * one at once.
 */
__attribute__((always_inline)) const AudienceData* FindAudienceKindDataFake(s64 kind, bool baseOnly) {
    const AudienceData* data = nullptr;
    if (!baseOnly) {
        char stageName[0x100];
        sprintf(stageName, "%s%s", s_AudienceKindNames[kind],
                s_AudienceStageSetSuffix[pouch::g_PouchData->batStageSet]);
        data = FindAudienceData(stageName);
    }
    if (data == nullptr) {
        data = FindAudienceData(s_AudienceKindNames[kind]);
        if (data == nullptr) {
            // FAKE: an empty asm hides `data` from the optimiser.
            FAKE_VALUE(data);
        }
    }
    return data;
}

}  // namespace btl
}  // namespace wld
