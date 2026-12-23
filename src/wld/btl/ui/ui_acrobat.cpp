// The timing tutor's mark over a unit (Acrobat_Icon).

#include "wld/btl/ui/ui.h"

#include "gfx/camera.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

UIAcrobat::~UIAcrobat() {}

/** Loads the mark that shows when to press the button for a Stylish move. */
void UIAcrobat::entry() {
    m_State = ACROBAT_UI_STATE_NONE;
    m_Icon = new UILayer(m_Manager);
    addChild(m_Icon);
    m_Icon->load("acrobat", "ui/battle", "Acrobat_Icon");
    UIBase::entry();
}

/** Frees the mark. */
void UIAcrobat::release() {
    UIBase::release();
    m_Icon = nullptr;
}

/** Readies the mark once it is loaded. */
void UIAcrobat::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

/**
 * The 1920x1080 layout position of the world point `world`, left in `pos` when the camera cannot project it.
 * Its screen vector sits above the caller's locals in the frame, as in main.
 */
static inline void GetScreenPos(math::Vec3* pos, const math::Vec3& world) {
    math::Vec3 screen(0.0f, 0.0f, 0.0f);
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        *pos = math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
    }
}

/** Shows the mark on the frames BattleAcrobatMain asks for it, over m_MarkPosition on the screen. */
void UIAcrobat::draw() {
    if (m_State == ACROBAT_UI_STATE_OPEN) {
        if (m_Show) {
            math::Vec3 world = m_MarkPosition * g_DispScale;
            math::Vec3 pos(0.0f, 0.0f, 0.0f);
            GetScreenPos(&pos, world);
            m_Icon->changeAnime("Acrobat_Icon_On", 0, 0, 0.0f);
            m_Icon->m_Position = math::Vec3(pos.get_x(), pos.get_y(), 60.0f);
            m_Icon->setAnimeSpeed(3.0f, 0);
            m_Icon->show();
        } else {
            m_Icon->hide();
        }
        m_Show = false;
    }
    UIBase::draw();
}

/** Does nothing: draw shows the mark on the frames it is asked for. */
void UIAcrobat::show() {}

/** Hides the mark. */
void UIAcrobat::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Icon->hide();
}

/** Once the layout is loaded, hides it and opens the mark. */
void UIAcrobat::setup() {
    if (m_Icon->isReady()) {
        m_Icon->hide();
        m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        m_State = ACROBAT_UI_STATE_OPEN;
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIAcrobat::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
