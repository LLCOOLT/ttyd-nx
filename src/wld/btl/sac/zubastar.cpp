// The Zubastar (Supernova) special move: the GameCube release's sac_zubastar.c. The star stone rises, then
// Mario cuts the screen into pieces with timed presses; the bomb throws the pieces off.

#include <math.h>
#include <random>
#include <string.h>

#include <algorithm>
#include <vector>

#include "gfx/manager.h"
#include "gfx/models/prim_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/script_targets.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/camera.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_zubastar.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/system.h"
#include "wld/btl/weapon/power.h"

namespace wld {

namespace chr {
// FAKE: always false, seen only at link time (src/wld/chr/pera_calculator_no_flip_for_pera_dir_check.cpp).
bool IsAlbedoPrelinkGuard();
}  // namespace chr

namespace btl {
namespace ui {

template <>
UIZubastar* Manager::getUI<UIZubastar>() {
    return DynamicCast<UIZubastar>(m_UIs[UI_INDEX_ZUBASTAR].get());
}

}  // namespace ui

namespace sac {

/** A frame of the star: it rises spinning out of Mario, then leaves through the top of the screen. */
s32 MainStarZubaStar() {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    switch (ac->m_ZubaStarStarStone.m_Step) {
    case 1: {
        // The star stone appears over Mario's head and rises.
        ac->m_ZubaStarStarStone.m_Step = 2;
        ac->m_ZubaStarStarStone.m_Frame = 0.0f;
        ac->m_ZubaStarStarStone.m_Star = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, 6, false);
        ac->m_ZubaStarStarStone.m_Pos = mario->m_Position;
        ac->m_ZubaStarStarStone.m_Pos.set_y(ac->m_ZubaStarStarStone.m_Pos.get_y() + (mario->m_StatusMg * mario->m_Height + 37.0f));
        ac->m_ZubaStarStarStone.m_Scale = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        ac->m_ZubaStarStarStone.m_Rot = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        f32 x = ac->m_ZubaStarStarStone.m_Pos.get_x();
        f32 y = ac->m_ZubaStarStarStone.m_Pos.get_y();
        f32 z = ac->m_ZubaStarStarStone.m_Pos.get_z();
        ac->m_ZubaStarStarStone.m_End = math::Vec3(x + 0.0f, y + 50.0f, z - 1.0f);
        ac->m_ZubaStarStarStone.m_Start = ac->m_ZubaStarStarStone.m_Pos;
        f32 scale = ui::g_DispScale;
        ac->m_ZubaStarStarStone.m_Se = snd::se::PlayPos("", "SE_BTL_CMN_Sp_Zubato_Star_Up", x * scale, y * scale, z * scale,
                                                snd::Fade(0.0f), 0.0f, 1.0f);
    }
        // fall through
    case 2: {
        f32 frame = pouch::g_PouchData->fieldTimeStep + ac->m_ZubaStarStarStone.m_Frame;
        if (frame > 120.0f) {
            frame = 120.0f;
        }
        ac->m_ZubaStarStarStone.m_Frame = frame;
        s32 time = static_cast<s32>(frame);
        if (time <= 100) {
            ac->m_ZubaStarStarStone.m_Pos.set_x(IntplValue(ac->m_ZubaStarStarStone.m_Start.get_x(), ac->m_ZubaStarStarStone.m_End.get_x(), 0, time, 100, false));
            ac->m_ZubaStarStarStone.m_Pos.set_y(IntplValue(ac->m_ZubaStarStarStone.m_Start.get_y(), ac->m_ZubaStarStarStone.m_End.get_y(), 0,
                                                   static_cast<s32>(ac->m_ZubaStarStarStone.m_Frame), 100, false));
            ac->m_ZubaStarStarStone.m_Pos.set_z(IntplValue(ac->m_ZubaStarStarStone.m_Start.get_z(), ac->m_ZubaStarStarStone.m_End.get_z(), 0,
                                                   static_cast<s32>(ac->m_ZubaStarStarStone.m_Frame), 100, false));
            f32 scale = IntplValue(0.0f, 2.0f, 0, static_cast<s32>(ac->m_ZubaStarStarStone.m_Frame), 100, false);
            // FAKE: lane shuffle, as in sac::MainStar.
            float32x4_t zv = nn::util::neon::VectorSet(0.0f, 0.0f, scale);
            ac->m_ZubaStarStarStone.m_Scale._v = __builtin_shufflevector(zv, zv, 2, 2, 2, 3);
            time = static_cast<s32>(ac->m_ZubaStarStarStone.m_Frame);
        } else {
            ac->m_ZubaStarStarStone.m_Pos = ac->m_ZubaStarStarStone.m_End;
            ac->m_ZubaStarStarStone.m_Scale = math::Vec4(2.0f, 2.0f, 2.0f, 0.0f);
        }
        ac->m_ZubaStarStarStone.m_Rot.set_y(IntplValue(0.0f, 2160.0f, 4, time, 120, false));
        if (static_cast<s32>(ac->m_ZubaStarStarStone.m_Frame) >= 120) {
            // It rises out of sight.
            ac->m_ZubaStarStarStone.m_Step = 3;
            ac->m_ZubaStarStarStone.m_Frame = 0.0f;
            ac->m_ZubaStarStarStone.m_Start = ac->m_ZubaStarStarStone.m_Pos;
            ac->m_ZubaStarStarStone.m_End.set_y(300.0f);
        }
        break;
    }
    case 3: {
        f32 frame = pouch::g_PouchData->fieldTimeStep + ac->m_ZubaStarStarStone.m_Frame;
        if (frame > 60.0f) {
            frame = 60.0f;
        }
        ac->m_ZubaStarStarStone.m_Frame = frame;
        ac->m_ZubaStarStarStone.m_Pos.set_y(
            IntplValue(ac->m_ZubaStarStarStone.m_Start.get_y(), ac->m_ZubaStarStarStone.m_End.get_y(), 1, static_cast<s32>(frame), 60, false));
        if (static_cast<s32>(ac->m_ZubaStarStarStone.m_Frame) >= 60) {
            snd::se::Stop(ac->m_ZubaStarStarStone.m_Se, snd::Fade(0.0f));
            ac->m_ZubaStarStarStone.m_Step = 4;
            ac->m_ZubaStarStarStone.m_Frame = 0.0f;
        }
        break;
    }
    }

