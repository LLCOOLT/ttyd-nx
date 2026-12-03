// The battle unit data file enemy/atomic_teresa: fixed data for the battle data module, and the
// Atomic Boo's swarm of small Boos.

#include <cstring>

#include "math/matrix.h"
#include "pouch/pouch.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/enemy/atomic_teresa.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/fld/nannpc.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA atmic_teresa_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {51, "predead_event"},
    {0, 0},
};

data::UNITFIXDATA unit_atmic_teresa("ENEMY_ATMIC_TERESA_BASIC_PARAM", 0x4, "ENEMY_ATMIC_TERESA_REGIST_STATUS", 1,
                                    "atomicTeresa_parts", "atomicTeresa_init_event", atmic_teresa_data_table);

AtmTeresa* teresa;
f32 teresa_count;
s32 atmic_teresa_id = -1;
s32 target_unit_id = -1;
s32 target_parts_id = -1;
f32 atmic_teresa_scale = 1.0f;

// The swarm's set-up: the 30 Boos allocated, each pose shown below the stage facing right and
// each Boo floating at state 0 with no velocity (the GameCube release's teresa_ext_init).
// 0x7100706460
void TeresaExtInit() {
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table;
    teresa = static_cast<AtmTeresa*>(g_BattleAllocator.Allocate(sizeof(AtmTeresa) * ATM_TERESA_NUM, 0x20));
    std::memset(teresa, 0, sizeof(AtmTeresa) * ATM_TERESA_NUM);
    for (s32 i = 0; i < fld::nannpc::GetMassWork().num; i++, pose++) {
        pose->flags = 1;
        pose->mtx = math::Mtx43::Identity();
        pose->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
        pose->dir = 90.0f;
        AtmTeresa& b = teresa[i];
        b.state = 0;
        b.animType = ATM_TERESA_ANIM_FLOAT;
        b.animFrame = 0;
        b.vel = math::Vec3(0.0f, 0.0f, 0.0f);
    }
}

// The swarm's frame (the GameCube release's teresa_ext_main): the Atomic Boo eased to its scale,
// then each Boo's texture animation, its wait and its state, and its pose placed. The counts run
// on the field clock's step (PouchData::fieldTimeStep).
// 0x7100706670
void TeresaExtMain() {
    f32 step = pouch::g_PouchData->fieldTimeStep;
    f32 scaleTo = atmic_teresa_scale;
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table;
    BTLUNIT* unit = g_BattleWork->getUnit(atmic_teresa_id);
    BTLUNIT* target = g_BattleWork->getUnit(target_unit_id);
    teresa_count += step;
    if (teresa_count >= 360.0f) {
        teresa_count -= 360.0f;
    }
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;
    if (unit != nullptr) {
        f32 sx = unit->m_Scale.get_x();
        f32 sz = unit->m_Scale.get_z();
        if (sx > scaleTo) {
            sx -= step * 0.005f;
            if (sx < scaleTo) {
                sx = scaleTo;
            }
            unit->m_Scale = math::Vec3(sx, sx, sz);
        }
        x = unit->m_Position.get_x();
        y = unit->m_Position.get_y() + 40.0f;
        z = unit->m_Position.get_z();
        if (sx < scaleTo) {
            sx += step * 0.005f;
            if (sx > scaleTo) {
                sx = scaleTo;
            }
            unit->m_Scale = math::Vec3(sx, sx, sz);
        }
    }
    // TODO: the target's hit position (hx, hy, hz; NaN without a target): the part
    // target_parts_id of `target`, at its position (or its body's position plus its offset, the
    // x mirrored by the unit's direction) plus its hit offsets scaled by the unit's size, z less 10.
    (void)target;

    for (s32 i = 0; i < fld::nannpc::GetMassWork().num; i++, pose++) {
        AtmTeresa& boo = teresa[i];
        f32 frame = boo.animFrame + step;
        s32 texId;
        if (boo.animType == ATM_TERESA_ANIM_GATHER) {
            boo.animFrame = frame;
            texId = 8;
            if (frame > 30.0f) {
                texId = frame < 44.0f ? (s32)((frame - 30.0f) * 0.5f + 9.0f) : 15;
            }
        } else {
            if (frame >= 24.0f) {
                frame -= 24.0f;
            }
            boo.animFrame = frame;
            texId = (s32)(frame / 3.0f);
        }
        pose->texId = texId;
        if (boo.wait > 0.0f) {
            boo.wait -= step;
            if (boo.wait < 0.0f) {
                boo.wait = 0.0f;
            }
            continue;
        }
        // The pose moves by the velocity, never below the floor; its sound follows.
        math::Vec3 pos = pose->pos + boo.vel;
        if (pos.get_y() < 0.0f) {
            pos.set_y(0.0f);
        }
        pose->pos = pos;
        if (boo.se.isValid()) {
            snd::se::SetPos(boo.se, pose->pos.get_x(), pose->pos.get_y(), pose->pos.get_z());
        }
        switch (boo.state) {
        case 0:
            pose->dir = 90.0f;
            pose->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            pose->scale = math::Vec3(1.0f, 1.0f, pose->scale.get_z());
            break;
        case 1: {
            f32 scale = btl::ui::g_DispScale;
            pose->flags &= ~2;
            pose->pos = math::Vec3(x * scale, y * scale, (z - 5.0f) * scale);
            pose->scale = math::Vec3(0.0f, 0.0f, pose->scale.get_z());
            // TODO: the rest of the state: the velocity at angle i * 45 degrees (3 times its
            // cosine and sine, scaled), the wait from the GameCube release's waits table, the timer
            // 50 and state 5.
            break;
        }
        // TODO: states 5 to 71 of the bikkuri and breath attacks (the GameCube release's
        // teresa_ext_main), with the counts on the field clock's step and the positions in display
        // units (btl::ui::g_DispScale).
        default:
            break;
        }
    }
}

// The body of teresa_wait_breath: once all 30 Boos reached the end of the breath's stream
// (60), each continues (63) after a wait of 30 frames; 2 then, else 0.
// 0x7100708030
s32 TeresaWaitBreath() {
    AtmTeresa* t = teresa;
    for (s32 i = 0; i < ATM_TERESA_NUM; i++) {
        if (t[i].state != 60) {
            return 0;
        }
    }
    for (s32 i = 0; i < ATM_TERESA_NUM; i++) {
        t[i].state = 63;
        t[i].wait = 30.0f;
    }
    return 2;
}

// The body of teresa_wait_breath2: once all 30 Boos reached the end of their return (70), each
// shrinks away (71) and the Atomic Boo eases back to full size; 2 then, else 0.
// 0x71007082b0
s32 TeresaWaitBreath2() {
    AtmTeresa* t = teresa;
    for (s32 i = 0; i < ATM_TERESA_NUM; i++) {
        if (t[i].state != 70) {
            return 0;
        }
    }
    for (s32 i = 0; i < ATM_TERESA_NUM; i++) {
        t[i].state = 71;
    }
    atmic_teresa_scale = 1.0f;
    return 2;
}

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
