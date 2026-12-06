// The star points shown at the battle's end (unit wld/btl/ui/ui_result_star_point, 0x71007dde28).

#include <cstring>
#include <random>

#include "eft/manager.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/effect.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIResultStarPoint::~UIResultStarPoint() {}

// 0x71007dde6c
void UIResultStarPoint::entry() {
    m_State = 0;
    m_Layout = new UILayer(m_Manager);
    addChild(m_Layout);
    m_Layout->load("base", "ui/battle", "Result_Layout");
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer = new UILayer(m_Manager);
        addChild(m_Stars[i].m_Layer);
        m_Stars[i].m_Layer->load("star", "ui/battle", "Sp");
    }
    UIBase::entry();
}

void UIResultStarPoint::release() {
    UIBase::release();
    m_Layout = nullptr;
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer = nullptr;
    }
}

// 0x71007de250
void UIResultStarPoint::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    updateState();
}

// 0x71007de28c
void UIResultStarPoint::updateState() {
    switch (m_State) {
    case RESULT_STAR_POINT_STATE_RESULT:
        if (std::strcmp(m_Layout->getAnimeName(0), "Result_In1") == 0 && m_Layout->isAnimeLoopTiming(0)) {
            m_Layout->changeAnime("Result_In2", 1, 0, 0.0f);
        }
        updateStars();
        break;
    case RESULT_STAR_POINT_STATE_BONUS:
        if (std::strcmp(m_Layout->getAnimeName(0), "Bonus_In1") == 0 && m_Layout->isAnimeLoopTiming(0)) {
            m_Layout->changeAnime("Bonus_In2", 1, 0, 0.0f);
        }
        break;
    case RESULT_STAR_POINT_STATE_OUT:
        updateEnd();
        break;
    }
}

// 0x71007de3ac
void UIResultStarPoint::draw() {
    UIBase::draw();
    if (m_State != RESULT_STAR_POINT_STATE_RESULT && m_State != RESULT_STAR_POINT_STATE_BONUS) {
        return;
    }
    if (m_State == RESULT_STAR_POINT_STATE_BONUS) {
        m_Layout->setText("Battle_Result_Bonus", "Txt_BossBonus", 0x10004, 1.0f);
        m_Layout->setText("Battle_Result_Bonus", "Txt_BossBonus_Sdw", 0x10004, 1.0f);
        m_Layout->setText("Battle_Result_Bonus_Num", m_Bonus, m_BonusText, 0x100, "Txt_Coin_Num", 0x10004, 1.0f);
        m_Layout->setText("Battle_Result_Bonus_Num", m_Bonus, m_BonusText, 0x100, "Txt_Coin_Num_Sdw", 0x10004,
                          1.0f);
    } else {
        const char* label = m_StarPoints < 2 ? "Battle_Result_SP" : "Battle_Result_SP_Plural";
        m_Layout->setText(label, "Txt_SpGet", 0x10004, 1.0f);
        m_Layout->setText(label, "Txt_SpGet_Sdw", 0x10004, 1.0f);
        m_Layout->setText("Battle_Result_SP_Num", m_StarPoints, m_StarPointText, 0x100, "Txt_SP_Num", 0x10004,
                          1.0f);
        m_Layout->setText("Battle_Result_SP_Num", m_StarPoints, m_StarPointText, 0x100, "Txt_SP_Num_Sdw",
                          0x10004, 1.0f);
    }
}

void UIResultStarPoint::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->show();
}

// 0x71007de60c
void UIResultStarPoint::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer->hide();
    }
    m_State = RESULT_STAR_POINT_STATE_RESULT;
}

// 0x71007de77c
void UIResultStarPoint::startResult() {
    CommandWork* command = g_BattleWork->m_Command;
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->changeAnime("Result_In1", 0, 0, 0.0f);
    m_Layout->show();
    m_StarPoints = command->m_ResultStarPoint;
    // The large stars are full size and the small ones half, all in front of the layout.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        Star& star = m_Stars[i];
        star.m_Layer->hide();
        star.m_Time = 0.0f;
        star.m_Position.set_z(20.0f);
        star.m_Layer->changeAnime("Sp_StarRotate", 0, 0, 0.0f);
        star.m_Scale = i < 10 ? math::Vec3(1.0f, 1.0f, 1.0f) : math::Vec3(0.5f, 0.5f, 1.0f);
    }
    command->m_LvupDispFlags |= 2;
    m_State = RESULT_STAR_POINT_STATE_RESULT;
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        FlyStar& fly = m_FlyStars[i];
        effect::Effect* effect = fly.m_Effect->get();
        if (effect != nullptr) {
            if (effect->m_Handle.isValid()) {
                eft::g_Manager->killEffect(effect->m_Handle.m_Effect);
                effect->m_Handle.m_Effect = nullptr;
            }
            // Stores m_Index before m_Serial to match original instruction ordering.
            fly.m_Effect->m_Index = util::HANDLE_INDEX_NONE;
            fly.m_Effect->m_Serial = 0;
            fly.m_Effect->m_Type = util::HANDLE_TYPE_NONE;
            fly.m_Effect->m_Object = nullptr;
        }
        fly.m_Time = 0.0f;
        fly.m_CountTime = 0.0f;
        fly.m_MoveTypeX = 0;
        fly.m_MoveTypeY = 0;
        fly.m_Arrived = false;
        fly.m_Active = false;
    }
    m_Moving = false;
    updateState();
}