    // The star model follows the star.
    item::Item* star = ac->m_ZubaStarStarStone.m_Star.get();
    if (star != nullptr) {
        f32 scale = ui::g_DispScale;
        star->m_Position = ac->m_ZubaStarStarStone.m_Pos * scale;
        star->m_2ndRot.set_x(ac->m_ZubaStarStarStone.m_Rot.get_x());
        star->m_2ndRot.set_y(ac->m_ZubaStarStarStone.m_Rot.get_y());
        star->m_2ndRot.set_z(ac->m_ZubaStarStarStone.m_Rot.get_z());
        f32 size = ac->m_ZubaStarStarStone.m_Scale.get_x() * 1.5f;
        star->m_Scale = math::Vec3(size, size, size);
    }
    if (ac->m_ZubaStarStarStone.m_Se.isValid()) {
        // The copy is read before the scale, so each product keeps its written operand order.
        math::Vec3 pos = ac->m_ZubaStarStarStone.m_Pos;
        f32 scale = ui::g_DispScale;
        snd::se::SetPos(ac->m_ZubaStarStarStone.m_Se, pos.get_x() * scale, pos.get_y() * scale, scale * pos.get_z());
    }
    return 0;
}

/** A cut across the screen that ZubaStarMain may draw. */
struct ZubaStarCut {
    nn::util::Vector3f m_Start;
    nn::util::Vector3f m_End;
};

s32 ZubaStarMain(bool first) {
    ACWork* ac = g_BattleWork->m_AC;
    if (first) {
        // The whole screen is the first piece.
        SacZubaStarPiece* piece = static_cast<SacZubaStarPiece*>(g_BattleAllocator.Allocate(sizeof(SacZubaStarPiece), 0x20));
        ac->m_ZubaStarPieces[ac->m_ZubaStarPieceCount] = piece;
        piece = ac->m_ZubaStarPieces[ac->m_ZubaStarPieceCount];
        math::Vec4* points = static_cast<math::Vec4*>(g_BattleAllocator.Allocate(4 * sizeof(math::Vec4), 0x20));
        piece->m_Pos = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
        piece->m_Frame = 0.0f;
        piece->m_State = SAC_ZUBASTAR_PIECE_WAIT;
        piece->m_PointCount = 4;
        piece->m_Points = points;
        piece->m_PrevFrame = 0.0f - pouch::g_PouchData->fieldTimeStep;
        piece->m_Duration = 1;
        piece->m_Points[0] = math::Vec4(-96.0f, 240.0f, 0.0f, 0.0f);
        piece->m_Points[1] = math::Vec4(304.0f, 240.0f, 0.0f, 0.0f);
        piece->m_Points[2] = math::Vec4(304.0f, -240.0f, 0.0f, 0.0f);
        piece->m_Points[3] = math::Vec4(-96.0f, -240.0f, 0.0f, 0.0f);
        ac->m_ZubaStarPieceCount++;
        ac->m_ZubaStarCut.m_Cursor = math::Vec3(0.0f, -1000.0f, 0.0f);
        ac->m_ResultAC = 0;
    }

    switch (ac->m_ZubaStarMainStep) {
    case 0:
        ac->m_ZubaStarMainStep = 1;
        ac->m_ZubaStarStep = 1;
        break;
    case 1:
        ac->m_ZubaStarMainStep = 2;
        ac->m_ZubaStarFrame = 0.0f;
        if (ac->m_ZubaStarCutStep == 0) {
            ac->m_ZubaStarCutStep = 1;
        } else if (ac->m_ZubaStarCutStep == 4) {
            ac->m_ZubaStarCutStep = 5;
        }
        // fall through
    case 2:
        if (ac->m_ZubaStarStep == 3 && ac->m_ZubaStarCutStep == 3) {
            ac->m_ZubaStarMainStep = 3;
        }
        break;
    case 3:
        ac->m_ZubaStarMainStep = 4;
        ac->m_ZubaStarTimeLeft = GetParam("SAC_ZUBASTAR_PLAY_TIME");
        // fall through
    case 4:
        // The gauge is filled in time, or the time is up.
        if (ac->m_ZubaStarGauge >= 100.0f) {
            ac->m_ZubaStarMainStep = 6;
            ac->m_ZubaStarACCount++;
            as::ContextHandle event = unit::RunEvent("nice_event", "sac_nice_event_zubastar", 0);
            s32 nice = std::min(ac->m_ZubaStarACCount, 5) + 1;
            event.getLW_Var(0).setInt(nice);
            ac->m_AttackAC = 0x24;
            ac->m_ResultAC = 3;
            break;
        }
        ac->m_ZubaStarTimeLeft -= pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_ZubaStarTimeLeft) <= 0) {
            ac->m_ZubaStarMainStep = 5;
            ac->m_AttackAC = 0x24;
            ac->m_ResultAC = 2;
            break;
        }
        if (g_BtlPads[0].m_Trigger[0] & BTLPAD_A) {
            snd::se::Play("button", "SE_BTL_SYS_Button_Push_Rush", snd::Fade(0.0f), 0.0f, 1.0f);
            ac->m_ZubaStarGaugeUp = data::GetParamData("SAC_ZUBASTAR_GAUGE_UP_VALUE", 0)->m_Value;
        }
        break;
    case 5:
        ac->m_ZubaStarCutStep = 6;
        ac->m_ZubaStarMainStep = 10;
        break;
    case 6:
        g_BattleWork->m_UIManager->getUI<ui::UIZubastar>()->end();
        ac->m_ZubaStarCutStep = 4;
        ac->m_ZubaStarMainStep = 7;
        ac->m_ZubaStarCutFrame = 0.0f;
        ac->m_ZubaStarStep = 4;
        break;
    case 7:
        if (ac->m_ZubaStarStep == 6) {
            ac->m_ZubaStarMainStep = 8;
            ac->m_ZubaStarFrame = 0.0f;
        }
        break;
    case 8: {
        ac->m_ZubaStarMainStep = 9;
        ac->m_ZubaStarStep = 7;

        // The cuts of each count, three at a time; one not on the screen yet is drawn, from
        // either end.
        ZubaStarCut cuts1[3] = {
            {math::Vec3(18.067f, 540.0f, 0.0f), math::Vec3(794.537f, -540.0f, 0.0f)},
            {math::Vec3(656.888f, 540.0f, 0.0f), math::Vec3(-219.57f, -540.0f, 0.0f)},
            {math::Vec3(934.526f, 540.0f, 0.0f), math::Vec3(169.255f, -540.0f, 0.0f)},
        };
        ZubaStarCut cuts2[3] = {
            {math::Vec3(-17.397f, 540.0f, 0.0f), math::Vec3(510.827f, -540.0f, 0.0f)},
            {math::Vec3(434.3f, 540.0f, 0.0f), math::Vec3(850.533f, -540.0f, 0.0f)},
            {math::Vec3(454.831f, 540.0f, 0.0f), math::Vec3(-198.449f, -540.0f, 0.0f)},
        };
        ZubaStarCut cuts3[3] = {
            {math::Vec3(148.723f, 540.0f, 0.0f), math::Vec3(-93.924f, -540.0f, 0.0f)},
            {math::Vec3(204.718f, 540.0f, 0.0f), math::Vec3(378.304f, -540.0f, 0.0f)},
            {math::Vec3(484.696f, 540.0f, 0.0f), math::Vec3(258.847f, -540.0f, 0.0f)},
        };
        ZubaStarCut cuts4[3] = {
            {math::Vec3(68.022f, 540.0f, 0.0f), math::Vec3(-74.457f, -540.0f, 0.0f)},
            {math::Vec3(284.516f, 540.0f, 0.0f), math::Vec3(-24.497f, -540.0f, 0.0f)},
            {math::Vec3(595.379f, 540.0f, 0.0f), math::Vec3(726.756f, -540.0f, 0.0f)},
        };
        ZubaStarCut cuts5[3] = {
            {math::Vec3(-157.308f, 540.0f, 0.0f), math::Vec3(47.462f, -540.0f, 0.0f)},
            {math::Vec3(445.816f, 540.0f, 0.0f), math::Vec3(510.827f, -540.0f, 0.0f)},
            {math::Vec3(813.079f, 540.0f, 0.0f), math::Vec3(537.077f, -540.0f, 0.0f)},
        };
        ZubaStarCut* cutTables[6] = {nullptr, cuts1, cuts2, cuts3, cuts4, cuts5};

        std::vector<ZubaStarCut> candidates;
        for (s32 i = 0; i < 3; i++) {
            const ZubaStarCut& cut = cutTables[ac->m_ZubaStarACCount][i];
            bool used = false;
            for (s32 j = 0; j < SAC_ZUBASTAR_LINE_MAX; j++) {
                const SacZubaStarLine& line = ac->m_ZubaStarLines[j];
                if (line.m_State != 0 &&
                    (line.m_Start.x == cut.m_Start.GetX() || line.m_End.x == cut.m_Start.GetX()) &&
                    (line.m_Start.x == cut.m_End.GetX() || line.m_End.x == cut.m_End.GetX())) {
                    used = true;
                }
            }
            if (!used) {
                candidates.emplace_back(cut);
            }
        }
        s32 pick = Irand(static_cast<s32>(candidates.size()));
        ac->m_ZubaStarCut.m_Start = candidates[pick].m_Start;
        ac->m_ZubaStarCut.m_End = candidates[pick].m_End;
        if (Irand(2) != 0) {
            math::Vec3 start = ac->m_ZubaStarCut.m_Start;
            ac->m_ZubaStarCut.m_Start = ac->m_ZubaStarCut.m_End;
            ac->m_ZubaStarCut.m_End = start;
        }
    }
        // fall through
    case 9:
        // Three cuts in a row.
        if (ac->m_ZubaStarStep == 11) {
            ac->m_ZubaStarFrame += 1.0f;
            if (static_cast<s32>(ac->m_ZubaStarFrame) >= 3) {
                ac->m_ZubaStarMainStep = 12;
            } else {
                ac->m_ZubaStarMainStep = 8;
            }
        }
        break;
    case 10:
        ac->m_ZubaStarMainStep = 11;
        ac->m_ZubaStarStep = 4;
        break;
    case 11:
        if (ac->m_ZubaStarStep == 6) {
            ac->m_ZubaStarMainStep = 13;
        }
        break;
    case 12:
        if (ac->m_ZubaStarACCount >= 5) {
            ac->m_ZubaStarMainStep = 13;
        } else {
            ac->m_ZubaStarMainStep = 0;
        }
        break;
    case 13:
        ac->m_ZubaStarMainStep = 14;
        ac->m_ZubaStarStep = 7;
        ac->m_ZubaStarCut.m_Start = math::Vec3(-259.924f, 540.0f, 0.0f);
        ac->m_ZubaStarCut.m_End = math::Vec3(-219.57f, -540.0f, 0.0f);
        break;
    case 14:
        if (ac->m_ZubaStarStep == 11) {
            ac->m_ZubaStarMainStep = 15;
            ac->m_ZubaStarFrame = 60.0f;
            BattleCamera* cam = g_BattleWork->m_Camera;
            if (cam->m_PriLimit <= 0) {
                cam->m_ShakeH0 = 5.0f;
                cam->m_ShakeH1 = 5.0f;
                cam->m_ShakeTypeH = 0;
                u32 flags = cam->m_Flags;
                cam->m_Flags = flags | CAMERA_FLAG_SHAKE_H;
                cam->m_ShakeFrameH = 60;
                cam->m_ShakeCountH = 60.0f;
                if (!(flags & CAMERA_FLAG_KEEP_POUCH_SHAKE)) {
                    pouch::g_PouchData->cameraShake[0] = 0;
                }
            }
        }
        break;
    case 15:
        ac->m_ZubaStarFrame -= pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_ZubaStarFrame) <= 0) {
            ac->m_ZubaStarMainStep = 16;
        }
        break;
    case 16: {
        ui::UIZubastar* ui = g_BattleWork->m_UIManager->getUI<ui::UIZubastar>();
        ui->hide();
        ui->m_State = ui::ZUBASTAR_STATE_END + 1;
        if (ui->isDeleteRequested()) {
            ui->release();
        }
        for (s32 i = 0; i < SAC_ZUBASTAR_LINE_MAX; i++) {
            ac->m_ZubaStarLines[i].m_State = 0;
        }
        ac->m_ZubaStarLine->m_Vertices.clear();
        return 2;
    }
    }

    // The cursor comes in, waits, leaves, and draws the cut.
    switch (ac->m_ZubaStarStep) {
    case 1:
        ac->m_ZubaStarStep = 2;
        ac->m_ZubaStarStepFrame = 0.0f;
        // fall through
    case 2:
        // FAKE: an opaque call that disappears at link time keeps the frame a load until then (the original
        // adds step + frame). No asm in it: the back end counts an asm that goes away as a devirtualised call
        // and simplifies the function a second time.
        chr::IsAlbedoPrelinkGuard();
        ac->m_ZubaStarStepFrame += pouch::g_PouchData->fieldTimeStep;
        ac->m_ZubaStarCut.m_Cursor.set_x(0.0f);
        ac->m_ZubaStarCut.m_Cursor.set_y(IntplValue(600.0f, 600.0f, 4, static_cast<s32>(ac->m_ZubaStarStepFrame), 15, false));
        ac->m_ZubaStarCut.m_Cursor = ac->m_ZubaStarCut.m_Cursor.XY();
        if (static_cast<s32>(ac->m_ZubaStarStepFrame) >= 15) {
            ac->m_ZubaStarStep = 3;
        }
        break;
    case 3:
        ac->m_ZubaStarCut.m_Cursor = math::Vec3(0.0f, 600.0f, 0.0f);
        break;
    case 4:
        ac->m_ZubaStarStep = 5;
        ac->m_ZubaStarStepFrame = 0.0f;
        // fall through
    case 5:
        // FAKE: an opaque call that disappears at link time keeps the frame a load until then (the original
        // adds step + frame). No asm in it: the back end counts an asm that goes away as a devirtualised call
        // and simplifies the function a second time.
        chr::IsAlbedoPrelinkGuard();
        ac->m_ZubaStarStepFrame = std::min(pouch::g_PouchData->fieldTimeStep + ac->m_ZubaStarStepFrame, 15.0f);
        ac->m_ZubaStarCut.m_Cursor.set_x(0.0f);
        ac->m_ZubaStarCut.m_Cursor.set_y(IntplValue(600.0f, 600.0f, 4, static_cast<s32>(ac->m_ZubaStarStepFrame), 15, false));
        ac->m_ZubaStarCut.m_Cursor = ac->m_ZubaStarCut.m_Cursor.XY();
        if (static_cast<s32>(ac->m_ZubaStarStepFrame) >= 15) {
            ac->m_ZubaStarStep = 6;
        }
        break;
    case 7:
        ac->m_ZubaStarStep = 8;
        ac->m_ZubaStarDrawFrame = 0.0f;
        for (s32 i = 0; i < SAC_ZUBASTAR_LINE_MAX; i++) {
            SacZubaStarLine* line = &ac->m_ZubaStarLines[i];
            if (line->m_State == 0) {
                line->m_State = 5;
                ac->m_ZubaStarDrawLine = i;
                ac->m_ZubaStarLines[ac->m_ZubaStarDrawLine].reserved_4 = 0;
                ac->m_ZubaStarLines[ac->m_ZubaStarDrawLine].m_Frame = 0.0f;
                ac->m_ZubaStarLines[ac->m_ZubaStarDrawLine].m_Start = ac->m_ZubaStarLines[ac->m_ZubaStarDrawLine].m_End =
                    math::Vec2(ac->m_ZubaStarCut.m_Start.get_x(), ac->m_ZubaStarCut.m_Start.get_y());
                break;
            }
        }
        switch (ac->m_ZubaStarACCount) {
        case 1:
            snd::se::Play("", "SE_BTL_CMN_Sp_Zubato_Slash_Lv1", snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case 2:
            snd::se::Play("", "SE_BTL_CMN_Sp_Zubato_Slash_Lv2", snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case 3:
            snd::se::Play("", "SE_BTL_CMN_Sp_Zubato_Slash_Lv3", snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case 4:
            snd::se::Play("", "SE_BTL_CMN_Sp_Zubato_Slash_Lv4", snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        default:
            snd::se::Play("", "SE_BTL_CMN_Sp_Zubato_Slash_Lv5", snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        }
        // fall through
    case 8:
        ac->m_ZubaStarDrawFrame = std::min(pouch::g_PouchData->fieldTimeStep + ac->m_ZubaStarDrawFrame, 15.0f);
        ac->m_ZubaStarCut.m_Cursor.set_x(IntplValue(ac->m_ZubaStarCut.m_Start.get_x(), ac->m_ZubaStarCut.m_End.get_x(), 0,
                                              static_cast<s32>(ac->m_ZubaStarDrawFrame), 15, false));
        ac->m_ZubaStarCut.m_Cursor.set_y(IntplValue(ac->m_ZubaStarCut.m_Start.get_y(), ac->m_ZubaStarCut.m_End.get_y(), 0,
                                              static_cast<s32>(ac->m_ZubaStarDrawFrame), 15, false));
        {
            f32& end_x = ac->m_ZubaStarLines[ac->m_ZubaStarDrawLine].m_End.x;
            end_x = ac->m_ZubaStarCut.m_Cursor.get_x();
            ac->m_ZubaStarLines[ac->m_ZubaStarDrawLine].m_End.y = ac->m_ZubaStarCut.m_Cursor.get_y();
        }
        if (static_cast<s32>(ac->m_ZubaStarDrawFrame) >= 15) {
            ac->m_ZubaStarStep = 9;
            ac->m_ZubaStarStepFrame = 0.0f;
            BattleCamera* cam = g_BattleWork->m_Camera;
            if (cam->m_PriLimit <= 0) {
                cam->m_ShakeH0 = 8.0f;
                cam->m_ShakeH1 = 0.0f;
                cam->m_ShakeTypeH = 0;
                u32 flags = cam->m_Flags;
                cam->m_Flags = flags | CAMERA_FLAG_SHAKE_H;
                cam->m_ShakeFrameH = 30;
                cam->m_ShakeCountH = 30.0f;
                if (!(flags & CAMERA_FLAG_KEEP_POUCH_SHAKE)) {
                    pouch::g_PouchData->cameraShake[0] = 0;
                }
            }
        }
        break;
    case 9:
        ac->m_ZubaStarStepFrame += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_ZubaStarStepFrame) >= 5) {
            ac->m_ZubaStarStep = 10;
        }
        break;
    case 10:
        ac->m_ZubaStarStep = 11;
        // fall through
    case 11:
        ac->m_ZubaStarCut.m_Cursor = math::Vec3(0.0f, -1000.0f, 0.0f);
        break;
    }

    for (s32 i = SAC_ZUBASTAR_TRAIL_MAX - 1; i > 0; i--) {
        ac->m_ZubaStarCut.m_Trail[i] = ac->m_ZubaStarCut.m_Trail[i - 1];
    }
    ac->m_ZubaStarCut.m_Trail[0] = ac->m_ZubaStarCut.m_Cursor;

    // The gauge slides in, falls by itself and rises with the presses, and slides out.
    switch (ac->m_ZubaStarCutStep) {
    case 1:
        g_BattleWork->m_UIManager->getUI<ui::UIZubastar>()->start();
        ac->m_ZubaStarCutStep = 2;
        ac->m_ZubaStarPlayTime = 200.0f;
        ac->m_ZubaStarGaugePos = math::Vec3(-1000.0f, 0.0f, 0.0f);
        ac->m_ZubaStarGaugeUp = 0.0f;
        ac->m_ZubaStarGauge = 0.0f;
        ac->m_ZubaStarCutFrame = 0.0f;
        ac->m_ZubaStarGaugeDown = -GetParam("SAC_ZUBASTAR_GAUGE_FIRST_DOWN_VALUE");
        ac->m_ZubaStarGaugeAlpha = 0xff;
        ac->m_ZubaStarGaugeFrame = 0.0f;
        break;
    case 2:
        ac->m_ZubaStarCutFrame = std::min(pouch::g_PouchData->fieldTimeStep + ac->m_ZubaStarCutFrame, 30.0f);
        ac->m_ZubaStarGaugePos.set_x(IntplValue(-1000.0f, 50.0f, 4, static_cast<s32>(ac->m_ZubaStarCutFrame), 30, false));
        if (static_cast<s32>(ac->m_ZubaStarCutFrame) >= 30) {
            ac->m_ZubaStarCutStep = 3;
        }
        break;
    case 3: {
        // In steps of at most a frame.
        f32 left = pouch::g_PouchData->fieldTimeStep;
        while (left > 0.0f) {
            f32 step = fminf(left, 1.0f);
            // FAKE: `left` is never taken; until the link the operand is not the fminf result, so Reassociate
            // keeps the original's `GaugeDown * step` order.
            ac->m_ZubaStarGauge = std::max(std::min(ac->m_ZubaStarGauge + ac->m_ZubaStarGaugeUp * step +
                                                       ac->m_ZubaStarGaugeDown * (chr::IsAlbedoPrelinkGuard() ? left : step), 100.0f), 0.0f);
            ac->m_ZubaStarGaugeUp -= step * GetParam("SAC_ZUBASTAR_GAUGE_UP_DOWN_VALUE");
            ac->m_ZubaStarGaugeUp = std::max(ac->m_ZubaStarGaugeUp, 0.0f);
            ac->m_ZubaStarGaugeFrame += step;
            if (static_cast<s32>(ac->m_ZubaStarGaugeFrame) > 7) {
                ac->m_ZubaStarGaugeFrame = 0.0f;
            }
            if (ac->m_ZubaStarGauge <= 0.0f) {
                ac->m_ZubaStarGauge = 0.0f;
            }
            left -= step;
        }
        break;
    }
    case 4:
        ac->m_ZubaStarGauge = 100.0f;
        ac->m_ZubaStarGaugeUp = 0.0f;
        ac->m_ZubaStarGaugeDown = 0.0f;
        ac->m_ZubaStarGaugeFrame = 0.0f;
        // fall through
    case 7:
        ac->m_ZubaStarCutFrame = std::min(pouch::g_PouchData->fieldTimeStep + ac->m_ZubaStarCutFrame, 30.0f);
        ac->m_ZubaStarGaugePos.set_x(IntplValue(50.0f, -1000.0f, 4, static_cast<s32>(ac->m_ZubaStarCutFrame), 30, false));
        break;
    case 5:
        g_BattleWork->m_UIManager->getUI<ui::UIZubastar>()->start();
        ac->m_ZubaStarCutStep = 2;
        ac->m_ZubaStarCutFrame = 0.0f;
        ac->m_ZubaStarGauge = 0.0f;
        ac->m_ZubaStarGaugeUp = 0.0f;
        ac->m_ZubaStarGaugeDown = -GetParam("SAC_ZUBASTAR_GAUGE_DOWN_VALUE") -
                                  GetParam("SAC_ZUBASTAR_NEXT_GAUGE_DOWN_VALUE") * static_cast<f32>(ac->m_ZubaStarACCount);
        break;
    case 6:
        g_BattleWork->m_UIManager->getUI<ui::UIZubastar>()->end();
        ac->m_ZubaStarCutStep = 7;
        ac->m_ZubaStarCutFrame = 0.0f;
        break;
    }

    for (s32 i = 0; i < SAC_ZUBASTAR_LINE_MAX; i++) {
        SacZubaStarLine* line = &ac->m_ZubaStarLines[i];
        if (line->m_State == 5) {
            line->m_Frame += pouch::g_PouchData->fieldTimeStep;
            if (line->m_Frame > 60.0f) {
                line->m_Frame = 0.0f;
            }
        }
    }

    // The lines go to the display, in its layout's units.
    ac = g_BattleWork->m_AC;
    for (s32 i = 0; i < SAC_ZUBASTAR_LINE_MAX; i++) {
        SacZubaStarLine* line = &ac->m_ZubaStarLines[i];
        if (line->m_State == 5) {
            f32 fromX = (line->m_Start.x + 960.0f) / 960.0f - 1.0f;
            f32 fromY = (line->m_Start.y + 540.0f) / 540.0f - 1.0f;
            f32 toX = (line->m_End.x + 960.0f) / 960.0f - 1.0f;
            f32 toY = (line->m_End.y + 540.0f) / 540.0f - 1.0f;
            ui::UIZubastar* ui = g_BattleWork->m_UIManager->getUI<ui::UIZubastar>();
            ui->m_Lines[i].m_Active = true;
            ui->m_Lines[i].m_FromX = fromX * 1920.0f * 0.5f;
            ui->m_Lines[i].m_FromY = fromY * 1080.0f * 0.5f;
            ui->m_Lines[i].m_ToX = toX * 1920.0f * 0.5f;
            ui->m_Lines[i].m_ToY = toY * 1080.0f * 0.5f;
        }
    }

    return 0;
}

// FAKE: the frame step add. The original adds the time step on the left; the frame read before the rise
// loop ranks below the time-step load in Reassociate, so ours swaps the operands. An empty asm on the
// frame after the time-step load lifts its rank. Three of them, because each counts as one micro-op in
// the post-RA scheduler's issue groups, and only three leave the m_Frame store ahead of the fcvtzs as in
// main.
/** A frame further. */
static inline f32 AddFrameStep(f32 frame) {
    f32 step = pouch::g_PouchData->fieldTimeStep;
    FAKE_VALUE_FP(frame);
    FAKE_VALUE_FP(frame);
    FAKE_VALUE_FP(frame);
    return step + frame;
}

// FAKE: one step of the fly loop without debug values (nodebug). The named products' debug values change
// the A57 FP load balancing and the order of the rot and rise updates.
/** One frame of a piece's flight: it rises, turns and falls. */
__attribute__((nodebug)) static inline void FlyStep(SacZubaStarPiece* piece, f32 step) {
    f32 rise = piece->m_RiseSpeed * step;
    f32 spin = piece->m_RotSpeed * step;
    piece->m_Pos.set_y(piece->m_Pos.get_y() + rise);
    piece->m_Rot += spin;
    piece->m_RiseSpeed += step * -1.25f;
}

/** One frame of the bomb: captures the screen for its pieces on the first, then throws them off. */
s32 ZubaStarBomb(bool first) {
    ACWork* ac = g_BattleWork->m_AC;
    if (first) {
        // The screen is captured for the pieces to show.
        gfx::CaptureImage* capture = gfx::g_Manager->m_Renderer->find<gfx::CaptureImage>("CaptureImage");
        if (capture != nullptr) {
            capture->m_StackIndex = 0;
            capture->m_CaptureIndex = 0;
            capture->m_IsCleared = true;
            capture->requestCapture(2);
        }
        ac->m_ZubaStarMainStep = 0;
        return 0;
    }
    if (ac->m_ZubaStarMainStep == 0) {
        // Done once every piece is gone.
        s32 count = ac->m_ZubaStarPieceCount;
        s32 i = 0;
        for (; i < count; i++) {
            if (ac->m_ZubaStarPieces[i]->m_State != SAC_ZUBASTAR_PIECE_END) {
                break;
            }
        }
        if (i == count) {
            return 2;
        }
    }
    for (s32 i = 0; i < ac->m_ZubaStarPieceCount; i++) {
        SacZubaStarPiece* piece = ac->m_ZubaStarPieces[i];
        switch (piece->m_State) {
        case SAC_ZUBASTAR_PIECE_WAIT: {
            // The piece flies from where it is towards the side its middle is on, for 30 to 59
            // frames, spinning at -35 to 35.
            s32 frames = math::Randi(0, 29);
            s32 n = piece->m_PointCount;
            piece->m_Duration = frames + 30;
            piece->m_Start = math::Vec4(0.0f, 0.0f, 0.0f, 0.0f);
            piece->m_End = math::Vec4(0.0f, -1000.0f, 200.0f, 0.0f);
            f32 z = 0.0f;
            f32 x = 0.0f;
            f32 y = 0.0f;
            for (s32 k = 0; k < n; k++) {
                x += piece->m_Points[k].get_x();
                y += piece->m_Points[k].get_y();
                z += piece->m_Points[k].get_z();
            }
            piece->m_Rot = 0.0f;
            piece->m_Center = math::Vec4(x / n, y / n, z / n, 0.0f);
            piece->m_End = math::Vec4(((x / n - 104.0f) * 600.0f) / 200.0f + 0.0f, -1000.0f, 200.0f, 0.0f);
            s32 spin = math::Randi(0, 0x7fff);
            piece->m_Frame = 0.0f;
            piece->m_RotSpeed = (spin * 70.0f) / 32767.0f - 35.0f;
            f32 rise = piece->m_End.get_y() - piece->m_Start.get_y();
            rise += rise;
            f32 length = static_cast<f32>(frames + 30);
            piece->m_RiseSpeed = (length * 1.25f * length + rise) / (length + length);
            piece->m_PrevFrame = 0.0f - pouch::g_PouchData->fieldTimeStep;
            piece->m_State = SAC_ZUBASTAR_PIECE_FLY;
            break;
        }
        case SAC_ZUBASTAR_PIECE_FLY: {
            piece->m_Pos.set_x(IntplValue(piece->m_Start.get_x(), piece->m_End.get_x(), 0, static_cast<s32>(piece->m_Frame),
                                          piece->m_Duration, false));
            f32 z = IntplValue(piece->m_Start.get_z(), piece->m_End.get_z(), 0, static_cast<s32>(piece->m_Frame),
                               piece->m_Duration, false);
            piece->m_Pos.set_z(z);
            piece->m_Pos.set_w(0.0f);
            f32 frame = piece->m_Frame;
            // The rise falls by 1.25 a frame, in steps of at most a frame.
            f32 left = frame - piece->m_PrevFrame;
            while (left > 0.0f) {
                f32 step = fminf(left, 1.0f);
                FlyStep(piece, step);
                left -= step;
            }
            piece->m_PrevFrame = frame;
            piece->m_Frame = AddFrameStep(frame);
            frame = piece->m_Frame;
            if (static_cast<s32>(frame) > piece->m_Duration) {
                piece->m_State = SAC_ZUBASTAR_PIECE_END;
            }
            break;
        }
        }
    }
    return 0;
}

void ZubaStarInit() {
    ACWork* ac = g_BattleWork->m_AC;
    // FAKE: the fields from m_ZubaStarMainStep to m_ZubaStarLines are cleared by their distance from two of
    // them: the original builds their addresses from these two.
    u8* stepBase = reinterpret_cast<u8*>(&ac->m_ZubaStarStep);
    *reinterpret_cast<u64*>(stepBase) = 0;
    u8* cursorBase = reinterpret_cast<u8*>(&ac->m_ZubaStarCut.m_Cursor);
    memset(cursorBase, 0, 0x78);
    memset(cursorBase + 0x80, 0, 0x18);
    memset(cursorBase + 0xa0, 0, 0x10);
    memset(&ac->m_ZubaStarStarStone.m_Pos, 0, 0x60);
    ac->m_ZubaStarACCount = 0;
    ac->m_ZubaStarPieceCount = 0;
    *reinterpret_cast<f32*>(stepBase + 0xc4) = 0.0f;       // m_ZubaStarGaugeFrame
    *reinterpret_cast<u64*>(stepBase - 0x18) = 0;          // m_ZubaStarFrame, m_ZubaStarTimeLeft
    *reinterpret_cast<u8*>(cursorBase + 0xb0) = 0;         // m_ZubaStarGaugeAlpha
    *reinterpret_cast<u64*>(stepBase - 0x20) = 0;          // reserved_40a0, m_ZubaStarMainStep
    memset(cursorBase + 0xc0, 0, offsetof(ACWork, m_ZubaStarStarStone.m_Pos) - offsetof(ACWork, m_ZubaStarPieces) - 8);
    ac->m_ZubaStarStarStone.m_Star.reset();
    ac->m_ZubaStarStarStone.m_Se = snd::VoiceHandle();
    ac->m_ZubaStarLine = nullptr;
    ac->m_ZubaStarQuad = nullptr;

    // The cut's line and the pieces, drawn in the 2D scene.
    gfx::models::PrimObj::CreateArg arg;
    arg.m_Name = "zubastar_lineobj";
    arg.m_VertexCount = 0x20;
    arg.m_LineWidth = 8.0f;
    arg.m_IsRainbow = false;
    arg.m_UsesTexture = false;
    arg.m_UseSrgb = false;
    arg.m_HasMask = false;
    arg.m_PrimitiveTopology = 1;
    gfx::SceneObj* scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    gfx::models::PrimObj* line = new gfx::models::PrimObj(*scene->m_Manager, scene, arg);
    scene->addModel(line);
    ac->m_ZubaStarLine = line;
    arg.m_IsRainbow = false;
    arg.m_Name = "zubastar_quadobj";
    arg.m_VertexCount = 0x18;
    arg.m_PrimitiveTopology = 3;
    arg.m_UsesTexture = true;
    arg.m_UseSrgb = true;
    scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    gfx::models::PrimObj* quad = new gfx::models::PrimObj(*scene->m_Manager, scene, arg);
    scene->addModel(quad);
    ac->m_ZubaStarQuad = quad;
}

/** Frees the star, the pieces of the screen and the drawn line at the end of the move. */
void ZubaStarEnd() {
    ACWork* ac = g_BattleWork->m_AC;
    DeleteModel(ac->m_ZubaStarStarStone.m_Star);
    for (s32 i = 0; i < SAC_ZUBASTAR_PIECE_MAX; i++) {
        SacZubaStarPiece* piece = ac->m_ZubaStarPieces[i];
        if (piece != nullptr) {
            if (piece->m_Points != nullptr) {
                g_BattleAllocator.Free(piece->m_Points);
                ac->m_ZubaStarPieces[i]->m_Points = nullptr;
                piece = ac->m_ZubaStarPieces[i];
            }
            if (piece != nullptr) {
                g_BattleAllocator.Free(piece);
            }
            ac->m_ZubaStarPieces[i] = nullptr;
        }
    }
    ac->m_ZubaStarLine->destroy();
    ac->m_ZubaStarQuad->destroy();
}

}  // namespace sac

namespace weapon {

/** The weapon's power for the number of action commands the zubastar game counted. */
s32 weaponGetPower_ZubaStar(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                            unit::UNITPARTS* parts) {
    return weapon->m_RawPower[g_BattleWork->m_AC->m_ZubaStarACCount];
}

}  // namespace weapon

}  // namespace btl
}  // namespace wld
