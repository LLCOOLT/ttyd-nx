// The battle unit data file enemy/atomic_teresa: fixed data for the battle data module, and the
// Atomic Boo's swarm of small Boos.

#include <cmath>
#include <cstring>
#include <random>

#include "math/math.h"
#include "math/matrix.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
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
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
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

static const s32 s_WaitTable[ATM_TERESA_BIKKURI_NUM] = {0, 2, 5, 7, 10, 12, 15, 17};

static const f32 s_BreathOffset[ATM_TERESA_NUM][2] = {
    {-30.0f, 8.0f},  {-28.0f, 10.0f}, {-26.0f, 6.0f},  {-24.0f, 30.0f}, {-22.0f, 16.0f}, {-20.0f, 50.0f},
    {-18.0f, 14.0f}, {-16.0f, 18.0f}, {-14.0f, 60.0f}, {-12.0f, 34.0f}, {-10.0f, 66.0f}, {-8.0f, 8.0f},
    {-6.0f, 28.0f},  {-4.0f, 40.0f},  {-2.0f, 46.0f},  {0.0f, 20.0f},   {2.0f, 26.0f},   {4.0f, 52.0f},
    {6.0f, 74.0f},   {8.0f, 68.0f},   {10.0f, 0.0f},   {12.0f, 28.0f},  {14.0f, 44.0f},  {16.0f, 72.0f},
    {18.0f, 42.0f},  {20.0f, 76.0f},  {22.0f, 56.0f},  {24.0f, 32.0f},  {26.0f, 4.0f},   {28.0f, 2.0f},
};

static const u8 s_IntplModes[7] = {0, 1, 2, 3, 4, 5, 6};

static inline snd::Handle PlayUnitSePos(BTLUNIT* unit, const char* name, const math::Vec3& pos) {
    return snd::se::PlayPos(name, GetSoundSignalName(unit, name).c_str(), pos.get_x(), pos.get_y(), pos.get_z(),
                            snd::Fade(0.0f), 0.0f, 1.0f);
}

