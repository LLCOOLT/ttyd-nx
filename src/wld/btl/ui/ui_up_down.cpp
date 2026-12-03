// The up and down marks of the status changes (wld::btl::ui::UIUpDown).

#include "wld/btl/ui/ui.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

// 0x710086c094
UIUpDown::UIUpDown(Manager* manager) : UIBase(manager), m_TextBuffer() {
#pragma clang loop unroll(full)
    for (s32 i = 0; i < MARK_NUM; i++) {
        Mark& mark = m_Marks[i];
        mark.m_Layer = nullptr;
        mark.m_State = 0;
        mark.m_Label = nullptr;
        mark.m_Kind = 0;
        mark.m_Value = 0;
        mark.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    m_Mode = 0;
}

// 0x710086c51c
UIUpDown::~UIUpDown() {}

// Loads a layer for each mark: the first MARK_UP_NUM up marks, the rest down marks.
// 0x710086c564
void UIUpDown::entry() {
    m_Mode = 0;
#pragma clang loop unroll(full)
    for (s32 i = 0; i < MARK_NUM; i++) {
        Mark& mark = m_Marks[i];
        mark.m_Kind = 4;
        mark.m_Layer = nullptr;
        mark.m_State = 0;
        mark.m_Label = nullptr;
        mark.m_Value = 0;
        mark.m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
        mark.m_Layer = new UILayer(m_Manager);
        addChild(mark.m_Layer);
        if (i < MARK_UP_NUM) {
            mark.m_Layer->load("up", "ui/battle", "Eff_PowerUp");
        } else {
            mark.m_Layer->load("down", "ui/battle", "Eff_PowerDown");
        }
    }
    UIBase::entry();
}

// 0x710086c788
void UIUpDown::release() {
    UIBase::release();
#pragma clang loop unroll(full)
    for (s32 i = 0; i < MARK_NUM; i++) {
        m_Marks[i].m_Layer = nullptr;
    }
}

// Sets the number of each shown mark, then draws the layers.
// 0x710086ca00
void UIUpDown::draw() {
    if (m_Mode == 1) {
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < MARK_NUM; i++) {
            Mark& mark = m_Marks[i];
            if (mark.m_State == 0) {
                continue;
            }
            switch (mark.m_Kind) {
            case 0:
            case 2:
                mark.m_Layer->setText(mark.m_Label, mark.m_Value, m_TextBuffer, 0x100, "Txt_Num_Attack", 0x10004,
                                      1.0f);
                mark.m_Layer->setText(mark.m_Label, mark.m_Value, m_TextBuffer, 0x100, "Txt_Num_Attack_Thick",
                                      0x10004, 1.0f);
                break;
            case 1:
            case 3:
                mark.m_Layer->setText(mark.m_Label, mark.m_Value, m_TextBuffer, 0x100, "Txt_Num_Defense", 0x10004,
                                      1.0f);
                mark.m_Layer->setText(mark.m_Label, mark.m_Value, m_TextBuffer, 0x100, "Txt_Num_Defense_Thick",
                                      0x10004, 1.0f);
                break;
            default:
                break;
            }
        }
    }
    UIBase::draw();
}

// Kinds 0 and 1 take a free up mark, 2 and 3 a free down mark (attack, defence).
// 0x710086cc28
void UIUpDown::entryMark(math::Vec3 pos, s32 kind, s32 value) {
    s32 amount = value < 0 ? -value : value;
    s32 no = -1;
    switch (kind) {
    case 0:
    case 1:
        for (s32 i = 0; i < MARK_UP_NUM; i++) {
            if (m_Marks[i].m_Kind == 4) {
                no = i;
                break;
            }
        }
        if (no < 0) {
            return;
        }
        break;
    case 2:
    case 3:
        for (s32 i = MARK_UP_NUM; i < MARK_NUM; i++) {
            if (m_Marks[i].m_Kind == 4) {
                no = i;
                break;
            }
        }
        if (no < 0) {
            return;
        }
        break;
    default:
        return;
    }
    static const char* const s_Animes[4] = {"Eff_PowerUp_Type_Attack", "Eff_PowerUp_Type_Defense",
                                            "Eff_PowerDown_Type_Attack", "Eff_PowerDown_Type_Defense"};
    bool up = kind < 2;
    Mark& mark = m_Marks[no];
    mark.m_Kind = kind;
    mark.m_Layer->changeAnime(s_Animes[kind], 0, 0, 0.0f);
    mark.m_Layer->changeAnime(up ? "Eff_PowerUp_IO" : "Eff_PowerDown_IO", 1, 1, 0.0f);
    mark.m_Label = up ? "Battle_Eff_PowerUp_Num" : "Battle_Eff_PowerDown_Num";
    mark.m_Value = amount;
    mark.m_Pos = pos * g_DispScale;
    math::Vec3 screen;
    math::Vec3 at(0.0f, 0.0f, 0.0f);
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, mark.m_Pos)) {
        at = math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
    }
    mark.m_Layer->m_Position = at;
    mark.m_Layer->show();
    mark.m_State = 1;
}

// FAKE: LTO ArgumentPromotion scalar-Vec3 ABI wrapper for callers of 0x710086cc28.
__attribute__((noinline)) void UIUpDown::entryMark(f32 x, f32 y, f32 z, s32 kind, s32 value) {
    entryMark(math::Vec3(x, y, z), kind, value);
}

// Once every mark's layer is loaded, hides them and starts following the units.
// 0x710086d314
void UIUpDown::setup() {
#pragma clang loop unroll(full)
    for (s32 i = 0; i < MARK_NUM; i++) {
        if (!m_Marks[i].m_Layer->isReady()) {
            return;
        }
    }
#pragma clang loop unroll(full)
    for (s32 i = 0; i < MARK_NUM; i++) {
        m_Marks[i].m_Layer->hide();
    }
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Ready = true;
    m_Mode = 1;
}

