// The battle UI (unit wld/btl/ui/ui_layer, 0x71006a4e38 onward): the Manager that keeps the UI
// objects, their base UIBase, and UIModel and UILayer.

#include "wld/btl/ui/ui.h"

#include "gfx/model_obj.h"
#include "gfx/srt.h"
#include "math/interp.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/os/os_Tick.h"
#include <cstddef>
#include <cstdio>
#include "fake.h"

#include "fade/fade.h"
#include "fs/manager.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/res/manager.h"
#include "wld/res/res_light.h"
#include "wld/res/res_model.h"
#include "wld/res/res_texture.h"
#include "snd/sound_signal.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/state.h"
#include "sys/time/manager.h"
#include "wld/btl/ui/ui_air_gauge.h"
#include "wld/btl/ui/ui_bakugame.h"
#include "wld/btl/ui/ui_button_down.h"
#include "wld/btl/ui/ui_caption.h"
#include "wld/btl/ui/ui_deka.h"
#include "wld/btl/ui/ui_gauge_timing.h"
#include "wld/btl/ui/ui_gauge_timing2.h"
#include "wld/btl/ui/ui_genki.h"
#include "wld/btl/ui/ui_keep_left.h"
#include "wld/btl/ui/ui_monosiri_target.h"
#include "wld/btl/ui/ui_muki.h"
#include "wld/btl/ui/ui_none.h"
#include "wld/btl/ui/ui_pendulum_crane_timing.h"
#include "wld/btl/ui/ui_power_gauge.h"
#include "wld/btl/ui/ui_power_gauge_lv2.h"
#include "wld/btl/ui/ui_repeat_dly.h"
#include "wld/btl/ui/ui_repeat_dly_lv.h"
#include "wld/btl/ui/ui_scissor.h"
#include "wld/btl/ui/ui_shot.h"
#include "wld/btl/ui/ui_shot_target.h"
#include "wld/btl/ui/ui_signal_timing.h"
#include "wld/btl/ui/ui_suki.h"
#include "wld/btl/ui/ui_timing_a.h"
#include "wld/btl/ui/ui_timing_wide.h"
#include "wld/btl/ui/ui_zubastar.h"
#include "wld/btl/ui/ui_guard.h"
#include "wld/btl/ui/ui_monosiri_view.h"
#include "wld/base/srt.h"

#include <cstring>

#include "fs/gfx_file.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/scissor_obj.h"
#include "gfx/scene_obj.h"
#include "msg/lms.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "msg/text_writer.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/gfx/gfx_Texture.h"
#include "ui/ui.h"
#include "wld/fld/item/data.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace ui {
namespace hud {
// The index of the icon called `name` in the HUD's icon archive (0x710096db60).
s32 IconGetIndex(const char* name, bool is3d);
}  // namespace hud
}  // namespace ui

