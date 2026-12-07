// The star points gained in the battle (unit wld/btl/ui/ui_star_point, 0x71007dc608).

#include <cstring>

#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// The scale is set before the position (the other order merges the first star's zero stores).
// 0x71007dc608
UIStarPoint::UIStarPoint(Manager* manager) : UIBase(manager), m_Base(nullptr) {
    for (s32 i = 0; i < STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer = nullptr;
        m_Stars[i].m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
        m_Stars[i].m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    m_State = STAR_POINT_STATE_NONE;
}

UIStarPoint::~UIStarPoint() {}

void UIStarPoint::entry() {
    m_State = STAR_POINT_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("Command_Layout", "ui/battle", "Command_Layout");
    for (s32 i = 0; i < STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer = new UILayer(m_Manager);
        addChild(m_Stars[i].m_Layer);
        m_Stars[i].m_Layer->load("star", "ui/battle", "Sp");
    }
    UIBase::entry();
}

void UIStarPoint::release() {
    UIBase::release();
    m_Base = nullptr;
    for (s32 i = 0; i < STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer = nullptr;
    }
}

// 0x71007dcb38
void UIStarPoint::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == STAR_POINT_STATE_READY) {
        BattleWork* work = g_BattleWork;
        // The shown count moves one point toward the gained points every four frames.
        if (work->m_StoredExp > work->m_ShownExp) {
            work->m_ExpCountTime += pouch::g_PouchData->fieldTimeStep;
            if (work->m_ExpCountTime >= 4.0f) {
                work->m_ShownExp++;
            }
        } else if (work->m_StoredExp < work->m_ShownExp) {
            work->m_ExpCountTime += pouch::g_PouchData->fieldTimeStep;
            if (work->m_ExpCountTime >= 4.0f) {
                work->m_ShownExp--;
            }
        }
    }
}

void UIStarPoint::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->show();
}

void UIStarPoint::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Stars[0].m_Layer->hide();
    m_Stars[1].m_Layer->hide();
    m_Stars[2].m_Layer->hide();
    m_Stars[3].m_Layer->hide();
    m_Stars[4].m_Layer->hide();
    m_Stars[5].m_Layer->hide();
    m_Stars[6].m_Layer->hide();
    m_Stars[7].m_Layer->hide();
    m_Stars[8].m_Layer->hide();
    m_Stars[9].m_Layer->hide();
    m_Stars[10].m_Layer->hide();
    m_Stars[11].m_Layer->hide();
    m_Stars[12].m_Layer->hide();
    m_Stars[13].m_Layer->hide();
    m_Stars[14].m_Layer->hide();
    m_Stars[15].m_Layer->hide();
    m_Stars[16].m_Layer->hide();
    m_Stars[17].m_Layer->hide();
    m_Stars[18].m_Layer->hide();
    m_Stars[19].m_Layer->hide();
    m_State = STAR_POINT_STATE_READY;
}

void UIStarPoint::setup() {
    if (!m_Base->isReady()) {
        return;
    }
    for (s32 i = 0; i < STAR_POINT_STAR_MAX; i++) {
        if (!m_Stars[i].m_Layer->isReady()) {
            return;
        }
    }
    m_Base->createLocator("Lct_StarpointS_1");
    m_Base->createLocator("Lct_StarpointS_2");
    m_Base->createLocator("Lct_StarpointL_1");
    m_Base->createLocator("Lct_StarpointL_2");
    m_Base->createLocator("Lct_StarpointL_3");
    m_Base->createLocator("Num_Audience");
    m_Base->hide();
    for (s32 i = 0; i < STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer->hide();
    }
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->hideLocator("Num_Audience");
    m_Base->show();
    m_State = STAR_POINT_STATE_READY;
    m_Ready = true;
}

// A star no longer counted plays its disappearing, then hides.
static inline void HideStar(UILayer* star) {
    if (std::strcmp(star->getAnimeName(0), "Sp_StarRotate") == 0) {
        star->changeAnime("Sp_Disappear", 0, 0, 0.0f);
        star->show();
    } else if (std::strcmp(star->getAnimeName(0), "Sp_Disappear") != 0 || star->isAnimeLooped(0)) {
        star->hide();
    }
}