// 0x710086c8a8
void UIUpDown::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_Mode != 1) {
        return;
    }
#pragma clang loop unroll(full)
    for (s32 i = 0; i < MARK_NUM; i++) {
        Mark& mark = m_Marks[i];
        if (mark.m_Kind > 3) {
            continue;
        }
        if (mark.m_State == 1 && mark.m_Layer->isAnimeLooped(1)) {
            mark.m_Layer->hide();
            mark.m_State = 0;
            mark.m_Kind = 4;
        }
        math::Vec3 screen;
        math::Vec3 pos(0.0f, 0.0f, 0.0f);
        if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, mark.m_Pos)) {
            pos = math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
        }
        mark.m_Layer->m_Position = pos;
    }
}

// 0x710086cc10
void UIUpDown::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
}

// 0x710086cc18
void UIUpDown::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
}

// 0x710086d778
const UIType* UIUpDown::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl

namespace fld {
namespace player {

// UNKNOWN: the source file. The function follows UIUpDown's code and g_MoveWork (0x7100ee5180)
// follows UIUpDown's vtable, so both are kept here; wld::fld::Manager::disposMap calls it.
// Puts back the defaults of the movement values.
// 0x710086d810
void InitMoveWork() {
    MoveWork& work = g_MoveWork;
    work.jumpFallSpeed = -0.1f;
    work.shellTime = 20.0f;
    work.jumpPower = 1.0f;
    work.jumpPowerSub = 0.07f;
    work.jumpPowerSubYoshi = 0.1f;
    work.jabaraSpinMin = 0.5f;
    work.jabaraSpinDefault = 0.3f;
    work.hipAttackLandWait = 300.0f;
    work.yoshiTurnKeepsSpeed = true;
    work.moonSpeedScale = 0.6f;
    work.hipAttackSpeedMax = 0.6f;
    work.hipAttackSpeedMin = -0.25f;
    work.jabaraCameraBlend[0] = 0.1f;
    work.jabaraCameraBlend[1] = 0.2f;
    work.jabaraCameraBlend[2] = 0.3f;
    work.jabaraCameraRate = 0.08f;
    work.kaitenCameraBlend[0] = 0.2f;
    work.kaitenCameraBlend[1] = 0.1f;
    work.kaitenCameraBlend[2] = 0.2f;
    work.kaitenCameraBlend[3] = 0.3f;
    work.kaitenCameraRate = 0.08f;
    work.kaitenCameraEndStep = 0.08f;
    work.kaitenSwingTime[0] = 700.0f;
    work.kaitenSwingTime[1] = 500.0f;
    work.kaitenSwingTime[2] = 1000.0f;
    work.kaitenSwingTurns[0] = 1.0f;
    work.kaitenSwingTurns[1] = 1.0f;
    work.kaitenSwingTurns[2] = 5.0f;
    work.kaitenEndWait = 150.0f;
    work.kaitenLv3EndWait = 500.0f;
    work.hammerLevel = 0;
    work.breathLen = 0.3f;
    work.breathHeight = 0.3f;
    work.breathTime = 500.0f;
    work.rollFlagA8 = true;
    work.rollFlagA9 = true;
    work.rollFloatAC = 0.035f;
    work.rollFloatB0 = 0.7f;
    work.slitBeginCancelFrame = 12.0f;
    work.jumpPowerNow = 0.0f;
    work.fallStartPos = math::Vec3::Zero();
    work.waterBaseY = 0.0f;
    work.waterRange = 0.0f;
    work.outerMoveX = 0.0f;
    work.outerMoveZ = 0.0f;
    work.slitDepth = 0;
    work.heightDamping = 0.0f;
    work.collideSilhouette = false;
    work.silhouetteFade = 0.0f;
    work.groundMoveScale = 0.0f;
    work.slitToggle = false;
    work.slitToggleOn = false;
    work.slitStopCount = 0;
    work.fixedSlitMode = false;
    work.rollByButton = false;
    work.koopaWaterCheckScale = 1.2f;
    work.moonGravity = false;
    work.walkBounceLoop = true;
    work.walkBounceScaleX = 13.0f;
    work.walkBounceScaleY = 20.0f;
    work.walkBounceSpeed = 1.5f;
    work.dashBounceLoop = true;
    work.dashBounceScaleX = 23.0f;
    work.dashBounceScaleY = 20.0f;
    work.dashBounceSpeed = 2.5f;
    work.landBounceLoop = true;
    work.landBounceScaleX = 23.0f;
    work.landBounceScaleY = 30.0f;
    work.landBounceSpeed = 2.5f;
    work.noWaterDownReset = false;
    work.waterUpEndTime = 200.0f;
    work.waterUpAnimeTime = 500.0f;
    work.kaitenResizesHit = false;
    work.fallCount = 0;
    work.groundSpeedScale = 1.0f;
    work.edgeSideAngle = 30.0f;
    work.edgeFrontOffset = -0.2f;
    work.edgeSideOffset = 0.2f;
    work.edgeFrontNear = 1.0f;
    work.edgeFrontFar = 0.5f;
    work.edgeSideNear = 0.5f;
    work.edgeSideFar = 0.5f;
    work.edgeDropHeight = -1.0f;
    work.edgeWaitRate = 0.3f;
    work.edgeWait = 0;
    work.groundMoveLimit = 0.0f;
}

}  // namespace player
}  // namespace fld
}  // namespace wld
