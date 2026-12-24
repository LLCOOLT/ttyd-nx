// The battle unit data file enemy/atomic_teresa (Atomic Boo): fixed data for the battle data module, and the Atomic
// Boo's swarm of small Boos.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>

#include "math/interp.h"
#include "math/math.h"
#include "math/matrix.h"
#include "math/random.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/event.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/enemy/atomic_teresa.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/nannpc/constants.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA atmic_teresa_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_atmic_teresa("ENEMY_ATMIC_TERESA_BASIC_PARAM", UNITATTR_Fly,
                                    "ENEMY_ATMIC_TERESA_REGIST_STATUS", 1, "atomicTeresa_parts",
                                    "atomicTeresa_init_event", atmic_teresa_data_table);

AtmTeresa* teresa;
f32 teresa_count;
s32 atmic_teresa_id = -1;
s32 target_unit_id = -1;
s32 target_parts_id = -1;
f32 atmic_teresa_scale = 1.0f;

/**
 * The swarm's set-up: the 30 Boos allocated, each pose shown below the stage facing right and each Boo
 * hidden and still (the GameCube release's teresa_ext_init).
 */
void TeresaExtInit() {
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
    teresa = static_cast<AtmTeresa*>(g_BattleAllocator.Allocate(sizeof(AtmTeresa) * ATM_TERESA_NUM, 0x20));
    std::memset(teresa, 0, sizeof(AtmTeresa) * ATM_TERESA_NUM);
    for (s32 i = 0; i < fld::nannpc::GetMassWork().num; i++, pose++) {
        pose->flags = fld::nannpc::EXTPOSE_FLAG_DispOn;
        pose->mtx = math::Mtx43::Identity();
        pose->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
        pose->dir = 90.0f;
        AtmTeresa& b = teresa[i];
        b.state = ATM_TERESA_STATE_NONE;
        b.animType = ATM_TERESA_ANIM_FLOAT;
        b.animFrame = 0;
        b.vel = math::Vec3(0.0f, 0.0f, 0.0f);
    }
}

/** How long each Boo of the startle waits before it starts, in frames. */
static const s32 s_WaitTable[ATM_TERESA_BIKKURI_NUM] = {0, 2, 5, 7, 10, 12, 15, 17};

/** Where each Boo of the breath flies to, as an offset at the target. */
static const f32 s_BreathOffset[ATM_TERESA_NUM][2] = {
    {-30.0f, 8.0f},
    {-28.0f, 10.0f},
    {-26.0f, 6.0f},
    {-24.0f, 30.0f},
    {-22.0f, 16.0f},
    {-20.0f, 50.0f},
    {-18.0f, 14.0f},
    {-16.0f, 18.0f},
    {-14.0f, 60.0f},
    {-12.0f, 34.0f},
    {-10.0f, 66.0f},
    {-8.0f, 8.0f},
    {-6.0f, 28.0f},
    {-4.0f, 40.0f},
    {-2.0f, 46.0f},
    {0.0f, 20.0f},
    {2.0f, 26.0f},
    {4.0f, 52.0f},
    {6.0f, 74.0f},
    {8.0f, 68.0f},
    {10.0f, 0.0f},
    {12.0f, 28.0f},
    {14.0f, 44.0f},
    {16.0f, 72.0f},
    {18.0f, 42.0f},
    {20.0f, 76.0f},
    {22.0f, 56.0f},
    {24.0f, 32.0f},
    {26.0f, 4.0f},
    {28.0f, 2.0f},
};

/** The curves the Boos of the breath move by, chosen at random. */
static const u8 s_IntplModes[7] = {
    math::MOVE_TYPE_LINEAR,
    math::MOVE_TYPE_ACCEL,
    math::MOVE_TYPE_DOUBLE_ACCEL,
    math::MOVE_TYPE_TRIPLE_ACCEL,
    math::MOVE_TYPE_DECEL,
    math::MOVE_TYPE_DOUBLE_DECEL,
    math::MOVE_TYPE_TRIPLE_DECEL,
};

