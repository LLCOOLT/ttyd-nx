// FAKE: the destructors of the battle objects' handles. The game defines them inline (as for the
// field characters' handles, src/wld/fld/handles.cpp); defined here, link-time optimisation still
// sees the empty bodies, and the vtables stay out of the units that reach them through the GOT.

#include <cstdio>
#include <cstring>

#include "fake.h"
#include "pouch/pouch.h"
#include "wld/btl/audience.h"
#include "wld/btl/handle.h"

namespace wld {
namespace btl {

item::ItemHandle::~ItemHandle() {}
mobj::MobjHandle::~MobjHandle() {}
effect::EffectHandle::~EffectHandle() {}
unit::ModelHandle::~ModelHandle() {}

extern const char* const s_AudienceKindNames[AUDIENCE_KIND_NUM];
extern const char* const s_AudienceStageSetSuffix[];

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
            FAKE_VALUE(data);
        }
    }
    return data;
}

}  // namespace btl
}  // namespace wld
