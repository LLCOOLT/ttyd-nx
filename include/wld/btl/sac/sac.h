#pragma once

// The special moves (star powers) behind the script functions of namespace btl::sac. They keep the shape of the
// GameCube battle code: a step returns non-zero when it is finished, 0 to be called again. The names are
// invented after the script functions that call them.

#include <string.h>

#include "math/vector.h"
#include "nn/mem/mem_StandardAllocator.h"
#include "types.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/handle.h"
#include "wld/btl/item/item.h"
#include "wld/btl/unit/model.h"
#include "wld/res/res.h"

namespace wld {
namespace btl {

namespace unit {
class BTLUNIT;
class UNITPARTS;
}  // namespace unit

// The heap the special moves' work buffers come from (also defined as s_NodeAllocator in
// src/wld/system.cpp).
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) nn::mem::StandardAllocator g_BattleAllocator;

/** The damage functions the special moves call, as battle.h declares them (it is not included here). */
s32 BattleCheckDamage(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* part,
                      data::WEAPON* weapon, u32 flags);
void BattleDamageDirect(s32 attackerId, unit::BTLUNIT* target, unit::UNITPARTS* part, s32 damage, s32 fpDamage,
                        s32 fpLost, u32 result, u32 pattern, s32 unused, u32 soundKind, bool canWake, s32 sourceId,
                        u32 soundFlags);

namespace sac {

/** The value of the battle parameter `name`, which must exist. */
inline f32 GetParam(const char* name) {
    data::ParamData* param = static_cast<data::ParamData*>(
        data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum");
    while (param->m_Name == nullptr || strcmp(param->m_Name, name) != 0) {
        param++;
    }
    return param->m_Value;
}

/** Deletes the item that `handle` holds and clears the handle. */
inline void DeleteModel(item::ItemHandle& handle) {
    item::Item* model = handle.get();
    if (model != nullptr) {
        model->remove();
        handle.reset();
    }
}

/**
 * The genki game: the per-frame step of main_genki (`first` on the script function's first call; the partner's unit and
 * the mode), the clean-up of end_genki, and the throw of a star from a free shot slot.
 */
s32 MainGenki(bool first, s32 partyId, s32 mode);
void GenkiEnd();
void GenkiWeaponEntry();

/** Places the buttons of a round of the deka game on its gauge at random. */
void DekaCreateTiming();

/** The muki and suki games' per-frame steps (`first` on the script function's first call; `arg` is kept but not read). */
s32 MainMuki(bool first, s32 arg);
s32 MainSuki(bool first, s32 arg);

/**
 * The zubastar's game and the pieces of the screen that fly off after it. Both return 2 when they are over, 0 before.
 */
s32 ZubaStarMain(bool first);
s32 ZubaStarBomb(bool first);

/**
 * The scissor game's drawing (scissor_control), the triangulation of the closed loop, the crossing of two
 * segments and whether a chord is a diagonal of the loop.
 */
s32 ScissorControl(bool first);
void Tess(math::Vec2* points, s32 count);
bool ScissorIntersection(f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3, f32 x4, f32 y4, f32* ox, f32* oy);
bool ScissorCross(math::Vec2* a, math::Vec2* b, math::Vec2* points, s32 count);

/** Hide and show the Bob-ombs of the Bomb Squad on the stage, and the bumps of Whacka, during a move. */
void BomzouHide();
void BomzouShow();
void TankobuHide();
void TankobuShow();

/**
 * Runs the event `event` (function `func`) of every enemy that stays on the stage, and of the shell
 * that guards Mario if one does (the sac script functions of the same names; their code is out of line).
 */
void RunEnemySlideEvent(const char* event, const char* func);
void RunKouraEvent(const char* event, const char* func);

/** The bakugame. */
void BakuGameInit();
s32 MainStar();
void BakuGameEnd();
/**
 * The bakugame's per-frame step (`first` on the script function's first call, the indices of Mario's and the partner's
 * units) and the Shy Guy stand-in's exit. BakuGameMain returns 2 when the bomb has gone off, with the side
 * that held it, the gauge (0 to 110) and the level it reached (-1 for none, 2 to 4).
 */
s32 BakuGameMain(bool first, s32 marioId, s32 partyId, s32& holder, s32& gauge, s32& level);
s32 BakuGameHeihoReturn(bool first);

/** The deka game's per-frame step (`first` on the script function's first call). */
s32 DekaMain(bool first, s32 arg);

/** The scissor game: ScissorDamage returns the damage, before the hit when `pre` is set. */
void ScissorInit();
s32 StarControlScissor();
s32 ScissorTimerMain();
void ScissorOffscreen(math::Vec3& min, math::Vec3& max);
s32 ScissorDamage(bool pre);
void ScissorEnd();

/** The zubastar. */
void ZubaStarInit();
s32 MainStarZubaStar();
void ZubaStarEnd();

}  // namespace sac
}  // namespace btl
}  // namespace wld
