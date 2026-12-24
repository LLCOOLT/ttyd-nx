// The up and down marks of the status changes (wld::btl::ui::UIUpDown).

#include "wld/btl/ui/ui.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

/** UIUpDown::Mark::m_State: free, shown until its animation is over. */
static const s32 MARK_STATE_NONE = 0;
static const s32 MARK_STATE_SHOWN = 1;

UIUpDown::UIUpDown(Manager* manager) : UIBase(manager) {}

UIUpDown::~UIUpDown() {}

/** Loads a layer for each mark: the first MARK_UP_NUM up marks, the rest down marks. */
void UIUpDown::entry() {
    m_Mode = UI_STATE_NONE;
    for (s32 i = 0; i < MARK_NUM; i++) {
        Mark& mark = m_Marks[i];
        mark.m_Kind = UP_DOWN_KIND_NONE;
        mark.m_Layer = nullptr;
        mark.m_State = MARK_STATE_NONE;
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

/** Frees the marks. */
void UIUpDown::release() {
    UIBase::release();
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < MARK_NUM; i++) {
        m_Marks[i].m_Layer = nullptr;
    }
}

/** Sets the number of each shown mark, then draws the layers. */
void UIUpDown::draw() {
    if (m_Mode == UI_STATE_READY) {
        for (s32 i = 0; i < MARK_NUM; i++) {
            Mark& mark = m_Marks[i];
            if (mark.m_State == MARK_STATE_NONE) {
                continue;
            }
            // FAKE: branch weights, here and in the next test, for the order of the original's code.
            if (__builtin_expect_with_probability(mark.m_Kind == UP_DOWN_KIND_DEFENSE_UP ||
                                                      mark.m_Kind == UP_DOWN_KIND_DEFENSE_DOWN,
                                                  1, 0.55)) {
                mark.m_Layer->setText(mark.m_Label, mark.m_Value, m_TextBuffer, 0x100, "Txt_Num_Defense",
                                      TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                mark.m_Layer->setText(mark.m_Label, mark.m_Value, m_TextBuffer, 0x100, "Txt_Num_Defense_Thick",
                                      TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
            } else if (__builtin_expect_with_probability(mark.m_Kind == UP_DOWN_KIND_ATTACK_DOWN, 0, 0.8)) {
                mark.m_Layer->setText(mark.m_Label, mark.m_Value, m_TextBuffer, 0x100, "Txt_Num_Attack",
                                      TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                mark.m_Layer->setText(mark.m_Label, mark.m_Value, m_TextBuffer, 0x100, "Txt_Num_Attack_Thick",
                                      TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
            } else if (mark.m_Kind == UP_DOWN_KIND_ATTACK_UP) {
                mark.m_Layer->setText(mark.m_Label, mark.m_Value, m_TextBuffer, 0x100, "Txt_Num_Attack",
                                      TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                mark.m_Layer->setText(mark.m_Label, mark.m_Value, m_TextBuffer, 0x100, "Txt_Num_Attack_Thick",
                                      TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
            }
        }
    }
    UIBase::draw();
}

/** Shows `value` in a free up or down mark, as `kind` (UP_DOWN_KIND_*) asks, over (x, y, z) of the battle. */
void UIUpDown::entryMark(s32 kind, s32 value, f32 x, f32 y, f32 z) {
    s32 amount = value < 0 ? -value : value;
    f32 scale = g_DispScale;
    s32 no = -1;
    Mark* mark;
    const char* label;
    switch (kind) {
    case UP_DOWN_KIND_ATTACK_UP:
        for (s32 i = 0; i < MARK_UP_NUM; i++) {
            if (m_Marks[i].m_Kind == UP_DOWN_KIND_NONE) {
                no = i;
                break;
            }
        }
        if (no < 0) {
            return;
        }
        mark = &m_Marks[no];
        mark->m_Kind = UP_DOWN_KIND_ATTACK_UP;
        mark->m_Layer->changeAnime("Eff_PowerUp_Type_Attack", 0, 0, 0.0f);
        mark->m_Layer->changeAnime("Eff_PowerUp_IO", 1, 1, 0.0f);
        label = "Battle_Eff_PowerUp_Num";
        break;
    case UP_DOWN_KIND_DEFENSE_UP:
        for (s32 i = 0; i < MARK_UP_NUM; i++) {
            if (m_Marks[i].m_Kind == UP_DOWN_KIND_NONE) {
                no = i;
                break;
            }
        }
        if (no < 0) {
            return;
        }
        mark = &m_Marks[no];
        mark->m_Kind = UP_DOWN_KIND_DEFENSE_UP;
        mark->m_Layer->changeAnime("Eff_PowerUp_Type_Defense", 0, 0, 0.0f);
        mark->m_Layer->changeAnime("Eff_PowerUp_IO", 1, 1, 0.0f);
        label = "Battle_Eff_PowerUp_Num";
        break;
    case UP_DOWN_KIND_ATTACK_DOWN:
        for (s32 i = MARK_UP_NUM; i < MARK_NUM; i++) {
            if (m_Marks[i].m_Kind == UP_DOWN_KIND_NONE) {
                no = i;
                break;
            }
        }
        if (no < 0) {
            return;
        }
        mark = &m_Marks[no];
        mark->m_Kind = UP_DOWN_KIND_ATTACK_DOWN;
        mark->m_Layer->changeAnime("Eff_PowerDown_Type_Attack", 0, 0, 0.0f);
        mark->m_Layer->changeAnime("Eff_PowerDown_IO", 1, 1, 0.0f);
        label = "Battle_Eff_PowerDown_Num";
        break;
    case UP_DOWN_KIND_DEFENSE_DOWN:
        for (s32 i = MARK_UP_NUM; i < MARK_NUM; i++) {
            if (m_Marks[i].m_Kind == UP_DOWN_KIND_NONE) {
                no = i;
                break;
            }
        }
        if (no < 0) {
            return;
        }
        mark = &m_Marks[no];
        mark->m_Kind = UP_DOWN_KIND_DEFENSE_DOWN;
        mark->m_Layer->changeAnime("Eff_PowerDown_Type_Defense", 0, 0, 0.0f);
        mark->m_Layer->changeAnime("Eff_PowerDown_IO", 1, 1, 0.0f);
        label = "Battle_Eff_PowerDown_Num";
        break;
    default:
        return;
    }
    f32 posX = x * scale;
    f32 posY = y * scale;
    f32 posZ = z * scale;
    m_Marks[no].m_Label = label;
    m_Marks[no].m_Value = amount;
    mark->m_Pos = math::Vec3(posX, posY, posZ);
    math::Vec3 screen;
    math::Vec3 at(0.0f, 0.0f, 0.0f);
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, mark->m_Pos)) {
        at = math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
    }
    // The layer stands at depth 20, as the marks update moves.
    at.set_z(20.0f);
    mark->m_Layer->m_Position = at;
    mark->m_Layer->show();
    mark->m_State = MARK_STATE_SHOWN;
}

/** Once every mark's layer is loaded, hides them and starts following the units. */
void UIUpDown::setup() {
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < MARK_NUM; i++) {
        if (!m_Marks[i].m_Layer->isReady()) {
            return;
        }
    }
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < MARK_NUM; i++) {
        m_Marks[i].m_Layer->hide();
    }
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Ready = true;
    m_Mode = UI_STATE_READY;
}

/** Keeps the marks over their units, and hides each once its animation is over. */
void UIUpDown::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_Mode != UI_STATE_READY) {
        return;
    }
    math::Vec3 pos(0.0f, 0.0f, 20.0f);
    for (s32 i = 0; i < MARK_NUM; i++) {
        Mark& mark = m_Marks[i];
        if (static_cast<u32>(mark.m_Kind) > UP_DOWN_KIND_DEFENSE_DOWN) {
            continue;
        }
        if (mark.m_State == MARK_STATE_SHOWN && mark.m_Layer->isAnimeLooped(1)) {
            mark.m_Layer->hide();
            mark.m_State = MARK_STATE_NONE;
            mark.m_Kind = UP_DOWN_KIND_NONE;
        }
        math::Vec3 screen;
        math::Vec3 at(0.0f, 0.0f, 0.0f);
        if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, mark.m_Pos)) {
            at = math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
        }
        math::Vec3 tmp = pos;
        tmp.set_x(at.get_x());
        tmp.set_y(at.get_y());
        mark.m_Layer->m_Position = tmp;
    }
}

/** Shows the display. */
void UIUpDown::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
}

/** Hides the display. */
void UIUpDown::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIUpDown::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl

namespace fld {
namespace player {

// UNKNOWN: the source file. The function follows UIUpDown's code and g_MoveWork follows UIUpDown's vtable, so
// both are kept here; wld::fld::Manager::disposMap calls it.
MoveWork g_MoveWork;

/** Puts back the defaults of the movement values. */
void InitMoveWork() {
    g_MoveWork = MoveWork();
}

}  // namespace player
}  // namespace fld
}  // namespace wld
