#pragma once

// The special moves (star powers) behind the script natives of namespace btl::sac. The
// functions are not decompiled yet; they keep the GameCube battle code's shape (a step returns
// non-zero when it is finished, 0 to be called again). The names are invented after the
// natives that call them (NAME_PROVENANCE.md).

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

// The heap the special moves' work buffers come from (0x710254cbd8; also defined as
// s_NodeAllocator in src/unknown/71003fd520.cpp).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) nn::mem::StandardAllocator g_BattleAllocator;

// The damage functions the special moves call (0x71004670f0, 0x7100461150), as battle.h declares
// them (it is not included here).
s32 BattleCheckDamage(unit::BTLUNIT* attacker, unit::BTLUNIT* target, unit::UNITPARTS* parts,
                       data::WEAPON* weapon, u32 flags);
void BattleDamageDirect(s32 attackerId, unit::BTLUNIT* target, unit::UNITPARTS* parts, s32 damage, s32 fpDamage,
                        s32 code, u32 attribute, u32 flags, s32 element, u32 special, bool noGuard, s32 pattern,
                        u32 extra);

namespace sac {

// The value of the battle parameter `name`, which must exist: the special moves' inlined lookup
// (it reads the parameter count without using it).
inline f32 GetParam(const char* name) {
    data::ParamData* param = static_cast<data::ParamData*>(
        data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum");
    while (param->m_Name == nullptr || strcmp(param->m_Name, name) != 0) {
        param++;
    }
    return param->m_Value;
}

// Deletes the item a handle names (slot 2 of its vtable, Chr::attach in chr.h's naming) and
// clears the handle.
inline void DeleteModel(item::ItemHandle& handle) {
    item::Item* model = handle.get();
    if (model != nullptr) {
        model->attach();
        handle.reset();
    }
}

// The genki game (0x71004cb9f0, 0x71004d0260, 0x71004d0700): the per-frame step of main_genki
// (`first` on the native's first call; the partner's unit and the mode), the clean-up of
// end_genki, and the throw of a star from a free shot slot.
s32 MainGenki(bool first, s32 partyId, s32 mode);
void GenkiEnd();
void GenkiWeaponEntry();

// The deka game's button timings (0x71004cb0c0).
void DekaCreateTiming();

// The muki and suki games' per-frame steps (0x71004d0890, 0x71004d6e70).
s32 MainMuki(bool first, s32 arg);
s32 MainSuki(bool first, s32 arg);

// The zubastar's drawing and its bomb (0x71004d8c20, 0x71004da880).
s32 ZubaStarMain(bool first);
s32 ZubaStarBomb(bool first);

// The scissor game's drawing (scissor_control, 0x71004d4710), the triangulation of the closed
// loop (0x71004d3700), the crossing of two segments (0x71004d4f20) and whether a chord is a
// diagonal of the loop (0x71004d67d0).
s32 ScissorControl(bool first);
void Tess(math::Vec2* points, s32 count);
bool ScissorIntersection(f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3, f32 x4, f32 y4, f32* ox, f32* oy);
bool ScissorCross(math::Vec2* a, math::Vec2* b, math::Vec2* points, s32 count);

// Hide and show the bomzou and tankobu units during a move (0x71004c1120,
// 0x71004c1240, 0x71004c1360, 0x71004c1460).
void BomzouHide();
void BomzouShow();
void TankobuHide();
void TankobuShow();

// Runs the event `event` (function `func`) of every enemy that stays on the stage, and of the shell
// that guards Mario if one does (the sac natives of the same names; their code is out of line).
void RunEnemySlideEvent(const char* event, const char* func);
void RunKouraEvent(const char* event, const char* func);

// The bakugame (0x71004c1a60, 0x71004c1560, 0x71004c1ce0).
void BakuGameInit();
s32 MainStar();
void BakuGameEnd();
// The bakugame's per-frame step (0x71004c1e40; `first` on the native's first call, the
// indices of Mario's and the partner's units) and the Shy Guy stand-in's exit (0x71004c6c70).
// BakuGameMain returns 2 when the bomb has gone off, with the side that held it, the gauge
// (0 to 110) and the level it reached (-1 for none, 2 to 4).
s32 BakuGameMain(bool first, s32 marioId, s32 partyId, s32& holder, s32& gauge, s32& level);
s32 BakuGameHeihoReturn(bool first);

// The deka game's per-frame step (0x71004c6ff0; `first` on the native's first call).
s32 DekaMain(bool first, s32 arg);

// The scissor game (0x71004d6230, 0x71004d3b90, 0x71004d44e0, 0x71004d5d70, 0x71004d5390,
// 0x71004d6700): ScissorDamage returns the damage, before the hit when `pre` is set.
void ScissorInit();
s32 StarControlScissor();
s32 ScissorTimerMain();
void ScissorOffscreen(math::Vec3& min, math::Vec3& max);
s32 ScissorDamage(bool pre);
void ScissorEnd();

// The zubastar (0x71004dad00, 0x71004d8700, 0x71004daf10).
void ZubaStarInit();
s32 MainStarZubaStar();
void ZubaStarEnd();

}  // namespace sac
}  // namespace btl
}  // namespace wld
