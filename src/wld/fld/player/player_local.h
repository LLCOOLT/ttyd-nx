#pragma once
// What player.cpp, state_manager.cpp and other files of the player each keep a copy of. Include it after the
// other headers.

#include "script/field.h"

/** The table the field's octant arctangent scales by. */
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern "C" __attribute__((visibility("hidden"))) const f32 g_AtanOctantTable[];

namespace wld {
namespace fld {
namespace player {

// The attributes of the map's faces that Player::getCollisionMask changes, by what they do to Mario. The tests go
// through a face when the mask holds one of its attributes. The *_SOLID ones stop only the form they are named after,
// the *_THROUGH ones let only that form (or move) through.
const u64 ATTRIBUTE_PLANE_SOLID = 1ull << 11;
const u64 ATTRIBUTE_PLANE_THROUGH = 1ull << 29;
const u64 ATTRIBUTE_SLIT_SOLID = 1ull << 8;
const u64 ATTRIBUTE_SLIT_THROUGH = 1ull << 50;
const u64 ATTRIBUTE_ROLL_SOLID = 1ull << 9;
const u64 ATTRIBUTE_ROLL_THROUGH = 1ull << 51;
const u64 ATTRIBUTE_SHIP_THROUGH = 1ull << 30;
const u64 ATTRIBUTE_JABARA_JUMP_SOLID = 1ull << 42;
const u64 ATTRIBUTE_JABARA_JUMP_THROUGH = 1ull << 55;
const u64 ATTRIBUTE_JABARA_GRAB_THROUGH = 1ull << 24;
const u64 ATTRIBUTE_KAITEN_HAMMER_THROUGH = 1ull << 12;
const u64 ATTRIBUTE_KOOPA_SOLID = 1ull << 0;
const u64 ATTRIBUTE_KOOPA_THROUGH = 1ull << 28;
const u64 ATTRIBUTE_SLIT_OUT_SOLID = 1ull << 39;  // while g_MoveWork.slitOutTime runs

namespace {

/** The HUD's window is being opened (it is not hidden, and its opening runs or was asked for). */
bool IsWinOpening() {
    const ui::hud::WinWork& win = ui::hud::g_WinWork;
    if (win.flags & ui::hud::WIN_HIDDEN) {
        return false;
    }
    return (win.openStep != 0 && win.openStep < 200) || win.openRequested;
}

/**
 * Bowser stands in the water of a 2D stage ("BB_Water"), looked for at his height scaled by
 * MoveWork::koopaWaterCheckScale, then at 0.7 of it.
 */
bool IsKoopaInWater(Player* player) {
    if (!player->m_Koopa2D) {
        return false;
    }
    {
        f32 height = player->m_Style->m_HitSize.get_y() * 2.0f + player->m_Style->m_HitOffsetY;
        math::Vec3 pos = player->m_Position + math::Vec3(0.0f, height * g_MoveWork.koopaWaterCheckScale, 0.0f);
        if (!col::FindHitShape("BB_Water", pos, 0.0f).empty()) {
            return true;
        }
    }
    if (!player->m_Koopa2D) {
        return false;
    }
    f32 height = player->m_Style->m_HitSize.get_y() * 2.0f + player->m_Style->m_HitOffsetY;
    math::Vec3 pos = player->m_Position + math::Vec3(0.0f, height * 0.7f, 0.0f);
    return !col::FindHitShape("BB_Water", pos, 0.0f).empty();
}

/** The entry `name` of wld::chr::s_jumpData, null when there is none. */
// FAKE: always_inline: the game has the table search written out at each use.
__attribute__((always_inline)) inline const chr::JumpData* FindJumpData(const char* name) {
    const chr::JumpData* data = static_cast<const chr::JumpData*>(
        g_Wld->m_ChrData.getAs<res::ResElf>()->getSymbol("wld::chr::s_jumpData"));
    if (data == nullptr) {
        return nullptr;
    }
    for (; data->name != nullptr; data++) {
        if (std::strcmp(data->name, name) == 0) {
            return data;
        }
    }
    return nullptr;
}

}  // namespace

/** The same test, for callers in another file. */
__attribute__((visibility("hidden"))) bool IsKoopaSwimming(Player* player);

/** The current map is eki_04. */
__attribute__((visibility("hidden"))) bool IsMapEki04();

/**
 * Whether Bowser is in the water of the 2D stages at `scale` of his height (PlayerStateManager and Run::update).
 * Not static, so that `scale` is read where the original reads it.
 */
inline bool IsKoopaInWater(Player* player, const f32& scale) {
    if (!player->m_Koopa2D) {
        return false;
    }
    f32 height = player->m_Style->m_HitSize.get_y() * 2.0f + player->m_Style->m_HitOffsetY;
    math::Vec3 pos = player->m_Position + math::Vec3(0.0f, height * scale, 0.0f);
    return !col::FindHitShape("BB_Water", pos, 0.0f).empty();
}

static inline s32 StickRoundToInt(f32 value) {
    return value >= 0.0f ? static_cast<s32>(value + 0.5f) : -static_cast<s32>(0.5f - value);
}

/** The angle (0 to 360 degrees) of the direction (x, z), by the octant approximation the field uses. */
static inline f32 StickAngle(f32 x, f32 z) {
    f32 ax = std::fabs(x);
    f32 az = std::fabs(z);
    if (ax > az) {
        f32 angle = (az / ax) * 45.0f;
        angle *= g_AtanOctantTable[StickRoundToInt(angle + angle)];
        if (x >= 0.0f) {
            if (z >= 0.0f) {
                return 90.0f + angle;
            }
            return 90.0f - angle;
        }
        if (z >= 0.0f) {
            return 270.0f - angle;
        }
        return 270.0f + angle;
    }
    if (z == 0.0f) {
        return 0.0f;
    }
    f32 angle = (ax / az) * 45.0f;
    angle *= g_AtanOctantTable[StickRoundToInt(angle + angle)];
    if (z >= 0.0f) {
        if (x >= 0.0f) {
            return 180.0f - angle;
        }
        return 180.0f + angle;
    }
    if (x >= 0.0f) {
        return angle;
    }
    return 360.0f - angle;
}

/** `angle` brought into [0, 360). */
static inline f32 WrapAngle(f32 angle) {
    return std::fmod(std::fmod(angle, 360.0f) + 360.0f, 360.0f) + 0.0f;
}

namespace state {

/** The two-argument change is out of line in the original. */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) static bool ChangeForce(PlayerStateManager* manager, PlayerStateId id, bool force) {
    return manager->change(id, force);
}

}  // namespace state

}  // namespace player
}  // namespace fld
}  // namespace wld