namespace wld {
namespace btl {
namespace ui {

Manager::~Manager() {
    deleteUIs();
}

void Manager::deleteUIs() {
    if (!m_Created) {
        return;
    }
    m_UIs[UI_INDEX_NONE].reset();
    m_UIs[UI_INDEX_RING_COMMAND].reset();
    m_UIs[UI_INDEX_COMMAND_LIST].reset();
    m_UIs[UI_INDEX_AUDIENCE_ATTACK].reset();
    m_UIs[UI_INDEX_ENEMY_NAME].reset();
    m_UIs[UI_INDEX_ENEMY_HP].reset();
    m_UIs[UI_INDEX_STATUS_ICON].reset();
    m_UIs[UI_INDEX_AUDIENCE].reset();
    m_UIs[UI_INDEX_BREAK_SLOT].reset();
    m_UIs[UI_INDEX_STAR_POINT].reset();
    m_UIs[UI_INDEX_RESULT_STAR_POINT].reset();
    m_UIs[UI_INDEX_LEVEL_UP].reset();
    m_UIs[UI_INDEX_TIMING_A].reset();
    m_UIs[UI_INDEX_KEEP_LEFT].reset();
    m_UIs[UI_INDEX_MONOSIRI_TARGET].reset();
    m_UIs[UI_INDEX_GAUGE_TIMING].reset();
    m_UIs[UI_INDEX_REPEAT_DLY].reset();
    m_UIs[UI_INDEX_REPEAT_DLY_LV].reset();
    m_UIs[UI_INDEX_HELP_AC].reset();
    m_UIs[UI_INDEX_MONOSIRI_VIEW].reset();
    m_UIs[UI_INDEX_MESSAGE].reset();
    m_UIs[UI_INDEX_ELEMENT_AP].reset();
    m_UIs[UI_INDEX_GENKI].reset();
    m_UIs[UI_INDEX_DEKA].reset();
    m_UIs[UI_INDEX_BAKUGAME].reset();
    m_UIs[UI_INDEX_MUKI].reset();
    m_UIs[UI_INDEX_SCISSOR].reset();
    m_UIs[UI_INDEX_SUKI].reset();
    m_UIs[UI_INDEX_ZUBASTAR].reset();
    m_UIs[UI_INDEX_AC].reset();
    m_UIs[UI_INDEX_AC_EFFECT].reset();
    m_UIs[UI_INDEX_CAPTION].reset();
    m_UIs[UI_INDEX_SHOT_TARGET].reset();
    m_UIs[UI_INDEX_AIR_GAUGE].reset();
    m_UIs[UI_INDEX_SIGNAL_TIMING].reset();
    m_UIs[UI_INDEX_POWER_GAUGE].reset();
    m_UIs[UI_INDEX_SHOT].reset();
    m_UIs[UI_INDEX_PENDULUM_CRANE_TIMING].reset();
    m_UIs[UI_INDEX_POWER_GAUGE_LV2].reset();
    m_UIs[UI_INDEX_GAUGE_TIMING2].reset();
    m_UIs[UI_INDEX_BUTTON_DOWN].reset();
    m_UIs[UI_INDEX_TIMING_WIDE].reset();
    m_UIs[UI_INDEX_KEY_ASSIGN].reset();
    m_UIs[UI_INDEX_ACROBAT].reset();
    m_UIs[UI_INDEX_DAMAGE].reset();
    m_UIs[UI_INDEX_ARENA].reset();
    m_UIs[UI_INDEX_GUARD].reset();
    m_UIs[UI_INDEX_SCRIPT].reset();
    m_UIs[UI_INDEX_UP_DOWN].reset();
    m_Created = false;
}

template <>
UIAudience* Manager::getUI<UIAudience>() {
    return DynamicCast<UIAudience>(m_UIs[UI_INDEX_AUDIENCE].get());
}

template <>
UIBreakSlot* Manager::getUI<UIBreakSlot>() {
    return DynamicCast<UIBreakSlot>(m_UIs[UI_INDEX_BREAK_SLOT].get());
}

template <>
UIStarPoint* Manager::getUI<UIStarPoint>() {
    return DynamicCast<UIStarPoint>(m_UIs[UI_INDEX_STAR_POINT].get());
}

template <>
UIACEffect* Manager::getUI<UIACEffect>() {
    return DynamicCast<UIACEffect>(m_UIs[UI_INDEX_AC_EFFECT].get());
}

template <>
UIAcrobat* Manager::getUI<UIAcrobat>() {
    return DynamicCast<UIAcrobat>(m_UIs[UI_INDEX_ACROBAT].get());
}

template <>
UIRingCommand* Manager::getUI<UIRingCommand>() {
    return DynamicCast<UIRingCommand>(m_UIs[UI_INDEX_RING_COMMAND].get());
}

template <>
UICommandList* Manager::getUI<UICommandList>() {
    return DynamicCast<UICommandList>(m_UIs[UI_INDEX_COMMAND_LIST].get());
}

template <>
UIAudienceAttack* Manager::getUI<UIAudienceAttack>() {
    return DynamicCast<UIAudienceAttack>(m_UIs[UI_INDEX_AUDIENCE_ATTACK].get());
}

template <>
UIEnemyName* Manager::getUI<UIEnemyName>() {
    return DynamicCast<UIEnemyName>(m_UIs[UI_INDEX_ENEMY_NAME].get());
}

template <>
UIEnemyHP* Manager::getUI<UIEnemyHP>() {
    return DynamicCast<UIEnemyHP>(m_UIs[UI_INDEX_ENEMY_HP].get());
}

template <>
UIStatusIcon* Manager::getUI<UIStatusIcon>() {
    return DynamicCast<UIStatusIcon>(m_UIs[UI_INDEX_STATUS_ICON].get());
}

template <>
UIResultStarPoint* Manager::getUI<UIResultStarPoint>() {
    return DynamicCast<UIResultStarPoint>(m_UIs[UI_INDEX_RESULT_STAR_POINT].get());
}

template <>
UILevelUp* Manager::getUI<UILevelUp>() {
    return DynamicCast<UILevelUp>(m_UIs[UI_INDEX_LEVEL_UP].get());
}

template <>
UIHelpAC* Manager::getUI<UIHelpAC>() {
    return DynamicCast<UIHelpAC>(m_UIs[UI_INDEX_HELP_AC].get());
}

template <>
UIMonosiriView* Manager::getUI<UIMonosiriView>() {
    return DynamicCast<UIMonosiriView>(m_UIs[UI_INDEX_MONOSIRI_VIEW].get());
}

template <>
UIElementAP* Manager::getUI<UIElementAP>() {
    return DynamicCast<UIElementAP>(m_UIs[UI_INDEX_ELEMENT_AP].get());
}

template <>
UIKeyAssign* Manager::getUI<UIKeyAssign>() {
    return DynamicCast<UIKeyAssign>(m_UIs[UI_INDEX_KEY_ASSIGN].get());
}

template <>
UIArena* Manager::getUI<UIArena>() {
    return DynamicCast<UIArena>(m_UIs[UI_INDEX_ARENA].get());
}

template <>
UIGuard* Manager::getUI<UIGuard>() {
    return DynamicCast<UIGuard>(m_UIs[UI_INDEX_GUARD].get());
}

using pouch::g_PouchData;

// 0x71006a4e38
Manager::Manager() : m_UIs(UI_COUNT), m_Created(false) {
    for (s32 i = 0; i < WORK_COUNT; i++) {
        Work& work = m_Works[i];
        for (s32 j = 0; j < 4; j++) {
            work.m_Values[j].m_Type = wld::btl::unit::UNITWORK_INT;
            work.m_Values[j].m_Value = 0;
        }
        memset(work.m_Data2, 0, sizeof(work.m_Data2));
    }
    m_EntryStep = -1;
    m_EntryState = 0;
}

// Copies `text` into announcement `work`. Out of line: the turn sequence's rule message works the
// text's address out after the work is cleared.
void SetAnnounceText(Manager::Work& work, const char* text) {
    strcpy(work.m_Message.m_Text, text);
}

// 0x71006a577c
void Manager::createUIs() {
    if (m_Created) {
        return;
    }
    clearWork();
    m_UIs[UI_INDEX_NONE].reset(new UINone(this));
    m_UIs[UI_INDEX_RING_COMMAND].reset(new UIRingCommand(this));
    m_UIs[UI_INDEX_COMMAND_LIST].reset(new UICommandList(this));
    m_UIs[UI_INDEX_AUDIENCE_ATTACK].reset(new UIAudienceAttack(this));
    m_UIs[UI_INDEX_ENEMY_NAME].reset(new UIEnemyName(this));
    m_UIs[UI_INDEX_ENEMY_HP].reset(new UIEnemyHP(this));
    m_UIs[UI_INDEX_STATUS_ICON].reset(new UIStatusIcon(this));
    m_UIs[UI_INDEX_AUDIENCE].reset(new UIAudience(this));
    m_UIs[UI_INDEX_BREAK_SLOT].reset(new UIBreakSlot(this));
    m_UIs[UI_INDEX_STAR_POINT].reset(new UIStarPoint(this));
    m_UIs[UI_INDEX_RESULT_STAR_POINT].reset(new UIResultStarPoint(this));
    m_UIs[UI_INDEX_LEVEL_UP].reset(new UILevelUp(this));
    m_UIs[UI_INDEX_TIMING_A].reset(new UITimingA(this));
    m_UIs[UI_INDEX_KEEP_LEFT].reset(new UIKeepLeft(this));
    m_UIs[UI_INDEX_MONOSIRI_TARGET].reset(new UIMonosiriTarget(this));
    m_UIs[UI_INDEX_GAUGE_TIMING].reset(new UIGaugeTiming(this));
    m_UIs[UI_INDEX_REPEAT_DLY].reset(new UIRepeatDly(this));
    m_UIs[UI_INDEX_REPEAT_DLY_LV].reset(new UIRepeatDlyLv(this));
    m_UIs[UI_INDEX_HELP_AC].reset(new UIHelpAC(this));
    m_UIs[UI_INDEX_MONOSIRI_VIEW].reset(new UIMonosiriView(this));
    m_UIs[UI_INDEX_MESSAGE].reset(new UIMessage(this));
    m_UIs[UI_INDEX_ELEMENT_AP].reset(new UIElementAP(this));
    m_UIs[UI_INDEX_GENKI].reset(new UIGenki(this));
    m_UIs[UI_INDEX_DEKA].reset(new UIDeka(this));
    m_UIs[UI_INDEX_BAKUGAME].reset(new UIBakugame(this));
    m_UIs[UI_INDEX_MUKI].reset(new UIMuki(this));
    m_UIs[UI_INDEX_SCISSOR].reset(new UIScissor(this));
    m_UIs[UI_INDEX_SUKI].reset(new UISuki(this));
    m_UIs[UI_INDEX_ZUBASTAR].reset(new UIZubastar(this));
    m_UIs[UI_INDEX_AC].reset(new UIAC(this));
    m_UIs[UI_INDEX_AC_EFFECT].reset(new UIACEffect(this));
    m_UIs[UI_INDEX_CAPTION].reset(new UICaption(this));
    m_UIs[UI_INDEX_SHOT_TARGET].reset(new UIShotTarget(this));
    m_UIs[UI_INDEX_AIR_GAUGE].reset(new UIAirGauge(this));
    m_UIs[UI_INDEX_SIGNAL_TIMING].reset(new UISignalTiming(this));
    m_UIs[UI_INDEX_POWER_GAUGE].reset(new UIPowerGauge(this));
    m_UIs[UI_INDEX_SHOT].reset(new UIShot(this));
    m_UIs[UI_INDEX_PENDULUM_CRANE_TIMING].reset(new UIPendulumCraneTiming(this));
    m_UIs[UI_INDEX_POWER_GAUGE_LV2].reset(new UIPowerGaugeLv2(this));
    m_UIs[UI_INDEX_GAUGE_TIMING2].reset(new UIGaugeTiming2(this));
    m_UIs[UI_INDEX_BUTTON_DOWN].reset(new UIButtonDown(this));
    m_UIs[UI_INDEX_TIMING_WIDE].reset(new UITimingWide(this));
    m_UIs[UI_INDEX_KEY_ASSIGN].reset(new UIKeyAssign(this));
    m_UIs[UI_INDEX_ACROBAT].reset(new UIAcrobat(this));
    m_UIs[UI_INDEX_DAMAGE].reset(new UIDamage(this));
    m_UIs[UI_INDEX_ARENA].reset(new UIArena(this));
    m_UIs[UI_INDEX_GUARD].reset(new UIGuard(this));
    m_UIs[UI_INDEX_SCRIPT].reset(new UIScript(this));
    m_UIs[UI_INDEX_UP_DOWN].reset(new UIUpDown(this));
    m_Created = true;
}

// 0x71006a70c0
void Manager::clearWork() {
    for (s32 i = 0; i < WORK_COUNT; i++) {
        Work& work = m_Works[i];
        work.m_Place.m_X = 0;
        work.m_Place.m_Y = 0;
        work.m_Place.m_Window = 0;
        for (s32 j = 0; j < 4; j++) {
            work.m_Values[j].m_Type = wld::btl::unit::UNITWORK_INT;
            work.m_Values[j].m_Value = 0;
        }
        memset(work.m_Data, 0, sizeof(work.m_Data));
    }
    m_EntryStep = -1;
    m_EntryState = 0;
}

// The objects update() enters one after another at the start of the battle (0x7100d32840).
static const u32 s_EntryOrder[13] = {
    UI_INDEX_TIMING_A, UI_INDEX_KEEP_LEFT, UI_INDEX_ELEMENT_AP, UI_INDEX_HELP_AC, UI_INDEX_MESSAGE,
    UI_INDEX_ENEMY_HP, UI_INDEX_ENEMY_NAME, UI_INDEX_KEY_ASSIGN, UI_INDEX_RING_COMMAND, UI_INDEX_COMMAND_LIST,
    UI_INDEX_AUDIENCE_ATTACK, UI_INDEX_STATUS_ICON, UI_INDEX_UP_DOWN,
};
// FIXME: the battle's set-up step (BattleWork::m_SeqInit) in which the entries run; its name
// is not known.
static const s32 SEQ_INIT_UI_ENTRY = 0x1000005;

// 0x71006a8e90
void Manager::update() {
    for (std::vector<std::unique_ptr<UIBase> >::iterator it = m_UIs.begin(), end = m_UIs.end(); it != end; ++it) {
        if (*it != nullptr && (*it)->isEntried()) {
            (*it)->update();
        }
    }
    if (g_PouchData->gameoverNoCheck && g_BattleWork->m_SeqInit == SEQ_INIT_UI_ENTRY && m_EntryStep >= 0) {
        if (m_EntryState == 0) {
            m_UIs[s_EntryOrder[m_EntryStep]]->entry();
            m_EntryState++;
        } else if (m_EntryState == 1) {
            if (m_UIs[s_EntryOrder[m_EntryStep]]->isReady()) {
                m_EntryState = 0;
                m_EntryStep = m_EntryStep > 11 ? -1 : m_EntryStep + 1;
            }
        }
    }
}

void Manager::entry() {
    clearWork();
    getUI<UIAudience>()->entry();
    getUI<UIBreakSlot>()->entry();
    getUI<UIStarPoint>()->entry();
    getUI<UIAC>()->entry();
    getUI<UIACEffect>()->entry();
    getUI<UIAcrobat>()->entry();
    DynamicCast<UIDamage>(m_UIs[UI_INDEX_DAMAGE].get())->entry();
    DynamicCast<UIScript>(m_UIs[UI_INDEX_SCRIPT].get())->entry();
    m_EntryStep = 0;
    m_EntryState = 0;
}

// 0x71006a7a2c
void Manager::release() {
    getUI<UIRingCommand>()->release();
    getUI<UICommandList>()->release();
    getUI<UIAudienceAttack>()->release();
    getUI<UIEnemyName>()->release();
    getUI<UIEnemyHP>()->release();
    getUI<UIStatusIcon>()->release();
    getUI<UIAudience>()->release();
    getUI<UIBreakSlot>()->release();
    getUI<UIStarPoint>()->release();
    getUI<UIResultStarPoint>()->release();
    getUI<UILevelUp>()->release();
    getUI<UITimingA>()->release();
    getUI<UIKeepLeft>()->release();
    getUI<UIMonosiriTarget>()->release();
    getUI<UIGaugeTiming>()->release();
    getUI<UIRepeatDly>()->release();
    getUI<UIRepeatDlyLv>()->release();
    getUI<UIHelpAC>()->release();
    getUI<UIMonosiriView>()->release();
    getUI<UIMessage>()->release();
    getUI<UIElementAP>()->release();
    getUI<UIGenki>()->release();
    getUI<UIDeka>()->release();
    getUI<UIBakugame>()->release();
    getUI<UIMuki>()->release();
    getUI<UIScissor>()->release();
    getUI<UISuki>()->release();
    getUI<UIZubastar>()->release();
    getUI<UIAC>()->release();
    getUI<UIACEffect>()->release();
    getUI<UIShotTarget>()->release();
    getUI<UIAirGauge>()->release();
    getUI<UISignalTiming>()->release();
    getUI<UIPowerGauge>()->release();
    getUI<UIShot>()->release();
    getUI<UIPendulumCraneTiming>()->release();
    getUI<UIPowerGaugeLv2>()->release();
    getUI<UIGaugeTiming2>()->release();
    getUI<UIButtonDown>()->release();
    getUI<UITimingWide>()->release();
    getUI<UIKeyAssign>()->release();
    getUI<UIAcrobat>()->release();
    DynamicCast<UIDamage>(m_UIs[UI_INDEX_DAMAGE].get())->release();
    getUI<UIArena>()->release();
    getUI<UIGuard>()->release();
    DynamicCast<UIScript>(m_UIs[UI_INDEX_SCRIPT].get())->release();
    getUI<UIUpDown>()->release();
    m_EntryStep = -1;
}

bool Manager::isReady() {
    return getUI<UIAudience>()->isReady() && getUI<UIBreakSlot>()->isReady() && getUI<UIStarPoint>()->isReady() &&
           getUI<UIAC>()->isReady() && getUI<UIACEffect>()->isReady() && getUI<UIAcrobat>()->isReady() &&
           DynamicCast<UIDamage>(m_UIs[UI_INDEX_DAMAGE].get())->isReady() &&
           DynamicCast<UIScript>(m_UIs[UI_INDEX_SCRIPT].get())->isReady();
}

// 0x71006a91ac
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) UIBase::UIBase(Manager* manager)
    : HandlePtr(HANDLE_TYPE_WORLD),
      m_Manager(manager),
      m_Entried(false),
      m_Ready(false),
      m_Visible(false),
      m_DeleteRequested(false),
      m_Scale(1.0f, 1.0f, 1.0f),
      m_Scale2(1.0f, 1.0f, 1.0f),
      m_FixAngle(false),
      m_TargetAngleY(0.0f),
      m_AngleY(0.0f),
      m_ParentScale(1.0f, 1.0f, 1.0f),
      m_MoveType(0),
      m_MoveFrame(0.0f),
      m_MoveFrames(0.0f),
      m_MoveState(MOVE_STATE_NONE),
      m_Name{} {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    const math::Mtx43& id1 = math::Mtx43::Identity();
    m_Matrix._m.val[0] = id1._m.val[0];
    m_Matrix._m.val[1] = id1._m.val[1];
    m_Matrix._m.val[2] = id1._m.val[2];
    m_Matrix._m.val[3] = id1._m.val[3];
    const math::Mtx43& id2 = math::Mtx43::Identity();
    nn::util::MatrixRowMajor4x3fType* unk150 = reinterpret_cast<nn::util::MatrixRowMajor4x3fType*>(pad_150);
    unk150->_m.val[0] = id2._m.val[0];
    unk150->_m.val[1] = id2._m.val[1];
    unk150->_m.val[2] = id2._m.val[2];
    unk150->_m.val[3] = id2._m.val[3];
}

// 0x71006a942c
UIBase::~UIBase() {
    UIBase::release();
}

// 0x71006a98f8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void UIBase::removeChild(UIBase* child) {
    m_Children.remove(child);
}

const UIType* UIBase::getType() {
    return GetStaticType();
}

void UIBase::entry() {
    if (!m_Entried) {
        m_Entried = true;
    }
}

void UIBase::release() {
    if (m_Entried) {
        while (!m_Children.empty()) {
            UIBase* child = m_Children.back();
            m_Children.pop_back();
            delete child;
        }
        m_DeleteRequested = false;
        m_Entried = false;
        m_Ready = false;
    }
}

void UIBase::addChild(UIBase* child) {
    child->entry();
    m_Children.push_back(child);
}

void UIBase::requestDelete() {
    m_DeleteRequested = true;
}

void UIBase::update() {
    if (m_MoveState == MOVE_STATE_SHOW && m_MoveFrame == 0.0f) {
        show();
    }
    if (isShow() && (m_MoveState == MOVE_STATE_SHOW || m_MoveState == MOVE_STATE_HIDE ||
                     m_MoveState == MOVE_STATE_MOVE)) {
        if (m_MoveFrame >= m_MoveFrames) {
            switch (m_MoveState) {
            case MOVE_STATE_MOVE:
            case MOVE_STATE_SHOW:
                m_MoveState = MOVE_STATE_SHOWN;
                break;
            case MOVE_STATE_HIDE:
                hide();
                m_MoveState = MOVE_STATE_NONE;
                break;
            }
        }
        m_MoveOffset.set_x(intplGetValue(m_MoveType, m_MoveFrom.get_x(), m_MoveTo.get_x(), m_MoveFrame, m_MoveFrames));
        m_MoveOffset.set_y(intplGetValue(m_MoveType, m_MoveFrom.get_y(), m_MoveTo.get_y(), m_MoveFrame, m_MoveFrames));
        m_MoveOffset.set_z(intplGetValue(m_MoveType, m_MoveFrom.get_z(), m_MoveTo.get_z(), m_MoveFrame, m_MoveFrames));
        // The timer under the root.
        m_MoveFrame += sys::time::g_TimeManager->m_Timers[1].m_Rate;
        if (m_MoveFrame > m_MoveFrames) {
            m_MoveFrame = m_MoveFrames;
        }
    }
    for (UIBase* child : m_Children) {
        child->update();
    }
}

void UIBase::draw() {
    for (UIBase* child : m_Children) {
        child->m_ParentPosition = m_Position + m_MoveOffset;
        child->m_ParentRotate = m_Rotate;
        child->m_ParentScale = m_Scale;
    }
    for (UIBase* child : m_Children) {
        child->draw();
    }
}

bool UIBase::isEntried() {
    return m_Entried;
}

bool UIBase::isReady() {
    return m_Ready;
}

bool UIBase::isDeleteRequested() {
    return m_DeleteRequested;
}

void UIBase::show() {
    m_Visible = true;
}

void UIBase::hide() {
    m_Visible = false;
}

bool UIBase::isShow() {
    return m_Visible;
}

bool UIModel::isReady() {
    return m_Ready;
}

UIModel::~UIModel() {
    release();
}

void UIModel::entry() {
    m_TargetAngleY = 180.0f;
    m_AngleY = 180.0f;
    for (s32 i = 0; i < ANIME_SLOT_COUNT; i++) {
        m_AnimeNames[i][0] = '\0';
    }
    UIBase::entry();
}

void UIModel::deleteAnime(s32 ch) {
    s32 index = getAnimeIndex(ch);
    m_AnimeNames[index][0] = '\0';
    if (m_ModelCreated) {
        m_Model->destroyAnime(index);
    }
}

// 0x71006a9cac
void UIModel::release() {
    if (m_Model.get() != nullptr) {
        // The light's animation leaves the scene's light group first.
        if (m_AnimeRes.get() != nullptr) {
            // FIXME: the light group of the model's scene (Model + 0xe8, + 0x620).
            auto* scene = m_Model->m_Scene;
            gfx::models::DefaultObj* obj = m_Model->getCurrentObj();
            gfx::LightGroup* lights = scene->m_LightGroup;
            if (lights != nullptr) {
                lights->removeLightAnim(obj);
            }
        }
        m_Model->destroy();
        m_Model = gfx::Handle<base::Model>();
    }
    if (m_ModelRes.get() != nullptr) {
        res::ReleaseHandle(res::g_ResManager, res::ResHandle(m_ModelRes.get()));
    }
    if (m_TextureRes.get() != nullptr) {
        res::ReleaseHandle(res::g_ResManager, res::ResHandle(m_TextureRes.get()));
    }
    UIBase::release();
    m_Model = gfx::Handle<base::Model>();
    m_ModelRes.reset();
    m_AnimeRes.reset();
    m_TextureRes.reset();
}

// 0x71006a9fe4
void UIModel::update() {
    UIBase::update();
    if (m_LoadState == 1) {
        createModel();
    }
    if (m_BlendFrames > 0.0f) {
        if (m_BlendFrame == m_BlendFrames) {
            m_BlendFrames = 0.0f;
        } else {
            f32 frame = m_BlendFrame + sys::time::g_TimeManager->m_Timers[1].m_Rate;
            if (frame > m_BlendFrames) {
                frame = m_BlendFrames;
            }
            m_BlendFrame = frame;
            if (m_ModelCreated) {
                f32 rate = frame / m_BlendFrames;
                base::Model* model = m_Model.get();
                s32 index = m_DefaultAnimeIndex;
                gfx::ModelAnimSet* set = model->getObj()->m_AnimSet;
                if (set->m_Anims[index] != nullptr) {
                    set->m_Alphas[index] = rate;
                }
                model = m_Model.get();
                s32 other = 1 - m_DefaultAnimeIndex;
                set = model->getObj()->m_AnimSet;
                if (set->m_Anims[other] != nullptr) {
                    set->m_Alphas[other] = 1.0f - rate;
                }
            }

        }
    }
}

// 0x71006aa120
void UIModel::draw() {
    UIBase::draw();
    if (!m_ModelCreated) {
        return;
    }
    base::Model* model = m_Model.get();
    if (!isShow()) {
        model->m_Visible = false;
        return;
    }
    base::Srt& srt = model->getSrt();
    if (m_FixAngle) {
        srt.setWorldMatrix(m_Matrix);
        srt.m_KeepMatrix = true;
    } else {
        auto wrapAngle = [](f32 a) {
            f32 r = std::fmodf(a, 360.0f);
            return std::fmodf(r + 360.0f, 360.0f);
        };
        f32 cur = wrapAngle(m_AngleY);
        f32 target = wrapAngle(m_TargetAngleY);
        f32 diff = target - cur;
        if (std::fabsf(diff) >= 180.0f) {
            target += (diff < 0.0f) ? 360.0f : -360.0f;
        }
        m_AngleY = wrapAngle(m_AngleY + (target - cur) * 0.25f);

        f32 rotX = wrapAngle(m_Rotate.get_x() + m_Rotate2.get_x());
        f32 rotZ = wrapAngle(m_Rotate.get_z() + m_Rotate2.get_z());
        f32 rotY = wrapAngle(m_Rotate.get_y() + m_Rotate2.get_y() - m_TargetAngleY + 180.0f);

        srt.m_Pos->set(m_Position + m_MoveOffset + m_ParentPosition);
        math::Vec3 scale;
        scale.set_x(m_Scale.get_x() * m_Scale2.get_x() * m_ParentScale.get_x());
        scale.set_y(m_Scale.get_y() * m_Scale2.get_y() * m_ParentScale.get_y());
        scale.set_z(m_Scale.get_z() * m_Scale2.get_z() * m_ParentScale.get_z());
        srt.m_Scale->set(scale);
        srt.m_Rotate1->set(math::Vec3(rotX, rotY, rotZ));
        srt.m_RotateOffset->set(m_RotatePivot);
    }
    if (!m_Is2D && m_ClipEnabled) {
        const gfx::cam::Viewproj* vp = ::g_Wld->m_GfxObj->getCamera3d();
        const float32x4x4_t& view = vp->m_ViewMtx._m;
        float32x4_t p = vld1q_f32(reinterpret_cast<const float*>(&srt.m_WorldMatrix._m.val[3]));
        f32 z = view.val[0][2] * p[0] + view.val[1][2] * p[1] + view.val[2][2] * p[2] + view.val[3][2];
        if (z < m_ClipDepth - 5.0f) {
            m_Clipped = false;
        } else if (z >= m_ClipDepth) {
            m_Clipped = true;
        }
    }
    model->m_Visible = !m_Clipped && !m_Hidden;
}

// Gives `obj` the light animation of `light` when the scene has a light group.
static inline void AddLightAnim(gfx::SceneObj* scene, gfx::models::DefaultObj* obj, res::ResLight* light) {
    if (gfx::LightGroup* lights = scene->m_LightGroup) {
        lights->addLightAnim(obj, reinterpret_cast<gfx::LightSetting*>(light->m_File));
    }
}

// 0x71006ac9c4
void UIModel::createModel() {
    if (m_ModelRes.get() == nullptr || !m_ModelRes.get()->isLoaded()) {
        return;
    }
    if (m_AnimeRes.get() != nullptr && !m_AnimeRes.get()->isLoaded()) {
        return;
    }
    if (m_TextureRes.get() != nullptr && !m_TextureRes.get()->isLoaded()) {
        return;
    }
    BattleWork* battle = g_BattleWork;
    if (battle->m_ModelSetupCount >= 100) {
        return;
    }
    nn::os::Tick elapsed = {nn::os::GetSystemTick().m_Value - unit::g_FrameStartTick.m_Value};
    if (nn::os::ConvertToTimeSpan(elapsed).m_NanoSeconds >= 10000000) {
        return;
    }
    battle->m_ModelSetupCount++;

    gfx::SceneObj* scene = m_Scene;
    base::Model* model = new base::Model(scene);
    scene->addUpdateObj(model);
    char* name = m_Name;
    {
        // FAKE: `m_Model = gfx::Handle<base::Model>(model)` with the serial, index and type copied as
        // one 16-byte block and the object after it (as SlitModelCtrl's SetModelHandle; FAKES.md):
        // main sets the null handle's serial before its object.
        gfx::Handle<base::Model> handle(model);
        std::memcpy(&m_Model.m_Serial, &handle.m_Serial,
                    offsetof(util::HandleBase, m_Object) - offsetof(util::HandleBase, m_Serial));
        m_Model.m_Object = handle.m_Object;
    }
    // addObj's option passed as an 8-byte aligned local (main stores the 2 at x29+0x18 early).
    alignas(8) s32 option = 2;
    s32 hasTexture = 0;
    if (m_TextureRes.get() != nullptr) {
        hasTexture = 1;
        // FAKE (FAKES.md): main sets the flag with a branch, ours would select it with cset.
        FAKE_VALUE(hasTexture);
    }
    m_Model.get()->addObj(name, m_ModelRes.getAs<res::ResModel>(), hasTexture, option);
    m_Model->m_CurrentObj = 0;

    if (m_AnimeRes.get() != nullptr) {
        res::ResLight* light = m_AnimeRes.getAs<res::ResLight>();
        light->m_File->m_RefCount++;
        gfx::SceneObj* lscene = m_Model->m_Scene;
        gfx::models::DefaultObj* obj = m_Model->getCurrentObj();
        AddLightAnim(lscene, obj, m_AnimeRes.getAs<res::ResLight>());
    }

    if (m_TextureRes.get() != nullptr) {
        gfx::models::DefaultObj* obj = m_Model->getCurrentObj();
        obj->setTextureFile(0, nn::gfx::ResTextureFile::ResCast(m_TextureRes.getAs<res::ResTexture>()->m_File->getData()));
    }

    gfx::SrtOrderRotateVec3* rotate = m_Model->getSrt().m_Rotate1;
    if (rotate->m_AxisOrder != 3) {
        rotate->m_AxisOrder = 3;
        *rotate->m_OwnerDirty = true;
    }
    m_Model->getSrt().m_Pos->set(math::Vec3(0.0f, -1000.0f, 0.0f));
    m_Model->getSrt().update();
    m_Model->m_Visible = false;
    m_ModelCreated = true;
    if (m_FollowCamera) {
        m_Model->getCurrentObj()->m_CastShadow = false;
        m_Model->getCurrentObj()->m_CastOmniShadow = false;
        m_Model->getCurrentObj()->m_CastStencilShadow = false;
    }
    disableSoundSignal();
    m_Ready = true;
    m_LoadState = 2;
}

// The scene object of pair `index` of the world's cameras and scenes: m_Scenes is read as ten
// 0x20-byte camera/scene pairs (index 8: the battle's 2D scene; inlined into the loads).
static inline gfx::SceneObj* SceneOf(u32 index) {
    struct CameraScene {
        gfx::Camera* m_Camera;
        gfx::SceneObj* m_Scene;
        u8 pad_10[0x20 - 0x10];
    };
    return reinterpret_cast<CameraScene*>(::g_Wld->m_GfxObj->m_Scenes)[index].m_Scene;
}

// 0x71006aa790
// 0x71006aa790
// FAKE: noinline (docs/FAKES.md): main calls it out of line from UILayer::load.
__attribute__((noinline)) void UIModel::loadLayout(const char* name, const char* folder, const char* layout) {
    strcpy(m_Name, name != nullptr ? name : layout);
    m_SceneIndex = 8;
    res::PushCategory(1);
    char path[0x80];
    sprintf(path, "contents:/%s/%s.bfres", folder, layout);
    m_ModelRes = res::g_ResManager->load<res::ResModel>(path);
    res::g_ResManager->popCategory();
    struct CameraScene {
        gfx::Camera* m_Camera;
        gfx::SceneObj* m_Scene;
        u8 pad_10[0x20 - 0x10];
    };
    m_Scene = reinterpret_cast<CameraScene*>(::g_Wld->m_GfxObj->m_Scenes)[static_cast<u32>(m_SceneIndex)].m_Scene;
    m_Is2D = true;
    m_LoadState = 1;
}

// 0x71006aa8f4
// FAKE: noinline (docs/FAKES.md): main calls it out of line from UILayer::loadFront.
__attribute__((noinline)) void UIModel::loadFront(const char* name, const char* folder, const char* model) {
    strcpy(m_Name, name != nullptr ? name : model);
    m_SceneIndex = 3;
    res::PushCategory(5);
    char path[0x80];
    sprintf(path, "contents:/%s/%s.bfres", folder, model);
    m_ModelRes = res::g_ResManager->load<res::ResModel>(path);
    res::g_ResManager->popCategory();
    // In front of everything: the fade scene.
    m_Scene = fade::g_Manager->m_Scene;
    m_Is2D = true;
    m_LoadState = 1;
}

// 0x71006aaa50
void UIModel::load(const char* name, const char* folder, const char* model) {
    strcpy(m_Name, name != nullptr ? name : model);
    m_SceneIndex = 5;
    res::PushCategory(1);
    char path[0x80];
    sprintf(path, "contents:/%s/%s.bfres", folder, model);
    m_ModelRes = res::g_ResManager->load<res::ResModel>(path);
    snprintf(path, sizeof(path), "contents:/%s/%s.light.bfres", folder, model);
    if (fs::g_Manager->exists(path)) {
        m_AnimeRes = res::g_ResManager->load<res::ResLight>(path);
    }
    res::g_ResManager->popCategory();
    struct CameraScene {
        gfx::Camera* m_Camera;
        gfx::SceneObj* m_Scene;
        u8 pad_10[0x20 - 0x10];
    };
    CameraScene* scenes = reinterpret_cast<CameraScene*>(::g_Wld->m_GfxObj->m_Scenes);
    m_Scene = scenes[static_cast<u32>(m_SceneIndex)].m_Scene;
    m_LoadState = 1;
}

// 0x71006aac10
void UIModel::changeAnime(const char* anime, s32 ch, s32 mode, f32 frame) {
    s32 index = getAnimeIndex(ch);
    if ((mode & 1) == 0 && strcmp(anime, m_AnimeNames[index]) == 0) {
        return;
    }
    if (frame > 0.0f && index <= 1) {
        m_BlendFrame = 0.0f;
        m_BlendFrames = frame;
        index = 1 - m_DefaultAnimeIndex;
        m_DefaultAnimeIndex = index;
    }
    strcpy(m_AnimeNames[index], anime);
    if (m_ModelCreated) {
        m_Model->changeAnime(anime, index, 0);
        if (m_BlendFrames > 0.0f) {
            gfx::ModelAnimSet* set = m_Model->getObj()->m_AnimSet;
            if (set->m_Anims[index] != nullptr) {
                set->m_Alphas[index] = 0.0f;
            }
        }
    }
}

// 0x71006aad8c
bool UIModel::isAnimeLooped(s32 ch) {
    if (m_ModelCreated) {
        gfx::ModelAnim* anim = getAnime(getAnimeIndex(ch));
        if (anim != nullptr) {
            f32 frame = anim->m_FrameCtrl != nullptr ? anim->m_FrameCtrl->m_Frame : 0.0f;
            // FAKE: value barriers on anim (docs/FAKES.md): main reloads m_FrameCtrl for the end frame and for
            // isEnd() (no GVN merge), so isEnd's null test stays.
            FAKE_VALUE(anim);
            f32 end = anim->m_FrameCtrl != nullptr ? anim->m_FrameCtrl->m_EndFrame : 0.0f;
            if (frame >= end) {
                return true;
            }
            FAKE_VALUE(anim);
            return anim->isEnd();
        }
    }
    return true;
}

bool UIModel::isAnimeLoopTiming(s32 ch) {
    if (m_ModelCreated) {
        gfx::ModelAnim* anim = getAnime(getAnimeIndex(ch));
        if (anim != nullptr) {
            return anim->m_IsLooped;
        }
    }
    return true;
}

void UIModel::setAnimeSpeed(f32 speed, s32 ch) {
    if (m_ModelCreated) {
        gfx::ModelAnim* anim = getAnime(getAnimeIndex(ch));
        if (anim != nullptr) {
            anim->m_Speed = speed;
        }
    }
}

void UIModel::setAnimeFrame(f32 frame, s32 ch) {
    if (m_ModelCreated) {
        s32 index = getAnimeIndex(ch);
        m_Model->setAnimeFrame(frame, index);
    }
}

f32 UIModel::getAnimeFrame(s32 ch) {
    if (m_ModelCreated) {
        gfx::ModelAnim* anim = getAnime(getAnimeIndex(ch));
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            return anim->m_FrameCtrl->m_Frame;
        }
    }
    return 0.0f;
}

