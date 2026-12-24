// The battle unit data file enemy/act_mario (Doopliss as Mario in the epilogue's play): fixed data for the
// battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA act_mario_data_table[] = {
    {BATTLEDATAINDEX_NULL, 0},
};

/**
 * The actors of the play. The battle data module registers the entries from the second on as
 * act_teresa1, act_teresa2, act_atomic_teresa, act_kinopio1, act_kinopio2, act_kinopiko and
 * act_christine.
 */
data::ENTRYUNIT act_mario_entry[] = {
    {"俳優クラウダ", BTL_BELONG_PLAYER, seq::UNITMOVEPHASE_MONSTER, math::Vec3(-140.0f, 0.0f, 5.0f)},
    {"俳優テレサ", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER, math::Vec3(45.0f, 40.0f, 0.0f)},
    {"俳優テレサ", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER, math::Vec3(85.0f, 40.0f, 0.0f)},
    {"俳優アトミックテレサ", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER, math::Vec3(150.0f, 40.0f, 0.0f)},
    {"俳優キノピオ", BTL_BELONG_NEUTRAL, seq::UNITMOVEPHASE_MONSTER, math::Vec3(-75.0f, 0.0f, -40.0f)},
    {"俳優キノピオ", BTL_BELONG_NEUTRAL, seq::UNITMOVEPHASE_MONSTER, math::Vec3(-15.0f, 0.0f, -40.0f)},
    {"俳優キノピコ", BTL_BELONG_NEUTRAL, seq::UNITMOVEPHASE_MONSTER, math::Vec3(-45.0f, 0.0f, -40.0f)},
    {"パーティクリスチーヌ", BTL_BELONG_NEUTRAL, seq::UNITMOVEPHASE_MONSTER, math::Vec3(0.0f, -50.0f, 110.0f)},
};

data::UNITFIXDATA unit_act_mario("ENEMY_ACT_MARIO_BASIC_PARAM", UNITATTR_NULL, "ENEMY_ACT_MARIO_REGIST_STATUS", 1,
                                 "actMario_parts", "actMario_init_event", act_mario_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