// 0x71007def30
void UIResultStarPoint::startBonus() {
    m_Bonus = g_BattleWork->m_Command->m_ResultBonus;
    if (m_Bonus <= 0) {
        return;
    }
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->changeAnime("Bonus_In1", 0, 0, 0.0f);
    m_Layout->show();
    snd::se::Play("bonus", "SE_BTL_CMN_ClearBonus", snd::Fade(0.0f), 0.0f, 1.0f);
    m_State = RESULT_STAR_POINT_STATE_BONUS;
    updateState();
}

// 0x71007df00c
void UIResultStarPoint::endResult() {
    m_Layout->changeAnime("Result_Out", 0, 0, 0.0f);
    m_Layout->deleteAnime(1);
    m_State = RESULT_STAR_POINT_STATE_OUT;
}

// 0x71007df068
void UIResultStarPoint::endBonus() {
    if (m_Bonus > 0) {
        m_Layout->changeAnime("Bonus_Out", 0, 0, 0.0f);
        m_Layout->deleteAnime(1);
    }
}

// Starts a star flying from `from` to the counter: takes a free FlyStar, or adds the point at
// once when none is free.
// FAKE: always_inline, as the game has it inlined at both call sites.
__attribute__((always_inline)) static void StartFlyStar(UIResultStarPoint* self, const math::Vec3& from) {
    UIResultStarPoint::FlyStar* fly = nullptr;
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        if (!self->m_FlyStars[i].m_Active) {
            fly = &self->m_FlyStars[i];
            break;
        }
    }
    if (fly == nullptr) {
        pouch::g_PouchData->starPoint++;
        snd::se::Play("count", "SE_BTL_SYS_StarPoint_Count", snd::Fade(0.0f), 0.0f, 1.0f);
        return;
    }
    fly->m_Active = true;
    fly->m_From = from;
    fly->m_Time = 0.0f;
    fly->m_Arrived = false;
    fly->m_CountTime = 0.0f;
    // One of three curves: (1, 13), (4, 14) or linear.
    std::uniform_int_distribution<s32> dist(0, 2);
    s32 kind = dist(math::g_RandomEngine);
    if (kind == 1) {
        fly->m_MoveTypeX = 1;
        fly->m_MoveTypeY = 13;
    } else if (kind == 0) {
        fly->m_MoveTypeX = 4;
        fly->m_MoveTypeY = 14;
    } else {
        fly->m_MoveTypeX = 0;
        fly->m_MoveTypeY = 0;
    }
    *fly->m_Effect = effect::Entry(1.0f, g_BattleWork->m_EffectManager, "star_point", "Eff_CMN_BTL_Star_Point", from,
                                  math::Vec3(0.0f, 0.0f, 0.0f));
    snd::se::Play("move", "SE_BTL_SYS_StarPoint_Move", snd::Fade(0.0f), 0.0f, 1.0f);
    self->m_Moving = true;
}

// Shows `star` at its place, fading it in.
static void ShowStar(UIResultStarPoint::Star& star) {
    star.m_Alpha = star.m_Alpha > 0 ? (star.m_Alpha < 0xc0 ? star.m_Alpha + 0x40 : 0xff) : 0x40;
    star.m_Layer->changeAnime("Sp_StarRotate", 0, 0, 0.0f);
    star.m_Layer->m_Position = star.m_Position;
    star.m_Layer->m_Scale = star.m_Scale;
    star.m_Layer->show();
}

