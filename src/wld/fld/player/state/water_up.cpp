// Rising through water: Bowser's 2D stages (wld::fld::player::state::WaterUp).

#include <cstring>
#include <string_view>

#include "script/game.h"
#include "sys/time/manager.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

// Bowser stands in the water of a 2D stage ("BB_Water"), looked for at his height scaled by
// MoveWork::koopaWaterCheckScale, then at 0.7 of it (as player.cpp's).
static bool IsKoopaInWater(Player* player) {
    if (!player->m_Koopa2D) {
        return false;
    }
    // The first point in a block of its own: the second one takes its stack slot.
    {
        PlayerStyle* style = player->m_Style.get();
        f32 height = style->m_HitSize.get_y() * 2.0f + style->m_HitOffsetY;
        math::Vec3 pos = player->m_Position + math::Vec3(0.0f, height * g_MoveWork.koopaWaterCheckScale, 0.0f);
        if (!fld::col::FindHitShape("BB_Water", pos, 0.0f).empty()) {
            return true;
        }
    }
    if (!player->m_Koopa2D) {
        return false;
    }
    f32 height =
        player->m_Style->m_HitOffsetY + (player->m_Style->m_HitSize.get_y() + player->m_Style->m_HitSize.get_y());
    math::Vec3 pos = player->m_Position + math::Vec3(0.0f, height * 0.7f, 0.0f);
    return !fld::col::FindHitShape("BB_Water", pos, 0.0f).empty();
}

// The entry `name` of wld::chr::s_jumpData (as player.cpp's).
static const chr::JumpData* FindJumpData(const char* name) {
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

static const math::Vec3& ZeroOffset() {
    static const math::Vec3 s_Zero(nn::util::Vector3f::ConstantZero);
    return s_Zero;
}

// 0x71008fabc8
void WaterUp::enter(Player* player) {
    player->getStateManager()->setSwimJumpData(true);
    player->changeAnime("泳ぎ", 0, 0.0f, false, false);
    chr::HitObj* hit = player->m_HitObj;
    hit->m_Rising = true;
    hit->isResolved = false;
    hit->pushCount = 0;
    for (s32 i = 0; i < 5; i++) {
        hit->pushes[i] = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    player->m_HitObj->m_Airborne = false;
    player->m_StatusFlags = (player->m_StatusFlags & ~chr::STATUS_AIR_MASK) | chr::STATUS_JUMP | 0x100;
    player->m_SystemCtrl->jumpCount = 0;
    // The bubbles of Bowser's level.
    switch (player->getKoopa2DLevel()) {
    case 0:
        player->entryEffect("Eff_chKPA_FLD_Bubble_Lv0", ZeroOffset());
        break;
    case 1:
        player->entryEffect("Eff_chKPA_FLD_Bubble_Lv1", ZeroOffset());
        break;
    case 2:
        player->entryEffect("Eff_chKPA_FLD_Bubble_Lv2", ZeroOffset());
        break;
    case 3:
        player->entryEffect("Eff_chKPA_FLD_Bubble_Lv3", ZeroOffset());
        break;
    default:
        break;
    }
    m_Time = 0.0f;
    // A new stroke unless it follows a jump: the jump starts again from the swim jump.
    State* prev = player->m_StateManager->m_Prev;
    if (prev == nullptr || prev->m_Id != STATE_JUMP) {
        const chr::JumpData* data = player->m_Jump.data;
        std::memcpy(player->m_Jump.params, data->params, sizeof(player->m_Jump.params));
        player->m_Jump.falling = false;
        player->m_Jump.started = false;
        player->m_Jump.step = 0;
        player->updateHitShape();
    }
}

// The A button: a new stroke in the water, else the jump out of it.
static void StrokeOrJump(Player* player, bool force) {
    if (IsKoopaInWater(player)) {
        player->m_StateManager->change(STATE_WATER_UP, force);
        return;
    }
    player->m_JumpDataOnce = false;
    player->m_Jump.data = FindJumpData(player->m_Style->m_JumpDataName);
    player->m_StateManager->change(STATE_JUMP);
    player->m_StatusFlags |= chr::STATUS_NO_HIP_ATTACK;
}

// 0x71008fae58
void WaterUp::update(Player* player) {
    g_MoveWork.waterUpEndTime = 200.0f;
    g_MoveWork.waterUpAnimeTime = 500.0f;
    m_Time += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate * (1000.0f / 60.0f);
    if (std::string_view(player->m_ModelLoads.m_AnimeNames[0].c_str()) == "泳ぎ" &&
        m_Time > g_MoveWork.waterUpAnimeTime) {
        player->changeAnime("水中上昇", 0, 0.0f, false, false);
    }
    player->getStateManager()->updateMoveSpeed();
    player->getStateManager()->updateHeight();
    player->getStateManager()->updateStickMove();
    if (m_Time > g_MoveWork.waterUpEndTime && !IsKoopaInWater(player)) {
        player->m_StateManager->change(STATE_FALL);
    }
    // The stroke has risen to its top: sink again.
    // FAKE: main tests the byte with `cmp w, #1` (not a bool load, which carries a 0..1 range).
    if (*reinterpret_cast<const u8*>(&player->getStateManager()->m_Player->m_Jump.falling) == 1) {
        player->m_StateManager->change(STATE_WATER_DOWN);
    }
    if (m_Time > g_MoveWork.waterUpEndTime && (hid::g_Manager->m_PadTrigger & hid::PAD_A)) {
        StrokeOrJump(player, true);
    }
    if ((hid::g_Manager->m_PadTrigger & hid::PAD_B) && IsKoopaInWater(player)) {
        player->m_StateManager->change(STATE_KOOPA_BREATH);
    }
}

// 0x71008fb4a8
void WaterUp::postCollision(Player* player) {
    // FIXME: m_DrawFlags bit 8 is not named.
    if (player->m_DrawFlags & 0x100) {
        player->m_SystemCtrl->moveVec = ZeroOffset();
    }
}

WaterUp::WaterUp(const char* name, s32 id) : State(name, id) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
