// The audience window of the command menu.

#include <algorithm>

#include "pouch/pouch.h"
#include "math/interp.h"
#include "script/game.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIAudience::~UIAudience() {}

/** Loads the window that counts the audience. */
void UIAudience::entry() {
    m_State = UI_STATE_NONE;
    m_WindowVisible = false;
    m_Work = 0;
    m_Offset = math::Vec3::Zero();
    m_WindowTime = 0.0f;
    m_ShownNum = 0.0f;
    m_Glow = new UILayer(m_Manager);
    addChild(m_Glow);
    static_cast<UILayer*>(m_Glow)->load("Command_Layout", "ui/battle", "Command_Layout");
    UIBase::entry();
}

/** Frees the window. */
void UIAudience::release() {
    UIBase::release();
    m_Glow = nullptr;
}

/** Moves the count shown towards the real size of the audience, and slides the window with it. */
void UIAudience::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State != UI_STATE_READY) {
        return;
    }
    // The count shown moves a tenth of the way to the audience's each frame, at least 0.1.
    f32 target = static_cast<f32>(g_BattleWork->m_Audience->m_Num);
    f32 diff = target - m_ShownNum;
    if (diff != 0.0f) {
        f32 step = diff * 0.1f * pouch::g_PouchData->fieldTimeStep;
        bool passed;
        if (diff > 0.0f) {
            m_ShownNum += std::max(step, 0.1f);
            passed = target - m_ShownNum < 0.0f;
        } else {
            f32 down = step > -0.1f ? 0.1f : diff * -0.1f * pouch::g_PouchData->fieldTimeStep;
            m_ShownNum -= down;
            passed = target - m_ShownNum > 0.0f;
        }
        if (passed) {
            m_ShownNum = target;
        }
    }
    // The window slides in from the left with the window time.
    m_Offset = math::Vec3(IntplValue(-500.0f, -280.0f, math::MOVE_TYPE_DECEL, static_cast<s32>(m_WindowTime), 15,
                                     false),
                          -160.0f,
                          0.0f);
}

/** Draws the window with the size of the audience. It stays hidden until Mario has his first Crystal Star. */
void UIAudience::draw() {
    UIBase::draw();
    if (m_State != UI_STATE_READY) {
        return;
    }
    // Without a crystal star there is no star power and no audience window.
    if (pouch::g_PouchData->starStones == 0) {
        m_Glow->hide();
        return;
    }
    if (m_WindowVisible) {
        m_Glow->changeAnime("Command_Layout_Wdw_Audience_In", 0, 0, 0.0f);
        m_WindowTime += pouch::g_PouchData->fieldTimeStep;
        if (m_WindowTime > 15.0f) {
            m_WindowTime = 15.0f;
        }
    } else {
        m_Glow->changeAnime("Command_Layout_Wdw_Audience_Out", 0, 0, 0.0f);
        m_WindowTime -= pouch::g_PouchData->fieldTimeStep;
        if (m_WindowTime < 0.0f) {
            m_WindowTime = 0.0f;
        }
    }
    static_cast<UILayer*>(m_Glow)->setText("Battle_Audience", static_cast<s32>(m_ShownNum), m_NumText, 0x100,
                                           "Txt_Num_Audience", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
    static_cast<UILayer*>(m_Glow)->setText("Battle_Audience", static_cast<s32>(m_ShownNum), m_NumThickText, 0x100,
                                           "Txt_Num_Audience_Thickness", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
    m_Glow->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Glow->show();
}

/** Shows the window. */
void UIAudience::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Glow->show();
}

/** Hides the window. */
void UIAudience::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Glow->hide();
}

/** Once the layouts are loaded, readies the object. */
void UIAudience::setup() {
    if (m_Glow->isReady()) {
        m_Glow->createLocator("Num_Audience");
        m_Glow->hide();
        m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        m_Glow->show();
        m_Glow->changeAnime("Command_Layout_Wdw_Audience_Out", 0, 0, 0.0f);
        m_Glow->changeAnime("Command_Layout_Audience_Glow_Off", 1, 0, 0.0f);
        m_Glow->setAnimeFrame(999.0f, 0);
        m_State = UI_STATE_READY;
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIAudience::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