// 0x71007df0d0
void UIResultStarPoint::updateStars() {
    s32 points = g_BattleWork->m_Command->m_ResultStarPoint;
    math::Vec3 small1 = m_Layout->getLocatorWorldPos("Lct_Sp_S1");
    math::Vec3 small2 = m_Layout->getLocatorWorldPos("Lct_Sp_S2");
    math::Vec3 large1 = m_Layout->getLocatorWorldPos("Lct_Sp_L1");
    math::Vec3 large2 = m_Layout->getLocatorWorldPos("Lct_Sp_L2");
    if (std::strcmp(m_Layout->getAnimeName(1), "Result_In2") == 0 && m_Layout->isAnimeLoopTiming(1)) {
        // A large star per ten points, centred on Lct_Sp_L1; the stars no longer counted
        // disappear and fly to the counter.
        f32 step = large1.get_x() - large2.get_x();
        s32 tens = points / 10;
        for (s32 i = 0; i < 10; i++) {
            Star& star = m_Stars[i];
            if (i < tens) {
                if (star.m_Time < 16.0f) {
                    star.m_Time += pouch::g_PouchData->fieldTimeStep;
                }
                star.m_Position.set_x(step * (tens - 1) * 0.5f + ((large1.get_x() - step * 0.5f) - step * i));
                star.m_Position.set_y(large1.get_y());
                ShowStar(star);
                continue;
            }
            if (star.m_Layer->isShow()) {
                if (std::strcmp(star.m_Layer->getAnimeName(0), "Sp_Disappear") != 0) {
                    star.m_Layer->changeAnime("Sp_Disappear", 0, 0, 0.0f);
                } else if (star.m_Layer->isAnimeLooped(0)) {
                    star.m_Layer->hide();
                    StartFlyStar(this, star.m_Position);
                }
            }
            star.m_Alpha = 0;
            star.m_Time = 0.0f;
        }
        // A small star per point over the tens, from Lct_Sp_S1 towards _S2.
        s32 ones = points % 10;
        for (s32 i = 0; i < 9; i++) {
            Star& star = m_Stars[10 + i];
            if (i < ones) {
                star.m_Position.set_x(small1.get_x() - (small1.get_x() - small2.get_x()) * i);
                star.m_Position.set_y(small1.get_y());
                ShowStar(star);
                continue;
            }
            if (star.m_Layer->isShow()) {
                star.m_Layer->hide();
                StartFlyStar(this, star.m_Position);
            }
            star.m_Alpha = 0;
        }
    }
    // The flying stars move to the counter over 20 frames, then count their point after 16 more.
    bool moving = false;
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        FlyStar& fly = m_FlyStars[i];
        if (fly.m_Active) {
            if (fly.m_Time < 20.0f) {
                fly.m_Time += pouch::g_PouchData->fieldTimeStep;
                f32 x = IntplValue(fly.m_From.get_x(), 558.0f, fly.m_MoveTypeX, static_cast<s32>(fly.m_Time), 20, false);
                f32 y = IntplValue(fly.m_From.get_y(), 491.0f, fly.m_MoveTypeY, static_cast<s32>(fly.m_Time), 20, false);
                effect::Effect* effect = fly.m_Effect->get();
                if (effect != nullptr) {
                    effect->m_Position = math::Vec3(x, y, fly.m_From.get_z());
                }
            } else {
                effect::Effect* effect = fly.m_Effect->get();
                if (effect != nullptr && effect->m_Handle.isValid()) {
                    eft::g_Manager->fadeEffect(effect->m_Handle.m_Effect);
                    effect->m_Handle.m_Effect = nullptr;
                }
                fly.m_Arrived = true;
            }
            moving = true;
        }
        if (fly.m_Arrived) {
            fly.m_CountTime += pouch::g_PouchData->fieldTimeStep;
            if (fly.m_CountTime >= 16.0f) {
                pouch::g_PouchData->starPoint++;
                snd::se::Play("count", "SE_BTL_SYS_StarPoint_Count", snd::Fade(0.0f), 0.0f, 1.0f);
                fly.m_Arrived = false;
                fly.m_Active = false;
                fly.m_CountTime = 0.0f;
            }
            moving = true;
        }
    }
    m_Moving = moving;
}

// 0x71007dfe4c
void UIResultStarPoint::updateEnd() {
    if (!m_Layout->isAnimeLooped(0)) {
        return;
    }
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer->hide();
    }
    m_State = RESULT_STAR_POINT_STATE_END;
}

// 0x71007dffd4
void UIResultStarPoint::setup() {
    if (!m_Layout->isReady()) {
        return;
    }
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        if (!m_Stars[i].m_Layer->isReady()) {
            return;
        }
    }
    m_Layout->createLocator("Lct_Sp_S1");
    m_Layout->createLocator("Lct_Sp_S2");
    m_Layout->createLocator("Lct_Sp_L1");
    m_Layout->createLocator("Lct_Sp_L2");
    m_Layout->hide();
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer->hide();
    }
    m_Ready = true;
}

const UIType* UIResultStarPoint::getType() {
    return GetStaticType();
}

// The level-up screen is constructed at the end of this unit in main.
// 0x71007e03c0
UILevelUp::UILevelUp(Manager* manager) : UIBase(manager), m_Layout(nullptr), m_Trans(nullptr) {
    for (s32 i = 0; i < LEVEL_UP_SELECT_MAX; i++) {
        SelectObject& object = m_SelectObjects[i];
        object.m_Layer = nullptr;
        object.m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        object.m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
        object.m_State = LEVEL_UP_OBJECT_STATE_NONE;
        object.m_Value = 0;
        object.m_NextValue = 0;
        object.m_Time = 0.0f;
        object.m_Bounce = 0.0f;
        object.m_ScaleRate = 1.0f;
        object.m_Visible = true;
        std::memset(object.m_ValueText, 0, sizeof(object.m_ValueText));
        std::memset(object.m_NextValueText, 0, sizeof(object.m_NextValueText));
    }
    m_SelectIndex = LEVEL_UP_SELECT_NONE;
    std::strcpy(m_Name, "UILevelUp");
    m_State = LEVEL_UP_STATE_NONE;
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
