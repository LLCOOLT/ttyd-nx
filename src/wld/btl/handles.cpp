// Two look-ups by name that other files inline: a map object of the stage, and the data of an audience kind.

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

/** The map object of the battle called `name`, or null. */
// FAKE: in this file and not in work.cpp, so that the compiler inlines it into StageWork::init late.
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

/**
 * The data of the audience kind `kind`: that of the stage set, else the plain one; `baseOnly` takes the plain
 * one at once.
 */
// FAKE: in this file and not in data.cpp, so that the compiler inlines it into SetupAudienceKindParams late.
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
            // FAKE: an empty asm, so that the second search keeps its test for a missing entry.
            FAKE_VALUE(data);
        }
    }
    return data;
}

}  // namespace btl
}  // namespace wld
