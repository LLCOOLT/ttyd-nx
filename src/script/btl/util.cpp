// The script namespace `btl::util`: natives for battle helpers.

#include <cstdlib>
#include <string>
#include <vector>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/util/constants.h"

// True when the unit `id`, facing the way it does, has reached or passed the span between x1 and
// x2 at check_x.
// 0x7100763560
static bool CheckThroughPosition(s32 id, f32 check_x, f32 x1, f32 x2) {
    wld::btl::unit::BTLUNIT* unit = wld::btl::GetUnit(id);
    bool result = false;
    if (unit != nullptr) {
        f32 hi = x1 > x2 ? x1 : x2;
        f32 lo = x1 > x2 ? x2 : x1;
        if (check_x >= lo && check_x <= hi) {
            result = true;
        } else if (unit->m_FaceDirection < 0) {
            if (check_x < lo) {
                result = true;
            }
        } else if (check_x > hi) {
            result = true;
        }
    }
    as::Context::current()->done();
    return result;
}

// Moves a point by `speed` in the direction `dir`, in degrees.
// 0x71007636e0
static void MovePos(math::Vec3& pos, f32 speed, f32 dir) {
    wld::btl::MovePos(speed, dir, pos);
    as::Context::current()->done();
}

// A badge and how readily the thieves (_steal_pri0 to 2) take it: 1, 2 or 3 (0 never).
struct StealPriority {
    const char* m_Item;
    s32 m_Priority;
};

// 0x7100edfc28, ended by a null entry
static const StealPriority s_StealPriorities[] = {
    {"ITEM_BADGE_GATSUN_JUMP", 2},
    {"ITEM_BADGE_TUGITUGI_JUMP", 2},
    {"ITEM_BADGE_RENZOKU_JUMP", 2},
    {"ITEM_BADGE_TATSUMAKI_JUMP", 2},
    {"ITEM_BADGE_MINIMINI_FUMI", 2},
    {"ITEM_BADGE_NEMURASE_FUMI", 2},
    {"ITEM_BADGE_FUNYAFUNYA_JUMP", 2},
    {"ITEM_BADGE_GATSUN_NAGURI", 2},
    {"ITEM_BADGE_JISHIN_HAMMER", 2},
    {"ITEM_BADGE_HAMMER_NAGERU", 2},
    {"ITEM_BADGE_TSURANUKI_NAGURI", 2},
    {"ITEM_BADGE_CONFUSE_HAMMER", 2},
    {"ITEM_BADGE_FIRE_NAGURI", 2},
    {"ITEM_BADGE_ICE_NAGURI", 2},
    {"ITEM_BADGE_2KAI_ITEM", 3},
    {"ITEM_BADGE_2KAI_ITEM_P", 3},
    {"ITEM_BADGE_CHARGE", 3},
    {"ITEM_BADGE_CHARGE_P", 3},
    {"ITEM_BADGE_SUPER_APPEAL", 3},
    {"ITEM_BADGE_SUPER_APPEAL_P", 3},
    {"ITEM_BADGE_POWER_PLUS", 2},
    {"ITEM_BADGE_POWER_PLUS_P", 2},
    {"ITEM_BADGE_MOROHA_NO_YAIBA", 3},
    {"ITEM_BADGE_MOROHA_NO_YAIBA_P", 3},
    {"ITEM_BADGE_ITI_KA_BATI_KA", 3},
    {"ITEM_BADGE_KIKEN_DE_POWER", 3},
    {"ITEM_BADGE_KIKEN_DE_POWER_P", 3},
    {"ITEM_BADGE_PINCH_DE_GANBARU", 3},
    {"ITEM_BADGE_PINCH_DE_GANBARU_P", 3},
    {"ITEM_BADGE_NAMAKURA_YAIBA", 3},
    {"ITEM_BADGE_NAMAKURA_YAIBA_P", 3},
    {"ITEM_BADGE_PINCH_DE_MAMORU", 3},
    {"ITEM_BADGE_PINCH_DE_MAMORU_P", 3},
    {"ITEM_BADGE_BOUGYO_PLUS", 2},
    {"ITEM_BADGE_BOUGYO_PLUS_P", 2},
    {"ITEM_BADGE_NICE_DE_BOUGYO", 3},
    {"ITEM_BADGE_NICE_DE_BOUGYO_P", 3},
    {"ITEM_BADGE_HEART_FUERU", 2},
    {"ITEM_BADGE_HEART_FUERU_P", 2},
    {"ITEM_BADGE_FLOWER_FUERU", 2},
    {"ITEM_BADGE_FLOWER_SETUYAKU", 3},
    {"ITEM_BADGE_FLOWER_SETUYAKU_P", 3},
    {"ITEM_BADGE_ICENO_CHIKARA", 3},
    {"ITEM_BADGE_TOGE_WO_GUARD", 3},
    {"ITEM_BADGE_ITUMO_GENKI", 3},
    {"ITEM_BADGE_ITUMO_GENKI_P", 3},
    {"ITEM_BADGE_BIRIBIRI", 3},
    {"ITEM_BADGE_2BAI_DAMAGE", 3},
    {"ITEM_BADGE_JUMP_ONLY", 2},
    {"ITEM_BADGE_HAMMER_ONLY", 2},
    {"ITEM_BADGE_DAMAGE_GAESHI", 3},
    {"ITEM_BADGE_HAPPY_HEART", 3},
    {"ITEM_BADGE_HAPPY_HEART_P", 3},
    {"ITEM_BADGE_HAPPY_FLOWER", 3},
    {"ITEM_BADGE_HEART_SUITORU", 3},
    {"ITEM_BADGE_HEART_SUITORU_P", 3},
    {"ITEM_BADGE_FLOWER_SUITORU", 3},
    {"ITEM_BADGE_PINCH_DE_LUCKY", 3},
    {"ITEM_BADGE_PINCH_DE_LUCKY_P", 3},
    {"ITEM_BADGE_TAMA_NI_LUCKY", 3},
    {"ITEM_BADGE_TAMA_NI_LUCKY_P", 3},
    {"ITEM_BADGE_KEKKOU_LUCKY", 3},
    {"ITEM_BADGE_COIN_MODORU", 3},
    {"ITEM_BADGE_DAMAGE_FLOWER", 3},
    {"ITEM_BADGE_QUICK_CHANGE", 3},
    {"ITEM_BADGE_HP_MIERU", 3},
    {"ITEM_BADGE_TIMING_OSHIEERU", 3},
    {"ITEM_BADGE_HEART_DERU", 3},
    {"ITEM_BADGE_FLOWER_DERU", 3},
    {"ITEM_BADGE_COIN_COIN", 3},
    {"ITEM_BADGE_ITEM_DERU", 3},
    {"ITEM_BADGE_PIKKYORO_R", 1},
    {"ITEM_BADGE_PIKKYORO_B", 1},
    {"ITEM_BADGE_PIKKYORO_G", 1},
    {"ITEM_BADGE_PIKKYORO_Y", 1},
    {"ITEM_BADGE_PIKKYORO_P", 1},
    {"ITEM_BADGE_SENSEI_SARENAI", 3},
    {"ITEM_BADGE_YATTUKE_ATTACK", 3},
    {"ITEM_BADGE_YATTUKE_TOUCH", 3},
    {"ITEM_BADGE_NORONORO_ARUUKU", 3},
    {"ITEM_BADGE_AC_EASY", 3},
    {"ITEM_BADGE_AC_DIFFICULT", 3},
    {"ITEM_BADGE_NANIKA_LUCKY", 3},
    {"ITEM_BADGE_SUPER_EMBLEM_L", 1},
    {"ITEM_BADGE_SUPER_EMBLEM_W", 1},
    {"ITEM_BADGE_3KAI_ITEM", 3},
    {"ITEM_BADGE_MUSIC_CHANGE", 0},
    {"ITEM_BADGE_SUPER_EMBLEM_GOLD", 1},
    {nullptr, 0},
};