f32 UIModel::getAnimeEndFrame(s32 ch) {
    if (m_ModelCreated) {
        gfx::ModelAnim* anim = getAnime(getAnimeIndex(ch));
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            return anim->m_FrameCtrl->m_EndFrame;
        }
    }
    return 0.0f;
}

void UIModel::setAnimeAlpha(f32 alpha, s32 ch) {
    if (m_ModelCreated) {
        s32 index = getAnimeIndex(ch);
        gfx::ModelAnimSet* set = m_Model->getObj()->m_AnimSet;
        if (set->m_Anims[index] != nullptr) {
            set->m_Alphas[index] = alpha;
        }
    }
}

const char* UIModel::getAnimeName(s32 ch) {
    s32 index = getAnimeIndex(ch);
    if (!m_ModelCreated) {
        return "";
    }
    return m_AnimeNames[index];
}

gfx::lct::Locator* UIModel::createLocator(const char* name) {
    if (!m_ModelCreated) {
        return nullptr;
    }
    return m_Model->getObj()->m_Locators->find(name);
}

// 0x71006ab0d0
void UIModel::setDefaultRotateOrder() {
    if (m_ModelCreated) {
        gfx::SrtOrderRotateVec3* rotate = m_Model->getSrt().m_Rotate1;
        if (rotate->m_AxisOrder != 3) {
            rotate->m_AxisOrder = 3;
            *rotate->m_OwnerDirty = true;
        }
    }
}