/** Plays sound `name` of the unit at a place on the stage. */
static inline snd::Handle PlayUnitSePos(BTLUNIT* unit, const char* name, const math::Vec3& pos) {
    return snd::se::PlayPos(name, GetSoundSignalName(unit, name).c_str(), pos.get_x(), pos.get_y(), pos.get_z(),
                            snd::Fade(0.0f), 0.0f, 1.0f);
}

/** A random whole number from 0 to `max`. */
static inline s32 RandTo(s32 max) {
    return std::uniform_int_distribution<s32>(0, max)(math::g_RandomEngine);
}

/**
 * The swarm's frame (the GameCube release's teresa_ext_main): the Atomic Boo eased to its scale, then each
 * Boo's texture animation, its wait and its state, and its pose placed. The timers count in frames.
 */
void TeresaExtMain() {
    fld::nannpc::MassNpc* pose = fld::nannpc::GetMassWork().table.get();
    BTLUNIT* unit = g_BattleWork->getUnit(atmic_teresa_id);
    BTLUNIT* target = g_BattleWork->getUnit(target_unit_id);
    teresa_count = GetFieldTimeStep() + teresa_count;
    if (teresa_count >= 360.0f) {
        teresa_count -= 360.0f;
    }
    f32 y;
    f32 x;
    f32 z;
    if (unit != nullptr) {
        x = unit->m_Position.get_x();
        y = unit->m_Position.get_y() + 40.0f;
        z = unit->m_Position.get_z();
        f32 scaleTo = atmic_teresa_scale;
        f32 sx = unit->m_Scale.get_x();
        f32 sz = unit->m_Scale.get_z();
        if (sx > scaleTo) {
            sx -= GetFieldTimeStep() * 0.005f;
            if (sx <= scaleTo) {
                sx = scaleTo;
            }
            SetPositionKeep(unit->m_Scale, sx, sx, sz);
        }
        if (sx < scaleTo) {
            sx += GetFieldTimeStep() * 0.005f;
            if (sx >= scaleTo) {
                sx = scaleTo;
            }
            SetPositionKeep(unit->m_Scale, sx, sx, sz);
        }
    }
    f32 hx;
    f32 hy;
    f32 hz = NAN;
    if (target != nullptr) {
        math::Vec3 hit = target->getHitPos(target->getParts(target_parts_id));
        hx = hit.get_x();
        hy = hit.get_y();
        hz = hit.get_z() - 10.0f;
    }

    for (s32 i = 0; i < fld::nannpc::GetMassWork().num; i++, pose++) {
        AtmTeresa& boo = teresa[i];
        s32 texId;
        if (boo.animType == ATM_TERESA_ANIM_GATHER) {
            f32 frame = GetFieldTimeStep() + boo.animFrame;
            boo.animFrame = frame;
            if (frame <= 30.0f) {
                texId = 8;
            } else if (frame < 44.0f) {
                texId = static_cast<s32>((frame - 30.0f) * 0.5f + 9.0f);
            } else {
                texId = 15;
            }
        } else {
            f32 frame = GetFieldTimeStep() + boo.animFrame;
            if (frame >= 24.0f) {
                frame -= 24.0f;
            }
            boo.animFrame = frame;
            texId = static_cast<s32>(frame / 3.0f);
        }
        pose->texId = texId;
        math::Vec3 at = pose->pos;
        if (boo.wait > 0.0f) {
            boo.wait -= GetFieldTimeStep();
            if (boo.wait < 0.0f) {
                boo.wait = 0.0f;
            }
        } else {
            // The pose moves by the velocity, never below the floor; its sound follows.
            pose->pos.set_x(at.get_x() + boo.vel.get_x());
            pose->pos.set_y(at.get_y() + boo.vel.get_y());
            pose->pos.set_z(at.get_z() + boo.vel.get_z());
            if (pose->pos.get_y() < 0.0f) {
                pose->pos.set_y(0.0f);
            }
            if (boo.se.isValid()) {
                snd::se::SetPos(boo.se, pose->pos.get_x(), pose->pos.get_y(), pose->pos.get_z());
            }
            switch (boo.state) {
            case ATM_TERESA_STATE_NONE:
                pose->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
                pose->dir = 90.0f;
                pose->scale.set_x(1.0f);
                pose->scale.set_y(1.0f);
                break;
            case ATM_TERESA_STATE_BIKKURI: {
                pose->flags &= ~fld::nannpc::EXTPOSE_FLAG_Pera;
                f32 scale = btl::ui::g_DispScale;
                pose->pos = math::Vec3(x * scale, y * scale, (z - 5.0f) * scale);
                pose->scale.set_x(0.0f);
                pose->scale.set_y(0.0f);
                f32 rad = static_cast<f32>(i) * 0.785398f;
                math::Vec3 dir;
                dir.set_x(scale * (math::CosRad(rad) * 3.0f));
                dir.set_y(scale * (math::SinRad(rad) * 3.0f));
                boo.vel = dir.XY();
                boo.wait = static_cast<f32>(s_WaitTable[i]);
                boo.timer = 50.0f;
                boo.state = ATM_TERESA_STATE_BIKKURI_APPEAR;
                if (i == 0) {
                    f32 px = unit->m_Position.get_x();
                    f32 py = unit->m_Position.get_y();
                    f32 pz = unit->m_Position.get_z();
                    f32 s = btl::ui::g_DispScale;
                    px = s * px;
                    py = s * py;
                    pz = s * pz;
                    snd::se::PlayPos("SE_BTL_TRSAT_SurpriseThrob_TRS_Appear",
                                     GetSoundSignalName(unit, "SE_BTL_TRSAT_SurpriseThrob_TRS_Appear").c_str(),
                                     px, py, pz,
                                     snd::Fade(0.0f), 0.0f, 1.0f);
                }
                break;
            }
            case ATM_TERESA_STATE_BIKKURI_APPEAR: {
                boo.timer -= GetFieldTimeStep();
                f32 step = GetFieldTimeStep();
                if (boo.timer <= 25.0f && boo.timer + step > 25.0f) {
                    atmic_teresa_scale -= 0.05f;
                    if (i == 0) {
                        f32 px = unit->m_Position.get_x();
                        f32 py = unit->m_Position.get_y();
                        f32 pz = unit->m_Position.get_z();
                        f32 s = btl::ui::g_DispScale;
                        px = s * px;
                        py = s * py;
                        pz = s * pz;
                        snd::se::PlayPos("SE_BTL_TRSAT_SurpriseThrob_Smaller",
                                         GetSoundSignalName(unit, "SE_BTL_TRSAT_SurpriseThrob_Smaller").c_str(),
                                         px, py, pz,
                                         snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                pose->scale.set_x(pose->scale.get_x() + GetFieldTimeStep() * 0.02f);
                pose->scale.set_y(pose->scale.get_y() + GetFieldTimeStep() * 0.02f);
                if (boo.timer <= 0.0f) {
                    pose->flags |= fld::nannpc::EXTPOSE_FLAG_Pera;
                    boo.vel = math::Vec3(0.0f, 0.0f, 0.0f);
                    boo.state = ATM_TERESA_STATE_BIKKURI_MOVE;
                    boo.timer = 150.0f;
                    if (i == 0) {
                        boo.se = snd::se::PlayPos("SE_BTL_TRSAT_SurpriseThrob_TRS_Move",
                                                  GetSoundSignalName(unit, "SE_BTL_TRSAT_SurpriseThrob_TRS_Move").c_str(),
                                                  pose->pos.get_x(), pose->pos.get_y(), pose->pos.get_z(),
                                                  snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                break;
            }
            case ATM_TERESA_STATE_BIKKURI_MOVE: {
                f32 phase = i != 0 ? static_cast<f32>(i) * 0.125f + teresa_count * 2.0f / 360.0f
                                   : teresa_count * 2.0f / 360.0f;
                f32 rad = phase * 6.283184f;
                boo.target.set_x((std::cos(rad) * 90.0f - 100.0f) * btl::ui::g_DispScale);
                boo.target.set_y(10.0f * btl::ui::g_DispScale);
                boo.target.set_z((std::sin(rad) * 90.0f + 0.0f) * btl::ui::g_DispScale);
                pose->dir = !(pose->pos.get_x() >= -100.0f * btl::ui::g_DispScale) ? 270.0f : 90.0f;
                boo.vel.set_x((boo.target.get_x() - pose->pos.get_x()) / 10.0f);
                boo.vel.set_y((boo.target.get_y() - pose->pos.get_y()) / 10.0f);
                boo.vel.set_z((boo.target.get_z() - pose->pos.get_z()) / 10.0f);
                if (boo.timer <= 100.0f) {
                    boo.state = ATM_TERESA_STATE_BIKKURI_CIRCLE;
                    if (i == 0) {
                        f32 px = target->m_Position.get_x();
                        f32 py = target->m_Position.get_y();
                        f32 pz = target->m_Position.get_z();
                        f32 s = btl::ui::g_DispScale;
                        px = s * px;
                        py = s * py;
                        pz = s * pz;
                        snd::se::PlayPos("SE_BTL_TRSAT_SurpriseThrob_TRS_GoAround",
                                         GetSoundSignalName(unit, "SE_BTL_TRSAT_SurpriseThrob_TRS_GoAround").c_str(),
                                         px, py, pz,
                                         snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                boo.timer -= GetFieldTimeStep();
                break;
            }
            case ATM_TERESA_STATE_BIKKURI_CIRCLE: {
                f32 phase = i != 0 ? static_cast<f32>(i) * 0.125f + teresa_count * 2.0f / 360.0f
                                   : teresa_count * 2.0f / 360.0f;
                f32 rad = phase * 6.283184f;
                boo.target.set_x((std::cos(rad) * 90.0f - 100.0f) * btl::ui::g_DispScale);
                boo.target.set_y(10.0f * btl::ui::g_DispScale);
                boo.target.set_z((std::sin(rad) * 90.0f + 0.0f) * btl::ui::g_DispScale);
                pose->dir = !(pose->pos.get_x() >= -100.0f * btl::ui::g_DispScale) ? 270.0f : 90.0f;
                boo.vel.set_x((boo.target.get_x() - pose->pos.get_x()) / 10.0f);
                boo.vel.set_y((boo.target.get_y() - pose->pos.get_y()) / 10.0f);
                boo.vel.set_z((boo.target.get_z() - pose->pos.get_z()) / 10.0f);
                if (boo.timer <= 0.0f) {
                    boo.vel = math::Vec3(0.0f, 0.0f, 0.0f);
                    boo.state = ATM_TERESA_STATE_BIKKURI_END;
                }
                boo.timer -= GetFieldTimeStep();
                break;
            }
            case ATM_TERESA_STATE_BIKKURI_END: {
                f32 phase = i != 0 ? static_cast<f32>(i) * 0.125f + teresa_count * 2.0f / 360.0f
                                   : teresa_count * 2.0f / 360.0f;
                f32 rad = phase * 6.283184f;
                boo.target.set_x((std::cos(rad) * 90.0f - 100.0f) * btl::ui::g_DispScale);
                boo.target.set_y(10.0f * btl::ui::g_DispScale);
                boo.target.set_z((std::sin(rad) * 90.0f + 0.0f) * btl::ui::g_DispScale);
                pose->dir = !(pose->pos.get_x() >= -100.0f * btl::ui::g_DispScale) ? 270.0f : 90.0f;
                boo.vel.set_x((boo.target.get_x() - pose->pos.get_x()) / 10.0f);
                boo.vel.set_y((boo.target.get_y() - pose->pos.get_y()) / 10.0f);
                boo.vel.set_z((boo.target.get_z() - pose->pos.get_z()) / 10.0f);
                bool allEnd = true;
                AtmTeresa* t = teresa;
                for (s32 j = 0; j < ATM_TERESA_BIKKURI_NUM; j++) {
                    if (t[j].state != ATM_TERESA_STATE_BIKKURI_END) {
                        allEnd = false;
                        break;
                    }
                }
                if (allEnd) {
                    for (s32 j = 0; j < ATM_TERESA_BIKKURI_NUM; j++) {
                        t[j].state = ATM_TERESA_STATE_BIKKURI_COVER;
                        t[j].animType = ATM_TERESA_ANIM_GATHER;
                        t[j].animFrame = 0.0f;
                        t[j].vel = math::Vec3(0.0f, 0.0f, 0.0f);
                    }
                }
                break;
            }
            case ATM_TERESA_STATE_BIKKURI_COVER:
                boo.state = ATM_TERESA_STATE_BIKKURI_COVERED;
                if (i == 0) {
                    f32 px = target->m_Position.get_x();
                    f32 py = target->m_Position.get_y();
                    f32 pz = target->m_Position.get_z();
                    f32 s = btl::ui::g_DispScale;
                    px = s * px;
                    py = s * py;
                    pz = s * pz;
                    snd::se::PlayPos("SE_BTL_TRSAT_SurpriseThrob_TRS_Blindfold",
                                     GetSoundSignalName(unit, "SE_BTL_TRSAT_SurpriseThrob_TRS_Blindfold").c_str(),
                                     px, py, pz,
                                     snd::Fade(0.0f), 0.0f, 1.0f);
                }
                // fall through
            case ATM_TERESA_STATE_BIKKURI_COVERED:
                if (boo.animFrame >= 30.0f) {
                    boo.state = ATM_TERESA_STATE_BIKKURI_SURPRISE;
                    if (i == 0) {
                        f32 px = target->m_Position.get_x();
                        f32 py = target->m_Position.get_y();
                        f32 pz = target->m_Position.get_z();
                        f32 s = btl::ui::g_DispScale;
                        px = s * px;
                        py = s * py;
                        pz = s * pz;
                        snd::se::PlayPos("SE_BTL_TRSAT_SurpriseThrob_TRS_Surprise",
                                         GetSoundSignalName(unit, "SE_BTL_TRSAT_SurpriseThrob_TRS_Surprise").c_str(),
                                         px, py, pz,
                                         snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                break;
            case ATM_TERESA_STATE_BIKKURI_SURPRISE:
                if (boo.animFrame >= 180.0f) {
                    boo.animType = ATM_TERESA_ANIM_FLOAT;
                    boo.animFrame = 0.0f;
                    boo.state = ATM_TERESA_STATE_BIKKURI_BACK;
                    boo.timer = 60.0f;
                    boo.wait = static_cast<f32>(s_WaitTable[i]);
                    pose->dir = 90.0f;
                    if (i == 7) {
                        boo.se = snd::se::PlayPos("SE_BTL_TRSAT_SurpriseThrob_TRS_MoveBack",
                                                  GetSoundSignalName(unit, "SE_BTL_TRSAT_SurpriseThrob_TRS_MoveBack").c_str(),
                                                  pose->pos.get_x(), pose->pos.get_y(), pose->pos.get_z(),
                                                  snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                break;
            case ATM_TERESA_STATE_BREATH_HIT:
            case ATM_TERESA_STATE_BREATH_MISS: {
                pose->flags &= ~fld::nannpc::EXTPOSE_FLAG_Pera;
                f32 scale = btl::ui::g_DispScale;
                pose->pos = math::Vec3((x - 15.0f) * scale, (y - 5.0f) * scale, (z + 5.0f) * scale);
                pose->scale.set_x(0.0f);
                pose->scale.set_y(0.0f);
                boo.vel = math::Vec3(0.0f, 0.0f, 0.0f);
                boo.start = pose->pos;
                boo.target = math::Vec3((hx + s_BreathOffset[i][0] - 200.0f) * scale,
                                        (hy + s_BreathOffset[i][1] - 35.0f) * scale,
                                        (hz - static_cast<f32>(i) * 0.05f) * scale);
                boo.wait = static_cast<f32>(i) * 3.0f;
                boo.timer = 0.0f;
                boo.state = ATM_TERESA_STATE_BREATH_APPEAR;
                boo.intplMode = s_IntplModes[RandTo(6)];
                break;
            }
            case ATM_TERESA_STATE_BREATH_APPEAR:
                atmic_teresa_scale -= 0.015f;
                boo.state = ATM_TERESA_STATE_BREATH_MOVE;
                break;
            case ATM_TERESA_STATE_BREATH_MOVE:
                pose->scale.set_x(pose->scale.get_x() + GetFieldTimeStep() * 0.04f);
                if (pose->scale.get_x() >= 1.0f) {
                    pose->scale.set_x(1.0f);
                }
                pose->scale.set_y(pose->scale.get_x());
                pose->pos.set_x(IntplValue(boo.start.get_x(), boo.target.get_x(), boo.intplMode,
                                           static_cast<s32>(std::min(boo.timer, 30.0f)), 30, false));
                pose->pos.set_y(IntplValue(boo.start.get_y(), boo.target.get_y(), boo.intplMode,
                                           static_cast<s32>(std::min(boo.timer, 30.0f)), 30, false));
                pose->pos.set_z(IntplValue(boo.start.get_z(), boo.target.get_z(), boo.intplMode,
                                           static_cast<s32>(std::min(boo.timer, 30.0f)), 30, false));
                if (boo.timer >= 30.0f) {
                    boo.state = ATM_TERESA_STATE_BREATH_END;
                }
                boo.timer = GetFieldTimeStep() + boo.timer;
                break;
            case ATM_TERESA_STATE_BREATH_BACK: {
                f32 rx = x - 35.0f + static_cast<f32>(RandTo(89));
                boo.target.set_x(btl::ui::g_DispScale * rx);
                f32 ry = y - 35.0f + static_cast<f32>(RandTo(89));
                boo.target.set_y(btl::ui::g_DispScale * ry);
                boo.target.set_z((z - 30.0f - static_cast<f32>(i) * 0.05f) * btl::ui::g_DispScale);
                boo.timer = 60.0f;
                boo.state = ATM_TERESA_STATE_BREATH_BACK_MOVE;
                break;
            }
            case ATM_TERESA_STATE_BREATH_BACK_MOVE:
                boo.vel.set_x((boo.target.get_x() - pose->pos.get_x()) / 7.5f);
                boo.vel.set_y((boo.target.get_y() - pose->pos.get_y()) / 7.5f);
                boo.vel.set_z((boo.target.get_z() - pose->pos.get_z()) / 7.5f);
                if (boo.timer <= 0.0f) {
                    boo.vel = math::Vec3(0.0f, 0.0f, 0.0f);
                    boo.state = ATM_TERESA_STATE_BREATH_GATHERED;
                }
                boo.timer -= GetFieldTimeStep();
                break;
            case ATM_TERESA_STATE_BIKKURI_BACK: {
                f32 rx = x - 35.0f + static_cast<f32>(RandTo(89));
                boo.target.set_x(btl::ui::g_DispScale * rx);
                f32 ry = y - 35.0f + static_cast<f32>(RandTo(89));
                boo.target.set_y(btl::ui::g_DispScale * ry);
                boo.target.set_z((z - 30.0f - static_cast<f32>(i) * 0.05f) * btl::ui::g_DispScale);
                boo.timer = 60.0f;
                boo.state = ATM_TERESA_STATE_BIKKURI_BACK_MOVE;
                break;
            }
            case ATM_TERESA_STATE_BIKKURI_BACK_MOVE:
                boo.vel.set_x((boo.target.get_x() - pose->pos.get_x()) / 10.0f);
                boo.vel.set_y((boo.target.get_y() - pose->pos.get_y()) / 10.0f);
                boo.vel.set_z((boo.target.get_z() - pose->pos.get_z()) / 10.0f);
                if (boo.timer <= 0.0f) {
                    boo.vel = math::Vec3(0.0f, 0.0f, 0.0f);
                    boo.state = ATM_TERESA_STATE_GATHERED;
                    pose->flags &= ~fld::nannpc::EXTPOSE_FLAG_Pera;
                    if (i == 0) {
                        f32 px = unit->m_Position.get_x();
                        f32 py = unit->m_Position.get_y();
                        f32 pz = unit->m_Position.get_z();
                        f32 s = btl::ui::g_DispScale;
                        px = s * px;
                        py = s * py;
                        pz = s * pz;
                        snd::se::PlayPos("SE_BTL_TRSAT_SurpriseThrob_Bigger",
                                         GetSoundSignalName(unit, "SE_BTL_TRSAT_SurpriseThrob_Bigger").c_str(),
                                         px, py, pz,
                                         snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                boo.timer -= GetFieldTimeStep();
                break;
            case ATM_TERESA_STATE_SHRINK: {
                f32 s = pose->scale.get_x() - GetFieldTimeStep() * 0.0125f;
                pose->scale.set_x(s);
                pose->scale.set_y(s);
                if (s <= 0.0f) {
                    boo.state = ATM_TERESA_STATE_NONE;
                }
                break;
            }
            // FAKE: the same as the case above, written twice: with one body for both the code comes out in another
            // order.
            case ATM_TERESA_STATE_BREATH_SHRINK: {
                f32 s = pose->scale.get_x() - GetFieldTimeStep() * 0.0125f;
                pose->scale.set_x(s);
                pose->scale.set_y(s);
                if (s <= 0.0f) {
                    boo.state = ATM_TERESA_STATE_NONE;
                }
                break;
            }
            default:
                break;
            }
        }
    }
}

/**
 * The body of teresa_wait_breath: once all 30 Boos reached the end of the breath's stream, each goes back after
 * a wait of 30 frames; 2 then, else 0.
 */
s32 TeresaWaitBreath() {
    AtmTeresa* t = teresa;
    for (s32 i = 0; i < ATM_TERESA_NUM; i++) {
        if (t[i].state != ATM_TERESA_STATE_BREATH_END) {
            return 0;
        }
    }
    for (s32 i = 0; i < ATM_TERESA_NUM; i++) {
        t[i].state = ATM_TERESA_STATE_BREATH_BACK;
        t[i].wait = 30.0f;
    }
    return 2;
}

/**
 * The body of teresa_wait_breath2: once all 30 Boos are back at the Atomic Boo, each shrinks away and the Atomic
 * Boo eases back to full size; 2 then, else 0.
 */
s32 TeresaWaitBreath2() {
    AtmTeresa* t = teresa;
    for (s32 i = 0; i < ATM_TERESA_NUM; i++) {
        if (t[i].state != ATM_TERESA_STATE_BREATH_GATHERED) {
            return 0;
        }
    }
    for (s32 i = 0; i < ATM_TERESA_NUM; i++) {
        t[i].state = ATM_TERESA_STATE_BREATH_SHRINK;
    }
    atmic_teresa_scale = 1.0f;
    return 2;
}

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
