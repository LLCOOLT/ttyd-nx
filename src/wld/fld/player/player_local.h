#pragma once
// File-local helpers shared by player.cpp and state_manager.cpp (one source file before split
// PlayerStateManager's unit out of it). Include it after the other headers of those two files only.

// An entry of the field's parameter table and its lookup (src/script/field.cpp).
struct FieldData {
    const char* m_Id;
    f32 m_Float;           // 0x8
    const char* m_String;  // 0x10
};

const FieldData* GetParameter(const char* id, s32 offset);

// The table the field's octant arctangent scales by (0x7100d18094).
extern "C" __attribute__((visibility("hidden"))) const f32 g_AtanOctantTable[];

namespace wld {
namespace fld {
namespace player {

namespace {

// The HUD's window is being opened (it is not hidden, and its opening runs or was asked for).
bool IsWinOpening() {
    const ui::hud::WinWork& win = ui::hud::g_WinWork;
    if (win.flags & ui::hud::WIN_HIDDEN) {
        return false;
    }
    return (win.openTimer != 0 && win.openTimer < 200) || win.openRequested;
}

// Bowser stands in the water of a 2D stage ("BB_Water"), looked for at his height scaled by
// MoveWork::koopaWaterCheckScale, then at 0.7 of it.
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

// The entry `name` of wld::chr::s_jumpData, null when there is none.
// FAKE: always_inline (docs/FAKES.md): main has the table search written out at each use.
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

// The same test out of line in player.cpp, for callers in another file: it is inlined at link time only, after
// their own code is simplified (Fall::enter's two state changes share their tail that way). Provisional name.
__attribute__((visibility("hidden"))) bool IsKoopaSwimming(Player* player);

// The current map is eki_04. In style.cpp, inlined at link time only (main loads the literal from memory).
// Provisional name.
__attribute__((visibility("hidden"))) bool IsMapEki04();

// Bowser in the water at his height scaled by `scale` (PlayerStateManager and Run::update).
// Not static: a file-local helper gets its `const f32&` turned into a value, loaded before the height,
// and the multiply then takes its operands the other way round.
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

// The angle (0 to 360 degrees) of the direction (x, z), by the octant approximation the field
// uses (inline wherever the stick is read; wld::base has the same).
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

// `angle` brought into [0, 360).
static inline f32 WrapAngle(f32 angle) {
    return std::fmod(std::fmod(angle, 360.0f) + 360.0f, 360.0f) + 0.0f;
}

namespace state {

// The two-argument change is out of line in the original (0x7100516a30).
__attribute__((noinline)) static bool ChangeForce(PlayerStateManager* manager, PlayerStateId id, bool force) {
    return manager->change(id, force);
}

}  // namespace state

}  // namespace player
}  // namespace fld
}  // namespace wld