// The g3d model whose bones `locator` follows.
static nn::g3d::ModelObj* G3dModelOf(const gfx::lct::Locator* locator) {
    return static_cast<nn::g3d::ModelObj*>(locator->m_Manager->m_Model->getG3dModel());
}

// 0x71006ab2ec
bool UIModel::isLocatorVisible(const char* name) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator == nullptr || !locator->m_IsVisible) {
        return false;
    }
    bool boneVisible = G3dModelOf(locator)->IsBoneVisible(locator->m_BoneIndex);
    bool hidesByScale = locator->m_HidesByScale != 0;
    return boneVisible & hidesByScale;
}

// 0x71006ab360
void UIModel::showBone(const char* name) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator != nullptr && m_ModelCreated) {
        static_cast<nn::g3d::ModelObj*>(m_Model->getObj()->getG3dModel())->SetBoneVisibility(locator->m_BoneIndex,
                                                                                            true);
    }
}

// 0x71006ab420
void UIModel::hideBone(const char* name) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator != nullptr && m_ModelCreated) {
        static_cast<nn::g3d::ModelObj*>(m_Model->getObj()->getG3dModel())->SetBoneVisibility(locator->m_BoneIndex,
                                                                                            false);
    }
}

// 0x71006ab4e0
bool UIModel::isBoneVisible(const char* name) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator == nullptr || !m_ModelCreated) {
        return false;
    }
    return static_cast<nn::g3d::ModelObj*>(m_Model->getObj()->getG3dModel())->IsBoneVisible(locator->m_BoneIndex);
}

