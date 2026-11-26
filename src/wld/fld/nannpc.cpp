// The field's crowd NPCs (wld::fld::nannpc): the functions the map natives call. Only what the
// natives need is written; the rest of the crowd's code (0x710045bb50 onward) is not decompiled yet.

#include <random>

#include "math/random.h"
#include "wld/fld/nannpc.h"

namespace wld {
namespace fld {
namespace nannpc {

void SetAnimeTable(NanNpc* npc, const s16* table, f32 rate) {
    s32 num = 0;
    while (table[num] != -1) {
        num++;
    }
    if (num == 0) {
        npc->animeNum = 0;
        npc->animeTable = nullptr;
        return;
    }
    npc->animeNum = 1;
    f32 count = num;
    if (rate < 0.0f || rate >= 1.0f) {
        if (rate == 1.0f) {
            npc->animeTable = &table[num - 1];
            return;
        }
        std::uniform_real_distribution<f32> dist(0.0f, 1.0f);
        rate = dist(math::g_RandomEngine);
    }
    npc->animeTable = &table[(s32)(rate * count)];
}

}  // namespace nannpc
}  // namespace fld
}  // namespace wld