// 0x71007dcc08
void UIStarPoint::draw() {
    UIBase::draw();
    if (m_State != STAR_POINT_STATE_READY) {
        return;
    }
    for (s32 i = 0; i < STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer->hide();
    }
    math::Vec3 small1 = m_Base->getLocatorWorldPos("Lct_StarpointS_1");
    math::Vec3 small2 = m_Base->getLocatorWorldPos("Lct_StarpointS_2");
    math::Vec3 large1 = m_Base->getLocatorWorldPos("Lct_StarpointL_1");
    math::Vec3 large2 = m_Base->getLocatorWorldPos("Lct_StarpointL_2");
    math::Vec3 large3 = m_Base->getLocatorWorldPos("Lct_StarpointL_3");
    // FIXME: bit 2 of BattleWork::m_BattleFlags2 shows the star points.
    if (!(g_BattleWork->m_BattleFlags2 & 4)) {
        return;
    }
    s32 points = g_BattleWork->m_ShownExp;
    if (points < 1) {
        return;
    }
    if (points > 99) {
        points = 100;
    }
    u32 tens = static_cast<u8>(points) / 10;
    s32 ones = points - tens * 10;
    // A small star for each point over the tens, along Lct_StarpointS_1 to _2.
    s32 slot = 0;
    for (; slot < ones; slot++) {
        UILayer* star = m_Stars[slot].m_Layer;
        star->m_Position = math::Vec3(small1.get_x() + (small2.get_x() - small1.get_x()) * slot, small1.get_y(),
                                      slot * 2.0f + 40.0f);
        star->m_Scale = math::Vec3(0.35f, 0.35f, 1.0f);
        star->changeAnime("Sp_StarRotate", 0, 0, 0.0f);
        star->show();
    }
    for (s32 i = ones; i < 10; i++, slot++) {
        HideStar(m_Stars[slot].m_Layer);
    }
    // A large star for each ten (from the eleventh star on), in rows of five from
    // Lct_StarpointL_1 and _3.
    if (static_cast<u8>(points) >= 10) {
        u32 count = tens < 2 ? 1 : tens;
        for (u32 i = 0; i < count; i++) {
            u32 column = i > 4 ? i - 5 : i;
            const math::Vec3& row = i < 5 ? large1 : large3;
            UILayer* star = m_Stars[slot + i].m_Layer;
            star->m_Position =
                math::Vec3((large2.get_x() - large1.get_x()) * column + row.get_x(), row.get_y(), 40.0f);
            star->m_Scale = math::Vec3(0.7f, 0.7f, 1.0f);
            star->changeAnime("Sp_StarRotate", 0, 0, 0.0f);
            star->show();
        }
        if (static_cast<u8>(points) > 99) {
            return;
        }
        slot += count;
    }
    for (u32 i = tens; i < 10; i++, slot++) {
        HideStar(m_Stars[slot].m_Layer);
    }
}

const UIType* UIStarPoint::getType() {
    return GetStaticType();
}

// The result's star points are constructed at the end of this unit in main.
// 0x71007dd8a8
UIResultStarPoint::UIResultStarPoint(Manager* manager) : UIBase(manager), m_State(0) {
    m_Layout = nullptr;
    std::memset(m_StarPointText, 0, sizeof(m_StarPointText));
    std::memset(m_BonusText, 0, sizeof(m_BonusText));
    m_StarPoints = 0;
    m_Bonus = 0;
    m_Moving = false;
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer = nullptr;
        m_Stars[i].m_Offset = math::Vec3(0.0f, 0.0f, 0.0f);
        m_Stars[i].m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
        m_Stars[i].m_Alpha = 0;
        m_Stars[i].m_Time = 0.0f;
        m_Stars[i].m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    }
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        m_FlyStars[i].m_From = math::Vec3(0.0f, 0.0f, 0.0f);
        m_FlyStars[i].m_Time = 0.0f;
        m_FlyStars[i].m_MoveTypeX = 0;
        m_FlyStars[i].m_MoveTypeY = 0;
        m_FlyStars[i].m_Arrived = false;
        m_FlyStars[i].m_Active = false;
        m_FlyStars[i].m_CountTime = 0.0f;
    }
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