// 0x71006ab57c
math::Vec3 UIModel::getLocatorWorldPos(const char* name) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator == nullptr) {
        return math::Vec3::Zero();
    }
    return static_cast<const nn::util::Vector3f&>(locator->m_WorldPos);
}

// 0x71006ab614
math::Vec3 UIModel::getLocatorWorldRotate(const char* name) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator == nullptr) {
        return math::Vec3::Zero();
    }
    return static_cast<const math::Vec3&>(locator->m_LocalPos);
}

// The vector of a locator's order as a Vec3.
static math::Vec3 OrderVec(const gfx::SrtOrderVec3* order) {
    return math::Vec3(order->m_Vec[0], order->m_Vec[1], order->m_Vec[2]);
}

// 0x71006ab6ac
void UIModel::setLocatorScale(const char* name, const math::Vec3& scale) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator != nullptr) {
        locator->m_Scale->set(scale);
    }
}

// 0x71006ab770
void UIModel::setLocatorScale(const char* name, f32 x, f32 y, f32 z) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator != nullptr) {
        gfx::SrtOrderVec3* scale = locator->m_Scale;
        scale->setX(x);
        scale->setY(y);
        scale->setZ(z);
    }
}

// 0x71006ab824
math::Vec3 UIModel::getLocatorScale(const char* name) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator == nullptr) {
        return math::Vec3::Zero();
    }
    return reinterpret_cast<const math::Vec3&>(locator->m_Scale->m_Vec);
}

