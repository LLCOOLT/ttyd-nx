// The Zubastar (Supernova) special move (unit ui/hud_3): the GameCube release's sac_zubastar.c.
// The star stone rises, then Mario cuts the screen into pieces with timed presses; the bomb
// throws the pieces off.

#include <math.h>
#include <random>
#include <string.h>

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
#include "wld/btl/weapon/power.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIZubastar* Manager::getUI<UIZubastar>() {
    return DynamicCast<UIZubastar>(m_UIs[UI_INDEX_ZUBASTAR].get());
}

}  // namespace ui

namespace sac {

// 0x71004d8700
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
            // FAKE: lane shuffle (docs/FAKES.md), as in sac::MainStar.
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

// 0x71004d8c20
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
        piece->m_Duration = 1;
        piece->m_PrevFrame = 0.0f - pouch::g_PouchData->fieldTimeStep;
        piece->m_Points[0] = math::Vec4(-96.0f, 240.0f, 0.0f, 0.0f);
        piece->m_Points[1] = math::Vec4(304.0f, 240.0f, 0.0f, 0.0f);
        piece->m_Points[2] = math::Vec4(304.0f, -240.0f, 0.0f, 0.0f);
        piece->m_Points[3] = math::Vec4(-96.0f, -240.0f, 0.0f, 0.0f);
        ac->m_ResultAC = 0;
        ac->m_ZubaStarPieceCount++;
        ac->m_ZubaStarCursor = math::Vec4(0.0f, -1000.0f, 0.0f, 0.0f);
    }

    auto& stepFrame = *reinterpret_cast<f32*>(ac->pad_40c4);
    auto& lineStart = *reinterpret_cast<math::Vec4*>(ac->pad_40e0 + 0x40);
    auto& lineEnd = *reinterpret_cast<math::Vec4*>(ac->pad_40e0 + 0x50);
    auto& lineCur = *reinterpret_cast<math::Vec4*>(ac->pad_40c4 + 0x10);
    auto& drawFrame = *reinterpret_cast<f32*>(ac->pad_40e0 + 0x60);
    auto& drawLineIdx = *reinterpret_cast<s32*>(ac->pad_40e0 + 0x64);
    auto& cutTimer = *reinterpret_cast<f32*>(ac->pad_4154 - 4);
    auto& gaugeUp = *reinterpret_cast<f32*>(ac->pad_415c);
    auto& gaugeDown = *reinterpret_cast<f32*>(ac->pad_415c + 4);
    auto& gaugePlayTime = *reinterpret_cast<f32*>(ac->pad_415c + 8);
    auto& gaugePosX = *reinterpret_cast<f32*>(ac->pad_415c + 0x10);
    auto& gaugeHitTimer = *reinterpret_cast<f32*>(ac->pad_415c + 0x24);
    auto& gaugeHold = *reinterpret_cast<u8*>(ac->pad_415c + 0x20);
    auto& gaugeStartPos = *reinterpret_cast<math::Vec4*>(ac->pad_415c + 0x14);
    (void)gaugeStartPos;

    struct ZubaStarLineWork {
        s32 state;
        s32 unk4;
        f32 frame;
        math::Vec2 start;
        math::Vec2 end;
    };
    ZubaStarLineWork* lines = reinterpret_cast<ZubaStarLineWork*>(ac->pad_47d0);
    math::Vec4* cursorTrail = reinterpret_cast<math::Vec4*>(ac->pad_40e0);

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
        ac->m_ZubaStarFrame = data::GetParamData("SAC_ZUBASTAR_PLAY_TIME", 0)->m_Value;
        // fall through
    case 4:
        if (ac->m_ZubaStarGauge >= 100.0f) {
            ac->m_ZubaStarMainStep = 6;
            s32 nice = ac->m_ZubaStarACCount++;
            if (nice >= 5) {
                nice = 5;
            }
            unit::RunEvent("nice_event", "sac_nice_event_zubastar", 0).getLW_Var(0).setInt(nice + 1);
            ac->m_ResultCountAC = 36;
            ac->m_ResultAC = 3;
            break;
        }
        ac->m_ZubaStarFrame -= pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(ac->m_ZubaStarFrame) <= 0) {
            ac->m_ZubaStarMainStep = 5;
            ac->m_ResultCountAC = 36;
            ac->m_ResultAC = 2;
            break;
        }
        if (g_BtlPads[0].m_Trigger[0] & BTLPAD_A) {
            snd::se::Play("button", "SE_BTL_SYS_Button_Push_Rush", snd::Fade(0.0f), 0.0f, 1.0f);
            gaugeUp = data::GetParamData("SAC_ZUBASTAR_GAUGE_UP_VALUE", 0)->m_Value;
        }
        break;
    case 5:
        ac->m_ZubaStarCutStep = 6;
        ac->m_ZubaStarMainStep = 10;
        break;
    case 6: {
        ui::UIZubastar* ui = g_BattleWork->m_UIManager->getUI<ui::UIZubastar>();
        ui->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
        if (ui->m_Sound.isValid()) {
            snd::se::Stop(ui->m_Sound, snd::Fade(0.0f));
        }
        ui->m_State = ui::ZUBASTAR_STATE_END;
        ac->m_ZubaStarCutStep = 4;
        ac->m_ZubaStarMainStep = 7;
        ac->m_ZubaStarStep = 4;
        break;
    }
    case 7:
        if (ac->m_ZubaStarStep == 6) {
            ac->m_ZubaStarMainStep = 8;
        }
        break;
    case 8: {
        static constexpr float32x4_t s_CutLines1[6] = {
            {18.067f, 540.0f, 0.0f, 0.0f},   {794.537f, -540.0f, 0.0f, 0.0f},
            {656.888f, 540.0f, 0.0f, 0.0f},  {-219.57f, -540.0f, 0.0f, 0.0f},
            {934.526f, 540.0f, 0.0f, 0.0f},  {169.255f, -540.0f, 0.0f, 0.0f},
        };
        static constexpr float32x4_t s_CutLines2[6] = {
            {-17.397f, 540.0f, 0.0f, 0.0f},  {510.827f, -540.0f, 0.0f, 0.0f},
            {434.3f, 540.0f, 0.0f, 0.0f},    {850.533f, -540.0f, 0.0f, 0.0f},
            {454.831f, 540.0f, 0.0f, 0.0f},  {-198.449f, -540.0f, 0.0f, 0.0f},
        };
        static constexpr float32x4_t s_CutLines3[6] = {
            {148.723f, 540.0f, 0.0f, 0.0f},  {-93.924f, -540.0f, 0.0f, 0.0f},
            {204.718f, 540.0f, 0.0f, 0.0f},  {378.304f, -540.0f, 0.0f, 0.0f},
            {484.696f, 540.0f, 0.0f, 0.0f},  {258.847f, -540.0f, 0.0f, 0.0f},
        };
        static constexpr float32x4_t s_CutLines4[6] = {
            {68.022f, 540.0f, 0.0f, 0.0f},   {-74.457f, -540.0f, 0.0f, 0.0f},
            {284.516f, 540.0f, 0.0f, 0.0f},  {-24.497f, -540.0f, 0.0f, 0.0f},
            {595.379f, 540.0f, 0.0f, 0.0f},  {726.756f, -540.0f, 0.0f, 0.0f},
        };
        static constexpr float32x4_t s_CutLines5[6] = {
            {-157.308f, 540.0f, 0.0f, 0.0f}, {47.462f, -540.0f, 0.0f, 0.0f},
            {445.816f, 540.0f, 0.0f, 0.0f},  {169.255f, -540.0f, 0.0f, 0.0f},
            {813.079f, 540.0f, 0.0f, 0.0f},  {537.077f, -540.0f, 0.0f, 0.0f},
        };
        static constexpr const float32x4_t* s_CutTable[6] = {
            nullptr, s_CutLines1, s_CutLines2, s_CutLines3, s_CutLines4, s_CutLines5,
        };

        ac->m_ZubaStarMainStep = 9;
        ac->m_ZubaStarStep = 7;

        const math::Vec4* table = reinterpret_cast<const math::Vec4*>(s_CutTable[ac->m_ZubaStarACCount]);
        std::vector<math::Vec4> candidates;
        for (s32 i = 0; i < 3; i++) {
            const math::Vec4& a = table[i * 2 + 0];
            const math::Vec4& b = table[i * 2 + 1];
            bool used = false;
            for (s32 j = 0; j < 16; j++) {
                if (lines[j].state != 0 &&
                    (lines[j].start.x == a.get_x() || lines[j].end.x == a.get_x()) &&
                    (lines[j].start.x == b.get_x() || lines[j].end.x == b.get_x())) {
                    used = true;
                    break;
                }
            }
            if (!used) {
                candidates.push_back(a);
                candidates.push_back(b);
            }
        }
        s32 pairCount = static_cast<s32>(candidates.size() / 2);
        s32 pick = 0;
        if (pairCount != 0) {
            std::uniform_int_distribution<s32> dist(0, pairCount - 1);
            pick = dist(math::g_RandomEngine);
        }
        lineStart = candidates[pick * 2 + 0];
        lineStart.set_w(0.0f);
        lineEnd = candidates[pick * 2 + 1];
        lineEnd.set_w(0.0f);
        std::uniform_int_distribution<s32> flipDist(0, 1);
        if (flipDist(math::g_RandomEngine) != 0) {
            math::Vec4 tmp = lineStart;
            lineStart = lineEnd;
            lineEnd = tmp;
        }
        break;
    }
    case 9:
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
            ac->m_ZubaStarMainStep = 12;
        }
        break;
    case 12:
        if (ac->m_ZubaStarACCount < 5) {
            ac->m_ZubaStarMainStep = 0;
        } else {
            ac->m_ZubaStarMainStep = 13;
        }
        break;
    case 13:
        ac->m_ZubaStarMainStep = 14;
        ac->m_ZubaStarStep = 7;
        lineStart = math::Vec4(-259.924f, 540.0f, 0.0f, 0.0f);
        lineEnd = math::Vec4(-219.57f, -540.0f, 0.0f, 0.0f);
        break;
    case 14:
        if (ac->m_ZubaStarStep == 11) {
            ac->m_ZubaStarMainStep = 15;
            ac->m_ZubaStarFrame = 60.0f;
            BattleCamera* cam = g_BattleWork->m_Camera;
            if (cam->m_PriLimit <= 0) {
                cam->m_ShakeTypeH = 0;
                cam->m_ShakeFrameH = 60;
                cam->m_ShakeCountH = 60.0f;
                cam->m_ShakeH0 = 5.0f;
                cam->m_ShakeH1 = 5.0f;
                cam->m_Flags |= 2;
                if (!(cam->m_Flags & 0x40)) {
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
        for (s32 i = 0; i < 16; i++) {
            lines[i].state = 0;
        }
        if (ac->m_ZubaStarLine != nullptr) {
            ac->m_ZubaStarLine->m_Vertices.clear();
        }
        return 2;
    }
    }

    switch (ac->m_ZubaStarStep) {
    case 1:
        stepFrame = 0.0f;
        ac->m_ZubaStarStep = 2;
        // fall through
    case 2: {
        stepFrame += pouch::g_PouchData->fieldTimeStep;
        f32 y = IntplValue(600.0f, 600.0f, 4, static_cast<s32>(stepFrame), 15, false);
        ac->m_ZubaStarCursor = math::Vec4(0.0f, y, 0.0f, 0.0f);
        if (static_cast<s32>(stepFrame) >= 15) {
            ac->m_ZubaStarStep = 3;
        }
        break;
    }
    case 3:
        ac->m_ZubaStarCursor = math::Vec4(0.0f, 600.0f, 0.0f, 0.0f);
        break;
    case 4:
        stepFrame = 0.0f;
        ac->m_ZubaStarStep = 5;
        // fall through
    case 5: {
        stepFrame = fminf(stepFrame + pouch::g_PouchData->fieldTimeStep, 15.0f);
        f32 y = IntplValue(600.0f, 600.0f, 4, static_cast<s32>(stepFrame), 15, false);
        ac->m_ZubaStarCursor = math::Vec4(0.0f, y, 0.0f, 0.0f);
        if (static_cast<s32>(stepFrame) >= 15) {
            ac->m_ZubaStarStep = 6;
        }
        break;
    }
    case 7: {
        ac->m_ZubaStarStep = 8;
        drawFrame = 0.0f;
        s32 idx = 0;
        for (; idx < 16; idx++) {
            if (lines[idx].state == 0) {
                break;
            }
        }
        if (idx < 16) {
            lines[idx].state = 5;
            drawLineIdx = idx;
            lines[idx].frame = 0.0f;
            lines[idx].start = math::Vec2(lineStart.get_x(), lineStart.get_y());
            lines[idx].end = math::Vec2(lineStart.get_x(), lineStart.get_y());
        }
        static const char* const s_SlashSe[5] = {
            "SE_BTL_CMN_Sp_Zubato_Slash_Lv1",
            "SE_BTL_CMN_Sp_Zubato_Slash_Lv2",
            "SE_BTL_CMN_Sp_Zubato_Slash_Lv3",
            "SE_BTL_CMN_Sp_Zubato_Slash_Lv4",
            "SE_BTL_CMN_Sp_Zubato_Slash_Lv5",
        };
        const char* se = ac->m_ZubaStarACCount >= 1 && ac->m_ZubaStarACCount <= 4
                             ? s_SlashSe[ac->m_ZubaStarACCount - 1]
                             : s_SlashSe[4];
        snd::se::Play("", se, snd::Fade(0.0f), 0.0f, 1.0f);
        // fall through
    }
    case 8: {
        drawFrame = fminf(drawFrame + pouch::g_PouchData->fieldTimeStep, 15.0f);
        f32 x = IntplValue(lineStart.get_x(), lineEnd.get_x(), 0, static_cast<s32>(drawFrame), 15, false);
        f32 y = IntplValue(lineStart.get_y(), lineEnd.get_y(), 0, static_cast<s32>(drawFrame), 15, false);
        lineCur.set_x(x);
        lineCur.set_y(y);
        lines[drawLineIdx].end = math::Vec2(ac->m_ZubaStarCursor.get_x(), y);
        if (static_cast<s32>(drawFrame) >= 15) {
            ac->m_ZubaStarStep = 9;
            BattleCamera* cam = g_BattleWork->m_Camera;
            if (cam->m_PriLimit <= 0) {
                cam->m_ShakeTypeH = 0;
                cam->m_ShakeFrameH = 30;
                cam->m_ShakeCountH = 30.0f;
                cam->m_ShakeH0 = 8.0f;
                cam->m_ShakeH1 = 0.0f;
                cam->m_Flags |= 2;
                if (!(cam->m_Flags & 0x40)) {
                    pouch::g_PouchData->cameraShake[0] = 0;
                }
            }
        }
        break;
    }
    case 9:
        drawFrame += pouch::g_PouchData->fieldTimeStep;
        if (static_cast<s32>(drawFrame) >= 5) {
            ac->m_ZubaStarStep = 10;
        }
        break;
    case 10:
        ac->m_ZubaStarStep = 11;
        ac->m_ZubaStarCursor = math::Vec4(0.0f, -1000.0f, 0.0f, 0.0f);
        break;
    }

    for (s32 i = 3; i > 0; i--) {
        cursorTrail[i] = cursorTrail[i - 1];
        cursorTrail[i].set_w(0.0f);
    }
    cursorTrail[0] = ac->m_ZubaStarCursor;
    cursorTrail[0].set_w(0.0f);

    switch (ac->m_ZubaStarCutStep) {
    case 1:
        g_BattleWork->m_UIManager->getUI<ui::UIZubastar>()->start();
        gaugePlayTime = data::GetParamData("SAC_ZUBASTAR_PLAY_TIME", 0)->m_Value;
        ac->m_ZubaStarCutStep = 2;
        ac->m_ZubaStarGauge = 0.0f;
        gaugeDown = -data::GetParamData("SAC_ZUBASTAR_GAUGE_FIRST_DOWN_VALUE", 0)->m_Value;
        gaugeHitTimer = 0.0f;
        gaugeHold = 0xff;
        gaugeStartPos = math::Vec4(-1000.0f, 0.0f, 0.0f, 0.0f);
        break;
    case 2:
        cutTimer = fminf(cutTimer + pouch::g_PouchData->fieldTimeStep, 30.0f);
        gaugePosX = IntplValue(-1004.0f, 50.0f, 4, static_cast<s32>(cutTimer), 30, false);
        if (static_cast<s32>(cutTimer) >= 30) {
            ac->m_ZubaStarCutStep = 3;
        }
        break;
    case 3: {
        f32 rem = pouch::g_PouchData->fieldTimeStep;
        while (rem > 0.0f) {
            f32 dt = fminf(rem, 1.0f);
            ac->m_ZubaStarGauge = fmaxf(
                fminf(ac->m_ZubaStarGauge + gaugeUp * dt + gaugeDown * dt, 100.0f), 0.0f);
            gaugeUp = fmaxf(gaugeUp - dt * data::GetParamData("SAC_ZUBASTAR_GAUGE_UP_DOWN_VALUE", 0)->m_Value, 0.0f);
            gaugeHitTimer += dt;
            if (static_cast<s32>(gaugeHitTimer) > 7) {
                gaugeHitTimer = 0.0f;
            }
            if (ac->m_ZubaStarGauge <= 0.0f) {
                ac->m_ZubaStarGauge = 0.0f;
            }
            rem -= dt;
        }
        break;
    }
    case 4:
        ac->m_ZubaStarGauge = 100.0f;
        gaugeDown = 0.0f;
        gaugeHitTimer = 0.0f;
        cutTimer = fminf(cutTimer + pouch::g_PouchData->fieldTimeStep, 30.0f);
        gaugePosX = IntplValue(50.0f, -1004.0f, 4, static_cast<s32>(cutTimer), 30, false);
        break;
    case 5:
        g_BattleWork->m_UIManager->getUI<ui::UIZubastar>()->start();
        cutTimer = 0.0f;
        ac->m_ZubaStarCutStep = 2;
        gaugeUp = 0.0f;
        gaugeDown = -data::GetParamData("SAC_ZUBASTAR_GAUGE_DOWN_VALUE", 0)->m_Value -
                    data::GetParamData("SAC_ZUBASTAR_NEXT_GAUGE_DOWN_VALUE", 0)->m_Value *
                        static_cast<f32>(ac->m_ZubaStarACCount);
        break;
    case 6: {
        ui::UIZubastar* ui = g_BattleWork->m_UIManager->getUI<ui::UIZubastar>();
        ui->m_Base->changeAnime("AC_Layout_Gauge_Out", 0, 0, 0.0f);
        if (ui->m_Sound.isValid()) {
            snd::se::Stop(ui->m_Sound, snd::Fade(0.0f));
        }
        ui->m_State = ui::ZUBASTAR_STATE_END;
        ac->m_ZubaStarCutStep = 7;
        break;
    }
    }

    for (s32 i = 0; i < 16; i++) {
        if (lines[i].state == 5) {
            lines[i].frame += pouch::g_PouchData->fieldTimeStep;
            if (lines[i].frame > 60.0f) {
                lines[i].frame = 0.0f;
            }
        }
    }

    ui::UIZubastar* ui = g_BattleWork->m_UIManager->getUI<ui::UIZubastar>();
    for (s32 i = 0; i < 16; i++) {
        if (lines[i].state == 5) {
            f32 x0 = ((lines[i].start.x + 960.0f) / 960.0f - 1.0f) * 1920.0f * 0.5f;
            f32 y0 = ((lines[i].start.y + 540.0f) / 540.0f - 1.0f) * 1080.0f * 0.5f;
            f32 x1 = ((lines[i].end.x + 960.0f) / 960.0f - 1.0f) * 1920.0f * 0.5f;
            f32 y1 = ((lines[i].end.y + 540.0f) / 540.0f - 1.0f) * 1080.0f * 0.5f;
            ui->m_Lines[i].m_Active = true;
            ui->m_Lines[i].m_FromX = x0;
            ui->m_Lines[i].m_FromY = y0;
            ui->m_Lines[i].m_ToX = x1;
            ui->m_Lines[i].m_ToY = y1;
        }
    }

    return 0;
}