// The swarm's frame (the GameCube release's teresa_ext_main): the Atomic Boo eased to its scale,
// then each Boo's texture animation, its wait and its state, and its pose placed. The counts run
// on the field clock's step (PouchData::fieldTimeStep).
// 0x7100706670
void TeresaExtMain() {
    f32 step = pouch::g_PouchData->fieldTimeStep;
    f32 scaleTo = atmic_teresa_scale;
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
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
            boo.wait = static_cast<f32>(s_WaitTable[i]);
            boo.timer = 50.0f;
            boo.state = 5;
            if (i == 0 && unit != nullptr) {
                PlayUnitSePos(unit, "SE_BTL_TRSAT_SurpriseThrob_TRS_Appear",
                              unit->m_Position * btl::ui::g_DispScale);
            }
            break;
        }
        case 5: {
            boo.timer -= step;
            if (boo.timer <= 25.0f && boo.timer + step > 25.0f) {
                atmic_teresa_scale -= 0.05f;
                if (i == 0 && unit != nullptr) {
                    PlayUnitSePos(unit, "SE_BTL_TRSAT_SurpriseThrob_Smaller",
                                  unit->m_Position * btl::ui::g_DispScale);
                }
            }
            f32 sx = pose->scale.get_x() + step * 0.02f;
            f32 sy = pose->scale.get_y() + step * 0.02f;
            pose->scale = math::Vec3(sx, sy, pose->scale.get_z());
            if (boo.timer <= 0.0f) {
                pose->flags |= 2;
                boo.vel = math::Vec3(0.0f, 0.0f, 0.0f);
                boo.state = 9;
                boo.timer = 150.0f;
                if (i == 0 && unit != nullptr) {
                    teresa[0].se = PlayUnitSePos(unit, "SE_BTL_TRSAT_SurpriseThrob_TRS_Move", pose->pos);
                }
            }
            break;
        }
        case 9:
        case 10:
        case 15: {
            f32 scale = btl::ui::g_DispScale;
            f32 phase = (teresa_count * 2.0f) / 360.0f;
            if (i != 0) {
                phase += static_cast<f32>(i) * 0.125f;
            }
            f32 rad = phase * 6.2831855f;
            boo.target = math::Vec3((nn::util::CosEst(rad) * 90.0f - 28.0f) * scale, 10.0f * scale,
                                    nn::util::SinEst(rad) * 90.0f * scale);
            pose->dir = (boo.target.get_z() < -28.0f * scale) ? 270.0f : 90.0f;
            boo.vel = (boo.target - pose->pos) / 10.0f;
            if (boo.state == 9) {
                boo.timer -= step;
                if (boo.timer <= 100.0f) {
                    boo.state = 10;
                    if (i == 0 && unit != nullptr) {
                        PlayUnitSePos(unit, "SE_BTL_TRSAT_SurpriseThrob_TRS_GoAround",
                                      unit->m_Position * btl::ui::g_DispScale);
                    }
                }
            } else if (boo.state == 10) {
                boo.timer -= step;
                if (boo.timer <= 0.0f) {
                    boo.vel = math::Vec3(0.0f, 0.0f, 0.0f);
                    boo.state = ATM_TERESA_STATE_BIKKURI_END;
                }
            } else {
                bool allEnd = true;
                for (s32 j = 0; j < ATM_TERESA_BIKKURI_NUM; j++) {
                    if (teresa[j].state != ATM_TERESA_STATE_BIKKURI_END) {
                        allEnd = false;
                        break;
                    }
                }
                if (allEnd) {
                    for (s32 j = 0; j < ATM_TERESA_BIKKURI_NUM; j++) {
                        teresa[j].state = 18;
                        teresa[j].animType = ATM_TERESA_ANIM_GATHER;
                        teresa[j].animFrame = 0.0f;
                        teresa[j].vel = math::Vec3(0.0f, 0.0f, 0.0f);
                    }
                }
            }
            break;
        }
        case 18:
            boo.state = 19;
            if (i == 0 && unit != nullptr) {
                PlayUnitSePos(unit, "SE_BTL_TRSAT_SurpriseThrob_TRS_Blindfold",
                              unit->m_Position * btl::ui::g_DispScale);
            }
            break;
        case 19:
            if (boo.animFrame >= 30.0f) {
                boo.state = 20;
                if (i == 0 && unit != nullptr) {
                    PlayUnitSePos(unit, "SE_BTL_TRSAT_SurpriseThrob_TRS_Surprise",
                                  unit->m_Position * btl::ui::g_DispScale);
                }
            }
            break;
        case 20:
            if (boo.animFrame >= 180.0f) {
                boo.animType = ATM_TERESA_ANIM_FLOAT;
                boo.state = 23;
                boo.animFrame = 0.0f;
                boo.timer = 60.0f;
                boo.wait = static_cast<f32>(s_WaitTable[i]);
                pose->dir = 90.0f;
                if (i == 7 && unit != nullptr) {
                    teresa[0].se = PlayUnitSePos(unit, "SE_BTL_TRSAT_SurpriseThrob_TRS_MoveBack", pose->pos);
                }
            }
            break;
        case 23: {
            f32 scale = btl::ui::g_DispScale;
            std::uniform_int_distribution<s32> dist(0, 89);
            f32 rx = static_cast<f32>(dist(math::g_RandomEngine));
            f32 ry = static_cast<f32>(dist(math::g_RandomEngine));
            boo.target = math::Vec3(((x - 24.0f) + rx) * scale, ((y - 24.0f) + ry) * scale,
                                    ((z - 30.0f) - static_cast<f32>(i) * 0.05f) * scale);
            boo.timer = 60.0f;
            boo.state = 25;
            break;
        }
        case 25: {
            boo.vel = (boo.target - pose->pos) / 10.0f;
            boo.timer -= step;
            if (boo.timer <= 0.0f) {
                boo.vel = math::Vec3(0.0f, 0.0f, 0.0f);
                boo.state = ATM_TERESA_STATE_GATHERED;
                pose->flags &= ~2;
                if (i == 0 && unit != nullptr) {
                    PlayUnitSePos(unit, "SE_BTL_TRSAT_SurpriseThrob_Bigger",
                                  unit->m_Position * btl::ui::g_DispScale);
                }
            }
            break;
        }
        case ATM_TERESA_STATE_SHRINK:
        case 71: {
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
            pose->pos = math::Vec3((x - 15.0f) * scale, (y - 5.0f) * scale, (z + 5.0f) * scale);
            pose->scale = math::Vec3(1.0f, 1.0f, pose->scale.get_z());
            boo.start = pose->pos;
            boo.target = math::Vec3((hx + s_BreathOffset[i][0] - 200.0f) * scale,
                                    (hy + s_BreathOffset[i][1] - 35.0f) * scale,
                                    (hz - static_cast<f32>(i) * 0.05f) * scale);
            boo.timer = 0.0f;
            boo.state = 53;
            boo.wait = static_cast<f32>(i) * 3.0f;
            std::uniform_int_distribution<s32> dist(0, 6);
            boo.intplMode = s_IntplModes[dist(math::g_RandomEngine)];
            break;
        }
        case 53:
            atmic_teresa_scale += -0.06f;
            boo.state = 55;
            break;
        case 55: {
            f32 s = pose->scale.get_x() + step * 0.04f;
            if (s < 1.0f) {
                s = 1.0f;
            }
            pose->scale = math::Vec3(s, s, pose->scale.get_z());
            s32 t = static_cast<s32>(std::fminf(boo.timer, 30.0f));
            pose->pos.set_x(IntplValue(boo.start.get_x(), boo.target.get_x(), boo.intplMode, t, 30, false));
            pose->pos.set_y(IntplValue(boo.start.get_y(), boo.target.get_y(), boo.intplMode, t, 30, false));
            pose->pos.set_z(IntplValue(boo.start.get_z(), boo.target.get_z(), boo.intplMode, t, 30, false));
            if (boo.timer >= 30.0f) {
                boo.state = 60;
            }
            boo.timer += step;
            break;
        }
        case 63: {
            f32 scale = btl::ui::g_DispScale;
            std::uniform_int_distribution<s32> dist(0, 89);
            f32 rx = static_cast<f32>(dist(math::g_RandomEngine));
            f32 ry = static_cast<f32>(dist(math::g_RandomEngine));
            boo.target = math::Vec3(((x - 30.0f) + rx) * scale, ((y - 30.0f) + ry) * scale,
                                    ((z - 30.0f) - static_cast<f32>(i) * 0.05f) * scale);
            boo.timer = 60.0f;
            boo.state = 65;
            break;
        }
        case 65:
            boo.vel = (boo.target - pose->pos) / 7.5f;
            boo.timer -= step;
            if (boo.timer <= 0.0f) {
                boo.vel = math::Vec3(0.0f, 0.0f, 0.0f);
                boo.state = 70;
            }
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