// 0x71006ab8bc
void UIModel::setLocatorTranslate(const char* name, const math::Vec3& translate) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator != nullptr) {
        locator->m_Translate->set(translate);
    }
}

// 0x71006ab980
void UIModel::setLocatorTranslate(const char* name, f32 x, f32 y, f32 z) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator != nullptr) {
        gfx::SrtOrderVec3* translate = locator->m_Translate;
        translate->setX(x);
        translate->setY(y);
        translate->setZ(z);
    }
}

// 0x71006aba34
math::Vec3 UIModel::getLocatorTranslate(const char* name) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator == nullptr) {
        return math::Vec3::Zero();
    }
    return reinterpret_cast<const math::Vec3&>(locator->m_Translate->m_Vec);
}

// 0x71006abacc
void UIModel::setLocatorRotate(const char* name, const math::Vec3& rotate) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator != nullptr) {
        math::Vec3 r(rotate);
        locator->m_Rotate->set(r);
    }
}

// 0x71006abb88
void UIModel::setLocatorRotate(const char* name, f32 x, f32 y, f32 z) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator != nullptr) {
        auto* rotate = locator->m_Rotate;
        rotate->setX(x);
        rotate->setY(y);
        rotate->setZ(z);
    }
}

// 0x71006abc3c
math::Vec3 UIModel::getLocatorRotate(const char* name) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator == nullptr) {
        return math::Vec3::Zero();
    }
    return OrderVec(locator->m_Rotate);
}

// 0x71006abce4
void UIModel::enableLocator(const char* name) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator != nullptr) {
        locator->m_IsEnabled = true;
    }
}

// 0x71006abd0c
void UIModel::setShaderParam(f32 value, const char* param) {
    if (!m_ModelCreated) {
        return;
    }
    nn::g3d::ModelObj* model = &m_Model->getCurrentObj()->m_G3dModel;
    s32 count = model->GetMaterialCount();
    for (s32 i = 0; i < count; i++) {
        nn::g3d::MaterialObj* material = model->GetMaterial(i);
        s32 index = material->FindShaderParamIndex(param);
        if (index >= 0) {
            *static_cast<f32*>(material->EditShaderParam(index)) = value;
        }
    }
}

// 0x71006abe70
void UIModel::setShaderParam(const char* param, const math::Vec3& value) {
    if (!m_ModelCreated) {
        return;
    }
    math::Vec3 val = value;
    nn::g3d::ModelObj* model = &m_Model->getCurrentObj()->m_G3dModel;
    s32 count = model->GetMaterialCount();
    for (s32 i = 0; i < count; i++) {
        nn::g3d::MaterialObj* material = model->GetMaterial(i);
        s32 index = material->FindShaderParamIndex(param);
        if (index >= 0) {
            nn::util::VectorStore(static_cast<nn::util::Float3*>(material->EditShaderParam(index)), val);
        }
    }
}

// 0x71006abff0
void UIModel::changeMaterialTexture(const char* material, nn::gfx::ResTextureFile* file, const char* texture) {
    if (!m_ModelCreated) {
        return;
    }
    s32 textureIndex = file->FindTextureIndex(texture);
    if (textureIndex < 0) {
        return;
    }
    nn::gfx::ResTexture* res = file->GetResTexture(textureIndex);
    nn::g3d::TextureRef ref = {res->GetTextureView(), res->GetUserDescriptorSlot()};
    nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(m_Model->getObj()->getG3dModel());
    s32 count = model->GetMaterialCount();
    for (s32 i = 0; i < count; i++) {
        nn::g3d::MaterialObj* obj =
            static_cast<nn::g3d::ModelObj*>(m_Model->getObj()->getG3dModel())->GetMaterial(i);
        if (strcmp(obj->GetResource()->GetName(), material) == 0) {
            obj->SetTexture(0, ref);
            return;
        }
    }
}

// 0x71006ac21c
void UIModel::replaceTexture(const char* base, const char* sub, nn::gfx::ResTextureFile* file) {
    if (!m_ModelCreated) {
        return;
    }
    s32 textureIndex = file->FindTextureIndex(sub);
    if (textureIndex == -1) {
        return;
    }
    nn::gfx::ResTexture* res = file->GetResTexture(textureIndex);
    nn::g3d::TextureRef ref;
    ref.descriptorSlot = res->GetUserDescriptorSlot();
    ref.pTextureView = res->GetTextureView();
    s32 count = static_cast<nn::g3d::ModelObj*>(m_Model->getObj()->getG3dModel())->GetMaterialCount();
    for (s32 i = 0; i < count; i++) {
        nn::g3d::MaterialObj* obj =
            static_cast<nn::g3d::ModelObj*>(m_Model->getObj()->getG3dModel())->GetMaterial(i);
        s32 textureCount = obj->GetResource()->GetTextureCount();
        for (s32 j = 0; j < textureCount; j++) {
            if (strcmp(obj->GetResource()->GetTextureName(j), base) == 0) {
                obj->SetTexture(j, ref);
            }
        }
    }
}

// 0x71006ac4bc
void UIModel::setBoundingTypeDynamic() {
    if (m_ModelCreated) {
        m_Model->getObj()->m_BoundingType = gfx::models::DefaultObj::BOUNDING_TYPE_DYNAMIC;
    }
}

// 0x71006ac508
void UIModel::setBoundingTypeDefault() {
    if (m_ModelCreated) {
        m_Model->getObj()->m_BoundingType = gfx::models::DefaultObj::BOUNDING_TYPE_DEFAULT;
    }
}

// 0x71006ac554
void UIModel::setOpaque() {
    if (m_ModelCreated) {
        gfx::models::DefaultObj* obj = m_Model->getObj();
        obj->m_IsOpaque = true;
        s32 count = obj->m_G3dModel.GetShapeCount();
        for (s32 i = 0; i < count; i++) {
            obj->m_Shapes[i]->m_StaticShadow = false;
        }
    }
}

// 0x71006ac5fc
void UIModel::disableShadow() {
    if (m_ModelCreated) {
        m_Model->getObj()->m_CastShadow = false;
        m_Model->getObj()->m_CastOmniShadow = false;
        m_Model->getObj()->m_CastStencilShadow = false;
    }
}

// 0x71006ac6ac
void UIModel::enableShadow() {
    if (m_ModelCreated) {
        m_Model->getObj()->m_CastShadow = true;
        m_Model->getObj()->m_CastOmniShadow = true;
        m_Model->getObj()->m_CastStencilShadow = true;
    }
}

// 0x71006ac760
void UIModel::calcAnimNow() {
    if (m_ModelCreated) {
        gfx::models::DefaultObj* obj = m_Model->getObj();
        obj->calcAnim();
        obj->m_SkipsAnim = true;
    }
}

// 0x71006ac7c8
void UIModel::setDisplayTypeLayer() {
    if (m_ModelCreated) {
        m_Model->getObj()->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_LAYER;
    }
}

// 0x71006ac814
void UIModel::enableUpdateOptimize() {
    if (m_ModelCreated) {
        // chr::UpdateOptimizeMode_Enable_MdlSrt_BV_Lct_WldSrt
        m_Model->getObj()->m_UpdateOptimizeMode = 2;
    }
}

// 0x71006ac860
void UIModel::disableUpdateOptimize() {
    if (m_ModelCreated) {
        // chr::UpdateOptimizeMode_Disable
        m_Model->getObj()->m_UpdateOptimizeMode = 0;
    }
}

// 0x71006ac8a8
void UIModel::enableSoundSignal() {
    if (m_ModelCreated) {
        m_Model->enableSoundSignal(true, true);
    }
}

// 0x71006ac8e8
void UIModel::disableSoundSignal() {
    if (m_ModelCreated) {
        m_Model->disableSoundSignal(true, true);
    }
}

// The helper keeps the model's lookup (and its null tests) apart from the handle's use.
static void AddSignalName(snd::Handle& signal, const char* name) {
    if (signal.isValid()) {
        snd::SoundSignal::SetAddName(signal.Get<snd::SoundSignal>(), name);
    }
}

// 0x71006ac928
void UIModel::setSoundSignalAddName(const char* name) {
    if (m_ModelCreated) {
        AddSignalName(m_Model.get()->m_SoundSignal, name);
    }
}

// 0x71006ab178
gfx::lct::Locator* UIModel::findLocator(const char* name) {
    if (m_ModelCreated && gfx::lct::FindBoneIndex(m_Model->getObj()->m_Locators->m_Skeleton, name) != -1) {
        return m_Model->getObj()->m_Locators->findLocator(name);
    }
    return nullptr;
}

