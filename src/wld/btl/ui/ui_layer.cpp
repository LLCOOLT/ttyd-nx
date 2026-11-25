// The battle UI (unit wld/btl/ui/ui_layer, 0x71006a4e38 onward): the Manager that keeps the UI
// objects, their base UIBase, and UIModel and UILayer.

#include "wld/btl/ui/ui.h"

#include "math/interp.h"
#include "script/game.h"
#include "sys/time/manager.h"
#include "wld/btl/ui/ui_guard.h"
#include "wld/btl/ui/ui_monosiri_view.h"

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

bool Manager::isReady() {
    return getUI<UIAudience>()->isReady() && getUI<UIBreakSlot>()->isReady() && getUI<UIStarPoint>()->isReady() &&
           getUI<UIAC>()->isReady() && getUI<UIACEffect>()->isReady() && getUI<UIAcrobat>()->isReady() &&
           DynamicCast<UIDamage>(m_UIs[UI_INDEX_DAMAGE].get())->isReady() &&
           DynamicCast<UIScript>(m_UIs[UI_INDEX_SCRIPT].get())->isReady();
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

bool UIModel::isAnimeLooped(s32 ch) {
    if (m_ModelCreated) {
        gfx::ModelAnim* anim = getAnime(getAnimeIndex(ch));
        if (anim != nullptr) {
            f32 frame = anim->m_FrameCtrl != nullptr ? anim->m_FrameCtrl->m_Frame : 0.0f;
            f32 end = anim->m_FrameCtrl != nullptr ? anim->m_FrameCtrl->m_EndFrame : 0.0f;
            if (frame < end) {
                return anim->isEnd();
            }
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

gfx::lct::Locator* UIModel::findLocator(const char* name) {
    if (!m_ModelCreated || gfx::lct::FindBoneIndex(m_Model->getObj()->m_Locators->m_Skeleton, name) == -1) {
        return nullptr;
    }
    return m_Model->getObj()->m_Locators->findLocator(name);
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

}  // namespace ui
}  // namespace btl
}  // namespace wld
