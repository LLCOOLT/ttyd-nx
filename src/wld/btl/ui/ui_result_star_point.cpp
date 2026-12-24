// The star points shown at the battle's end.

#include <cstring>

#include "eft/manager.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "math/interp.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/effect.h"
#include "wld/btl/seq/constants.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

/** Moves the shown star points by `delta`, for UIStarPoint::update. */
// FAKE: a function of its own in another file: the original has only its code, inside UIStarPoint::update.
void AddShownExp(BattleWork* work, s32 delta) {
    work->m_ShownExp += delta;
}

UIResultStarPoint::UIResultStarPoint(Manager* manager) : UIBase(manager), m_FlyStars{}, m_State(0) {}

UIResultStarPoint::~UIResultStarPoint() {}

/** Loads the window and its stars. */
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

/** Frees the window and its stars. */
void UIResultStarPoint::release() {
    UIBase::release();
    m_Layout = nullptr;
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer = nullptr;
    }
}

/** Runs the window's state: the stars of the result, the bonus, or the closing. */
void UIResultStarPoint::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    updateState();
}

/** Goes from the opening animation to the loop, moves the stars and hides the window once it has slid out. */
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

/** Writes the number of Star Points won, or the coins of the boss bonus. */
void UIResultStarPoint::draw() {
    UIBase::draw();
    if (m_State != RESULT_STAR_POINT_STATE_RESULT && m_State != RESULT_STAR_POINT_STATE_BONUS) {
        return;
    }
    if (m_State == RESULT_STAR_POINT_STATE_BONUS) {
        m_Layout->setText("Battle_Result_Bonus", "Txt_BossBonus", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        m_Layout->setText("Battle_Result_Bonus", "Txt_BossBonus_Sdw", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        m_Layout->setText("Battle_Result_Bonus_Num", m_Bonus, m_BonusText, 0x100, "Txt_Coin_Num",
                          TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        m_Layout->setText("Battle_Result_Bonus_Num", m_Bonus, m_BonusText, 0x100, "Txt_Coin_Num_Sdw",
                          TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
    } else {
        const char* label = m_StarPoints < 2 ? "Battle_Result_SP" : "Battle_Result_SP_Plural";
        m_Layout->setText(label, "Txt_SpGet", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        m_Layout->setText(label, "Txt_SpGet_Sdw", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        m_Layout->setText("Battle_Result_SP_Num", m_StarPoints, m_StarPointText, 0x100, "Txt_SP_Num",
                          TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
        m_Layout->setText("Battle_Result_SP_Num", m_StarPoints, m_StarPointText, 0x100, "Txt_SP_Num_Sdw",
                          TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
    }
}

/** Shows the window. */
void UIResultStarPoint::show() {
    m_Position = math::Vec3();
    m_Layout->show();
}

/** Hides the window and its stars. */
void UIResultStarPoint::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer->hide();
    }
    m_State = RESULT_STAR_POINT_STATE_RESULT;
}

/** Opens the window with the Star Points gained. */
void UIResultStarPoint::startResult() {
    CommandWork* command = g_BattleWork->m_Command;
    m_Position = math::Vec3();
    m_Layout->m_Position = math::Vec3();
    m_Layout->changeAnime("Result_In1", 0, 0, 0.0f);
    m_Layout->show();
    m_StarPoints = command->m_ResultStarPoint;
    // The large stars are full size and the small ones half, all in front of the layout.
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        Star& star = m_Stars[i];
        star.m_Layer->hide();
        star.m_Time = 0.0f;
        star.m_Position.set_z(20.0f);
        star.m_Layer->changeAnime("Sp_StarRotate", 0, 0, 0.0f);
        star.m_Scale = i < 10 ? math::Vec3(1.0f, 1.0f, 1.0f) : math::Vec3(0.5f, 0.5f, 1.0f);
    }
    command->m_LvupDispFlags |= seq::BTLSEQEND_DISPFLAG_GETEXPCOUNT;
    m_State = RESULT_STAR_POINT_STATE_RESULT;
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        FlyStar& fly = m_FlyStars[i];
        effect::Effect* effect = fly.m_Effect->get();
        if (effect != nullptr) {
            if (effect->m_Handle.isValid()) {
                eft::g_Manager->killEffect(effect->m_Handle.m_Effect);
                effect->m_Handle.m_Effect = nullptr;
            }
            // Lets go of the effect.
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

/** Opens the window with the bonus in coins for a boss; nothing happens without one. */
void UIResultStarPoint::startBonus() {
    m_Bonus = g_BattleWork->m_Command->m_ResultBonus;
    if (m_Bonus <= 0) {
        return;
    }
    m_Position = math::Vec3();
    m_Layout->m_Position = math::Vec3();
    m_Layout->changeAnime("Bonus_In1", 0, 0, 0.0f);
    m_Layout->show();
    snd::se::Play("bonus", "SE_BTL_CMN_ClearBonus", snd::Fade(0.0f), 0.0f, 1.0f);
    m_State = RESULT_STAR_POINT_STATE_BONUS;
    updateState();
}

/** Closes the window with the Star Points. */
void UIResultStarPoint::endResult() {
    m_Layout->changeAnime("Result_Out", 0, 0, 0.0f);
    m_Layout->deleteAnime(1);
    m_State = RESULT_STAR_POINT_STATE_OUT;
}

/** Closes the window with the bonus, if it was open. */
void UIResultStarPoint::endBonus() {
    if (m_Bonus > 0) {
        m_Layout->changeAnime("Bonus_Out", 0, 0, 0.0f);
        m_Layout->deleteAnime(1);
    }
}

/**
 * Lays out the Star Points won, a large star for every ten and a small one for the rest. Each star that is
 * counted flies to the counter and adds its point there.
 */
void UIResultStarPoint::updateStars() {
    s32 points = g_BattleWork->m_Command->m_ResultStarPoint;
    pouch::PouchData* pouchData = pouch::g_PouchData;
    math::Vec3 small1 = m_Layout->getLocatorWorldPos("Lct_Sp_S1");
    math::Vec3 small2 = m_Layout->getLocatorWorldPos("Lct_Sp_S2");
    math::Vec3 large1 = m_Layout->getLocatorWorldPos("Lct_Sp_L1");
    math::Vec3 large2 = m_Layout->getLocatorWorldPos("Lct_Sp_L2");
    f32 smallStep = small1.get_x() - small2.get_x();
    f32 step = large1.get_x() - large2.get_x();
    if (std::strcmp(m_Layout->getAnimeName(1), "Result_In2") == 0 && m_Layout->isAnimeLoopTiming(1)) {
        // A large star per ten points, centred on Lct_Sp_L1; the stars no longer counted
        // disappear and fly to the counter.
        s32 tens = points / 10;
        s32 count = 0;
        for (s32 i = 0; i < 10; i++, count++) {
            Star& star = m_Stars[i];
            if (count < tens) {
                star.m_Alpha = star.m_Alpha <= 0 ? 0x40 : star.m_Alpha >= 0xc0 ? 0xff
                                                                               : star.m_Alpha + 0x40;
                if (star.m_Time < 16.0f) {
                    star.m_Time += pouch::g_PouchData->fieldTimeStep;
                }
                star.m_Position.set_x(step * (tens - 1) * 0.5f + ((large1.get_x() - step * 0.5f) - step * count));
                star.m_Position.set_y(large1.get_y());
                star.m_Layer->changeAnime("Sp_StarRotate", 0, 0, 0.0f);
                star.m_Layer->m_Position = math::Vec3(star.m_Position);
                star.m_Layer->m_Scale = star.m_Scale;
                star.m_Layer->show();
                continue;
            }
            if (star.m_Layer->isShow()) {
                if (std::strcmp(star.m_Layer->getAnimeName(0), "Sp_Disappear") != 0) {
                    star.m_Layer->changeAnime("Sp_Disappear", 0, 0, 0.0f);
                } else if (star.m_Layer->isAnimeLooped(0)) {
                    star.m_Layer->hide();
                    // A free FlyStar flies from the star's place to the counter; none free: the point counts now.
                    s32 index = -1;
                    for (s32 j = 0; j < RESULT_STAR_POINT_STAR_MAX; j++) {
                        if (!m_FlyStars[j].m_Active) {
                            m_FlyStars[j].m_Active = true;
                            index = j;
                            break;
                        }
                    }
                    if (index < 0) {
                        pouchData->starPoint++;
                        snd::se::Play("count", "SE_BTL_SYS_StarPoint_Count", snd::Fade(0.0f), 0.0f, 1.0f);
                        continue;
                    }
                    m_FlyStars[index].m_From = math::Vec3(star.m_Position);
                    m_FlyStars[index].m_Time = 0.0f;
                    m_FlyStars[index].m_Arrived = false;
                    m_FlyStars[index].m_CountTime = 0.0f;
                    // One of three curves.
                    s32 kind = math::Randi(0, 2);
                    switch (kind) {
                    case 0:
                        m_FlyStars[index].m_MoveTypeX = math::MOVE_TYPE_DECEL;
                        m_FlyStars[index].m_MoveTypeY = math::MOVE_TYPE_SIN_ACCEL;
                        break;
                    case 1:
                        m_FlyStars[index].m_MoveTypeX = math::MOVE_TYPE_ACCEL;
                        m_FlyStars[index].m_MoveTypeY = math::MOVE_TYPE_TRIPLE_SIN;
                        break;
                    default:
                        // FAKE: y first, not x as in the other two: it keeps the stores of the three arms apart.
                        m_FlyStars[index].m_MoveTypeY = math::MOVE_TYPE_LINEAR;
                        m_FlyStars[index].m_MoveTypeX = math::MOVE_TYPE_LINEAR;
                        break;
                    }
                    *m_FlyStars[index].m_Effect = effect::Entry(
                        g_BattleWork->m_EffectManager, "star_point", "Eff_CMN_BTL_Star_Point", star.m_Position, 1.0f,
                        math::Vec3(0.0f, 0.0f, 0.0f));
                    snd::se::Play("move", "SE_BTL_SYS_StarPoint_Move", snd::Fade(0.0f), 0.0f, 1.0f);
                    m_Moving = true;
                }
            }
            star.m_Alpha = 0;
            star.m_Time = 0.0f;
        }
        // A small star per point over the tens, from Lct_Sp_S1 towards _S2.
        s32 ones = points % 10;
        Star* small = &m_Stars[10];
        for (s32 i = 0; i < 9; i++, small++) {
            Star& star = *small;
            if (i < ones) {
                star.m_Alpha = star.m_Alpha <= 0 ? 0x40 : star.m_Alpha >= 0xc0 ? 0xff
                                                                               : star.m_Alpha + 0x40;
                star.m_Position.set_x(small1.get_x() - smallStep * i);
                star.m_Position.set_y(small1.get_y());
                star.m_Layer->changeAnime("Sp_StarRotate", 0, 0, 0.0f);
                star.m_Layer->m_Position = math::Vec3(star.m_Position);
                star.m_Layer->m_Scale = star.m_Scale;
                star.m_Layer->show();
                continue;
            }
            if (star.m_Layer->isShow()) {
                star.m_Layer->hide();
                // A free FlyStar flies from the star's place to the counter; none free: the point counts now.
                s32 index = -1;
                for (s32 j = 0; j < RESULT_STAR_POINT_STAR_MAX; j++) {
                    if (!m_FlyStars[j].m_Active) {
                        m_FlyStars[j].m_Active = true;
                        index = j;
                        break;
                    }
                }
                if (index < 0) {
                    pouchData->starPoint++;
                    snd::se::Play("count", "SE_BTL_SYS_StarPoint_Count", snd::Fade(0.0f), 0.0f, 1.0f);
                    continue;
                }
                m_FlyStars[index].m_From = math::Vec3(star.m_Position);
                m_FlyStars[index].m_Time = 0.0f;
                m_FlyStars[index].m_Arrived = false;
                m_FlyStars[index].m_CountTime = 0.0f;
                // One of three curves.
                s32 kind = math::Randi(0, 2);
                switch (kind) {
                case 0:
                    m_FlyStars[index].m_MoveTypeX = math::MOVE_TYPE_DECEL;
                    m_FlyStars[index].m_MoveTypeY = math::MOVE_TYPE_SIN_ACCEL;
                    break;
                case 1:
                    m_FlyStars[index].m_MoveTypeX = math::MOVE_TYPE_ACCEL;
                    m_FlyStars[index].m_MoveTypeY = math::MOVE_TYPE_TRIPLE_SIN;
                    break;
                default:
                    // FAKE: y first, not x as in the other two: it keeps the stores of the three arms apart.
                    m_FlyStars[index].m_MoveTypeY = math::MOVE_TYPE_LINEAR;
                    m_FlyStars[index].m_MoveTypeX = math::MOVE_TYPE_LINEAR;
                    break;
                }
                *m_FlyStars[index].m_Effect = effect::Entry(
                    g_BattleWork->m_EffectManager, "star_point", "Eff_CMN_BTL_Star_Point", star.m_Position, 1.0f,
                    math::Vec3(0.0f, 0.0f, 0.0f));
                snd::se::Play("move", "SE_BTL_SYS_StarPoint_Move", snd::Fade(0.0f), 0.0f, 1.0f);
                m_Moving = true;
            }
            star.m_Alpha = 0;
        }
    }
    // The flying stars move to the counter over 20 frames, then count their point after 16 more.
    bool moving = false;
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        FlyStar& fly = m_FlyStars[i];
        if (fly.m_Active) {
            if (!(fly.m_Time >= 20.0f)) {
                fly.m_Time += pouch::g_PouchData->fieldTimeStep;
                f32 x = IntplValue(fly.m_From.get_x(), 558.0f, fly.m_MoveTypeX,
                                   static_cast<s32>(fly.m_Time), 20, false);
                f32 y = IntplValue(fly.m_From.get_y(), 491.0f, fly.m_MoveTypeY,
                                   static_cast<s32>(fly.m_Time), 20, false);
                math::Vec3 pos(x, y, fly.m_From.get_z());
                effect::Effect* effect = fly.m_Effect->get();
                if (effect != nullptr) {
                    effect->m_Position = pos;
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
                pouchData->starPoint++;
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

/** Hides the window once it has slid out. */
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

/** Once the layouts are loaded, readies the object. */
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

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIResultStarPoint::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
