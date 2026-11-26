// The script namespace `muj_10`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/fld/nannpc.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace muj_10_native {
HIDDEN void nannpc_senin_event_init();
HIDDEN void suifu_stepping_back();
}  // namespace muj_10_native

using namespace muj_10_native;

namespace muj_10 {
// The update of the elmos that set_elmosalpha_func installs (0x71009bb6e0; not decompiled yet,
// hidden: it is in this file in main).
HIDDEN void updateElmosAlpha(wld::fld::nannpc::NanNpc* npc);
}  // namespace muj_10

// The sailors are the crowd's NPCs 0 to 93, the elmos 94 to 153.
static const s32 SUIFU_NUM = 94;
static const s32 ELMOS_END = 154;

// Keeps the sailors' positions as the base of suifu_option_func.
static void suifu_option_init_func() {
    for (s32 i = 0; i < SUIFU_NUM; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->prevPos = npc->pos;
    }
}

// Raises the sailors by `ypos` from their kept positions.
static void suifu_option_func(f32 ypos) {
    for (s32 i = 0; i < SUIFU_NUM; i++) {
        wld::fld::nannpc::NanNpc* npc = &wld::fld::nannpc::g_Work.table[i];
        npc->optionY = ypos;
        npc->pos.set_y(npc->prevPos.get_y() + ypos);
    }
}

static void set_elmosalpha_func() {
    for (s32 i = SUIFU_NUM; i < ELMOS_END; i++) {
        wld::fld::nannpc::g_Work.table[i].update = muj_10::updateElmosAlpha;
    }
}


// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(45.0f, -2.5f, 0.0f);

// The script API of namespace `muj_10`.
static as::RegisterGlobalFunction s_suifu_option_init_func("muj_10", asFUNCTION(suifu_option_init_func), "void suifu_option_init_func()");
static as::RegisterGlobalFunction s_suifu_option_func("muj_10", asFUNCTION(suifu_option_func), "void suifu_option_func(as_f32 ypos)");
static as::RegisterGlobalFunction s_nannpc_senin_event_init("muj_10", asFUNCTION(nannpc_senin_event_init), "void nannpc_senin_event_init()");
static as::RegisterGlobalFunction s_set_elmosalpha_func("muj_10", asFUNCTION(set_elmosalpha_func), "void set_elmosalpha_func()");
static as::RegisterGlobalFunction s_suifu_stepping_back("muj_10", asFUNCTION(suifu_stepping_back), "void suifu_stepping_back()");
