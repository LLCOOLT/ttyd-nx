// The scissor special move (Art Attack): the GameCube release's sac_scissor.c. Mario draws loops round the
// enemies with the stick; each closed loop is cut into triangles, and every enemy inside takes damage by how
// much of it the loop covers.

#include <math.h>
#include <string.h>

#include "fake.h"
#include "gfx/camera.h"
#include "gfx/models/prim_obj.h"
#include "gfx/scene_obj.h"
#include "math/interp.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/sac/steps.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_scissor.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/btl/weapon/constants.h"
#include "wld/btl/weapon/power.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIScissor* Manager::getUI<UIScissor>() {
    return DynamicCast<UIScissor>(m_UIs[UI_INDEX_SCISSOR].get());
}

}  // namespace ui

namespace sac {

namespace {

// The middle of the drawing area and half its size (SAC_SCISSOR_CENTER_X and the like, read by ScissorInit).
f32 s_CenterX;
f32 s_CenterY;
f32 s_HalfX = 300.0f;
f32 s_HalfY = 200.0f;

/** The drawing's looping sound for each number of loops already scored. */
const char* const s_DrawSe[] = {
    "SE_BTL_CMN_Sp_Kakonde_Line_Lv1_lp",
    "SE_BTL_CMN_Sp_Kakonde_Line_Lv2_lp",
    "SE_BTL_CMN_Sp_Kakonde_Line_Lv3_lp",
    "SE_BTL_CMN_Sp_Kakonde_Line_Lv4_lp",
    "SE_BTL_CMN_Sp_Kakonde_Line_Lv5_lp",
};

/** An x of the drawing (screen units, the middle at 0) in the line models' clip space. */
inline f32 ToClipX(f32 x) {
    return (x * 2.25f + 960.0f) / 960.0f - 1.0f;
}
/** A y of the drawing in the line models' clip space. */
inline f32 ToClipY(f32 y) {
    return (y * 2.25f + 540.0f) / 540.0f - 1.0f;
}

/** A line model's vertex at a clip space place. */
inline nn::util::Vector3fType ClipVertex(f32 x, f32 y) {
    nn::util::Vector3fType v;
    nn::util::VectorSet(&v, x, y, 0.0f);
    return v;
}

/** A point of the drawing in clip space. */
inline nn::util::Vector3fType ToClip(f32 x, f32 y) {
    return ClipVertex(ToClipX(x), ToClipY(y));
}

/** The battle's 3D camera. */
inline gfx::Camera* GetCamera3d() {
    return g_Wld->m_GfxObj->getCamera3d();
}

/** True for the units the scissors do not hurt (the Shadow Queen's invincible forms). */
inline bool IsScissorImmune(const unit::BTLUNIT* unit) {
    return unit->m_KindBase == "UNITKIND_ENEMY_BLACK_PEACH" || unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_QUEEN_MUTEKI" ||
           unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_BIG1_MUTEKI" ||
           unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_BIG2_MUTEKI" ||
           unit->m_KindBase == "UNITKIND_ENEMY_SHADOW_HAND_SMALL_MUTEKI";
}

/** ScissorIntersection when the segments share no end (sharing one is not a crossing). */
inline bool Intersection2(f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3, f32 x4, f32 y4, f32* ox, f32* oy) {
    if ((x1 == x3 && y1 == y3) || (x1 == x4 && y1 == y4) || (x2 == x3 && y2 == y3) || (x2 == x4 && y2 == y4)) {
        return false;
    }
    return ScissorIntersection(x1, y1, x2, y2, x3, y3, x4, y4, ox, oy);
}

/** ScissorIntersection with the first segment stretched 1000 units both ways. */
inline bool Intersection3(f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3, f32 x4, f32 y4, f32* ox, f32* oy) {
    f32 dx = x2 - x1;
    if (dx != 0.0f) {
        f32 slope = (y2 - y1) / dx;
        if (x1 >= x2) {
            x1 += 1000.0f;
            slope = slope * 1000.0f;
            y1 += slope;
            x2 -= 1000.0f;
            y2 -= slope;
        } else {
            x1 -= 1000.0f;
            slope = slope * 1000.0f;
            x2 += 1000.0f;
            y1 -= slope;
            y2 += slope;
        }
    } else if (y1 >= y2) {
        y1 = 1000.0f;
        y2 = -1000.0f;
    } else {
        y1 = -1000.0f;
        y2 = 1000.0f;
    }
    return ScissorIntersection(x1, y1, x2, y2, x3, y3, x4, y4, ox, oy);
}

/** Intersection3, where a shared end counts as a crossing at that end. */
inline bool Intersection4(f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3, f32 x4, f32 y4, f32* ox, f32* oy) {
    if (x1 == x3 && y1 == y3) {
        *ox = x1;
        *oy = y1;
        return true;
    }
    if (x1 == x4 && y1 == y4) {
        *ox = x1;
        *oy = y1;
        return true;
    }
    if (x2 == x3 && y2 == y3) {
        *ox = x2;
        *oy = y2;
        return true;
    }
    if (x2 == x4 && y2 == y4) {
        *ox = x2;
        *oy = y2;
        return true;
    }
    return Intersection3(x1, y1, x2, y2, x3, y3, x4, y4, ox, oy);
}

/** Adds a triangle of the loop to the list and frees its points. */
inline void AddTri(ACWork* ac, math::Vec2* points) {
    SacScissorTri* tri = &ac->m_ScissorTris[ac->m_ScissorTriCount];
    for (s32 k = 0; k < 3; k++) {
        tri->m_X[k] = points[k].x;
        tri->m_Y[k] = points[k].y;
    }
    ac->m_ScissorTriCount++;
    g_BattleAllocator.Free(points);
}

}  // namespace

/**
 * Splits the closed loop `points` into triangles, for drawing it and finding the enemies inside. Frees
 * `points`.
 */
void Tess(math::Vec2* points, s32 count) {
    ACWork* ac = g_BattleWork->m_AC;
    if (count == 3) {
        AddTri(ac, points);
        return;
    }
    for (s32 i = 0; i < count; i++) {
        for (s32 j = 2; j < count - 1; j++) {
            s32 end = i + j;
            if (ScissorCross(&points[i], &points[end % count], points, count)) {
                s32 countA = j + 1;
                s32 countB = count - j + 1;
                math::Vec2* a = static_cast<math::Vec2*>(g_BattleAllocator.Allocate(countA * sizeof(math::Vec2), 0x20));
                for (s32 k = 0; k < countA; k++) {
                    memcpy(&a[k], &points[(i + k) % count], sizeof(math::Vec2));
                }
                math::Vec2* b = static_cast<math::Vec2*>(g_BattleAllocator.Allocate(countB * sizeof(math::Vec2), 0x20));
                memcpy(&b[0], &points[i], sizeof(math::Vec2));
                for (s32 k = 0; k < countB - 1; k++) {
                    const math::Vec2* from = &points[(end + k) % count];
                    memcpy(&b[k + 1], from, sizeof(math::Vec2));
                }
                g_BattleAllocator.Free(points);
                Tess(a, countA);
                Tess(b, countB);
                // Always true here, but the original tests it after the calls.
                if (j < count - 1) {
                    return;
                }
                break;
            }
        }
    }
    AddTri(ac, points);
}

/**
 * Fades the cursor and the four stars of its trail out in 30 frames once the time is up. The alpha is worked out but
 * not used.
 */
inline void UpdateTrailAlpha() {
    static const f32 s_TrailAlpha[] = {255.0f, 192.0f, 128.0f, 64.0f, 32.0f};
    for (s32 i = 0; i < 5; i++) {
        ACWork* work = g_BattleWork->m_AC;
        if (work->m_ScissorStarStone.m_Step < SAC_SCISSOR_STAR_STONE_END || (i == 0 &&
                                                                             static_cast<u32>(work->m_ScissorStarStone.m_Step - SAC_STAR_STONE_RISE) >= 5)) {
            break;
        }
        f32 frame = pouch::g_PouchData->fieldTimeStep + work->m_ScissorStarStone.m_Frame;
        if (frame > 30.0f) {
            frame = 30.0f;
        }
        work->m_ScissorStarStone.m_Frame = frame;
        IntplValue(s_TrailAlpha[i], 0.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(frame), 30, false);
    }
}

/**
 * A frame of the star: it rises spinning out of Mario, leaves through the top of the screen, and comes back
 * down as the cursor that draws.
 */
s32 StarControlScissor() {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    // The cursor's trail moves on every fourth frame.
    if ((ac->m_ScissorFrame & 3) == 0) {
        for (s32 i = 3; i > 0; i--) {
            ac->m_ScissorTrailX[i] = ac->m_ScissorTrailX[i - 1];
            ac->m_ScissorTrailY[i] = ac->m_ScissorTrailY[i - 1];
        }
        ac->m_ScissorTrailX[0] = ac->m_ScissorCursorX;
        ac->m_ScissorTrailY[0] = ac->m_ScissorCursorY;
    }
    switch (ac->m_ScissorStarStone.m_Step) {
    case SAC_STAR_STONE_RISE_START: {
        // The star stone appears over Mario's head and rises.
        ac->m_ScissorStarStone.m_Step = SAC_STAR_STONE_RISE;
        ac->m_ScissorStarStone.m_Frame = 0.0f;
        ac->m_ScissorStarStone.m_Star = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, 3, false);
        ac->m_ScissorStarStone.m_Pos = mario->m_Position;
        ac->m_ScissorStarStone.m_Pos.set_y(ac->m_ScissorStarStone.m_Pos.get_y() + (mario->m_StatusMg * mario->m_Height + 37.0f));
        ac->m_ScissorStarStone.m_Scale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        ac->m_ScissorStarStone.m_Rot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        f32 x = ac->m_ScissorStarStone.m_Pos.get_x();
        f32 y = ac->m_ScissorStarStone.m_Pos.get_y();
        f32 z = ac->m_ScissorStarStone.m_Pos.get_z();
        ac->m_ScissorStarStone.m_Start = ac->m_ScissorStarStone.m_Pos;
        ac->m_ScissorStarStone.m_End = math::Vec3(x + 0.0f, y + 50.0f, z - 1.0f);
    }
        // fall through
    case SAC_STAR_STONE_RISE: {
        f32 frame = pouch::g_PouchData->fieldTimeStep + ac->m_ScissorStarStone.m_Frame;
        if (frame > 120.0f) {
            frame = 120.0f;
        }
        ac->m_ScissorStarStone.m_Frame = frame;
        s32 time = static_cast<s32>(frame);
        if (time <= 100) {
            ac->m_ScissorStarStone.m_Pos.set_x(
                IntplValue(ac->m_ScissorStarStone.m_Start.get_x(), ac->m_ScissorStarStone.m_End.get_x(), math::MOVE_TYPE_LINEAR, time, 100, false));
            ac->m_ScissorStarStone.m_Pos.set_y(IntplValue(ac->m_ScissorStarStone.m_Start.get_y(), ac->m_ScissorStarStone.m_End.get_y(), math::MOVE_TYPE_LINEAR,
                                                          static_cast<s32>(ac->m_ScissorStarStone.m_Frame), 100, false));
            ac->m_ScissorStarStone.m_Pos.set_z(IntplValue(ac->m_ScissorStarStone.m_Start.get_z(), ac->m_ScissorStarStone.m_End.get_z(), math::MOVE_TYPE_LINEAR,
                                                          static_cast<s32>(ac->m_ScissorStarStone.m_Frame), 100, false));
            f32 scale = IntplValue(0.0f, 2.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>(ac->m_ScissorStarStone.m_Frame), 100, false);
            // FAKE: the scale is copied from the vector's z into x and y instead of being set three times; the
            // original has the extra vector step.
            float32x4_t zv = nn::util::neon::VectorSet(0.0f, 0.0f, scale);
            ac->m_ScissorStarStone.m_Scale._v = __builtin_shufflevector(zv, zv, 2, 2, 2, 3);
            time = static_cast<s32>(ac->m_ScissorStarStone.m_Frame);
        } else {
            ac->m_ScissorStarStone.m_Pos = ac->m_ScissorStarStone.m_End;
            ac->m_ScissorStarStone.m_Scale = math::Vec4(2.0f, 2.0f, 2.0f, 0.0f);
        }
        ac->m_ScissorStarStone.m_Rot.set_y(IntplValue(0.0f, 2160.0f, math::MOVE_TYPE_DECEL, time, 120, false));
        if (static_cast<s32>(ac->m_ScissorStarStone.m_Frame) >= 120) {
            // It flies up out of sight.
            ac->m_ScissorStarStone.m_Step = SAC_STAR_STONE_LEAVE;
            ac->m_ScissorStarStone.m_Frame = 0.0f;
            ac->m_ScissorStarStone.m_Start = ac->m_ScissorStarStone.m_Pos;
            ac->m_ScissorStarStone.m_End.set_y(300.0f);
            f32 scale = ui::g_DispScale;
            ac->m_ScissorStarStone.m_Se = snd::se::PlayPos("star", "SE_BTL_CMN_Sp_Kakonde_Star_Up",
                                                           scale * ac->m_ScissorStarStone.m_Pos.get_x(),
                                                           scale * ac->m_ScissorStarStone.m_Pos.get_y(),
                                                           scale * ac->m_ScissorStarStone.m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
        break;
    }
    case SAC_STAR_STONE_LEAVE: {
        ac->m_ScissorStarStone.m_Frame = pouch::g_PouchData->fieldTimeStep + ac->m_ScissorStarStone.m_Frame;
        ac->m_ScissorStarStone.m_Pos.set_y(IntplValue(ac->m_ScissorStarStone.m_Start.get_y(), ac->m_ScissorStarStone.m_End.get_y(), math::MOVE_TYPE_ACCEL,
                                                      static_cast<s32>(ac->m_ScissorStarStone.m_Frame), 60, false));
        if (static_cast<s32>(ac->m_ScissorStarStone.m_Frame) < 60) {
            break;
        }
        // The star drops back in as the cursor, and the drawing's display opens.
        ac->m_ScissorStarStone.m_Step = SAC_SCISSOR_STAR_STONE_CURSOR_IN;
        ac->m_ScissorStarStone.m_Frame = 0.0f;
        for (s32 i = 0; i < 4; i++) {
            ac->m_ScissorTrailX[i] = 0.0f;
        }
        ac->m_ScissorStarStone.m_Rot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        ac->m_ScissorStarStone.m_End.set_y(0.0f);
        ac->m_ScissorStarStone.m_Pos = math::Vec3(0.0f, 300.0f, 0.0f);
        ac->m_ScissorStarStone.m_Scale = math::Vec4(1.0f, 1.0f, 1.0f, 0.0f);
        ac->m_ScissorStarStone.m_Start.set_y(300.0f);
        ac->m_ScissorCursorX = 0.0f;
        ac->m_ScissorCursorY = 300.0f;
        for (s32 i = 0; i < 4; i++) {
            ac->m_ScissorTrailY[i] = -1000.0f;
        }
        g_BattleWork->m_UIManager->getUI<ui::UIScissor>()->open();
        snd::se::Stop(ac->m_ScissorStarStone.m_Se, snd::Fade(0.0f));
        ac->m_ScissorStarStone.m_Se = snd::se::PlayPos("star", "SE_BTL_CMN_Sp_Kakonde_Star_Fall",
                                                       ac->m_ScissorStarStone.m_Pos.get_x() * ui::g_DispScale,
                                                       ac->m_ScissorStarStone.m_Pos.get_y() * ui::g_DispScale,
                                                       ui::g_DispScale * ac->m_ScissorStarStone.m_Pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    }
    case SAC_SCISSOR_STAR_STONE_CURSOR_IN: {
        f32 frame = pouch::g_PouchData->fieldTimeStep + ac->m_ScissorStarStone.m_Frame;
        if (frame > 60.0f) {
            frame = 60.0f;
        }
        ac->m_ScissorStarStone.m_Frame = frame;
        f32 y = IntplValue(ac->m_ScissorStarStone.m_Start.get_y(), ac->m_ScissorStarStone.m_End.get_y(), math::MOVE_TYPE_DECEL, static_cast<s32>(frame), 60, false);
        ac->m_ScissorStarStone.m_Pos.set_y(y);
        f32 x = ac->m_ScissorStarStone.m_Pos.get_x();
        ac->m_ScissorCursorY = y;
        ac->m_ScissorCursorX = x;
        if (static_cast<s32>(ac->m_ScissorStarStone.m_Frame) >= 60) {
            ac->m_ScissorStarStone.m_Step = SAC_SCISSOR_STAR_STONE_DRAW;
            ac->m_ScissorStarStone.m_Frame = 0.0f;
        }
        break;
    }
    }

    // The star model follows the star (it is put out of sight once it is the cursor).
    item::Item* star = ac->m_ScissorStarStone.m_Star.get();
    if (star != nullptr) {
        if (ac->m_ScissorStarStone.m_Step >= SAC_SCISSOR_STAR_STONE_CURSOR_IN) {
            star->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
        } else {
            f32 scale = ui::g_DispScale;
            star->m_Position = ac->m_ScissorStarStone.m_Pos * scale;
        }
        star->m_2ndRot.set_x(ac->m_ScissorStarStone.m_Rot.get_x());
        star->m_2ndRot.set_y(ac->m_ScissorStarStone.m_Rot.get_y());
        star->m_2ndRot.set_z(ac->m_ScissorStarStone.m_Rot.get_z());
        f32 size = ac->m_ScissorStarStone.m_Scale.get_x() * 1.5f;
        star->m_Scale = math::Vec3(size, size, size);
    }
    if (ac->m_ScissorStarStone.m_Se.isValid()) {
        bool drawing = static_cast<u32>(ac->m_ScissorStarStone.m_Step - SAC_SCISSOR_STAR_STONE_CURSOR_IN) < 3;
        math::Vec3 pos = ac->m_ScissorStarStone.m_Pos;
        f32 scale = ui::g_DispScale;
        f32 x = scale * pos.get_x();
        if (drawing) {
            snd::se::SetPos(ac->m_ScissorStarStone.m_Se, x + 8.0f, scale * pos.get_y() + 5.0f, scale * pos.get_z());
        } else {
            snd::se::SetPos(ac->m_ScissorStarStone.m_Se, x, scale * pos.get_y(), scale * pos.get_z());
        }
    }

    if (static_cast<u32>(ac->m_ScissorStarStone.m_Step - SAC_SCISSOR_STAR_STONE_CURSOR_IN) < 3) {
        UpdateTrailAlpha();
    }
    return 0;
}

/**
 * A frame of the time left for drawing; the display closes when 60 frames are left. Returns 2 when the time is
 * up, 0 before.
 */
s32 ScissorTimerMain() {
    ACWork* ac = g_BattleWork->m_AC;
    ac->m_ScissorFrame += 2;
    switch (ac->m_ScissorTimerStep) {
    case SAC_SCISSOR_TIMER_START:
        ac->m_ScissorTimerPos.set_x(320.0f);
        ac->m_ScissorTimerPos.set_y(185.0f);
        ac->m_ScissorTimerStep = SAC_SCISSOR_TIMER_SLIDE_IN;
        ac->m_ScissorTimerFrame = 0.0f;
        // fall through
    case SAC_SCISSOR_TIMER_SLIDE_IN:
        ac->m_ScissorTimerPos.set_x(IntplValue(320.0f, 120.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(ac->m_ScissorTimerFrame), 15, false));
        ac->m_ScissorTimerFrame += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_ScissorTimerFrame) > 15) {
            ac->m_ScissorTimerStep = SAC_SCISSOR_TIMER_COUNT;
        }
        break;
    case SAC_SCISSOR_TIMER_COUNT:
        ac->m_ScissorTimer -= pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_ScissorTimer) < 60) {
            ac->m_ScissorTimerStep = SAC_SCISSOR_TIMER_SLIDE_OUT;
            ac->m_ScissorTimerFrame = 0.0f;
            ui::UIScissor* ui = g_BattleWork->m_UIManager->getUI<ui::UIScissor>();
            ui->hide();
            ui->m_State = ui::SCISSOR_STATE_END;
            if (ui->isDeleteRequested()) {
                ui->release();
            }
        }
        break;
    case SAC_SCISSOR_TIMER_SLIDE_OUT:
        ac->m_ScissorTimerPos.set_x(IntplValue(120.0f, 320.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(ac->m_ScissorTimerFrame), 15, false));
        ac->m_ScissorTimerFrame += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_ScissorTimerFrame) > 15) {
            ac->m_ScissorTimerStep = SAC_SCISSOR_TIMER_END;
        }
        ac->m_ScissorTimer -= pouch::g_PouchData->fieldTimeStep;
        if (ac->m_ScissorTimer < 0.0f) {
            ac->m_ScissorTimer = 0.0f;
            return 0;
        }
        break;
    case SAC_SCISSOR_TIMER_END:
        ac->m_ScissorTimer -= pouch::g_PouchData->fieldTimeStep;
        if (ac->m_ScissorTimer < 0.0f) {
            ac->m_ScissorTimer = 0.0f;
            return 2;
        }
        break;
    }
    return 0;
}

