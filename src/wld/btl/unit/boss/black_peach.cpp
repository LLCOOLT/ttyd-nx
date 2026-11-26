// The battle unit data file boss/black_peach: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_shadow_queen = {"影の女王", 1, 0x4000004, math::Vec3(75.0f, 0.0f, 0.0f)};

data::ENTRYUNIT entry_shadow_hand_1 = {"大きい手１", 1, 0x4000004, math::Vec3(15.0f, 0.0f, -50.0f)};

data::ENTRYUNIT entry_shadow_hand_2 = {"大きい手２", 1, 0x4000004, math::Vec3(160.0f, 0.0f, 50.0f)};

data::ENTRYUNIT entry_shadow_hand_small = {"小さい手", 1, 0x4000004, math::Vec3(95.0f, 0.0f, 0.0f)};

data::ENTRYUNIT entry_shadow_hand_1_muteki = {"大きい手１無敵", 1, 0x4000004, math::Vec3(15.0f, 0.0f, -50.0f)};

data::ENTRYUNIT entry_shadow_hand_2_muteki = {"大きい手２無敵", 1, 0x4000004, math::Vec3(160.0f, 0.0f, 50.0f)};

data::ENTRYUNIT entry_shadow_hand_small_muteki = {"小さい手無敵", 1, 0x4000004, math::Vec3(95.0f, 0.0f, 0.0f)};

data::BATTLEDATA shadow_hand_small_muteki_data_table[] = {
    {52, "queen_hand_small_dead_event"},
    {8, "queen_hand_small_recovery_event"},
    {0, 0},
};

data::BATTLEDATA shadow_hand_big2_muteki_data_table[] = {
    {52, "queen_hand_2_dead_event"},
    {8, "queen_hand_2_recovery_event"},
    {0, 0},
};

data::BATTLEDATA shadow_hand_big1_muteki_data_table[] = {
    {52, "queen_hand_1_dead_event"},
    {8, "queen_hand_1_recovery_event"},
    {0, 0},
};

data::BATTLEDATA shadow_queen_data_table[] = {
    {51, "queen_predead_event"},
    {52, "queen_dead_event"},
    {0, 0},
};

data::BATTLEDATA black_peach_data_table[] = {
    {52, "peach_dead_event"},
    {0, 0},
};

data::UNITFIXDATA unit_black_peach("ENEMY_BLACK_PEACH_BASIC_PARAM", 0, "ENEMY_BLACK_PEACH_REGIST_STATUS", 7,
                                   "bossBlackPeach_parts", "bossBlackPeach_init_event", black_peach_data_table);

data::UNITFIXDATA unit_shadow_hand_big1_muteki("ENEMY_SHADOW_HAND_BIG1_MUTEKI_BASIC_PARAM", 0x2000080,
                                               "ENEMY_SHADOW_HAND_BIG1_REGIST_STATUS", 1, "bossQueenHand1_parts",
                                               "bossQueenHand1_init_event", shadow_hand_big1_muteki_data_table);

data::UNITFIXDATA unit_shadow_hand_big2_muteki("ENEMY_SHADOW_HAND_BIG2_MUTEKI_BASIC_PARAM", 0x2000080,
                                               "ENEMY_SHADOW_HAND_BIG2_REGIST_STATUS", 1, "bossQueenHand2_parts",
                                               "bossQueenHand2_init_event", shadow_hand_big2_muteki_data_table);

data::UNITFIXDATA unit_shadow_hand_small_muteki("ENEMY_SHADOW_HAND_SMALL_MUTEKI_BASIC_PARAM", 0x80,
                                                "ENEMY_SHADOW_HAND_SMALL_REGIST_STATUS", 1, "bossQueenHandSmall_parts",
                                                "bossQueenHandSmall_init_event", shadow_hand_small_muteki_data_table);

data::UNITFIXDATA unit_shadow_queen("ENEMY_SHADOW_QUEEN_BASIC_PARAM", 0x80, "ENEMY_SHADOW_QUEEN_REGIST_STATUS", 5,
                                    "bossShadowQueen_parts", "bossShadowQueen_init_event", shadow_queen_data_table);

data::UNITFIXDATA unit_shadow_hand_big1("ENEMY_SHADOW_HAND_BIG1_BASIC_PARAM", 0x2000080,
                                        "ENEMY_SHADOW_HAND_BIG1_REGIST_STATUS", 1, "bossQueenHand1_parts",
                                        "bossQueenHand1_init_event", shadow_hand_big1_muteki_data_table);

data::UNITFIXDATA unit_shadow_hand_big2("ENEMY_SHADOW_HAND_BIG2_BASIC_PARAM", 0x2000080,
                                        "ENEMY_SHADOW_HAND_BIG2_REGIST_STATUS", 1, "bossQueenHand2_parts",
                                        "bossQueenHand2_init_event", shadow_hand_big2_muteki_data_table);

data::UNITFIXDATA unit_shadow_hand_small("ENEMY_SHADOW_HAND_SMALL_BASIC_PARAM", 0x80,
                                         "ENEMY_SHADOW_HAND_SMALL_REGIST_STATUS", 1, "bossQueenHandSmall_parts",
                                         "bossQueenHandSmall_init_event", shadow_hand_small_muteki_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