// FAKE: the frame step add. Main adds the time step on the left; the frame read before the rise
// loop ranks below the time-step load in Reassociate, so ours swaps the operands. An empty asm on the
// frame after the time-step load lifts its rank. Three of them, because each counts as one
// micro-op in the post-RA scheduler's issue groups, and only three leave the m_Frame store ahead of the
// fcvtzs as in main.
static inline f32 AddFrameStep(f32 frame) {
    f32 step = pouch::g_PouchData->fieldTimeStep;
    FAKE_VALUE_FP(frame);
    FAKE_VALUE_FP(frame);
    FAKE_VALUE_FP(frame);
    return step + frame;
}

// FAKE: one step of the fly loop without debug values (nodebug). The named products' debug values
// change the A57 FP load balancing and the order of the rot and rise updates.
__attribute__((nodebug)) static inline void FlyStep(SacZubaStarPiece* piece, f32 step) {
    f32 rise = piece->m_RiseSpeed * step;
    f32 spin = piece->m_RotSpeed * step;
    piece->m_Pos.set_y(piece->m_Pos.get_y() + rise);
    piece->m_Rot += spin;
    piece->m_RiseSpeed += step * -1.25f;
}

// 0x71004da880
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

// 0x71004dad00
void ZubaStarInit() {
    ACWork* ac = g_BattleWork->m_AC;
    u8* stepBase = reinterpret_cast<u8*>(&ac->m_ZubaStarStep);
    *reinterpret_cast<u64*>(stepBase) = 0;
    u8* cursorBase = reinterpret_cast<u8*>(&ac->m_ZubaStarCursor);
    memset(cursorBase, 0, 0x78);
    memset(cursorBase + 0x80, 0, 0x18);
    memset(cursorBase + 0xa0, 0, 0x10);
    memset(&ac->m_ZubaStarStarStone.m_Pos, 0, 0x60);
    ac->m_ZubaStarACCount = 0;
    ac->m_ZubaStarPieceCount = 0;
    *reinterpret_cast<f32*>(stepBase + 0xc4) = 0.0f;
    *reinterpret_cast<u64*>(stepBase - 0x18) = 0;
    *reinterpret_cast<u8*>(cursorBase + 0xb0) = 0;
    *reinterpret_cast<u64*>(stepBase - 0x20) = 0;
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

// 0x71004daf10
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

// The weapon's power for the number of action commands the zubastar game counted.
// (In this unit in main, between the game's functions.)
s32 weaponGetPower_ZubaStar(unit::BTLUNIT* attacker, data::WEAPON* weapon, unit::BTLUNIT* target,
                            unit::UNITPARTS* parts) {
    return weapon->m_RawPower[g_BattleWork->m_AC->m_ZubaStarACCount];
}

}  // namespace weapon

}  // namespace btl
}  // namespace wld