s32 ScissorControl(bool first) {
    ACWork* ac = g_BattleWork->m_AC;
    math::Vec2* points = ac->m_ScissorPoints;
    s32* pointCount = &ac->m_ScissorPointCount;
    if (first) {
        // A new stroke.
        ac->m_ScissorVelX = 0.0f;
        ac->m_ScissorVelY = 0.0f;
        ac->m_ScissorPointCount = 0;
        ac->reserved_3934 = 0;
        ac->m_ScissorPrevStickX = 0.0f;
        ac->m_ScissorPrevStickY = 0.0f;
        ac->m_ScissorStickX = 0.0f;
        ac->m_ScissorStickY = 0.0f;
        memset(points, 0, SAC_SCISSOR_POINT_MAX * sizeof(math::Vec2));
        ac->m_ResultAC = ac::ACRESULT_NONE;
        ac->m_ScissorFlags &= ~SAC_SCISSOR_FLAG_REGION_DRAWN;
        ac->m_ScissorLine->m_Vertices.clear();
        ac->m_ScissorStrokeCount++;
    }
    ac->m_ScissorPrevStickX = ac->m_ScissorStickX;
    ac->m_ScissorPrevStickY = ac->m_ScissorStickY;
    ac->m_ScissorStickX = static_cast<f32>(static_cast<s8>(g_BtlPads[0].m_Data[0].stickX));
    ac->m_ScissorStickY = static_cast<f32>(static_cast<s8>(g_BtlPads[0].m_Data[0].stickY));
    f32 stickX = ac->m_ScissorStickX;
    f32 stickY = ac->m_ScissorStickY;

    // The cursor moves in steps of at most one frame.
    f32 left = pouch::g_PouchData->fieldTimeStep;
    while (left > 0.0f) {
        f32 rate = fminf(left, 1.0f);
        if (sqrtf(stickX * stickX + stickY * stickY) > 42.0f) {
            f32 move = GetParam("SAC_SCISSOR_STICK_MOVE_RATE");
            ac->m_ScissorVelX += rate * ((move / 100.0f) * (ac->m_ScissorStickX / 50.0f));
            ac->m_ScissorVelY += rate * ((move / 100.0f) * (ac->m_ScissorStickY / 50.0f));
        }
        f32 brake = GetParam("SAC_SCISSOR_STICK_MOVE_BREAK_RATE");
        ac->m_ScissorVelX = brake * ac->m_ScissorVelX;
        ac->m_ScissorCursorX = ac->m_ScissorVelX + ac->m_ScissorCursorX;
        ac->m_ScissorVelY = brake * ac->m_ScissorVelY;
        ac->m_ScissorCursorY = ac->m_ScissorVelY + ac->m_ScissorCursorY;
        // The cursor stays in the drawing area.
        f32 halfX = s_HalfX;
        f32 centerX = s_CenterX;
        f32 x = ac->m_ScissorCursorX;
        if (x < centerX - halfX) {
            x = centerX - halfX;
            ac->m_ScissorCursorX = x;
        }
        if (x > centerX + halfX) {
            x = centerX + halfX;
            ac->m_ScissorCursorX = x;
        }
        f32 halfY = s_HalfY;
        f32 centerY = s_CenterY;
        f32 y = ac->m_ScissorCursorY;
        if (y < centerY - halfY) {
            y = centerY - halfY;
            ac->m_ScissorCursorY = y;
        }
        if (y > centerY + halfY) {
            y = centerY + halfY;
            ac->m_ScissorCursorY = y;
        }

        if (static_cast<s32>(ac->m_ScissorTimer) < 60) {
            // Time is up.
            ac->m_ScissorLine->m_Vertices.clear();
            if (ac->m_ScissorDrawSe.isValid()) {
                snd::se::Stop(ac->m_ScissorDrawSe, snd::Fade(0.0f));
            }
            ac->m_ScissorStarStone.m_Step = SAC_SCISSOR_STAR_STONE_END;
            return 2;
        }

        if (ac->m_ScissorFrame % 6 == 0 && ac->m_ScissorPointCount < SAC_SCISSOR_POINT_MAX) {
            if (ac->m_ScissorLastX != x || ac->m_ScissorLastY != y) {
                if (fabsf(x - ac->m_ScissorLastX) >= 5.0f || fabsf(ac->m_ScissorCursorY - ac->m_ScissorLastY) >= 5.0f) {
                    if (!ac->m_ScissorDrawSe.isValid()) {
                        if (ac->m_ScissorSeIndex > 3) {
                            ac->m_ScissorSeIndex = 4;
                        }
                        ac->m_ScissorDrawSe = snd::se::Play("", s_DrawSe[ac->m_ScissorSeIndex], snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                } else if (ac->m_ScissorDrawSe.isValid()) {
                    snd::se::Stop(ac->m_ScissorDrawSe, snd::Fade(0.0f));
                    ac->m_ScissorDrawSe = snd::VoiceHandle();
                }
                if (ac->m_ScissorDrawSe.isValid()) {
                    f32 pan = IntplValue(-0.8f, 1.0f, math::MOVE_TYPE_LINEAR, static_cast<s32>((ac->m_ScissorCursorX - s_CenterX) + s_HalfX),
                                         static_cast<s32>(s_HalfX + s_HalfX), false);
                    snd::se::SetPan(ac->m_ScissorDrawSe, pan, 0.0f);
                }
                // The cursor's place is added to the stroke.
                points[ac->m_ScissorPointCount].x = ac->m_ScissorCursorX;
                points[ac->m_ScissorPointCount].y = ac->m_ScissorCursorY;
                ac->m_ScissorPointCount++;
                ac->m_ScissorLastX = ac->m_ScissorCursorX;
                ac->m_ScissorLastY = ac->m_ScissorCursorY;
                ac->m_ScissorLine->addVertex(ToClip(ac->m_ScissorCursorX, ac->m_ScissorCursorY));
            } else {
                // The cursor stands still: the drawing's sound stops.
                if (ac->m_ScissorDrawSe.isValid()) {
                    snd::se::Stop(ac->m_ScissorDrawSe, snd::Fade(0.0f));
                    ac->m_ScissorDrawSe = snd::VoiceHandle();
                }
            }
        }
        if ((*pointCount) > 3) {
            // The stroke's last segment crosses an earlier one: the loop is closed there.
            s32 count = (*pointCount);
            f32 ox;
            f32 oy;
            s64 i = 0;
            for (; i < count - 3; i++) {
                if (!ScissorIntersection(points[i].x, points[i].y, points[i + 1].x, points[i + 1].y, points[count - 2].x,
                                         points[count - 2].y, points[count - 1].x, points[count - 1].y, &ox, &oy)) {
                    count = (*pointCount);
                    continue;
                }
                points[(*pointCount) - 1].x = ox;
                points[i].x = ox;
                points[(*pointCount) - 1].y = oy;
                points[i].y = oy;
                // The points before the crossing are dropped onto it.
// Kept (possibly original): the loop is unrolled by four.
#pragma clang loop unroll_count(4)
                for (s64 k = 0; k < i; k++) {
                    memcpy(&points[k], &points[i], sizeof(math::Vec2));
                }
                ac->m_ScissorLine->m_Vertices.clear();
                if (i < (*pointCount)) {
                    s64 k = i;
                    do {
                        ac->m_ScissorLine->addVertex(ClipVertex(ToClipX(points[k].x), ToClipY(points[k].y)));
                        k++;
                    } while (static_cast<s32>(k) < (*pointCount));
                }
                ac->m_ScissorLine->updateMask();
                if (ac->m_ScissorDrawSe.isValid()) {
                    snd::se::Stop(ac->m_ScissorDrawSe, snd::Fade(0.0f));
                    ac->m_ScissorDrawSe = snd::VoiceHandle();
                }
                goto closed;
            }
        }
        left -= rate;
        if (!(left > 0.0f)) {
            break;
        }
        stickX = ac->m_ScissorStickX;
        stickY = ac->m_ScissorStickY;
    }

    {
        // The cursor blinks on a 60-frame cycle.
        f32 blink = pouch::g_PouchData->fieldTimeStep + g_BattleWork->m_AC->m_ScissorBlinkFrame;
        if (blink >= 60.0f) {
            blink -= 60.0f;
        }
        g_BattleWork->m_AC->m_ScissorBlinkFrame = blink;
        s32 time = static_cast<s32>(blink);
        if (time < 30) {
            IntplValue(0.0f, 255.0f, math::MOVE_TYPE_LINEAR, time, 29, false);
        } else {
            IntplValue(255.0f, 0.0f, math::MOVE_TYPE_LINEAR, time - 30, 59, false);
        }
    }
    return 0;
closed:
    // The stroke crossed itself.
    return 2;
}

/**
 * Whether the line from (x1, y1) to (x2, y2) crosses the one from (x3, y3) to (x4, y4); the crossing goes to
 * `ox` and `oy`.
 */
bool ScissorIntersection(f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3, f32 x4, f32 y4, f32* ox, f32* oy) {
    f32 maxX1, minX1;
    if (x1 <= x2) {
        minX1 = x1;
        maxX1 = x2;
    } else {
        minX1 = x2;
        maxX1 = x1;
    }
    f32 maxY1, minY1;
    if (y1 <= y2) {
        minY1 = y1;
        maxY1 = y2;
    } else {
        minY1 = y2;
        maxY1 = y1;
    }
    f32 maxX2, minX2;
    if (x3 <= x4) {
        minX2 = x3;
        maxX2 = x4;
    } else {
        minX2 = x4;
        maxX2 = x3;
    }
    f32 minY2, maxY2;
    if (y3 <= y4) {
        minY2 = y3;
        maxY2 = y4;
    } else {
        minY2 = y4;
        maxY2 = y3;
    }
    f32 dx1 = x2 - x1;
    f32 dy1 = y2 - y1;
    f32 dx2 = x4 - x3;
    f32 dy2 = y4 - y3;
    enum { SLOPED,
           VERTICAL,
           HORIZONTAL };
    s32 kind1 = dy1 == 0.0f ? HORIZONTAL : (dx1 == 0.0f ? VERTICAL : SLOPED);
    s32 kind2 = dy2 == 0.0f ? HORIZONTAL : (dx2 == 0.0f ? VERTICAL : SLOPED);

    if ((kind1 | kind2) == SLOPED) {
        // Each line by its smaller ratio, y over x or x over y, so that no division is by a small number.
        f32 ratio1, ratio2, div;
        if (fabsf(dx1) > fabsf(dy1)) {
            ratio1 = dy1 / dx1;
            if (fabsf(dx2) > fabsf(dy2)) {
                ratio2 = dy2 / dx2;
                div = ratio1 - ratio2;
                div = div != 0.0f ? div : 1e-6f;
                *ox = ((y3 - y1) + (ratio1 * x1 - ratio2 * x3)) / div;
                *oy = ratio1 * (*ox - x1) + y1;
            } else {
                ratio2 = dx2 / dy2;
                div = 1.0f - ratio1 * ratio2;
                div = ratio1 * ratio2 != 1.0f ? div : 1e-6f;
                *ox = (((y1 - ratio1 * x1) - y3) * ratio2 + x3) / div;
                *oy = ratio1 * (*ox - x1) + y1;
            }
        } else {
            ratio1 = dx1 / dy1;
            if (fabsf(dx2) > fabsf(dy2)) {
                ratio2 = dy2 / dx2;
                div = 1.0f - ratio1 * ratio2;
                div = ratio1 * ratio2 != 1.0f ? div : 1e-6f;
                *oy = (((x1 - ratio1 * y1) - x3) * ratio2 + y3) / div;
                *ox = ratio1 * (*oy - y1) + x1;
            } else {
                ratio2 = dx2 / dy2;
                div = ratio1 - ratio2;
                div = div != 0.0f ? div : 1e-6f;
                *oy = ((x3 - x1) + (ratio1 * y1 - ratio2 * y3)) / div;
                *ox = ratio1 * (*oy - y1) + x1;
            }
        }
        if (*ox >= minX1 && *ox <= maxX1 && *oy >= minY1 && *oy <= maxY1 && *ox >= minX2 && *ox <= maxX2 &&
            *oy >= minY2 && *oy <= maxY2) {
            return true;
        }
    } else if (kind1 == SLOPED && kind2 == VERTICAL) {
        *ox = x3;
        *oy = (dy1 / dx1) * (x3 - x1) + y1;
        return *ox >= minX1 && *ox <= maxX1 && *oy >= minY2 && *oy <= maxY2;
    } else if (kind1 == VERTICAL && kind2 == SLOPED) {
        *ox = x1;
        *oy = (x1 - x3) * (dy2 / dx2) + y3;
        return *ox >= minX2 && *ox <= maxX2 && *oy >= minY1 && *oy <= maxY1;
    } else if (kind1 == SLOPED && kind2 == HORIZONTAL) {
        *oy = y3;
        *ox = ((y3 - y1) + (dy1 / dx1) * x1) / (dy1 / dx1);
        return *oy >= minY1 && *oy <= maxY1 && *ox >= minX2 && *ox <= maxX2;
    } else if (kind1 == HORIZONTAL && kind2 == SLOPED) {
        f32 slope = dy2 / dx2;
        *oy = y1;
        *ox = ((y1 - y3) + slope * x3) / slope;
        return *oy >= minY2 && *oy <= maxY2 && *ox >= minX1 && *ox <= maxX1;
    } else if (kind1 == VERTICAL && kind2 == VERTICAL) {
        if (x1 == x3) {
            *ox = x3;
            *oy = y3;
            if ((y1 >= minY2 && y1 <= maxY2) || (y2 >= minY2 && y2 <= maxY2)) {
                return true;
            }
        }
    } else if (kind1 == VERTICAL && kind2 == HORIZONTAL) {
        *ox = x1;
        *oy = y3;
        return x1 >= minX2 && x1 <= maxX2 && y3 >= minY1 && y3 <= maxY1;
    } else if (kind1 == HORIZONTAL && kind2 == VERTICAL) {
        *ox = x3;
        *oy = y1;
        return x3 >= minX1 && x3 <= maxX1 && y1 >= minY2 && y1 <= maxY2;
    } else {
        if (dy1 != 0.0f || dy2 != 0.0f) {
            return false;
        }
        if (y1 == y3) {
            *ox = x3;
            *oy = y3;
            if ((x1 >= minX2 && x1 <= maxX2) || (x2 >= minX2 && x2 <= maxX2)) {
                return true;
            }
        }
    }
    return false;
}

/** The point (x, y, z) times `m`. */
static inline math::Vec3 TransformPoint(f32 x, f32 y, f32 z, float32x4x4_t m) {
    float32x4_t r = vmulq_n_f32(m.val[0], x);
    r = vfmaq_n_f32(r, m.val[1], y);
    r = vfmaq_n_f32(r, m.val[2], z);
    return math::Vec3(vaddq_f32(m.val[3], r));
}

/** True when the point is inside one of the loop's triangles. */
static inline bool IsInScissorTris(f32 x, f32 y) {
    ACWork* ac = g_BattleWork->m_AC;
    s32 i = 0;
    for (; i < ac->m_ScissorTriCount; i++) {
        const SacScissorTri* tri = &ac->m_ScissorTris[i];
        f32 c0 = (x - tri->m_X[0]) * (tri->m_Y[1] - tri->m_Y[0]) - (y - tri->m_Y[0]) * (tri->m_X[1] - tri->m_X[0]);
        f32 c1 = (x - tri->m_X[1]) * (tri->m_Y[2] - tri->m_Y[1]) - (y - tri->m_Y[1]) * (tri->m_X[2] - tri->m_X[1]);
        f32 c2 = (x - tri->m_X[2]) * (tri->m_Y[0] - tri->m_Y[2]) - (y - tri->m_Y[2]) * (tri->m_X[0] - tri->m_X[2]);
        if ((c0 > 0.0f && c1 > 0.0f && c2 > 0.0f) || (c0 < 0.0f && c1 < 0.0f && c2 < 0.0f)) {
            break;
        }
    }
    return i < ac->m_ScissorTriCount;
}

/**
 * Hits the enemies inside the closed loop: with 30, 60 or 90 percent of its body covered, an enemy takes 1, 2
 * or 3. With `pre` set they only take a hit without damage, and the result is 0; otherwise it is the rating to
 * show (2 to 6, better for each loop) if every enemy was hit, or -1.
 */
s32 ScissorDamage(bool pre) {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    s32 hitCount = 0;
    s32 unitCount = 0;
    bool allHit = true;
    for (s32 id = 0; id < UNIT_MAX; id++) {
        // FAKE: makes the compiler read g_BattleWork again for every unit.
        FAKE_CLOBBER();
        unit::BTLUNIT* unit = g_BattleWork->m_Units[id];
        if (unit == nullptr || unit->m_Belong != unit::BTL_BELONG_MONSTER) {
            continue;
        }
        unit::UNITPARTS* body = unit->findBodyParts();
        s32 turn;
        s32 power;
        unit->getStatus(STATUS_DEAD, &turn, &power);
        if (turn != 0) {
            continue;
        }
        if ((body->m_Attribute & (unit::PARTSATTR_MirageBody | unit::PARTSATTR_NoSelect | unit::PARTSATTR_Invincible)) != 0 ||
            body->m_DefenceAttr[unit::DEFENCE_NORMAL] == unit::DEFENCE_ATTR_IMMUNE_EXCEPT_GULP) {
            continue;
        }
        if (body->m_DefenceAttr[unit::DEFENCE_NORMAL] == unit::DEFENCE_ATTR_IMMUNE) {
            if (!IsScissorImmune(unit)) {
                continue;
            }
            allHit = false;
        }
        // A 10 by 10 grid over the unit's cut area, counted where the loop's triangles cover it.
        s32 inside = 0;
        math::Vec3 pos = unit->m_Position;
        f32 dir = (unit->m_Attribute & unit::UNITATTR_Ceil) ? -1.0f : 1.0f;
        f32 width = unit->m_CutWidth * unit->m_StatusMg;
        f32 height = unit->m_StatusMg * unit->m_CutHeight;
        f32 offsetX = unit->m_StatusMg * unit->m_CutBaseOffset.get_x();
        f32 offsetY = unit->m_StatusMg * unit->m_CutBaseOffset.get_y();
        f32 centerX = pos.get_x() + offsetX;
        f32 centerY = pos.get_y() + dir * offsetY;
        for (s32 i = 0; i < 10; i++) {
            f32 x = (centerX - width * 0.5f) + (width * i) / 9.0f;
            for (s32 j = 0; j < 10; j++) {
                f32 y = centerY + dir * ((height * j) / 9.0f - height * 0.5f);
                f32 worldX = x * ui::g_DispScale;
                f32 worldY = y * ui::g_DispScale;
                f32 worldZ = pos.get_z() * ui::g_DispScale;
                gfx::Camera* camera = g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d;
                math::Vec3 view = TransformPoint(worldX, worldY, worldZ, camera->m_ViewMtx._m);
                math::Vec3 screen = camera->m_ProjMtx.TransformCoord(view);
                f32 sx = screen.get_x() * 304.0f * 1.4f;
                f32 sy = screen.get_y() * 240.0f;
                if (IsInScissorTris(sx, sy)) {
                    inside++;
                }
            }
        }
        f32 rate = inside / 100.0f;
        s32 damage = rate >= 0.3f;
        if (rate >= 0.6f) {
            damage = 2;
        }
        if (rate >= 0.9f) {
            damage = 3;
        }
        ac->m_ScissorDamages[unitCount] = damage;
        ac->m_ScissorUnitIds[unitCount] = id;
        unitCount++;
        hitCount += damage != 0;
        allHit = damage != 0 && allHit;
    }
    if (hitCount > 0) {
        ac->m_ScissorSeIndex++;
    }

    bool cleared = unitCount != 0 && allHit;
    bool damaged = false;
    for (s32 i = 0; i < unitCount; i++) {
        s32 id = ac->m_ScissorUnitIds[i];
        if (id == -1 || ac->m_ScissorDamages[i] <= 0) {
            continue;
        }
        if (!pre) {
            unit::BTLUNIT* unit = g_BattleWork->m_Units[static_cast<u32>(id)];
            unit::UNITPARTS* body = unit->findBodyParts();
            BattleCheckDamage(mario, unit, body, data::GetWeapon("MARIO_WEAPON_SCISSOR"), 0);
        } else {
            unit::BTLUNIT* unit = g_BattleWork->getUnit(id);
            unit::UNITPARTS* body = unit->findBodyParts();
            s32 turn;
            s32 power;
            if (IsScissorImmune(unit) && body->m_DefenceAttr[unit::DEFENCE_NORMAL] == unit::DEFENCE_ATTR_IMMUNE) {
                BattleDamageDirect(mario->m_Id, unit, body, 0, 0, 0, 0, 0, 0, 0, false, unit::BTLID_SYSTEM, 0);
            } else if ((unit->getStatus(STATUS_FREEZE, &turn, &power), turn != 0) ||
                       (unit->getStatus(STATUS_STAN, &turn, &power), turn != 0) ||
                       (unit->getStatus(STATUS_SLEEP, &turn, &power), turn != 0)) {
                BattleDamageDirect(mario->m_Id, unit, body, 0, 0, 0, 0, 0, 0, 0, false, unit::BTLID_SYSTEM, 0);
            } else {
                s32 marioId = mario->m_Id;
                BattleDamageDirect(marioId, unit, body, 0, 0, 0, 0, weapon::ATTACKPATTERN_DAMAGE_MOTION, 0, 0, false,
                                   unit::BTLID_SYSTEM, 0);
                // FAKE: keeps the compiler from merging this call with the ones above.
                FAKE_ASSUME_NONNEG(marioId);
            }
        }
        damaged = true;
    }

    s32 result;
    if (!pre) {
        s32 resultAC = 4;
        if (cleared) {
            s32 loops = ac->m_ScissorLoopCount;
            ac->m_ScissorLoopCount = loops + 1;
            if (loops > 3) {
                loops = 4;
            }
            result = loops + 2;
            resultAC = 3;
        } else {
            result = -1;
        }
        ac->m_AttackAC = ac::ACATTACK_SAC_KAKONDE_PON;
        ac->m_ResultAC = resultAC;
    } else {
        result = 0;
    }
    if (damaged) {
        u32 volume = ac->m_ScissorAudienceVolume + 20;
        if (volume >= 100) {
            volume = 100;
        }
        ac->m_ScissorAudienceVolume = volume;
    }
    return result;
}

/**
 * Finds the square part of the stage around the closed loop, from `min` to `max`, whose picture is cut out.
 * Also plays the success sound for the loop's size and clears the drawn line.
 */
void ScissorOffscreen(math::Vec3& min, math::Vec3& max) {
    ACWork* ac = g_BattleWork->m_AC;
    // The bounds of the loop's triangles in clip space (z 0); left unset when there are no triangles.
    nn::util::Vector3fType loStore;
    nn::util::Vector3fType hiStore;
    math::Vec3& lo = static_cast<math::Vec3&>(loStore);
    math::Vec3& hi = static_cast<math::Vec3&>(hiStore);
    s32 count = ac->m_ScissorTriCount;
    const SacScissorTri* tris = ac->m_ScissorTris;
    for (s32 i = 0; i < count; i++) {
        const SacScissorTri& tri = tris[i];
        f32 screenY1 = tri.m_Y[1];
        f32 screenY2 = tri.m_Y[2];
        f32 x1 = ToClipX(tri.m_X[1]);
        f32 y1 = ToClipY(screenY1);
        f32 x2 = ToClipX(tri.m_X[2]);
        f32 y0 = ToClipY(tri.m_Y[0]);
        f32 x0 = ToClipX(tri.m_X[0]);
        f32 y2 = ToClipY(screenY2);
        math::Vec3 p0(math::Vec2(x0, y0));
        if (i == 0) {
            hiStore._v = p0._v;
            loStore = hiStore;
        }
        math::Vec3 low(lo._v);
        hiStore = math::Vec3Static::Maximize(hi, p0);
        math::Vec3 p1(math::Vec2(x1, y1));
        hiStore = math::Vec3Static::Maximize(hi, p1);
        math::Vec3 p2(math::Vec2(x2, y2));
        hiStore = math::Vec3Static::Maximize(hi, p2);
        loStore = math::Vec3Static::Minimize(low, p0);
        loStore = math::Vec3Static::Minimize(lo, p1);
        loStore = math::Vec3Static::Minimize(lo, p2);
    }
    math::Vec3 extent = hi - lo;
    // The bigger the loop, the bigger the success sound.
    s32 area = static_cast<s32>(extent.get_x() * extent.get_y() * 100.0f);
    if (area < 20) {
        snd::se::Play("hit", "SE_BTL_CMN_Sp_Kakonde_Success_Small", snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (area < 60) {
        snd::se::Play("hit", "SE_BTL_CMN_Sp_Kakonde_Success_Mid", snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (area < 100) {
        snd::se::Play("hit", "SE_BTL_CMN_Sp_Kakonde_Success_Big", snd::Fade(0.0f), 0.0f, 1.0f);
    } else {
        snd::se::Play("hit", "SE_BTL_CMN_Sp_Kakonde_Success_ExBig", snd::Fade(0.0f), 0.0f, 1.0f);
    }

    // The corners on the near and far planes, cut at depth 0: the box to capture, made square.
    nn::util::Vector3fType nearLoStore;
    nn::util::Vector3fType farLoStore;
    nn::util::Vector3fType nearHiStore;
    nn::util::Vector3fType farHiStore;
    math::Vec3& nearLo = static_cast<math::Vec3&>(nearLoStore);
    math::Vec3& farLo = static_cast<math::Vec3&>(farLoStore);
    math::Vec3& nearHi = static_cast<math::Vec3&>(nearHiStore);
    math::Vec3& farHi = static_cast<math::Vec3&>(farHiStore);
    GetCamera3d()->calcWorldPos(&nearLo, lo, 0.0f);
    GetCamera3d()->calcWorldPos(&farLo, lo, 1.0f);
    GetCamera3d()->calcWorldPos(&nearHi, hi, 0.0f);
    GetCamera3d()->calcWorldPos(&farHi, hi, 1.0f);
    math::Vec3 dLo = farLo - nearLo;
    min = nearLo + dLo * (0.0f - nearLo.get_z()) / dLo.get_z();
    math::Vec3 dHi = farHi - nearHi;
    max = nearHi + dHi * (0.0f - nearHi.get_z()) / dHi.get_z();
    math::Vec3 extent2 = max - min;
    f32 size = extent2.get_x() < extent2.get_y() ? extent2.get_y() : extent2.get_x();
    math::Vec3 square(size, size, 0.0f);
    math::Vec3 center = (min + max) * 0.5f;
    math::Vec3 half = square * 0.5f;
    min = center - half;
    max = center + half;
    ac->m_ScissorFlags |= SAC_SCISSOR_FLAG_REGION_DRAWN;
    ac->m_ScissorLine->m_Vertices.clear();
}

void ScissorInit() {
    ACWork* ac = g_BattleWork->m_AC;
    s_CenterX = GetParam("SAC_SCISSOR_CENTER_X");
    s_CenterY = GetParam("SAC_SCISSOR_CENTER_Y");
    s_HalfX = GetParam("SAC_SCISSOR_HALF_X");
    s_HalfY = GetParam("SAC_SCISSOR_HALF_Y");
    // The work from the flags to the star's rotation is cleared.
    ac->m_ScissorTimerFrame = 0.0f;
    ac->m_ScissorTimer = 0.0f;
    memset(&ac->m_ScissorFlags, 0, offsetof(ACWork, m_ScissorDrawSe) - offsetof(ACWork, m_ScissorFlags));
    ac->m_ScissorDrawSe.Invalidate();
    ac->m_ScissorTimerStep = SAC_SCISSOR_TIMER_START;
    // The star's place, the start and end of its move, scale and rotation.
    memset(&ac->m_ScissorStarStone.m_Pos, 0, offsetof(SacStarStone, m_Star) - offsetof(SacStarStone, m_Pos));
    ac->m_ScissorTimerPos = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    ac->m_ScissorPoints = nullptr;
    ac->m_ScissorTris = nullptr;
    ac->m_ScissorStarStone.m_Step = SAC_STAR_STONE_NONE;
    ac->m_ScissorStarStone.m_Frame = 0.0f;
    ac->m_ScissorStarStone.m_Star.m_Index = util::HANDLE_INDEX_NONE;
    ac->m_ScissorStarStone.m_Star.m_Type = util::HANDLE_TYPE_NONE;
    ac->m_ScissorStarStone.m_Star.m_Serial = 0;
    ac->m_ScissorStarStone.m_Star.m_Object = nullptr;
    ac->m_ScissorStarStone.m_Se.Invalidate();
    ac->m_ScissorStrokeCount = 0;
    ac->m_ScissorSeIndex = 0;
    ac->m_ScissorQuad = nullptr;
    ac->m_ScissorLine = nullptr;
    ac->m_ScissorTimer = GetParam("SAC_SCISSOR_PLAY_TIME") + 59.0f;
    ac->m_ScissorPoints = static_cast<math::Vec2*>(g_BattleAllocator.Allocate(SAC_SCISSOR_POINT_MAX * sizeof(math::Vec2), 0x20));
    ac->m_ScissorTris = static_cast<SacScissorTri*>(g_BattleAllocator.Allocate(SAC_SCISSOR_TRI_MAX * sizeof(SacScissorTri), 0x20));
    ac->m_ScissorCursorX = 0.0f;
    ac->m_ScissorCursorY = 0.0f;
    ac->m_ScissorLoopCount = 0;
    ac->m_ScissorAudienceVolume = 0;
    ac->m_ScissorStrokeCount = 0;

    // The stroke's line and the loop's filled triangles, drawn in the 2D scene.
    gfx::models::PrimObj::CreateArg arg;
    arg.m_IsRainbow = true;
    arg.m_UsesTexture = false;
    arg.m_UseSrgb = false;
    arg.m_HasMask = true;
    arg.m_PrimitiveTopology = 2;
    arg.m_Name = "scissor_lineobj";
    arg.m_VertexCount = 0x200;
    arg.m_LineWidth = 8.0f;
    gfx::SceneObj* scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    gfx::models::PrimObj* line = new gfx::models::PrimObj(*scene->m_Manager, scene, arg);
    scene->addModel(line);
    ac->m_ScissorLine = line;
    arg.m_Name = "scissor_quadobj";
    arg.m_VertexCount = 0x18;
    arg.m_IsRainbow = false;
    arg.m_PrimitiveTopology = 3;
    arg.m_UsesTexture = true;
    arg.m_UseSrgb = true;
    scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    gfx::models::PrimObj* quad = new gfx::models::PrimObj(*scene->m_Manager, scene, arg);
    scene->addModel(quad);
    ac->m_ScissorQuad = quad;
}

/** Frees the star, the drawn line and the loop's triangles at the end of the move. */
void ScissorEnd() {
    ACWork* ac = g_BattleWork->m_AC;
    DeleteModel(ac->m_ScissorStarStone.m_Star);
    if (ac->m_ScissorPoints != nullptr) {
        g_BattleAllocator.Free(ac->m_ScissorPoints);
    }
    if (ac->m_ScissorTris != nullptr) {
        g_BattleAllocator.Free(ac->m_ScissorTris);
    }
    ac->m_ScissorLine->destroy();
    ac->m_ScissorQuad->destroy();
}

/**
 * Whether the line from `a` to `b` cuts the loop of `count` points in two: it must cross no side of the loop,
 * and its middle must be inside.
 */
bool ScissorCross(math::Vec2* a, math::Vec2* b, math::Vec2* points, s32 count) {
    f32 xs[SAC_SCISSOR_POINT_MAX];
    f32 ys[SAC_SCISSOR_POINT_MAX];
    // A chord that crosses an edge is no diagonal.
    s32 k = 0;
    do {
        // FAKE: starts a new block, so that `k` and `k + 1` are kept apart.
        FAKE_NEW_BLOCK();
        const math::Vec2& p = points[k];
        const math::Vec2& q = points[k + 1 != count ? k + 1 : 0];
        if (Intersection2(a->x, a->y, b->x, b->y, p.x, p.y, q.x, q.y, xs, ys)) {
            return 0;
        }
    } while (++k != count);
    // The crossings of the chord's line with the edges, from -1000 to 1000 along it.
    xs[0] = -1000.0f;
    ys[0] = -1000.0f;
    s32 n = 1;
    s32 i = 0;
    do {
        math::Vec2* cur = &points[i];
        math::Vec2* next = &points[i + 1 != count ? i + 1 : 0];
        f32 ox;
        f32 oy;
        if (!Intersection4(a->x + 1.0f, a->y, b->x + 1.0f, b->y, cur->x, cur->y, next->x, next->y, &ox, &oy)) {
            continue;
        }
        bool found = false;
        if (cur->x == ox && cur->y == oy) {
            math::Vec2* prev = i != 0 ? &points[i - 1] : &points[count - 1];
            f32 tx;
            f32 ty;
            found = Intersection3(a->x, a->y, b->x, b->y, prev->x, prev->y, next->x, next->y, &tx, &ty);
        }
        if (found) {
            // BUG: this looks through `count` entries, but only `n` are set.
            s32 k = 0;
            do {
                if (xs[k] == ox && ys[k] == oy) {
                    break;
                }
            } while (++k != count);
            if (k != count) {
                continue;
            }
        }
        xs[n] = ox;
        ys[n] = oy;
        n++;
    } while (++i != count);
    xs[n] = 1000.0f;
    ys[n] = 1000.0f;
    // Sorted along the chord: the chord's middle is inside when an odd number come before it.
    if (a->x != b->x) {
        for (s32 i = 0; i < n; i++) {
            for (s32 j = i + 1; j < n + 1; j++) {
                if (xs[i] > xs[j]) {
                    f32 x = xs[i];
                    xs[i] = xs[j];
                    xs[j] = x;
                    f32 y = ys[i];
                    ys[i] = ys[j];
                    ys[j] = y;
                }
            }
        }
        f32 mid = 0.5f * (a->x + b->x);
        for (s32 k = 0; k < n; k++) {
            if (mid >= xs[k] && mid < xs[k + 1]) {
                return k & 1;
            }
        }
    } else {
        for (s32 i = 0; i < n; i++) {
            for (s32 j = i + 1; j < n + 1; j++) {
                if (ys[i] > ys[j]) {
                    f32 x = xs[i];
                    xs[i] = xs[j];
                    xs[j] = x;
                    f32 y = ys[i];
                    ys[i] = ys[j];
                    ys[j] = y;
                }
            }
        }
        f32 mid = 0.5f * (a->y + b->y);
        for (s32 k = 0; k < n; k++) {
            if (mid >= ys[k] && mid < ys[k + 1]) {
                return k & 1;
            }
        }
    }
    return 0;
}

}  // namespace sac

namespace weapon {

/** The damage the scissor game gave the enemy `target`, 0 for any other unit. */
s32 weaponGetPower_Scissor(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                           unit::UNITPARTS* parts) {
    if (target == nullptr || target->m_Belong != unit::BTL_BELONG_MONSTER) {
        return 0;
    }
    ACWork* ac = g_BattleWork->m_AC;
    for (s32 i = 0; i < SAC_SCISSOR_UNIT_MAX; i++) {
        if (target->m_Id == ac->m_ScissorUnitIds[i]) {
            return ac->m_ScissorDamages[i];
        }
    }
    return 0;
}

}  // namespace weapon

}  // namespace btl
}  // namespace wld
