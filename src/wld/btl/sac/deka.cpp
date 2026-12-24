// The Deka (Earth Tremor) special move (after the GameCube release's sac_deka.c): A is pressed in time with the marks
// on a running gauge, for up to five rounds; the star stone grows with each and then shakes the stage.

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <random>

#include "as/variable.h"
#include "fake.h"
#include "gfx/models/default_obj.h"
#include "math/interp.h"
#include "math/random.h"
#include "mem/manager.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/effect.h"
#include "wld/btl/item/item.h"
#include "wld/btl/mobj/mobj.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/sac/steps.h"
#include "wld/btl/stage.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_deka.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/model.h"
#include "wld/btl/unit/parts.h"
#include "wld/chr/chr.h"
#include "wld/res/res_script.h"
#include "wld/system.h"
#include "wld/btl/weapon/power.h"
#include "wld/btl/work.h"

namespace wld {
namespace chr {
// FAKE: always false, seen only at link time (src/wld/chr/script_func.cpp).
bool IsAlbedoPrelinkGuard();
}  // namespace chr
namespace btl {
namespace ui {

template <>
UIDeka* Manager::getUI<UIDeka>() {
    return DynamicCast<UIDeka>(m_UIs[UI_INDEX_DEKA].get());
}

}  // namespace ui

namespace sac {

namespace {

/** The effect of the star stone. */
inline effect::Effect* GetStarEffect(item::Item* star) {
    return star->m_Effect.unchecked();
}

}  // namespace

void DekaCreateTiming() {
    ACWork* ac = g_BattleWork->m_AC;
    memcpy(ac->m_DekaPrevTimings, ac->m_DekaTimings, sizeof(ac->m_DekaTimings));
    // SAC_DEKA_TIME_SPAN sets how close the buttons may be and how far the first and last stay
    // from the gauge's ends.
    f32 span = GetParam("SAC_DEKA_TIME_SPAN");
    f32 endGap = span - 2.0f;
    f32 startGap = span * 0.5f + 2.0f;
    f32 minGap = span * (0.125f / (span / 18.0f) + 1.0f);
    s32 idx[SAC_DEKA_TIMING_MAX];
    f32 pos[SAC_DEKA_TIMING_MAX];
    while (true) {
        s32 n = ac->m_DekaRound + static_cast<s32>(GetParam("SAC_DEKA_FIRST_BUTTON_NUM"));
        // The round's buttons at random places.
        for (s32 i = 0; i < SAC_DEKA_TIMING_MAX; i++) {
            SacDekaTiming& t = ac->m_DekaTimings[i];
            t.m_Hit = SAC_DEKA_TIMING_HIT_NONE;
            if (i < n) {
                t.m_Type = SAC_DEKA_TIMING_TYPE_BUTTON;
                f32 r = math::Randi(0, 0x7fff);
                t.m_State = SAC_DEKA_TIMING_WAIT;
                f32 pos = ((ac->m_DekaGaugeLen - 40.0f) * r) / 32767.0f;
                f32 limit = ac->m_DekaGaugeLen - endGap;
                if (pos <= 30.0f) {
                    pos = 30.0f;
                }
                if (pos >= limit) {
                    pos = limit;
                }
                t.m_Pos = pos;
            } else {
                t.m_State = SAC_DEKA_TIMING_NONE;
            }
        }
        // Their order along the gauge.
        for (s32 i = 0; i < n; i++) {
            idx[i] = i;
            pos[i] = ac->m_DekaTimings[i].m_Pos;
        }
        for (s32 i = 0; i < n - 1; i++) {
            for (s32 j = i + 1; j < n; j++) {
                f32 p = pos[i];
                if (p > pos[j]) {
                    s32 k = idx[i];
                    pos[i] = pos[j];
                    pos[j] = p;
                    idx[i] = idx[j];
                    idx[j] = k;
                }
            }
        }
        // The last is near the gauge's end, the first not before SAC_DEKA_LEFT_LIMIT (20 less for
        // each success so far).
        SacDekaTiming& last = ac->m_DekaTimings[idx[n - 1]];
        last.m_Pos = (ac->m_DekaGaugeLen - span * 0.5f) - 2.0f;
        f32 left = GetParam("SAC_DEKA_LEFT_LIMIT") + ac->m_DekaResult * -20.0f;
        SacDekaTiming& head = ac->m_DekaTimings[idx[0]];
        f32 first = left < startGap ? startGap : left;
        if (first <= 15.0f) {
            first = 15.0f;
        }
        if (head.m_Pos > first) {
            head.m_Pos = first;
        }
        // The ones between are spaced at least minGap and at most a share of the gauge apart from
        // the one before.
        f32 share = ac->m_DekaGaugeLen / n;
        for (s32 k = 0; k < n - 2; k++) {
            f32 prev = ac->m_DekaTimings[idx[k]].m_Pos;
            SacDekaTiming& t = ac->m_DekaTimings[idx[k + 1]];
            f32 diff = t.m_Pos - prev;
            if (diff > share) {
                t.m_Pos = share + prev + math::Randf(diff - share);
            } else if (diff < minGap) {
                t.m_Pos = minGap + prev + math::Randf(share);
            }
        }
        if (ac->m_DekaTimings[idx[n - 2]].m_Pos >= last.m_Pos - minGap) {
            continue;
        }
        return;
    }
}

/**
 * One frame of the star stone: it rises over Mario, flies to its place, grows with each won round (or shrinks back)
 * and at the end bounces on the floor six times to make the quake.
 */
static void DekaStarStone(ACWork* ac) {
    static const s32 s_Wobble[] = {1, 2, 0, 2, 3, 1, 3, 4, 2, 4, 5};
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    switch (ac->m_DekaStarStoneStep) {
    case SAC_STAR_STONE_RISE_START:
        ac->m_DekaStarStoneStep = SAC_STAR_STONE_RISE;
        ac->m_DekaStarStoneFrame = 0.0f;
        ac->m_DekaStar = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, 0, false);
        {
            f32 mx = mario->m_Position.get_x();
            ac->m_DekaStarStonePos.set_x(mx);
            f32 my = mario->m_Position.get_y();
            ac->m_DekaStarStonePos.set_y(my);
            f32 mz = mario->m_Position.get_z();
            ac->m_DekaStarStonePos.set_z(mz);
            f32 rise = mario->m_StatusMg * mario->m_Height + 37.0f;
            f32 y = my + rise;
            ac->m_DekaStarStonePos.set_y(y);
            math::Vec3 end(mx + 0.0f, y + 50.0f, mz - 1.0f);
            ac->m_DekaStarStoneEnd = end;
            ac->m_DekaStarStoneStart = ac->m_DekaStarStonePos;
            ac->m_DekaStarStoneScale = math::Vec3(0.0f, 0.0f, 1.0f);
            ac->m_DekaStarStoneRot.set_x(0.0f);
            ac->m_DekaStarStoneRot.set_y(0.0f);
            ac->m_DekaStarStoneRot.set_z(0.0f);
        }
        // fall through
    case SAC_STAR_STONE_RISE: {
        ac->m_DekaStarStoneFrame += pouch::g_PouchData->fieldTimeStep;
        s32 frame = static_cast<s32>(ac->m_DekaStarStoneFrame);
        if (frame <= 100) {
            ac->m_DekaStarStonePos.set_x(
                IntplValue(ac->m_DekaStarStoneStart.get_x(), ac->m_DekaStarStoneEnd.get_x(), math::MOVE_TYPE_LINEAR, frame, 100, false));
            ac->m_DekaStarStonePos.set_y(
                IntplValue(ac->m_DekaStarStoneStart.get_y(), ac->m_DekaStarStoneEnd.get_y(), math::MOVE_TYPE_LINEAR,
                           static_cast<s32>(ac->m_DekaStarStoneFrame), 100, false));
            ac->m_DekaStarStonePos.set_z(
                IntplValue(ac->m_DekaStarStoneStart.get_z(), ac->m_DekaStarStoneEnd.get_z(), math::MOVE_TYPE_LINEAR,
                           static_cast<s32>(ac->m_DekaStarStoneFrame), 100, false));
            f32 s = IntplValue(0.0f, 2.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(ac->m_DekaStarStoneFrame), 100, false);
            ac->m_DekaStarStoneScale.set_x(s);
            ac->m_DekaStarStoneScale.set_y(s);
        } else {
            ac->m_DekaStarStonePos = ac->m_DekaStarStoneEnd;
            ac->m_DekaStarStoneScale.set_x(2.0f);
            // FAKE: keeps the compiler from setting x and y in one store.
            FAKE_VALUE_FP(ac->m_DekaStarStoneScale._v);
            ac->m_DekaStarStoneScale.set_y(2.0f);
        }
        ac->m_DekaStarStoneRot.set_y(
            IntplValue(0.0f, 2160.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(ac->m_DekaStarStoneFrame), 120, false));
        if (static_cast<s32>(ac->m_DekaStarStoneFrame) >= 120) {
            math::Vec3 pos = ac->m_DekaStarStonePos * ui::g_DispScale;
            ac->m_DekaStarSe = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Dekaku_Star_Fall",
                                                pos.get_x(), pos.get_y(), pos.get_z(),
                                                snd::Fade(0.0f), 0.0f, 1.0f);
            ac->m_DekaStarStoneStep = SAC_DEKA_STAR_STONE_MOVE;
            ac->m_DekaStarStoneFrame = 0.0f;
            ac->m_DekaStarStoneStart = ac->m_DekaStarStonePos;
            ac->m_DekaStarStoneEnd = math::Vec3(-100.0f, 30.0f, 50.0f);
        }
        break;
    }
    case SAC_DEKA_STAR_STONE_MOVE: {
        f32 frame = pouch::g_PouchData->fieldTimeStep + ac->m_DekaStarStoneFrame;
        if (frame > 60.0f) {
            frame = 60.0f;
        }
        ac->m_DekaStarStoneFrame = frame;
        ac->m_DekaStarStonePos.set_x(
            IntplValue(ac->m_DekaStarStoneStart.get_x(), ac->m_DekaStarStoneEnd.get_x(), math::MOVE_TYPE_DECEL,
                       static_cast<s32>(frame), 60, false));
        ac->m_DekaStarStonePos.set_y(
            IntplValue(ac->m_DekaStarStoneStart.get_y(), ac->m_DekaStarStoneEnd.get_y(), math::MOVE_TYPE_DECEL,
                       static_cast<s32>(ac->m_DekaStarStoneFrame), 60, false));
        ac->m_DekaStarStonePos.set_z(
            IntplValue(ac->m_DekaStarStoneStart.get_z(), ac->m_DekaStarStoneEnd.get_z(), math::MOVE_TYPE_DECEL,
                       static_cast<s32>(ac->m_DekaStarStoneFrame), 60, false));
        f32 es = IntplValue(1.0f, 2.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(ac->m_DekaStarStoneFrame), 60, false);
        GetStarEffect(ac->m_DekaStar.get())->m_Scale.Set(es, es, 1.0f);
        if (static_cast<s32>(ac->m_DekaStarStoneFrame) >= 60) {
            ac->m_DekaStarStoneStep = SAC_DEKA_STAR_STONE_ARRIVED;
            ac->m_DekaStarStoneFrame = 0.0f;
            GetStarEffect(ac->m_DekaStar.get())->m_Scale.Set(2.0f, 2.0f, 1.0f);
        }
        break;
    }
    case SAC_DEKA_STAR_STONE_GROW_START: {
        static const char* const s_GrowSe[] = {
            "SE_BTL_CMN_Sp_Dekaku_Star_Grow1",
            "SE_BTL_CMN_Sp_Dekaku_Star_Grow2",
            "SE_BTL_CMN_Sp_Dekaku_Star_Grow3",
            "SE_BTL_CMN_Sp_Dekaku_Star_Grow4",
            "SE_BTL_CMN_Sp_Dekaku_Star_Grow5",
        };
        ac->m_DekaStarStoneStep = SAC_DEKA_STAR_STONE_GROW;
        ac->m_DekaStarStoneFrame = 0.0f;
        ac->m_DekaStarScaleStart = ac->m_DekaStarStoneScale.get_x();
        ac->m_DekaStarScaleEnd = ac->m_DekaStarScaleStart + 1.0f;
        math::Vec3 pos = ac->m_DekaStarStonePos * ui::g_DispScale;
        ac->m_DekaStarGrowSe = snd::se::PlayPos("", s_GrowSe[ac->m_DekaStarGrowCount],
                                                pos.get_x(), pos.get_y(), pos.get_z(),
                                                snd::Fade(0.0f), 0.0f, 1.0f);
        ac->m_DekaStarGrowCount++;
    }
        // fall through
    case SAC_DEKA_STAR_STONE_GROW: {
        f32 frame = pouch::g_PouchData->fieldTimeStep + ac->m_DekaStarStoneFrame;
        if (frame > 43.0f) {
            frame = 43.0f;
        }
        ac->m_DekaStarStoneFrame = frame;
        f32 s = IntplValue(ac->m_DekaStarScaleStart, ac->m_DekaStarScaleEnd, math::MOVE_TYPE_DECEL,
                           s_Wobble[static_cast<s32>(frame) / 4], 5, false);
        ac->m_DekaStarStoneScale.set_x(s);
        ac->m_DekaStarStoneScale.set_y(s);
        if (ac->m_DekaStarGrowCount < 3) {
            effect::Effect* effect = GetStarEffect(ac->m_DekaStar.get());
            f32 es = (s + s) * 0.45f;
            effect->m_Scale.Set(es, es, 1.0f);
        }
        ac->m_DekaStarStonePos.set_y((ac->m_DekaStarStoneScale.get_y() - 2.0f) * 12.5f + 30.0f);
        if (static_cast<s32>(ac->m_DekaStarStoneFrame) >= 43) {
            ac->m_DekaStarStoneStep = SAC_DEKA_STAR_STONE_REST;
            ac->m_DekaStarStoneFrame = 0.0f;
            ac->m_DekaStarStoneScale.set_x(ac->m_DekaStarScaleEnd);
            ac->m_DekaStarStoneScale.set_y(ac->m_DekaStarScaleEnd);
            f32 excess = ac->m_DekaStarGrowCount - 2 < 0 ? 0.0f : static_cast<f32>(ac->m_DekaStarGrowCount - 2);
            effect::Effect* effect = GetStarEffect(ac->m_DekaStar.get());
            f32 es = (ac->m_DekaStarScaleEnd - excess) * 2.0f * 0.45f;
            effect->m_Scale.Set(es, es, 1.0f);
        }
        break;
    }
    case SAC_DEKA_STAR_STONE_SHRINK_START:
        ac->m_DekaStarStoneStep = SAC_DEKA_STAR_STONE_SHRINK;
        ac->m_DekaStarStoneFrame = 0.0f;
        ac->m_DekaStarScaleStart = ac->m_DekaStarStoneScale.get_x();
        ac->m_DekaStarScaleEnd = 2.0f;
        // fall through
    case SAC_DEKA_STAR_STONE_SHRINK: {
        // FAKE: makes the compiler read the frame again when the step above has just cleared it.
        chr::IsAlbedoPrelinkGuard();
        f32 frame = pouch::g_PouchData->fieldTimeStep + ac->m_DekaStarStoneFrame;
        if (frame > 43.0f) {
            frame = 43.0f;
        }
        ac->m_DekaStarStoneFrame = frame;
        f32 s = IntplValue(ac->m_DekaStarScaleStart, ac->m_DekaStarScaleEnd, math::MOVE_TYPE_DECEL,
                           s_Wobble[static_cast<s32>(frame) / 4], 5, false);
        ac->m_DekaStarStoneScale.set_x(s);
        ac->m_DekaStarStoneScale.set_y(s);
        ac->m_DekaStarStonePos.set_y((s - 2.0f) * 12.5f + 30.0f);
        if (static_cast<s32>(ac->m_DekaStarStoneFrame) >= 43) {
            ac->m_DekaStarStoneStep = SAC_DEKA_STAR_STONE_REST;
            ac->m_DekaStarStoneFrame = 0.0f;
            ac->m_DekaStarStoneScale.set_x(ac->m_DekaStarScaleEnd);
            ac->m_DekaStarStoneScale.set_y(ac->m_DekaStarScaleEnd);
        }
        break;
    }
    case SAC_DEKA_STAR_STONE_QUAKE_START:
        ac->m_DekaStarStoneStep = SAC_DEKA_STAR_STONE_QUAKE;
        ac->m_DekaStarStoneFrame = 0.0f;
        ac->m_DekaQuakeCount = 0;
        ac->m_DekaStarStoneEnd.set_y(ac->m_DekaStarStonePos.get_y());
        ac->m_DekaStarStoneVel.set_y(5.0f);
        snd::se::Play("", "SE_BTL_CMN_Sp_Dekaku_Quake_Start", snd::Fade(0.0f), 0.0f, 1.0f);
        unit::RunEvent(g_StageScript.getAs<res::ResScript>(), "EffectSacOpen", 0, "EffectSacOpen", 0);
        // fall through
    case SAC_DEKA_STAR_STONE_QUAKE: {
        f32 left = pouch::g_PouchData->fieldTimeStep;
        while (left > 0.0f) {
            f32 step = fmaxf(left, 1.0f);
            f32 dy = ac->m_DekaStarStoneVel.get_y() * step;
            ac->m_DekaStarStonePos.set_y(ac->m_DekaStarStonePos.get_y() + dy);
            ac->m_DekaStarStoneVel.set_y(ac->m_DekaStarStoneVel.get_y() - 0.5f * step);
            left -= step;
        }
        if (ac->m_DekaStarStonePos.get_y() < ac->m_DekaStarStoneEnd.get_y()) {
            if (ac->m_DekaQuakeCount == 0) {
                StageWork* stage = g_BattleWork->m_StageWork;
                s32 floorIdx = stage->findObject("floor");
                if (floorIdx >= 0) {
                    static const char* const s_DokkanAnimes[] = {
                        "C1_Special_Dokkan1",
                        "C1_Special_Dokkan2",
                        "C1_Special_Dokkan3",
                        "C1_Special_Dokkan4",
                        "C1_Special_Dokkan5",
                        "C1_Special_Dokkan6",
                    };
                    StageObject& floor = stage->m_Objects[floorIdx];
                    floor.m_Mobj->changeAnime(s_DokkanAnimes[ac->m_DekaResult], 2, 0.0f, true, false);
                    floor.m_Mobj->changeAnime("C2", 0, 0.0f, true, false);
                }
            }
            ++ac->m_DekaQuakeCount;
            {
                static const f32 s_ShakeAmts[] = {1.0f, 1.3f, 2.0f, 2.6f, 3.3f, 3.8f};
                BattleCamera* camera = g_BattleWork->m_Camera;
                f32 count = static_cast<f32>(ac->m_DekaQuakeCount);
                s32 level = ac->m_DekaResult;
                if (camera->m_PriLimit < 1) {
                    camera->m_ShakeH1 = 0.0f;
                    camera->m_ShakeTypeH = 0;
                    f32 amt = s_ShakeAmts[level];
                    f32 shake = amt * count;
                    u32 flags = camera->m_Flags;
                    camera->m_Flags = flags | CAMERA_FLAG_SHAKE_H;
                    camera->m_ShakeFrameH = 20;
                    camera->m_ShakeCountH = 20.0f;
                    camera->m_ShakeH0 = shake;
                    if (!(flags & CAMERA_FLAG_KEEP_POUCH_SHAKE)) {
                        pouch::g_PouchData->cameraShake[0] = 0;
                    }
                }
            }
            {
                static const char* const s_QuakeSe[] = {
                    "SE_BTL_CMN_Sp_Dekaku_Quake_Lv1",
                    "SE_BTL_CMN_Sp_Dekaku_Quake_Lv2",
                    "SE_BTL_CMN_Sp_Dekaku_Quake_Lv3",
                    "SE_BTL_CMN_Sp_Dekaku_Quake_Lv4",
                    "SE_BTL_CMN_Sp_Dekaku_Quake_Lv5",
                    "SE_BTL_CMN_Sp_Dekaku_Quake_Lv6",
                };
                snd::se::Play("", s_QuakeSe[ac->m_DekaResult], snd::Fade(0.0f), 0.0f, 1.0f);
            }
            if (ac->m_DekaQuakeCount >= 6) {
                ac->m_DekaStarStoneStep = SAC_DEKA_STAR_STONE_LEAVE;
                ac->m_DekaStarStoneFrame = 30.0f;
                ac->m_DekaStarStoneStart = ac->m_DekaStarStonePos;
                ac->m_DekaStarStoneEnd = ac->m_DekaStarStoneStart;
                ac->m_DekaStarStoneEnd.set_y(ac->m_DekaStarStoneEnd.get_y() + 40.0f);
            } else {
                f32 bounce = ac->m_DekaQuakeCount * 4.0f + 20.0f;
                ac->m_DekaStarStonePos.set_y(ac->m_DekaStarStoneEnd.get_y());
                ac->m_DekaStarStoneVel.set_y((0.5f * bounce * bounce) / (bounce + bounce));
            }
        }
        break;
    }
    case SAC_DEKA_STAR_STONE_LEAVE: {
        f32 step = pouch::g_PouchData->fieldTimeStep;
        f32 frame = ac->m_DekaStarStoneFrame - step;
        if (frame < 0.0f) {
            frame = 0.0f;
        }
        ac->m_DekaStarStoneFrame = frame;
        ac->m_DekaStarStonePos.set_y(
            IntplValue(ac->m_DekaStarStoneStart.get_y(), ac->m_DekaStarStoneEnd.get_y(), math::MOVE_TYPE_DECEL,
                       30 - static_cast<s32>(frame), 30, false));
        if (static_cast<s32>(ac->m_DekaStarStoneFrame) <= 0) {
            if (item::Item* star = ac->m_DekaStar.get()) {
                star->changeAnime("C1_Hidden_C2", 1, 0.0f, false, false);
                item::SetOriginalOpacityFade(star);
                GetStarEffect(ac->m_DekaStar.get())->kill();
            }
            ac->m_DekaStarStoneStep = SAC_DEKA_STAR_STONE_GONE;
            ac->m_DekaStarStoneFrame = 0.0f;
        }
        break;
    }
    case SAC_DEKA_STAR_STONE_GONE: {
        f32 frame = pouch::g_PouchData->fieldTimeStep + ac->m_DekaStarStoneFrame;
        if (frame > 30.0f) {
            frame = 30.0f;
        }
        ac->m_DekaStarStoneFrame = frame;
        IntplValue(255.0f, 0.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(frame), 30, false);
        s32 floorIdx = g_BattleWork->m_StageWork->findObject("floor");
        if (floorIdx >= 0) {
            StageObject& floorObj = g_BattleWork->m_StageWork->m_Objects[floorIdx];
            if (floorObj.m_Mobj->isAnimeEnd(2)) {
                floorObj.m_Mobj->changeAnime("C1", 0, 0.0f, true, false);
            }
        }
        break;
    }
    }
}

/** Reads the wave's points from the floor's locators. */
static void DekaUpdateWave(SacDekaWave* wave) {
    s32 floorIdx = g_BattleWork->m_StageWork->findObject("floor");
    if (floorIdx >= 0) {
        StageObject& floorObj = g_BattleWork->m_StageWork->m_Objects[floorIdx];
        gfx::models::DefaultObj* obj = floorObj.m_Mobj->m_ModelLoads.m_Model->getObj();
        obj->calcAnim();
        obj->m_SkipsAnim = true;
        for (s32 i = 0; i < SAC_DEKA_WAVE_POINT_MAX; i++) {
            char name[256];
            sprintf(name, "Lct_Floor%d", i + 1);
            math::Vec3 lctPos = floorObj.m_Mobj->getLocatorWorldPos(name);
            f32 y = lctPos.get_y() < 0.1f ? 0.0f : lctPos.get_y();
            wave->m_PrevPoints[i] = wave->m_Points[i];
            wave->m_PrevPoints[i].set_w(0.0f);
            f32 scale = ui::g_DispScale;
            math::Vec4 pt(lctPos.get_x() / scale, y / scale * 1.5f, lctPos.get_z() / scale, 0.0f);
            if (pt.get_y() > 1.0f) {
                pt.set_y(pt.get_y() + 5.0f);
            }
            wave->m_Points[i] = pt;
        }
    }
}

/** Puts a hit enemy in its damage pose (and the Shadow Queen's head in its own). */
void DekaDamagePose(unit::BTLUNIT* unit, unit::UNITPARTS* body) {
    body->changePoseType(POSETYPE_DMG_DEFAULT);
    if (unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_QUEEN") {
        unit::BTLUNIT* queen =
            static_cast<u32>(unit->m_Id) < BTLUNIT_MAX
                ? g_BattleWork->m_Units[unit->m_Id]
                : nullptr;
        if (queen != nullptr) {
            if (unit::UNITPARTS* head = queen->getParts(2)) {
                unit::ChangePose(head, "N_Head_DamageA1", 0.0f, unit::ANIME_FLAGS_SET_POSE, false);
                head->changePoseCh(1, "N_Face_DamageA1", false);
            }
        }
    }
}

/** Whether the unit has the status `type`. */
static inline bool HasStatus(unit::BTLUNIT* unit, s32 type) {
    s32 turn, power;
    unit->getStatus(type, &turn, &power);
    return turn != 0;
}

/**
 * Moves the enemies on the wave: it lifts them, turns them and puts them in their damage pose. A weak wave (few rounds
 * won) does not lift the ones on the ceiling, a very weak one not the high flyers either.
 */
static void DekaMoveEnemies() {
    ACWork* ac = g_BattleWork->m_AC;
    s32 id = 0;
    s32 hitIdx = 0;
    for (; id < BTLUNIT_MAX; id++) {
        unit::BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, id);
        if (unit == nullptr || unit->m_Belong != unit::BTL_BELONG_MONSTER) {
            continue;
        }
        ACWork* work = g_BattleWork->m_AC;
        SacDekaWave* uwave = *work->m_DekaWave;
        unit->m_UnitFlags |= unit::UNITFLAG_DekaBounding;
        unit->m_RotateOffset = unit->m_RotateOffsetCenter;
        bool isWanwan = false;
        if (unit->m_Kind == "UNITKIND_ENEMY_WANWAN" || unit->m_Kind == "UNITKIND_ENEMY_BURST_WANWAN") {
            isWanwan = true;
        }

        math::Vec3 savedPos = unit->m_Position;
        f32 clampedX = savedPos.get_x() <= 0.0f ? 0.0f : savedPos.get_x();
        if (savedPos.get_x() >= 250.0f) {
            clampedX = 250.0f;
        }

        f32 left = pouch::g_PouchData->fieldTimeStep;
        if (left > 0.0f) {
            do {
                f32 step = fminf(left, 1.0f);
                f32 fall = 1.25f * step;
                work->m_DekaEnemyVel[hitIdx].set_y(work->m_DekaEnemyVel[hitIdx].get_y() - fall);

                f32 maxWaveY = 0.0f;
                for (s32 i = 0; i < SAC_DEKA_WAVE_POINT_MAX - 1; i++) {
                    if (uwave->m_Points[i].get_y() > maxWaveY) {
                        maxWaveY = uwave->m_Points[i].get_y();
                    }
                }
                s32 maxWaveInt = static_cast<s32>(maxWaveY);

                for (s32 i = 0; i < SAC_DEKA_WAVE_POINT_MAX - 1; i++) {
                    f32 segW = 1.1200008f / ui::g_DispScale;
                    f32 startX = -17.35f / ui::g_DispScale;
                    f32 x0 = segW * i + startX;
                    f32 x1 = segW + x0;
                    if (clampedX >= x0 && clampedX < x1) {
                        f32 t = (clampedX - x0) / segW;
                        f32 y0 = uwave->m_Points[i].get_y();
                        f32 y1 = uwave->m_Points[i + 1].get_y();
                        f32 waveY = (y1 - y0) * t + y0;
                        f32 unitY = unit->m_Position.get_y();
                        if (!(unitY < waveY)) {
                            if (work->m_DekaEnemyIdleTime[hitIdx] > 30.0f) {
                                work->m_DekaEnemyBounce[hitIdx] = false;
                            }
                            continue;
                        }
                        if ((unit->m_Attribute & unit::UNITATTR_Ceil) && waveY < 120.0f) {
                            break;
                        }
                        f32 dy = (y0 - uwave->m_PrevPoints[i].get_y()) * 0.25f;
                        dy = dy < 0.0f ? 0.0f : dy;
                        if (!(dy > 0.0f)) {
                            continue;
                        }
                        if (work->m_DekaEnemyVel[hitIdx].get_y() < 0.0f) {
                            work->m_DekaEnemyVel[hitIdx].set_y(0.0f);
                        }
                        if (!(unit->m_Attribute & unit::UNITATTR_NoDekaSpin)) {
                            unit->m_Rotate.set_z(0.0f);
                        }
                        work->m_DekaEnemyRotVel[hitIdx] = 0.0f;

                        bool skipLift = false;
                        s32 res = work->m_DekaResult;
                        if (res <= 1) {
                            if ((unit->m_Attribute & unit::UNITATTR_Ceil) ||
                                ((unit->m_Attribute & unit::UNITATTR_Fly) &&
                                 (unit->getBodyParts()->m_Attribute & unit::PARTSATTR_HammerScopeOff))) {
                                skipLift = true;
                            }
                        } else if (res <= 3) {
                            if (unit->m_Attribute & unit::UNITATTR_Ceil) {
                                skipLift = true;
                            }
                        }
                        if (skipLift) {
                            work->m_DekaEnemyVel[hitIdx].set_y(0.0f);
                        } else {
                            unit->m_Position.set_y(waveY + 0.0f);
                            f32 lift = (dy * 0.5f) * step;
                            work->m_DekaEnemyVel[hitIdx].set_y(work->m_DekaEnemyVel[hitIdx].get_y() + lift);
                        }
                        const std::string& kindBase = unit->m_KindBase;
                        if ((unit->m_Position.get_y() + work->m_DekaEnemyVel[hitIdx].get_y() * step) - unitY > 4.0f) {
                            if (!work->m_DekaEnemyBounce[hitIdx]) {
                                work->m_DekaEnemyHit[hitIdx] = true;
                            }
                            work->m_DekaEnemyBounce[hitIdx] = true;
                        }
                        if (work->m_DekaEnemyHit[hitIdx]) {
                            {
                                work->m_DekaEnemyHit[hitIdx] = false;
                                f32 vol = IntplValue(0.2f, 1.0f, math::MOVE_TYPE_LINEAR, maxWaveInt, 200, false);
                                unit->getBodyParts()->playSe("SE_BTL_CMN_Sp_Dekaku_Quake_Hit", 0.0f, vol, 0.0f);
                                work->m_DekaEnemyIdleTime[hitIdx] = 0.0f;
                                unit::UNITPARTS* body = unit->findBodyParts();
                                if (isWanwan) {
                                    body->m_Position.set_y(waveY + 0.0f);
                                }
                                if (body->m_Attribute & (unit::PARTSATTR_MirageBody | unit::PARTSATTR_Invincible)) {
                                    continue;
                                }
                                // These take no hit at all.
                                if ((kindBase == "UNITKIND_ENEMY_BLACK_PEACH" ||
                                     kindBase == "UNITKIND_ENEMY_SHADOW_QUEEN_MUTEKI" ||
                                     kindBase == "UNITKIND_ENEMY_SHADOW_HAND_BIG1_MUTEKI" ||
                                     kindBase == "UNITKIND_ENEMY_SHADOW_HAND_BIG2_MUTEKI" ||
                                     kindBase == "UNITKIND_ENEMY_SHADOW_HAND_SMALL_MUTEKI") &&
                                    body->m_DefenceAttr[unit::DEFENCE_NORMAL] == unit::DEFENCE_ATTR_IMMUNE) {
                                    continue;
                                }
                                if (kindBase == "UNITKIND_ENEMY_IRON_SINEMON" ||
                                    kindBase == "UNITKIND_ENEMY_IRON_SINEMON2" ||
                                    kindBase == "UNITKIND_ENEMY_FAKER_MARIO_GRA" ||
                                    (kindBase == "UNITKIND_ENEMY_PRINCE_MASH" &&
                                     body->m_DefenceAttr[unit::DEFENCE_NORMAL] == unit::DEFENCE_ATTR_IMMUNE) ||
                                    (kindBase == "UNITKIND_ENEMY_BATTEN_LEADER" &&
                                     body->m_DefenceAttr[unit::DEFENCE_NORMAL] == unit::DEFENCE_ATTR_IMMUNE) ||
                                    kindBase == "UNITKIND_ENEMY_PRINCE_MASH_BUNSIN") {
                                    continue;
                                }
                                if (!(unit->m_Attribute & unit::UNITATTR_Corpse)) {
                                    if (!HasStatus(unit, STATUS_DEAD) && !(unit->m_UnitFlags & unit::UNITFLAG_NoOutFieldBySAC)) {
                                        if (!HasStatus(unit, STATUS_FREEZE)) {
                                            if (!HasStatus(unit, STATUS_STAN)) {
                                                if (!HasStatus(unit, STATUS_SLEEP)) {
                                                    DekaDamagePose(unit, body);
                                                }
                                            }
                                        }
                                    }
                                }
                                effect::Entry(
                                    g_BattleWork->m_EffectManager, "star", "Eff_CMN_FLD_Star_Norotate",
                                    math::Vec3(clampedX, unit->m_Position.get_y(), unit->m_Position.get_z()) *
                                        ui::g_DispScale,
                                    1.0f,
                                    math::Vec3(0.0f, 0.0f, 0.0f));
                                if (!(unit->m_Attribute & unit::UNITATTR_NoSpin) &&
                                    !(unit->m_UnitFlags & unit::UNITFLAG_NoOutFieldBySAC) &&
                                    !(unit->m_Attribute & unit::UNITATTR_Corpse)) {
                                    if (!HasStatus(unit, STATUS_DEAD)) {
                                        work->m_DekaEnemyRotVel[hitIdx] = 20.0f;
                                        if (std::uniform_int_distribution<s32>(0, 1)(math::g_RandomEngine) == 0) {
                                            work->m_DekaEnemyRotVel[hitIdx] = -work->m_DekaEnemyRotVel[hitIdx];
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                math::Vec3 pos = unit->m_Position;
                unit->m_Position.set_x(savedPos.get_x());
                f32 moveX = work->m_DekaEnemyVel[hitIdx].get_x() * step;
                unit->m_Position.set_x(savedPos.get_x() + moveX);
                f32 moveY = work->m_DekaEnemyVel[hitIdx].get_y() * step;
                unit->m_Position.set_y(pos.get_y() + moveY);
                f32 moveZ = work->m_DekaEnemyVel[hitIdx].get_z() * step;
                unit->m_Position.set_z(pos.get_z() + moveZ);
                if (isWanwan) {
                    unit::UNITPARTS* body = unit->getBodyParts();
                    f32 velY = work->m_DekaEnemyVel[hitIdx].get_y();
                    body->m_Position.set_y(body->m_Position.get_y() + velY * step);
                }
                if (!(unit->m_Attribute & unit::UNITATTR_NoDekaSpin)) {
                    unit->m_RotateOffsetCenter.set_y(unit->m_Height * 0.5f * unit->m_StatusMg);
                    unit->m_Rotate.set_z(work->m_DekaEnemyRotVel[hitIdx] * step + unit->m_Rotate.get_z());
                }
                work->m_DekaEnemyIdleTime[hitIdx] += step;
                left -= step;
            } while (left > 0.0f);
        }
        if (unit->m_Position.get_y() <= unit->m_HomePosition.get_y()) {
            unit->m_Position.set_y(unit->m_HomePosition.get_y());
            unit->m_RotateOffsetCenter.set_y(0.0f);
            work->m_DekaEnemyVel[hitIdx].set_y(0.0f);
            if (!(unit->m_Attribute & unit::UNITATTR_Corpse)) {
                if (!HasStatus(unit, STATUS_DEAD)) {
                    unit->m_Rotate.set_z(0.0f);
                    work->m_DekaEnemyRotVel[hitIdx] = 0.0f;
                }
            }
            unit->m_UnitFlags &= ~unit::UNITFLAG_DekaBounding;
        }
        if (isWanwan) {
            unit::UNITPARTS* body = unit->findBodyParts();
            // FAKE: keeps the test for a missing body part, which is then read all the same.
            FAKE_BARRIER_VOLATILE();
            if (body->m_Position.get_y() <= body->m_HomePosition.get_y()) {
                body->m_Position.set_y(body->m_HomePosition.get_y());
            }
        }
        work->m_DekaHitUnits[hitIdx] = unit->m_Id;
        hitIdx++;
    }
    for (s32 i = hitIdx; i < SAC_DEKA_ENEMY_MAX; i++) {
        ac->m_DekaHitUnits[i] = -1;
    }
}

/**
 * The rounds: a running round is the gauge and its sound, the round's end, missed timings and the
 * button presses.
 */
static void DekaRounds() {
    ACWork* ac = g_BattleWork->m_AC;

    switch (ac->m_DekaStep) {
    case SAC_DEKA_STEP_START:
        ac->m_DekaStep = SAC_DEKA_STEP_GAUGE_IN;
        ac->m_DekaRound = 1;
        ac->m_DekaResult = 0;
        ac->m_DekaGaugeLen = data::GetParamData("SAC_DEKA_TOTAL_TIME", 0)->m_Value;
        ac->m_DekaGauge = 0.0f;
        ac->m_DekaWait = data::GetParamData("SAC_DEKA_WAIT_FRAME", 0)->m_Value + 30.0f;
        DekaCreateTiming();
        ac->m_DekaDispStep = SAC_DEKA_DISP_IN_START;
        // fall through
    case SAC_DEKA_STEP_GAUGE_IN: {
        f32 step = pouch::g_PouchData->fieldTimeStep;
        f32 wait = ac->m_DekaWait - step;
        ac->m_DekaWait = wait < 0.0f ? 0.0f : wait;
        if (ac->m_DekaDispStep != SAC_DEKA_DISP_SHOWN || !(ac->m_DekaWait <= 0.0f)) {
            break;
        }
        ac->m_DekaStep = SAC_DEKA_STEP_ROUND;
    }
        // fall through
    case SAC_DEKA_STEP_ROUND: {
        if (ac->m_DekaDispStep == SAC_DEKA_DISP_SHOWN) {
            // The gauge runs (faster each round) and its sound rises.
            f32 speed = static_cast<f32>(ac->m_DekaResult) * 0.1f + 0.8f;
            ac->m_DekaGauge += pouch::g_PouchData->fieldTimeStep * speed;
            if (ac->m_DekaGauge > ac->m_DekaGaugeLen) {
                ac->m_DekaGauge = ac->m_DekaGaugeLen;
            }
            // FAKE: makes the compiler read the result again below.
            chr::IsAlbedoPrelinkGuard();
            snd::VoiceHandle& se = ac->m_DekaGaugeSe;
            f32 gauge = ac->m_DekaGauge;
            f32 base = static_cast<f32>(ac->m_DekaResult) * 683.0f;
            snd::se::SetPitch(se,
                              (gauge * 4096.0f / ac->m_DekaGaugeLen + base) *
                                  (1.0f / 8192.0f),
                              snd::Fade(0.0f));
            if (ac->m_DekaGauge >= ac->m_DekaGaugeLen) {
                // The round is won: the star stone grows and the "nice" event runs.
                ac->m_DekaGauge = 0.0f;
                ac->m_DekaRound++;
                ac->m_DekaResult++;
                ac->m_DekaStarStoneStep = SAC_DEKA_STAR_STONE_GROW_START;
                snd::se::Stop(ac->m_DekaGaugeSe, snd::Fade(0.0f));
                ac->m_DekaGaugeSe.clear();
                s32 nice = ac->m_DekaResult;
                as::ContextHandle event = unit::RunEvent("nice_event", "sac_nice_event", 0);
                s32 niceVal = (nice < 5 ? nice : 5) + 1;
                event.getLW_Var(0).setInt(niceVal);
                if (ac->m_DekaRound >= 6) {
                    ac->m_DekaStep = SAC_DEKA_STEP_END;
                    ac->m_DekaDispStep = SAC_DEKA_DISP_OUT;
                } else {
                    // The next round, with more buttons.
                    ac->m_DekaStep = SAC_DEKA_STEP_NEXT_ROUND;
                    ac->m_DekaDispStep = SAC_DEKA_DISP_NEXT_ROUND;
                    ac->m_DekaWait = data::GetParamData("SAC_DEKA_WAIT_FRAME", 0)->m_Value + 30.0f;
                    ac->m_DekaGaugeDY = -40.0f;
                    DekaCreateTiming();
                }
                ac->m_AttackAC = ac::ACATTACK_SAC_DEKA;
                ac->m_ResultAC = ac::ACRESULT_SUCCESS;
            }
        }
        f32 pos[SAC_DEKA_TIMING_MAX];
        s32 order[SAC_DEKA_TIMING_MAX];
        for (s32 i = 0; i < SAC_DEKA_TIMING_MAX; i++) {
            pos[i] = ac->m_DekaTimings[i].m_Pos;
            order[i] = i;
        }
        for (s32 i = 0; i < SAC_DEKA_TIMING_MAX - 1; i++) {
            for (s32 j = i + 1; j < SAC_DEKA_TIMING_MAX; j++) {
                if (pos[i] > pos[j]) {
                    f32 tmpPos = pos[i];
                    pos[i] = pos[j];
                    pos[j] = tmpPos;
                    s32 tmpIdx = order[i];
                    order[i] = order[j];
                    order[j] = tmpIdx;
                }
            }
        }
        for (s32 i = 0; i < SAC_DEKA_TIMING_MAX; i++) {
            SacDekaTiming& t = ac->m_DekaTimings[order[i]];
            if (t.m_State == SAC_DEKA_TIMING_WAIT && t.m_Type != SAC_DEKA_TIMING_TYPE_TRAP) {
                f32 span = data::GetParamData("SAC_DEKA_TIME_SPAN", 0)->m_Value;
                if (ac->m_DekaGauge > t.m_Pos + span * 0.5f) {
                    ac->m_DekaStep = SAC_DEKA_STEP_MISS;
                    ac->m_DekaDispStep = SAC_DEKA_DISP_BLINK;
                    t.m_Hit = SAC_DEKA_TIMING_HIT_MISS;
                    snd::se::Stop(ac->m_DekaGaugeSe, snd::Fade(0.0f));
                    ac->m_DekaGaugeSe.clear();
                    ac->m_ResultAC = ac::ACRESULT_FAILED_LATE;
                    ac->m_AttackAC = ac::ACATTACK_SAC_DEKA;
                    break;
                }
            }
        }
        if (ac->m_DekaStep == SAC_DEKA_STEP_ROUND && (g_BtlPads[0].m_Trigger[0] & BTLPAD_A)) {
            bool hitWindow = false;
            for (s32 i = 0; i < SAC_DEKA_TIMING_MAX; i++) {
                SacDekaTiming& t = ac->m_DekaTimings[order[i]];
                if (t.m_State == SAC_DEKA_TIMING_WAIT) {
                    f32 span = data::GetParamData("SAC_DEKA_TIME_SPAN", 0)->m_Value;
                    if (ac->m_DekaGauge >= t.m_Pos - span * 0.5f && ac->m_DekaGauge <= t.m_Pos + span * 0.5f) {
                        if (t.m_Type == SAC_DEKA_TIMING_TYPE_BUTTON) {
                            t.m_State = SAC_DEKA_TIMING_PRESSED;
                            t.m_Hit = SAC_DEKA_TIMING_HIT_GOOD;
                        } else {
                            s32& hit = t.m_Hit;
                            ac->m_DekaStep = SAC_DEKA_STEP_MISS;
                            ac->m_DekaDispStep = SAC_DEKA_DISP_BLINK;
                            ac->m_DekaStarStoneStep = SAC_DEKA_STAR_STONE_SHRINK_START;
                            ac->m_DekaResult = 0;
                            hit = 2;
                            snd::se::Stop(ac->m_DekaGaugeSe, snd::Fade(0.0f));
                            ac->m_DekaGaugeSe.clear();
                        }
                        hitWindow = true;
                        break;
                    }
                    if (ac->m_DekaGauge < t.m_Pos - span * 0.5f) {
                        ac->m_AttackAC = ac::ACATTACK_SAC_DEKA;
                        ac->m_ResultAC = ac::ACRESULT_FAILED_EARLY;
                    }
                }
            }
            if (!hitWindow) {
                for (s32 i = 0; i < SAC_DEKA_TIMING_MAX; i++) {
                    SacDekaTiming& t = ac->m_DekaTimings[order[i]];
                    if (t.m_State == SAC_DEKA_TIMING_WAIT && t.m_Type == SAC_DEKA_TIMING_TYPE_BUTTON) {
                        ac->m_DekaStep = SAC_DEKA_STEP_MISS;
                        ac->m_DekaDispStep = SAC_DEKA_DISP_BLINK;
                        t.m_Hit = SAC_DEKA_TIMING_HIT_MISS;
                        snd::se::Stop(ac->m_DekaGaugeSe, snd::Fade(0.0f));
                        ac->m_DekaGaugeSe.clear();
                        if (ac->m_ResultAC == ac::ACRESULT_NONE) {
                            ac->m_ResultAC = ac::ACRESULT_FAILED_LATE;
                            ac->m_AttackAC = ac::ACATTACK_SAC_DEKA;
                        }
                        break;
                    }
                }
            }
        }
        break;
    }
    case SAC_DEKA_STEP_NEXT_ROUND: {
        // The gauge drops back in for the next round.
        f32 step = pouch::g_PouchData->fieldTimeStep;
        f32 wait = ac->m_DekaWait - step;
        ac->m_DekaWait = wait < 0.0f ? 0.0f : wait;
        ac->m_DekaGaugeDY = IntplValue(-40.0f, 0.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(30.0f - ac->m_DekaWait), 30, false);
        if (ac->m_DekaWait <= 0.0f) {
            ac->m_DekaStep = SAC_DEKA_STEP_ROUND;
            ac->m_DekaDispStep = SAC_DEKA_DISP_SHOWN;
        }
        break;
    }
    case SAC_DEKA_STEP_MISS: {
        if (ac->m_DekaWait <= 0.0f) {
            ac->m_DekaWait = 80.0f;
        }
        ac->m_DekaWait -= pouch::g_PouchData->fieldTimeStep;
        if (ac->m_DekaWait <= 0.0f) {
            ac->m_DekaStep = SAC_DEKA_STEP_END;
            ac->m_DekaDispStep = SAC_DEKA_DISP_OUT_START;
        }
        break;
    }
    }
}

/** The gauge's display: it slides in from the left, shows, blinks and slides out. */
static void DekaGaugeDisp() {
    ACWork* ac = g_BattleWork->m_AC;
    switch (ac->m_DekaDispStep) {
    case SAC_DEKA_DISP_IN_START:
        ac->m_DekaDispStep = SAC_DEKA_DISP_IN;
        ac->m_DekaDispFrame = 0.0f;
        ac->m_DekaDispPos = math::Vec4(-1000.0f, 100.0f, 0.0f, 0.0f);
        ac->m_DekaDispWidth = 500.0f;
        ac->m_DekaDispAlpha = 0xff;
        // fall through
    case SAC_DEKA_DISP_IN:
        // FAKE: makes the compiler read the frame again when the step above has just cleared it.
        chr::IsAlbedoPrelinkGuard();
        ac->m_DekaDispFrame += pouch::g_PouchData->fieldTimeStep;
        ac->m_DekaDispPos.set_x(IntplValue(-1000.0f, 0.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(ac->m_DekaDispFrame), 30, false));
        if (ac->m_DekaDispFrame >= 30.0f) {
            ac->m_DekaDispStep = SAC_DEKA_DISP_SHOWN;
            ac->m_DekaDispFrame = 0.0f;
        }
        break;
    case SAC_DEKA_DISP_SHOWN:
        ac->m_DekaDispFrame = 0.0f;
        break;
    case SAC_DEKA_DISP_BLINK:
        ac->m_DekaDispFrame += pouch::g_PouchData->fieldTimeStep;
        ac->m_DekaDispAlpha = static_cast<u32>(static_cast<s32>(ac->m_DekaDispFrame) % 12) > 5 ? 0xff : 0;
        if (ac->m_DekaDispFrame >= 80.0f) {
            ac->m_DekaDispStep = SAC_DEKA_DISP_OUT_START;
            ac->m_DekaDispFrame = 0.0f;
            ac->m_DekaDispAlpha = 0xff;
        }
        break;
    case SAC_DEKA_DISP_OUT_START:
        ac->m_DekaDispStep = SAC_DEKA_DISP_OUT;
        break;
    case SAC_DEKA_DISP_OUT:
        ac->m_DekaDispFrame += pouch::g_PouchData->fieldTimeStep;
        ac->m_DekaDispPos.set_x(IntplValue(0.0f, -1000.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(ac->m_DekaDispFrame), 30, false));
        if (static_cast<s32>(ac->m_DekaDispFrame) >= 30) {
            ac->m_DekaDispStep = SAC_DEKA_DISP_SHOWN;
            ac->m_DekaDispFrame = 0.0f;
        }
        break;
    }
}

/** Resets the display of timing `i` while it waits, and marks a pressed one as done. */
static inline void DekaTimingStep(s32 i) {
    SacDekaTiming& t = g_BattleWork->m_AC->m_DekaTimings[i];
    switch (t.m_State) {
    case SAC_DEKA_TIMING_PRESSED:
        t.m_State = SAC_DEKA_TIMING_DONE;
        t.m_SubState = 0;
        t.m_Alpha = 0xff;
        break;
    case SAC_DEKA_TIMING_NONE:
        t.m_Type = SAC_DEKA_TIMING_TYPE_NONE;
        break;
    case SAC_DEKA_TIMING_WAIT:
        t.m_DispOffset2 = 0.0f;
        t.m_DispOffset3 = 0.0f;
        t.m_Alpha = 0xff;
        t.m_DispOffset = 0.0f;
        t.m_DispOffset1 = 0.0f;
        break;
    }
}

/** Steps the displays of all the timings, two in each pass. */
static void DekaTimingDisp() {
    for (s32 i = 0; i < SAC_DEKA_TIMING_MAX; i += 2) {
        DekaTimingStep(i);
        DekaTimingStep(i + 1);
    }
}

/**
 * Runs a frame of the deka game (main_deka; Earth Tremor): rounds of buttons on a running gauge (the gauge's
 * sound rises with it), the "nice" event for each round, the gauge's display, the timings' displays, the star
 * stone and the quake. 2 when the game is over (or its wave buffer is missing), 0 otherwise.
 */
s32 DekaMain(bool first, s32 arg) {
    ACWork* ac = g_BattleWork->m_AC;
    // The pool slot that holds the wave buffer.
    SacDekaWave**& waveHolder = ac->m_DekaWave;
    if (first) {
        ac->m_DekaDispStep = SAC_DEKA_DISP_NONE;
        ac->m_DekaDispWidth = 0.0f;
        ac->m_DekaDispFrame = 0.0f;
        ac->m_DekaDispPos = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        ac->m_DekaDispAlpha = 0;
        ac->m_DekaGaugeSe.Invalidate();
        waveHolder = nullptr;
        ac->m_DekaStep = SAC_DEKA_STEP_NONE;
        ac->m_DekaWait = 0.0f;
        ac->m_DekaGaugeLen = 0.0f;
        ac->m_DekaGauge = 0.0f;
        ac->m_DekaRound = 0;
        ac->m_DekaResult = 0;
        ac->m_DekaArg = 0;
        ac->m_DekaGaugeDY = 0.0f;
        for (s32 i = 0; i < SAC_DEKA_TIMING_MAX; i++) {
            ac->m_DekaTimings[i].m_SubState = 0;
            ac->m_DekaTimings[i].m_State = SAC_DEKA_TIMING_NONE;
            ac->m_DekaTimings[i].m_Type = SAC_DEKA_TIMING_TYPE_NONE;
            ac->m_DekaTimings[i].m_Pos = 0.0f;
            ac->m_DekaTimings[i].m_DispOffset = 0.0f;
            ac->m_DekaTimings[i].m_DispOffset1 = 0.0f;
            ac->m_DekaTimings[i].m_DispOffset2 = 0.0f;
            ac->m_DekaTimings[i].m_DispOffset3 = 0.0f;
            ac->m_DekaTimings[i].m_DispPos = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            ac->m_DekaTimings[i].m_DispScale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            ac->m_DekaTimings[i].m_Alpha = 0;
            ac->m_DekaTimings[i].m_Hit = SAC_DEKA_TIMING_HIT_NONE;
            ac->m_DekaPrevTimings[i].m_SubState = 0;
            ac->m_DekaPrevTimings[i].m_State = SAC_DEKA_TIMING_NONE;
            ac->m_DekaPrevTimings[i].m_Type = SAC_DEKA_TIMING_TYPE_NONE;
            ac->m_DekaPrevTimings[i].m_Pos = 0.0f;
            ac->m_DekaPrevTimings[i].m_DispOffset = 0.0f;
            ac->m_DekaPrevTimings[i].m_DispOffset1 = 0.0f;
            ac->m_DekaPrevTimings[i].m_DispOffset2 = 0.0f;
            ac->m_DekaPrevTimings[i].m_DispOffset3 = 0.0f;
            ac->m_DekaPrevTimings[i].m_DispPos = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            ac->m_DekaPrevTimings[i].m_DispScale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            ac->m_DekaPrevTimings[i].m_Alpha = 0;
            ac->m_DekaPrevTimings[i].m_Hit = SAC_DEKA_TIMING_HIT_NONE;
        }
        ac->m_DekaStarStoneStep = SAC_STAR_STONE_NONE;
        ac->m_DekaStarStoneFrame = 0.0f;
        ac->m_DekaQuakeCount = 0;
        ac->m_DekaStarGrowCount = 0;
        ac->m_DekaStarStonePos = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_DekaStarStoneStart = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_DekaStarStoneEnd = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_DekaStarStoneVel = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_DekaStarStoneScale = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_DekaStarStoneRot = math::Vec3(0.0f, 0.0f, 0.0f);
        ac->m_DekaStarScaleStart = 0.0f;
        ac->m_DekaStarScaleEnd = 0.0f;
        ac->m_DekaStar.reset();
        ac->m_DekaStarSe.Invalidate();
        ac->m_DekaStarGrowSe.Invalidate();
        for (s32 i = 0; i < SAC_DEKA_ENEMY_MAX; i++) {
            ac->m_DekaHitUnits[i] = 0;
            ac->m_DekaEnemyVel[i] = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            ac->m_DekaEnemyBounce[i] = false;
            ac->m_DekaEnemyHit[i] = false;
            ac->m_DekaEnemyIdleTime[i] = 0.0f;
            ac->m_DekaEnemyRotVel[i] = 0.0f;
        }

        ac->m_DekaGaugeSe.Invalidate();
        ac->m_DekaArg = arg;
        ACWork* work = g_BattleWork->m_AC;
        void** waveSlot = nullptr;
        for (s32 i = 0; i < WORK_BLOCK_NUM; i++) {
            if (g_WorkBlocks[i].ptr == nullptr) {
                g_WorkBlocks[i].ptr = mem::g_Manager->Alloc(sizeof(SacDekaWave), 0x20, 0);
                g_WorkBlocks[i].lifetime = WORK_BLOCK_BATTLE;
                waveSlot = &g_WorkBlocks[i].ptr;
                break;
            }
        }
        work->m_DekaWave = reinterpret_cast<SacDekaWave**>(waveSlot);
        SacDekaWave* initWave = *work->m_DekaWave;
        // FAKE: keeps the test for a free block; without one, the null pointer is read all the same.
        FAKE_ASSUME_NONNEG(reinterpret_cast<__INTPTR_TYPE__>(waveSlot));
        for (s32 i = 0; i < SAC_DEKA_WAVE_POINT_MAX; i++) {
            f32 scale = ui::g_DispScale;
            math::Vec4 pt((i * 1.1200008f - 17.35f) / scale, 0.0f, 0.0f, 0.0f);
            initWave->m_Points[i] = pt;
            initWave->m_PrevPoints[i] = pt;
        }
        ac->m_ResultAC = ac::ACRESULT_NONE;
        g_BattleWork->m_UIManager->getUI<ui::UIDeka>()->start();
    }
    if (*waveHolder == nullptr) {
        return 2;
    }
    DekaRounds();
    DekaGaugeDisp();
    DekaTimingDisp();

    ac = g_BattleWork->m_AC;
    DekaStarStone(ac);

    if (item::Item* star = ac->m_DekaStar.get()) {
        math::Vec3 pos = ac->m_DekaStarStonePos * ui::g_DispScale;
        star->m_Position = pos;
        star->m_2ndRot = ac->m_DekaStarStoneRot;
        star->m_Scale.Set(ac->m_DekaStarStoneScale.get_x() * 1.5f, ac->m_DekaStarStoneScale.get_x() * 1.5f, 1.0f);
    }
    if (ac->m_DekaStarSe.isValid()) {
        math::Vec3 pos = ac->m_DekaStarStonePos * ui::g_DispScale;
        snd::se::SetPos(ac->m_DekaStarSe, pos.get_x(), pos.get_y(), pos.get_z());
    }
    if (ac->m_DekaStarGrowSe.isValid()) {
        math::Vec3 pos = ac->m_DekaStarStonePos * ui::g_DispScale;
        snd::se::SetPos(ac->m_DekaStarGrowSe, pos.get_x(), pos.get_y(), pos.get_z());
    }

    SacDekaWave* wave = *g_BattleWork->m_AC->m_DekaWave;
    DekaUpdateWave(wave);

    DekaMoveEnemies();
    return 0;
}

}  // namespace sac

namespace weapon {

/** The power of the Deka (Earth Tremor) game's result. */
s32 weaponGetPower_Deka(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target, unit::UNITPARTS* parts) {
    return g_BattleWork->m_AC->m_DekaResult + 1;
}

}  // namespace weapon

}  // namespace btl
}  // namespace wld