// A badge Mario has of steal priority `pri`, "ITEM_NULL" for none: the badges are shuffled, and
// from a random one on the first of that priority is taken. A badge not in the table ends the
// search.
// One copy per priority, each inlined into its one thief; the three copies' push_back calls keep
// vector<string>::push_back out of line, as main has it.
template <s32 pri>
static as::string StealBadge() {
    std::string result = "ITEM_NULL";
    std::vector<std::string> badges;
    s32 count = pouch::g_PouchData->getHaveBadgeCount();
    for (s32 i = 0; i < count;) {
        badges.push_back(std::string(pouch::g_PouchData->haveBadges[i++]));
    }
    s32 max = std::abs(count) - 1;
    if (count > 0) {
        for (s32 n = count; n != 0; n--) {
            s32 a = std::uniform_int_distribution<s32>(0, max)(math::g_RandomEngine);
            s32 b = std::uniform_int_distribution<s32>(0, max)(math::g_RandomEngine);
            std::string tmp = badges[a];
            badges[a] = badges[b];
            badges[b] = tmp;
        }
        s32 index = std::uniform_int_distribution<s32>(0, max)(math::g_RandomEngine);
        u32 tries = u32(count) < 2 ? 1 : u32(count);
        for (u32 n = 0; n != tries; n++) {
            const StealPriority* entry = nullptr;
            for (s32 i = 0; s_StealPriorities[i].m_Item != nullptr; i++) {
                if (badges[index] == s_StealPriorities[i].m_Item) {
                    entry = &s_StealPriorities[i];
                    break;
                }
            }
            if (entry == nullptr) {
                break;
            }
            if (entry->m_Priority == pri) {
                result = badges[index];
                break;
            }
            index = index + 1 < count ? index + 1 : 0;
        }
    }
    as::Context::current()->done();
    return as::string(result.c_str());
}

// One of Mario's badges with the steal priority 1, chosen at random, for an enemy thief to take;
// ITEM_NULL when he has none.
// 0x71007637a0
static as::string _steal_pri0() {
    return StealBadge<1>();
}

// One of Mario's badges with the steal priority 2, chosen at random, for an enemy thief to take;
// ITEM_NULL when he has none.
// 0x7100763c10
static as::string _steal_pri1() {
    return StealBadge<2>();
}

// One of Mario's badges with the steal priority 3, chosen at random, for an enemy thief to take;
// ITEM_NULL when he has none.
// 0x7100764080
static as::string _steal_pri2() {
    return StealBadge<3>();
}

static as::RegisterNamespace s_Namespace("btl::util");
static as::RegisterGlobalFunction s_CheckThroughPosition("btl::util", asFUNCTION(CheckThroughPosition), "bool CheckThroughPosition(as_s32 id, as_f32 check_x, as_f32 x1, as_f32 x2)");
static as::RegisterGlobalFunction s_MovePos("btl::util", asFUNCTION(MovePos), "void MovePos(math::Vec3& pos, as_f32 speed, as_f32 dir)");
static as::RegisterGlobalFunction s__steal_pri0("btl::util", asFUNCTION(_steal_pri0), "string _steal_pri0()");
static as::RegisterGlobalFunction s__steal_pri1("btl::util", asFUNCTION(_steal_pri1), "string _steal_pri1()");
static as::RegisterGlobalFunction s__steal_pri2("btl::util", asFUNCTION(_steal_pri2), "string _steal_pri2()");