void UIModel::showLocator(const char* name) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator != nullptr && !locator->m_IsVisible) {
        if (!locator->m_IsEnabled) {
            locator->m_IsEnabled = true;
        }
        locator->m_IsVisible = true;
    }
}

void UIModel::hideLocator(const char* name) {
    gfx::lct::Locator* locator = findLocator(name);
    if (locator != nullptr) {
        if (!locator->m_IsEnabled) {
            locator->m_IsEnabled = true;
        }
        locator->m_IsVisible = false;
    }
}

const UIType* UIModel::getType() {
    return GetStaticType();
}

base::Model* UIModel::getModel() {
    return static_cast<base::Model*>(m_Model.get());
}

void UILayer::entry() {
    UIModel::entry();
}

void UILayer::update() {
    UIModel::update();
}

const UIType* UILayer::getType() {
    return GetStaticType();
}


// The icon archive the battle UI shows item icons from (0x7102604830; the command list and the
// enemy names read it too). Name invented.
extern fs::BntxFile* g_BattleIconFile;

namespace {

// UILayer::setText's `flags`: how the text is aligned (none: centred), and black instead of
// white.
const u32 TEXT_FLAG_LEFT = 1 << 0;
const u32 TEXT_FLAG_RIGHT = 1 << 1;
const u32 TEXT_FLAG_TOP_LEFT = 1 << 4;
const u32 TEXT_FLAG_TOP = 1 << 5;
const u32 TEXT_FLAG_BLACK = 1 << 17;

// The writer of the text locator `pane` of `layout`; it must exist.
inline msg::TextWriter* GetPaneWriter(::ui::SceneNode* layout, const char* pane) {
    ::ui::UI* ui = layout->m_UIs;
    while (std::strcmp(ui->m_Name, pane) != 0) {
        ui = ui->m_Next;
    }
    return ui->m_TextPane.get()->m_Writer.get();
}

// Aligns the writer's text as `flags` ask and puts its cursor at the origin.
inline void SetTextAlign(msg::TextWriter* writer, u32 flags) {
    if (flags & TEXT_FLAG_LEFT) {
        writer->SetDrawFlag(0x100);
    } else if (flags & TEXT_FLAG_RIGHT) {
        writer->SetDrawFlag(0x122);
    } else if (flags & TEXT_FLAG_TOP_LEFT) {
        writer->SetDrawFlag(0);
    } else if (flags & TEXT_FLAG_TOP) {
        writer->SetDrawFlag(0x11);
    } else {
        writer->SetDrawFlag(0x111);
    }
    // FAKE: cursor through the writer (docs/FAKES.md): main stores the cursor off the writer itself,
    // not off its font base (whose address it forms only for StartPrint).
    f32* cursor = reinterpret_cast<f32*>(reinterpret_cast<u8*>(writer) + 0x1c);
    cursor[0] = writer->m_OriginX;
    cursor[1] = writer->m_OriginY;
}

// The colour `flags` ask for.
inline nn::util::Color4u8 GetTextColor(u32 flags) {
    return msg::GetBlackOrWhite((flags & TEXT_FLAG_BLACK) != 0);
}

// Scales the writer's font by `scale` (y flipped) and colours it.
inline void SetTextScale(msg::TextWriter* writer, nn::util::Color4u8 color, f32 scale) {
    writer->m_BaseScaleX = scale;
    writer->m_BaseScaleY = -scale;
    writer->SetTextColor(color);
    writer->SetScale(writer->GetFontSize() * (writer->m_WidthRatio * scale), writer->GetFontSize() * -scale);
}

// Prints `length` units of `text` from the writer's cursor through a copy of its base, whose
// cursor the writer takes after.
inline void PrintText(msg::TextWriter* writer, const char16_t* text, s32 length) {
    nn::font::TextWriterBase<u16> printer = *writer;
    printer.PrintImpl(reinterpret_cast<const u16*>(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
}

// Expands `label` with `values` into `buffer` and prints it in the text pane `pane` of `layout`.
// FAKE: always_inline forces inlining into all four UILayer::setText overloads, matching main.
__attribute__((always_inline)) inline void SetExpandedText(UILayer* layer, const char* label,
                                                           const msg::pm2::InsertValues& values, char16_t* buffer,
                                                           s32 size, const char* pane, u32 flags, f32 scale) {
    s32 length = msg::pm2::ExpandText(values, buffer, size, label);
    msg::TextWriter* writer = GetPaneWriter(layer->m_Layout.get(), pane);
    SetTextAlign(writer, flags);
    SetTextScale(writer, GetTextColor(flags), scale);
    writer->StartPrint();
    msg::SetTextStyle(writer, label);
    PrintText(writer, buffer, length);
    writer->EndPrint();
}

}  // namespace

UILayer::UILayer(Manager* manager)
    : UIModel(manager), m_Layout(nullptr), m_Scissor(nullptr), m_ScissorOff(nullptr) {}

// 0x71006ad090
UILayer::~UILayer() {
    release();
}

// 0x71006ad430
void UILayer::release() {
    while (!m_LocatorModels.empty()) {
        std::unique_ptr<LocatorModel>& entry = m_LocatorModels.front();
        if (entry->m_Object != nullptr) {
            entry.reset();
            m_LocatorModels.remove(entry);
        }
    }
    while (!m_Follows.empty()) {
        std::unique_ptr<Follow>& entry = m_Follows.front();
        if (entry->m_Target != nullptr) {
            entry.reset();
            m_Follows.remove(entry);
        }
    }
    while (!m_LocatorTexts.empty()) {
        std::unique_ptr<LocatorText>& entry = m_LocatorTexts.front();
        if (entry->m_Target != nullptr) {
            entry.reset();
            m_LocatorTexts.remove(entry);
        }
    }
    if (m_Layout != nullptr) {
        m_Layout.reset();
    }
    if (m_Scissor != nullptr) {
        m_Scissor->destroy();
    }
    if (m_ScissorOff != nullptr) {
        m_ScissorOff->destroy();
    }
    UIModel::release();
}

// 0x71006addbc
void UILayer::draw() {
    UIModel::draw();
    if (!m_ModelCreated) {
        return;
    }
    base::Model* model = m_Model.get();
    if (m_LocatorModels.empty() && m_Follows.empty() && m_LocatorTexts.empty()) {
        return;
    }
    // The locators must be up to date: compute the animations now if calc has not.
    gfx::models::DefaultObj* obj = model->getObj();
    if (!obj->m_SkipsAnim) {
        model->calc();
        obj = model->getObj();
        obj->calcAnim();
        obj->m_SkipsAnim = true;
    }
    for (const std::unique_ptr<LocatorModel>& entry : m_LocatorModels) {
        if (entry->m_Locator != nullptr && entry->m_Object != nullptr) {
            nn::util::MatrixRowMajor4x3fType mtx =
                entry->m_Locator->m_Skeleton->GetWorldMtxArray()[entry->m_Locator->m_BoneIndex];
            entry->m_Object->setWorldMatrix(mtx);
        }
    }
    for (const std::unique_ptr<Follow>& entry : m_Follows) {
        if (entry->m_Locator != nullptr && entry->m_Target != nullptr) {
            const float32x4x4_t& world =
                entry->m_Locator->m_Skeleton->GetWorldMtxArray()[entry->m_Locator->m_BoneIndex]._m;
            float32x4x4_t mtx;
            mtx.val[0] = world.val[0];
            mtx.val[1] = world.val[1];
            mtx.val[2] = world.val[2];
            mtx.val[3] = world.val[3];
            entry->m_Target->m_FixAngle = true;
            mtx.val[3] = vaddq_f32(mtx.val[3], entry->m_Target->m_FollowOffset._v);
            entry->m_Target->m_Matrix._m = mtx;
            entry->m_Target->m_Position = math::Vec3(mtx.val[3]);
        }
    }
    for (const std::unique_ptr<LocatorText>& entry : m_LocatorTexts) {
        if (entry->m_Locator != nullptr && entry->m_Target != nullptr) {
            const float32x4x4_t& world =
                entry->m_Locator->m_Skeleton->GetWorldMtxArray()[entry->m_Locator->m_BoneIndex]._m;
            float32x4x4_t mtx;
            mtx.val[0] = world.val[0];
            mtx.val[1] = world.val[1];
            mtx.val[2] = world.val[2];
            mtx.val[3] = world.val[3];
            entry->m_Target->m_FixAngle = true;
            mtx.val[3] = vaddq_f32(mtx.val[3], entry->m_Target->m_FollowOffset._v);
            entry->m_Target->m_Matrix._m = mtx;
            entry->m_Target->m_Position = math::Vec3(mtx.val[3]);
        }
    }
}

// 0x71006ae0bc
void UILayer::load(const char* name, const char* folder, const char* layout) {
    UIModel::loadLayout(name, folder, layout);
    if (!m_ModelCreated) {
        return;
    }
    m_Layout.reset(::ui::g_SceneNodes->addNode(name));
    m_Layout->addUIs(m_Model->getCurrentObj());
}

// 0x71006ae2cc
void UILayer::loadFront(const char* name, const char* folder, const char* layout) {
    UIModel::loadFront(name, folder, layout);
    if (!m_ModelCreated) {
        return;
    }
    m_Layout.reset(::ui::g_SceneNodes->addNode(name));
    m_Layout->addUIs(m_Model->getCurrentObj());
}

// 0x71006ae4dc
// FAKE: noinline (docs/FAKES.md): main calls it out of line from its 15 callers.
__attribute__((noinline)) void UILayer::loadModel(const char* name, const char* folder, const char* layout) {
    UIModel::load(name, folder, layout);
    if (!m_ModelCreated) {
        return;
    }
    m_Layout.reset(::ui::g_SceneNodes->addNode(name));
    m_Layout->addUIs(m_Model->getCurrentObj());
}

// 0x71006ae6ec
void UILayer::setFollow(const char* name, UIBase* target, bool posOnly) {
    for (std::list<std::unique_ptr<Follow> >::iterator it = m_Follows.begin(); it != m_Follows.end(); ++it) {
        if ((*it)->m_Target == target) {
            target->m_FixAngle = false;
            it->reset();
            m_Follows.remove(*it);
            break;
        }
    }
    Follow* follow = new Follow();
    follow->m_Target = target;
    follow->m_Locator = getModel()->getObj()->m_Locators->find(name);
    follow->m_PosOnly = posOnly;
    m_Follows.push_back(std::unique_ptr<Follow>(follow));
}

// 0x71006ae82c
void UILayer::setFollowLocator(const char* name, UIBase* target) {
    for (std::list<std::unique_ptr<LocatorText> >::iterator it = m_LocatorTexts.begin();
         it != m_LocatorTexts.end(); ++it) {
        if ((*it)->m_Target == target) {
            target->m_FixAngle = false;
            LocatorText* text = it->get();
            text->m_Target = nullptr;
            text->m_Locator = nullptr;
            m_LocatorTexts.remove(*it);
            break;
        }
    }
    LocatorText* entry = new LocatorText();
    entry->m_Target = target;
    entry->m_Locator = getModel()->getObj()->m_Locators->find(name);
    m_LocatorTexts.push_back(std::unique_ptr<LocatorText>(entry));
}

// 0x71006ae930
void UILayer::clearFollowAll() {
    while (!m_LocatorTexts.empty()) {
        std::unique_ptr<LocatorText>& entry = m_LocatorTexts.front();
        entry->m_Target->m_FixAngle = false;
        entry.reset();
        m_LocatorTexts.remove(entry);
    }
    clearFollows();
    while (!m_LocatorModels.empty()) {
        std::unique_ptr<LocatorModel>& entry = m_LocatorModels.front();
        entry.reset();
        m_LocatorModels.remove(entry);
    }
}

// 0x71006aea70
void UILayer::setText(const char* label, const char* pane, u32 flags, f32 scale) {
    msg::TextWriter* writer = GetPaneWriter(m_Layout.get(), pane);
    SetTextAlign(writer, flags);
    SetTextScale(writer, GetTextColor(flags), scale);
    writer->StartPrint();
    msg::CalcLabelWidth(writer, label);
    writer->EndPrint();
}

// 0x71006aebf0
void UILayer::setTextLines(const char* label, const char* pane, u32 flags, f32 scale) {
    msg::TextWriter* writer = GetPaneWriter(m_Layout.get(), pane);
    SetTextAlign(writer, flags);
    SetTextScale(writer, GetTextColor(flags), scale);
    writer->StartPrint();
    msg::CalcLabelLinesWidth(writer, label, 0, 2, "", "");
    writer->EndPrint();
}

// 0x71006aed84
// FAKE: noinline (docs/FAKES.md): main calls these setText overloads out of line across wld/btl/ui.
__attribute__((noinline)) void UILayer::setText(const char* label, s32 value, char16_t* buffer, s32 size, const char* pane, u32 flags,
                      f32 scale) {
    msg::pm2::InsertValues values;
    values.values[0] = value;
    SetExpandedText(this, label, values, buffer, size, pane, flags, scale);
}

// 0x71006af030
__attribute__((noinline)) void UILayer::setText(const char* label, s32 value0, s32 value1, char16_t* buffer, s32 size, const char* pane,
                      u32 flags, f32 scale) {
    msg::pm2::InsertValues values;
    values.values[0] = value0;
    values.values[1] = value1;
    SetExpandedText(this, label, values, buffer, size, pane, flags, scale);
}

// FAKE: inline helper (docs/FAKES.md): main allocates the temporary text Value below the insert
// values on the stack, which the assignment only gets when it is inlined from a helper.
static inline void SetTextValue(msg::pm2::InsertValues& values, s32 index, const char* text) {
    values.values[index] = text;
}

// 0x71006af2f0
__attribute__((noinline)) void UILayer::setText(const char* label, const char* text, char16_t* buffer, s32 size, const char* pane,
                      u32 flags, f32 scale) {
    msg::pm2::InsertValues values;
    SetTextValue(values, 0, text);
    SetExpandedText(this, label, values, buffer, size, pane, flags, scale);
}

// 0x71006af624
void UILayer::setText(const char* label, const char* text, s32 value, char16_t* buffer, s32 size,
                      const char* pane, u32 flags, f32 scale) {
    msg::pm2::InsertValues values;
    values.values[0] = text;
    values.values[1] = value;
    SetExpandedText(this, label, values, buffer, size, pane, flags, scale);
}

// 0x71006af9b4
void UILayer::setTextUpTo(const char* label, s32 count, const char* pane, u32 flags, f32 scale) {
    msg::TextWriter* writer = GetPaneWriter(m_Layout.get(), pane);
    SetTextAlign(writer, flags);
    SetTextScale(writer, GetTextColor(flags), scale);
    writer->resetCursor();
    writer->StartPrint();
    msg::SetTextStyle(writer, label);
    // FIXME: msg/text_writer.h calls 0x71002a55bc a width; here it prints the first `count`
    // characters.
    msg::CalcCharWidth(writer, label, count, 0);
    writer->EndPrint();
}

// 0x71006afb5c
void UILayer::createScissor() {
    gfx::SceneObj* scene = m_Scene;
    if (scene == nullptr || m_Scissor != nullptr) {
        return;
    }
    {
        gfx::models::ScissorObj::InitArg arg;
        arg.m_Enable = true;
        arg.m_Name = "ScissorObj";
        arg.m_Scissor[0] = 0;
        arg.m_Scissor[1] = 0;
        arg.m_Scissor[2] = 1920;
        arg.m_Scissor[3] = 1080;
        gfx::models::ScissorObj* scissor = new gfx::models::ScissorObj(scene->m_Manager, scene, arg);
        scene->addModel(scissor);
        m_Scissor = scissor;
        scissor->m_HideFlags |= 1;
    }

    {
        gfx::models::ScissorObj::InitArg arg;
        arg.m_Name = "ScissorObj";
        arg.m_Scissor[0] = 0;
        arg.m_Scissor[1] = 0;
        arg.m_Scissor[2] = 1920;
        arg.m_Scissor[3] = 1080;
        arg.m_Enable = false;
        gfx::SceneObj* scene2 = m_Scene;
        gfx::models::ScissorObj* scissor = new gfx::models::ScissorObj(scene2->m_Manager, scene2, arg);
        scene2->addModel(scissor);
        m_ScissorOff = scissor;
        scissor->m_HideFlags |= 1;
    }
}

// 0x71006afc6c
void UILayer::changeItemIcon(const char* itemId, const char* mtName) {
    if (!m_ModelCreated) {
        return;
    }
    gfx::models::DefaultObj* obj = m_Model->getCurrentObj();
    const fld::item::ItemData* item = fld::item::GetData(itemId);
    if (item->icon == nullptr) {
        return;
    }
    s32 index = ::ui::hud::IconGetIndex(item->icon, false);
    if (index < 0) {
        return;
    }
    nn::gfx::ResTexture* texture =
        nn::gfx::ResTextureFile::ResCast(g_BattleIconFile->getData())->GetResTexture(index);
    nn::g3d::TextureRef ref;
    ref.pTextureView = texture->GetTextureView();
    ref.descriptorSlot = texture->GetUserDescriptorSlot();
    s32 count = static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetMaterialCount();
    for (s32 i = 0; i < count; i++) {
        nn::g3d::MaterialObj* material = static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetMaterial(i);
        if (std::strcmp(material->GetResource()->GetName(), mtName) == 0) {
            material->SetTexture(0, ref);
            return;
        }
    }
}

// 0x71006afdd8
void UILayer::createModel() {
    UIModel::createModel();
    if (!m_ModelCreated) {
        return;
    }
    m_Model->getObj()->m_VisibilityAnimToScale = true;
    m_Layout.reset(::ui::g_SceneNodes->addNode(m_Name));
    m_Layout->addUIs(m_Model->getCurrentObj());
}

// FAKE: the casts CommandWork::seqMove and seqAct call out of line (0x71006c4090, 0x71006c5a20);
// those callers are not written yet.
template UIElementAP* DynamicCast<UIElementAP>(UIBase* ui);
template UIMessage* DynamicCast<UIMessage>(UIBase* ui);

}  // namespace ui
}  // namespace btl
}  // namespace wld
