// The battle unit data file enemy/atomic_teresa: fixed data for the battle data module, and the
// Atomic Boo's swarm of small Boos.

#include <cmath>
#include <cstring>

#include "math/math.h"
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
    f32 hx = NAN;
    f32 hy = NAN;
    f32 hz = NAN;
    if (target != nullptr) {
        math::Vec3 hit = target->getHitPos(target->getParts(target_parts_id));
        hx = hit.get_x();
        hy = hit.get_y();
        hz = hit.get_z() - 10.0f;
    }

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
            f32 deg = static_cast<f32>(i) * 45.0f;
            boo.vel = math::Vec3(math::CosDeg(deg) * 3.0f * scale, math::SinDeg(deg) * 3.0f * scale, 0.0f);
            boo.wait = static_cast<f32>((i % ATM_TERESA_BIKKURI_NUM) * 2);
            boo.timer = 50.0f;
            boo.state = 5;
            break;
        }
        case 5: {
            f32 scale = btl::ui::g_DispScale;
            f32 s = pose->scale.get_x() + step * 0.05f;
            if (s > 1.0f) {
                s = 1.0f;
            }
            pose->scale = math::Vec3(s, s, pose->scale.get_z());
            boo.vel *= 0.9f;
            boo.timer -= step;
            if (boo.timer <= 0.0f) {
                boo.timer = 10.0f;
                boo.state = 10;
                boo.start = pose->pos;
                boo.target = math::Vec3(x * scale, y * scale, (z - 5.0f) * scale);
            }
            break;
        }
        case 10: {
            f32 scale = btl::ui::g_DispScale;
            math::Vec3 goal(x * scale, y * scale, (z - 5.0f) * scale);
            boo.vel = (goal - pose->pos) / 10.0f;
            boo.timer -= step;
            if (boo.timer <= 0.0f) {
                boo.vel = math::Vec3::Zero();
                boo.state = ATM_TERESA_STATE_GATHERED;
                pose->flags &= ~2;
                if (i == 0 && unit != nullptr) {
                    unit->playSePos("SE_BTL_TRSAT_SurpriseThrob_Bigger", 0.0f, 1.0f, 1.0f);
                }
            }
            break;
        }
        case ATM_TERESA_STATE_SHRINK: {
            f32 s = pose->scale.get_x() - step * 0.05f;
            pose->scale = math::Vec3(s, s, pose->scale.get_z());
            if (s <= 0.0f) {
                boo.state = 0;
            }
            break;
        }
        case 50:
            pose->dir = 90.0f;
            pose->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            pose->scale = math::Vec3(1.0f, 1.0f, pose->scale.get_z());
            break;
        case ATM_TERESA_STATE_BREATH_HIT:
        case ATM_TERESA_STATE_BREATH_MISS: {
            f32 scale = btl::ui::g_DispScale;
            pose->flags &= ~2;
            pose->pos = math::Vec3(x * scale, y * scale, (z - 5.0f) * scale);
            boo.start = pose->pos;
            boo.target = math::Vec3(hx * scale, hy * scale, hz * scale);
            boo.timer = 20.0f;
            boo.state = 55;
            break;
        }
        case 55:
            boo.timer -= step;
            if (boo.timer <= 0.0f) {
                boo.state = 60;
            } else {
                f32 t = (20.0f - boo.timer) / 20.0f;
                pose->pos = boo.start + (boo.target - boo.start) * t;
            }
            break;
        case 63:
            if (unit != nullptr) {
                unit->playSePos("SE_BTL_TRSAT_SurpriseThrob_TRS_Surprise", 0.0f, 1.0f, 1.0f);
            }
            boo.state = 20;
            break;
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
