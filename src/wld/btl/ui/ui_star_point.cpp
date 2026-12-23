// The star points gained in the battle (unit wld/btl/ui/ui_star_point).

#include <cstring>

#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

/** Defined in ui_result_star_point.cpp. */
void AddShownExp(BattleWork* work, s32 delta);

/** The stars take their zeros and ones from UIStarPointStar's member initializers. */
UIStarPoint::UIStarPoint(Manager* manager) : UIBase(manager), m_Base(nullptr) {
    m_State = STAR_POINT_STATE_NONE;
}

UIStarPoint::~UIStarPoint() {}

/** Loads the counter and its twenty stars. */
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

/** Frees the counter and its stars. */
void UIStarPoint::release() {
    UIBase::release();
    m_Base = nullptr;
    for (s32 i = 0; i < STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer = nullptr;
    }
}

/** Moves the count shown towards the Star Points won so far, one point every four frames. */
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
                AddShownExp(work, 1);
            }
        } else if (work->m_StoredExp < work->m_ShownExp) {
            work->m_ExpCountTime += pouch::g_PouchData->fieldTimeStep;
            if (work->m_ExpCountTime >= 4.0f) {
                AddShownExp(work, -1);
            }
        }
    }
}

/** Shows the counter. */
void UIStarPoint::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->show();
}

/** Hides the counter and its stars. */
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

/** Once the layouts are loaded, creates their locators and shows the layout. */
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

/** A star no longer counted plays its disappearing, then hides. */
static inline void HideStar(UILayer*& star) {
    if (std::strcmp(star->getAnimeName(0), "Sp_StarRotate") == 0) {
        star->changeAnime("Sp_Disappear", 0, 0, 0.0f);
        star->show();
    } else if (std::strcmp(star->getAnimeName(0), "Sp_Disappear") != 0 || star->isAnimeLooped(0)) {
        star->hide();
    }
}

/** One small star per point and one large star per ten. */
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
    // Bit 2 of these battle flags shows the Star Points.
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
    f32 smallStep = small2.get_x() - small1.get_x();
    f32 largeStep = large2.get_x() - large1.get_x();
    s32 slot = 0;
    // The post-increment at the top of the body gives main's star pointer and trip count registers
    // (the IV's uses in main's order, L240).
    while (slot < ones) {
        s32 cur = slot++;
        m_Stars[cur].m_Layer->m_Position =
            math::Vec3(small1.get_x() + smallStep * cur, small1.get_y(), cur * 2.0f + 40.0f);
        m_Stars[cur].m_Layer->m_Scale = math::Vec3(0.35f, 0.35f, 1.0f);
        m_Stars[cur].m_Layer->changeAnime("Sp_StarRotate", 0, 0, 0.0f);
        m_Stars[cur].m_Layer->show();
    }
    for (s32 i = ones; i < 10; i++) {
        HideStar(m_Stars[slot++].m_Layer);
    }
    // A large star for each ten (from the eleventh star on), in rows of five from
    // Lct_StarpointL_1 and _3.
    for (u32 i = 0; i < tens; i++, slot++) {
        s32 column = i < 5 ? i : i - 5;
        f32 rowX = i < 5 ? large1.get_x() : large3.get_x();
        math::Vec3 row = i < 5 ? large1 : large3;
        m_Stars[slot].m_Layer->m_Position._v =
            nn::util::neon::VectorSetLanes(largeStep * column + rowX, row.get_y(), 40.0f);
        m_Stars[slot].m_Layer->m_Scale = math::Vec3(0.7f, 0.7f, 1.0f);
        m_Stars[slot].m_Layer->changeAnime("Sp_StarRotate", 0, 0, 0.0f);
        m_Stars[slot].m_Layer->show();
    }
    for (u32 i = tens; i < 10; i++, slot++) {
        HideStar(m_Stars[slot].m_Layer);
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIStarPoint::getType() {
    return GetStaticType();
}


}  // namespace ui
}  // namespace btl
}  // namespace wld
