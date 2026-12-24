// msg::Message, one message window: its states, its tail, the tags of its text, and the functions that expand and
// measure message texts.

#include "fake.h"
#include "msg/message.h"
#include "msg/pm2.h"
#include "msg/tag.h"
#include "msg/manager.h"
#include "msg/text_writer.h"

#include <cmath>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <cstring>
#include <new>
#include <wctype.h>

#include "as/context.h"
#include "as/manager.h"
#include "as/script.h"
#include "dbg/draw_manager.h"
#include "font/manager.h"
#include "gfx/lct/locator.h"
#include "gfx/models/pera_chara.h"
#include "gfx/models/scissor_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/shapes/text_pane.h"
#include "gfx/camera.h"
#include "gfx/manager.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/gfx/gfx_Texture.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_FormatString.h"
#include "mem/manager.h"
#include "pouch/pouch.h"
#include "ui/manager.h"
#include "ui/hud/message_window.h"
#include "wld/gfx_obj.h"
#include "wld/btl/ui/ui.h"
#include "wld/fld/data/ui_data.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "fs/crc32.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "math/interp.h"
#include "math/random.h"
#include "nn/util/util_CharacterEncoding.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "util/split.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/handle.h"
#include "ui/hud/win_root.h"
#include "wld/fld/item/data.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace msg {

/** The timer that the page timer and the scrolling follow (sys::time::TimeManager::m_Timers). */
static const s32 MESSAGE_TIMER = 1;
/** The usual speed of the print, in milliseconds a letter (Message::m_PrintSpeed). */
static const s32 NORMAL_PRINT_SPEED = 24;
/**
 * The frames the key does nothing after a page of a style that prints at once: signs, the ancient tablets and scraps,
 * unless their text can be skipped, and the others. Styles that print by letter use Manager::m_KeyLockFrames.
 */
static const s32 KEY_LOCK_SIGN = 30;
static const s32 KEY_LOCK_AT_ONCE = 16;
/** The frames a window waits after a selection and around a change of the speaker's motion (Message::m_StateDelay). */
static const s32 STATE_CHANGE_DELAY = 8;

/** The parameter of a tag that starts at `params`. */
template <typename T>
static inline const T& TagParam(const u16* params) {
    return *reinterpret_cast<const T*>(params);
}

/** The pictures of the icon tags. */
static IconData s_IconData[] = {
    {"black_key", "ICON_ID_EVENT_BLACK_KEY", {{10.0f, 40.0f}}, nullptr, {}},
    {"c_kuri_h", "ICON_ID_C_KURI_H", {{-10.0f, -20.0f}}, nullptr, {}},
    {"c_peach", "ICON_ID_C_PEACH", {{-10.0f, -45.0f}}, nullptr, {}},
    {"c_puni", "ICON_ID_C_PUNI", {{-10.0f, 0.0f}}, nullptr, {}},
    {"c_m_ojo", "ICON_ID_C_M_OJO_WAKA", {{-20.0f, -30.0f}}, nullptr, {}},
    {"c_m_waka", "ICON_ID_C_M_OJO_WAKA", {{-20.0f, -30.0f}}, nullptr, {}},
    {"star_point", "ICON_ID_C_SP", {{0.0f, 10.0f}}, "SE_EVT_gor_StarPoint_Hint_Icon", {}},
    {"monoshiri_x", "ICON_ID_MONOSHIRI_X", {{0.0f, 10.0f}}, nullptr, {}},
};

/** The icon with this name, or null. */
const IconData* SearchIconData(const char* name) {
    for (IconData& data : s_IconData) {
        if (strcmp(data.name, name) == 0) {
            return &data;
        }
    }
    return nullptr;
}

/** The 3D camera of the scene on screen: the battle's during a battle, else the field's. */
static inline gfx::Camera* GetCamera3d() {
    const char* name = "btlCamera3d";
    if (!(wld::fld::g_Manager != nullptr &&
          (wld::fld::g_Manager->m_InBattle || pouch::g_PouchData->inBattle))) {
        name = "camera3d";
    }
    for (gfx::Camera* camera : gfx::g_Manager->m_Cameras) {
        if (strcmp(camera->m_Name, name) == 0) {
            return camera;
        }
    }
    return nullptr;
}

/** How far from the 3D camera of the scene on screen the tail points. */
f32 Message::getTargetDistance() {
    gfx::Camera* camera = GetCamera3d();
    math::Vec3 pos;
    m_Toge.getTargetPos(&pos);
    return math::Vec3Static::Distance(camera->m_View->m_Eye, pos);
}

/**
 * Where the tail points: the target position, the speaker's balloon locator or the battle unit, with the
 * target offset; false when there is none.
 */
bool Toge::getTargetPos(math::Vec3* pos) {
    *pos = math::Vec3();
    if (!m_TargetSet && m_TargetType != Message::TARGET_FIXED) {
        if (m_TargetType == Message::TARGET_CHR) {
            wld::chr::Chr* chr = m_TargetChr.get();
            if (chr == nullptr) {
                return false;
            }
            math::Vec3 locator;
            if (chr->getLocatorPos(&locator, "Lct_Balloontarget")) {
                *pos = locator + m_TargetOffset;
                return true;
            }
            *pos = m_TargetChr->m_Position + m_TargetOffset;
            pos->set_y(pos->get_y() + m_TargetChr->m_HitHeight);
            return true;
        }
        if (m_TargetType == Message::TARGET_UNIT) {
            wld::btl::unit::BTLUNIT* unit = m_TargetUnit.get();
            if (unit == nullptr) {
                return false;
            }
            // The battle's positions are scaled to the screen's.
            f32 scale = wld::btl::ui::g_DispScale;
            math::Vec3 unitPos;
            unitPos = unit->m_Position;
            *pos = m_TargetOffset + unitPos * scale;
            pos->set_y(pos->get_y() + scale * m_TargetUnit->m_Height);
            return true;
        }
        return false;
    }
    *pos = m_Target + m_TargetOffset;
    return true;
}

/** How far the star sits from the window when the window has no locator for it. */
static const math::Vec3 STAR_OFFSET(450.0f, -140.0f, 0.0f);

/**
 * Looks for the star's locator in the window, once the window has its model, and hides it. Runs every frame until the
 * window shows the star.
 */
void Message::Star::stateSetup() {
    if (m_Owner->m_Model == nullptr) {
        return;
    }
    if (gfx::lct::FindBoneIndex(static_cast<nn::g3d::ModelObj*>(m_Owner->m_Model->getG3dModel())->GetSkeleton(),
                                "Pos_Star") != -1) {
        m_Locator = m_Owner->m_Model->m_Locators->find("Pos_Star");
        hideLocator();
    }
    if (m_Locator == nullptr) {
        if (gfx::lct::FindBoneIndex(static_cast<nn::g3d::ModelObj*>(m_Owner->m_Model->getG3dModel())->GetSkeleton(),
                                    "Lct_KeyStar") != -1) {
            m_Locator = m_Owner->m_Model->m_Locators->find("Lct_KeyStar");
            hideLocator();
        }
    }
    m_State = std::bind(&Star::stateSetup, this);
}

/** Shows the star at its locator and plays its opening animation. */
void Message::Star::stateIn() {
    if (m_Model != nullptr) {
        playAnime("Star_In", "Info_KeyStar_In");
        m_Model->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
        math::Vec3 pos = m_Locator != nullptr ? getLocatorPos()
                                              : math::Vec3(m_Owner->m_Model->m_Translate->m_Vec) + STAR_OFFSET;
        m_Model->setTranslate(pos);
    }
    showLocator();
    m_State = std::bind(&Star::stateInWait, this);
}

/** Plays the star's closing animation. */
void Message::Star::stateOut() {
    if (m_Model != nullptr) {
        playAnime("Star_Out", "Info_KeyStar_Out");
    }
    showLocator();
    m_State = std::bind(&Star::stateOutWait, this);
}

/** Nothing to do until another state is set. */
void Message::Star::stateNone() {}

/** Waits for the opening animation, then plays the waiting one. */
void Message::Star::stateInWait() {
    if (m_Model != nullptr) {
        gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr && !anim->isEnd()) {
            return;
        }
    }
    gfx::ModelAnim* textAnim = m_Owner->m_Model->m_AnimSet->m_Anims[OWNER_ANIM_CHANNEL].get();
    if (textAnim != nullptr && !textAnim->isEnd()) {
        return;
    }
    if (m_Model != nullptr) {
        playAnime("Star_Wait", "Info_KeyStar_Wait");
    }
    m_State = std::bind(&Star::stateNone, this);
}

/** Waits for the closing animation, then hides the star. */
void Message::Star::stateOutWait() {
    if (m_Model != nullptr) {
        gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr && !anim->isEnd()) {
            return;
        }
        m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    gfx::ModelAnim* textAnim = m_Owner->m_Model->m_AnimSet->m_Anims[OWNER_ANIM_CHANNEL].get();
    if (textAnim != nullptr && !textAnim->isEnd()) {
        return;
    }
    hideLocator();
    m_State = std::bind(&Star::stateNone, this);
}

TextWriter::~TextWriter() {}

/** Sets value `no`, which a tag of the message puts into its text, to `text`. */
void Message::setValue(s32 no, const char* text) {
    m_Values[no] = Value(text);
}

/**
 * Opens the files of the window's layout, and of the speaker icon and the key star where the style shows
 * them.
 */
void Message::stateLoad() {
    char path[0x100];
    sprintf(path, "contents:/%s.bfres", m_Style->layout);
    m_LayoutFile = fs::g_Manager->open(path, &fs::g_Memory);
    if (hasSpeakerIcon()) {
        m_SpeakerIconFile = fs::g_Manager->open("contents:/ui/cmn/SpeakerIcon.bfres", &fs::g_Memory);
    }
    // The styles whose window shows the key star.
    const char* style = m_Style->name;
    if (strcmp(style, "normal") == 0 || strcmp(style, "housou") == 0 || strcmp(style, "diary") == 0 ||
        strcmp(style, "tec") == 0 || strcmp(style, "kanban") == 0 || strcmp(style, "system") == 0 ||
        strcmp(style, "plate") == 0 || strcmp(style, "majo") == 0 || strcmp(style, "boss") == 0 ||
        strcmp(style, "ghost") == 0 || strcmp(style, "scream") == 0 || strcmp(style, "clear") == 0 ||
        strcmp(style, "memo") == 0 || strcmp(style, "scream_ghost") == 0 || isEchoOrEnding() ||
        strcmp(style, "NarrationKey") == 0 || strcmp(style, "NarrationCafe") == 0) {
        m_Star.m_File = fs::g_Manager->open("contents:/ui/cmn/Info_KeyStar.bfres", &fs::g_Memory);
    }
    m_State = STATE_CREATE;
}

/** Waits for the request to open or to close. */
void Message::stateReady() {
    if (m_OpenRequest) {
        m_State = STATE_OPEN;
    } else if (m_CloseRequest) {
        m_State = STATE_FINISH;
    }
}

/** Waits for the opening animation, then starts the text. */
void Message::stateOpenWait() {
    gfx::ModelAnimSet* animSet = m_Model->m_AnimSet;
    gfx::ModelAnim* anim = animSet->m_Anims[0].get();
    if (anim != nullptr && !anim->isEnd()) {
        return;
    }
    if (m_Style->waitAnime != nullptr) {
        animSet->play(m_Style->waitAnime, 0, 0);
    }
    m_State = STATE_PRINT;
}

/** At the end of the text: waits for the key. */
void Message::statePageKey() {
    if (m_Star.m_KeyLock > 0) {
        return;
    }
    if (!isNext()) {
        return;
    }
    if (!m_PageLastSE.empty()) {
        snd::se::Play("", m_PageLastSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }
    m_Star.out();
    m_WaitFrame = g_Manager->m_KeyDelayFrame;
    m_State = STATE_PAGE_DELAY;
}

/** Waits a few frames after the key, then ends the text or starts the page's timer. */
void Message::statePageDelay() {
    if (m_WaitFrame != 0) {
        m_WaitFrame--;
        return;
    }
    if (m_PageWaitMsec > 0) {
        m_PageTimerMsec = m_PageWaitMsec;
        m_State = STATE_PAGE_TIMER;
        return;
    }
    m_State = STATE_TEXT_END;
}

/** Waits for the key inside the text, then prints on. */
void Message::stateKey() {
    if (m_Star.m_KeyLock > 0) {
        return;
    }
    if (!isNext()) {
        return;
    }
    if (m_Text[m_TextPos] == 0) {
        if (!m_PageLastSE.empty()) {
            snd::se::Play("", m_PageLastSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
    } else {
        if (!m_PageSE.empty()) {
            snd::se::Play("", m_PageSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
    }
    m_Star.out();
    m_State = STATE_PRINT;
}

/** Ends the text once the page has shown for its time. */
void Message::statePageTimer() {
    if (m_PageTimerMsec != 0) {
        nn::os::Tick elapsed = {
            sys::time::g_TimeManager->m_Timers[MESSAGE_TIMER].m_TotalTicks - m_PageTimerStart.m_Value};
        s64 msec = nn::os::ConvertToTimeSpan(elapsed).GetMilliSeconds();
        if (msec < m_PageTimerExtraMsec + m_PageTimerMsec) {
            return;
        }
    }
    m_PageTimerMsec = 0;
    m_State = STATE_TEXT_END;
}

/** The text is done: nothing to do until the window is closed. */
void Message::stateTextEnd() {}

/** Starts the closing animation. */
void Message::stateClose() {
    clearIcons();
    if (m_Style->outAnime != nullptr) {
        m_Model->m_AnimSet->play(m_Style->outAnime, 0, 0);
    }
    m_State = STATE_CLOSE_WAIT;
}

/** Waits for the closing animation, then hides the window. */
void Message::stateCloseWait() {
    gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[0].get();
    if (anim != nullptr && !anim->isEnd()) {
        return;
    }
    m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    m_State = STATE_FINISH;
}

/** The window is closed; has the manager delete it if that was asked for. */
void Message::stateFinish() {
    if (m_StopOnFinish) {
        m_StopOnFinish = false;
        m_Stopped = true;
    }
}

/** Waits for the key before the next page, if the window's style and speaker want it. */
void Message::stateNextKey() {
    if (m_NextKeyWait && m_Style->nextKeyWait && !m_Star.m_KeyWaitDisabled) {
        if (m_Star.m_KeyLock > 0) {
            return;
        }
        if (!isNext()) {
            return;
        }
        if (!m_PageSE.empty()) {
            snd::se::Play("", m_PageSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
        m_Star.out();
        m_WaitFrame = g_Manager->m_KeyDelayFrame;
    } else {
        m_WaitFrame = 0;
    }
    m_State = STATE_NEXT_DELAY;
}

/** Waits a few frames after the key, then turns the page. */
void Message::stateNextDelay() {
    if (m_WaitFrame == 0) {
        clearIcons();
        m_State = STATE_NEXT_PAGE;
        return;
    }
    m_WaitFrame--;
}

/** Scrolls the old page away, then prints on; the keys can skip the scroll and the text. */
void Message::stateNextPage() {
    if (!m_Skip) {
        if (m_Style->nextKeyWait && hid::g_Manager->m_Hold.b) {
            m_Skip = true;
        }
        if (m_Skippable && !m_SkipLocked) {
            bool key = (hid::g_Manager->m_PadTrigger &
                        (m_KeyX ? hid::PAD_A | hid::PAD_B | hid::PAD_X : hid::PAD_A | hid::PAD_B)) != 0;
            // Both states of the hint mode are tested, with the same answer, as in isNext.
            if (((!m_HintMode || key) && m_HintMode) || key) {
                m_Skip = true;
            }
        }
    }
    if (m_ScrollFrame < m_ScrollFrames) {
        m_ScrollFrame = std::min(m_ScrollFrame + sys::time::g_TimeManager->m_Timers[MESSAGE_TIMER].m_Rate * 0.5f,
                                 m_ScrollFrames);
        m_ScrollY = intplGetValue(m_ScrollInterp, m_ScrollFrom, m_ScrollTo, m_ScrollFrame, m_ScrollFrames);
    } else {
        m_ScrollY = m_ScrollTo;
    }
    f32 x;
    f32 y;
    calcTextPos(&x, &y);
    const math::Vec2 pos(x, y);
    printPage(m_TextLocator, pos);
    if (m_SubTextLocator != nullptr) {
        printPage(m_SubTextLocator, pos);
    }
    // The text pane is looked up once, after the scroll test.
    bool in_place = !(m_ScrollFrame < m_ScrollFrames);
    gfx::shapes::TextPane* pane = getTextPane();
    if (!in_place) {
        pane->m_Clip = m_ClipScroll;
        return;
    }
    pane->m_Clip = false;
    // The page is in place: print on from it.
    memset(getTextPane()->m_CharScales, 0, sizeof(gfx::shapes::TextPane::m_CharScales));
    m_PageTop = m_TextPos;
    m_ScrollY = 0.0f;
    m_ScrollFrame = 0.0f;
    m_ScrollFrames = 0.0f;
    m_ScrollFrom = 0.0f;
    m_ScrollTo = 0.0f;
    m_ScrollInterp = math::MOVE_TYPE_SIN;
    m_CenteringY = false;
    m_State = STATE_PRINT;
}

/** The text has stopped at a tag: nothing to do until the script or a scene lets it go on. */
void Message::stateIdle() {}

/** Waits until the selection the text opened is made and its window has closed. */
void Message::stateSelectWait() {
    SelectMessage* select = m_SelectMessage.get();
    if (select != nullptr && !select->isFinish()) {
        return;
    }
    if (m_Selector != nullptr && m_Selector->m_State != ui::hud::Selector::STATE_CLOSED) {
        return;
    }
    m_State = STATE_SELECT;
    m_StateDelay = STATE_CHANGE_DELAY;
}

/** Takes the choice made, closes the selection and goes on with the text. */
void Message::stateSelect() {
    if (SelectMessage* select = m_SelectMessage.get()) {
        m_SelectResult = select->m_Result;
        SelectMessage* message = m_SelectMessage.operator->();
        Manager* manager = message->m_Manager;
        // FAKE: the extra use keeps the manager's load in this block, so that the two tests below are joined
        // into one comparison as in the original.
        FAKE_USE_VOLATILE(manager);
        if (message->IsLinked()) {
            manager->m_Messages.erase(*message);
        }
        delete message;
    }
    if (m_Selector != nullptr && m_Selector->m_Decided) {
        m_SelectResult = m_Selector->getChoice();
        m_SelectIndex = m_Selector->getChoiceIndex(m_SelectResult);
        m_Selector->close();
        m_Selector = nullptr;
        m_Toge.m_Shrink = false;
        m_Toge.m_ShrinkDelay = TOGE_SHRINK_DELAY;
    }
    nn::font::CharStrmReader reader = getTextWriter()->GetFont()->GetCharStrmReader(0);
    reader.Set(&m_Text[m_TextPos]);
    if (reader.Next() != 0) {
        m_State = STATE_PRINT;
        return;
    }
    m_TextPos++;
    if (m_PageWaitMsec > 0) {
        m_PageTimerMsec = m_PageWaitMsec;
        m_State = STATE_PAGE_TIMER;
    } else {
        m_State = STATE_TEXT_END;
    }
}

/** Waits for the key before the window goes out for the next page. */
void Message::stateScrollKey() {
    if (m_Star.m_KeyLock > 0) {
        return;
    }
    if (!isNext()) {
        return;
    }
    m_Star.out();
    m_WaitFrame = g_Manager->m_KeyDelayFrame;
    m_State = STATE_SCROLL_DELAY;
}

/** Waits a few frames after the key, then lets the text or the window go out. */
void Message::stateScrollDelay() {
    if (m_WaitFrame != 0) {
        m_WaitFrame--;
        return;
    }
    m_State = STATE_SCROLL_OUT;
}

/** Plays the animation that takes the text (or the whole window) away. */
void Message::stateScrollOut() {
    const MessageStyle* style = m_Style;
    const char* name = style->name;
    if (strcmp(name, "Echo") == 0 || strcmp(name, "Ending") == 0) {
        m_Model->m_AnimSet->play("Txt_Out", 0, 0);
    } else if (style->outAnime != nullptr) {
        m_Model->m_AnimSet->play(style->outAnime, 0, 0);
    }
    m_State = STATE_SCROLL_OUT_WAIT;
}

/** Waits until the text or the window has gone, then clears the text and hides the window. */
void Message::stateScrollOutWait() {
    gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[0].get();
    if (anim != nullptr && !anim->isEnd()) {
        return;
    }
    m_PageTop = m_TextPos;
    clearText(m_TextLocator);
    if (m_SubTextLocator != nullptr) {
        clearText(m_SubTextLocator);
    }
    const char* name = m_Style->name;
    if (strcmp(name, "Echo") != 0 && strcmp(name, "Ending") != 0) {
        m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    if (m_AnimeLines.count != 0) {
        m_StateDelay = STATE_CHANGE_DELAY;
    }
    m_State = STATE_SCROLL;
}

/** Gives the speaker the motion and animations that the message names for the next page. */
void Message::stateScroll() {
    if (m_AnimeLines.count == 0) {
        m_State = STATE_SCROLL_IN;
        return;
    }
    if (m_AnimeLines.count > 0) {
        setMotion(m_AnimeLines.lines[0]);
        if (m_AnimeLines.count == Lines::MAX) {
            setChrAnime(m_AnimeLines.lines[1].c_str(), m_AnimeLines.lines[2].c_str());
        }
    }
    m_AnimeLines.count = 0;
    m_StateDelay = STATE_CHANGE_DELAY;
    m_State = STATE_SCROLL_IN;
}

/** Plays the animation that brings the text or the window back. */
void Message::stateScrollIn() {
    const MessageStyle* style = m_Style;
    const char* name = style->name;
    if (strcmp(name, "Echo") == 0 || strcmp(name, "Ending") == 0) {
        m_Model->m_AnimSet->play("Txt_In", 0, 0);
    } else {
        if (style->inAnime != nullptr) {
            m_Model->m_AnimSet->play(style->inAnime, 0, 0);
        }
        m_Model->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    m_State = STATE_SCROLL_IN_WAIT;
}

/** Waits until the text or the window has come back, then prints on. */
void Message::stateScrollInWait() {
    gfx::ModelAnimSet* animSet = m_Model->m_AnimSet;
    gfx::ModelAnim* anim = animSet->m_Anims[0].get();
    if (anim != nullptr && !anim->isEnd()) {
        return;
    }
    if (m_Style->waitAnime != nullptr) {
        animSet->play(m_Style->waitAnime, 0, 0);
    }
    m_State = STATE_PRINT;
}

/** The number of pages of the message with this label. */
s32 GetPageNum(const char* label) {
    nn::font::CharStrmReader reader = font::g_Manager->m_Font.GetCharStrmReader(0);
    reader.Set(g_Manager->getText(BaseLabel(label).c_str()));
    s32 pages = 1;
    for (;;) {
        u16 c = reader.Next();
        if (c == LMS_CHAR_TAG_END) {
            reader.Next();
            reader.Next();
            continue;
        }
        if (c == 0) {
            break;
        }
        if (c == LMS_CHAR_TAG) {
            u16 group = reader.Next();
            u16 type = reader.Next();
            u16 size = reader.Next();
            for (u32 n = size / 2; n != 0; n--) {
                reader.Next();
            }
            if (group == TAG_GROUP_SYSTEM && type == TAG_PAGE_BREAK) {
                pages++;
            }
        }
    }
    return pages;
}

/**
 * The small-talk styles ("FaceSmallTalk", "Audience", "small", "SmallTalk", ...), which do not count as an
 * open window.
 */
bool Message::isSmallTalk() const {
    const char* name = m_Style->name;
    return strcmp(name, "FaceSmallTalk") == 0 || strcmp(name, "Audience") == 0 || strcmp(name, "small") == 0 ||
           strcmp(name, "small_ghost") == 0 || strcmp(name, "small_3d") == 0 || strcmp(name, "SmallTalk") == 0;
}

/** The hash a flag name is kept under in the switch's list. */
static inline u32 FlagHash(const char* name) {
    return crc32(0, name, strlen(name));
}

/** Whether `name` has only ASCII characters. */
static inline bool IsAscii(const std::string& name) {
    for (char c : name) {
        if (c < 0) {
            return false;
        }
    }
    return true;
}

/** Whether the text with this label may be skipped: it was read since the last ClearSkipFlag. */
bool GetSkipFlag(const char* label) {
    // The game flag of the label.
    std::string name;
    name = "GF_MSG_";
    name += BaseLabel(label);
    pouch::detail::vector<u32>& hashes = pouch::g_Switch->m_MessageFlagHashes;
    u32 hash = FlagHash(name.c_str());
    return std::find(hashes.begin(), hashes.end(), hash) != hashes.end();
}

/** Marks the text with this label as read, and as one that may be skipped. */
void SetReadFlag(const char* label) {
    // The game flag of the label.
    std::string name;
    name = "GF_MSG_";
    name += BaseLabel(label);
    if (!IsAscii(name)) {
        return;
    }
    pouch::g_Switch->setGswf(name.c_str(), true);
    pouch::g_Switch->addMessageFlag(name.c_str());
}

/** The label without what follows a '#'. */
std::string BaseLabel(const char* label) {
    std::vector<std::string> parts;
    util::Split(parts, std::string(label), '#');
    if (!parts.empty()) {
        return parts[0];
    }
    return std::string();
}

/** Makes the text with this label one that cannot be skipped. */
void ClearSkipFlag(const char* label) {
    // The game flag of the label.
    std::string name;
    name = "GF_MSG_";
    name += BaseLabel(label);
    if (IsAscii(name)) {
        pouch::detail::vector<u32>& hashes = pouch::g_Switch->m_MessageFlagHashes;
        u32 hash = FlagHash(name.c_str());
        auto it = std::find(hashes.begin(), hashes.end(), hash);
        if (it != hashes.end()) {
            hashes.erase(it);
        }
        // FAKE: an empty asm, so that the code before and after it is not merged or moved.
        FAKE_BARRIER();
    }
}

/** Whether the text with this label was read. */
bool GetReadFlag(const char* label) {
    // The game flag of the label.
    std::string name;
    name = "GF_MSG_";
    name += BaseLabel(label);
    return pouch::g_Switch->getGswf(name.c_str());
}

/** Marks the text with this label as not read. */
void ClearReadFlag(const char* label) {
    // The game flag of the label.
    std::string name;
    name = "GF_MSG_";
    name += BaseLabel(label);
    pouch::g_Switch->setGswf(name.c_str(), false);
}

/**
 * Takes the voice of the player, NPC or partner called `name`: the player's by the message's label, the
 * others' from the character.
 */
void Message::setSpeaker(const char* name) {
    wld::fld::player::PlayerHandle player = wld::fld::player::GetHandle(name, wld::fld::player::PlayerHandle());
    wld::fld::npc::NpcHandle npc = wld::fld::npc::GetHandle(name, wld::fld::npc::NpcHandle());
    wld::fld::party::PartyHandle party = wld::fld::party::GetHandle(name, wld::fld::party::PartyHandle());
    if (player.get() != nullptr) {
        const char* voice = g_Manager->getVoice(m_Label);
        if (voice != nullptr) {
            setVoice(voice);
        }
    } else {
        // For an NPC or a partner, getKeyControl returns the name of its voice.
        wld::chr::Chr* chr = party.get();
        if (chr == nullptr) {
            chr = npc.get();
            if (chr == nullptr) {
                return;
            }
        }
        const char* voice = static_cast<const char*>(chr->getKeyControl());
        if (voice != nullptr) {
            setVoice(voice);
        }
    }
}

/** Places the window above or below its target by where the target is on screen, the tail pointing at it. */
void Message::setPosAuto() {
    math::Vec3 target;
    m_Toge.getTargetPos(&target);
    gfx::Camera* camera = GetCamera3d();
    math::Vec3 screen;
    if (camera == nullptr || !camera->calcScreenPosForMessage(&screen, target)) {
        return;
    }
    // A target low on the screen puts the window at the top, the tail pointing down.
    if (screen.get_y() < 0.2f) {
        setPos(0.0f, 350.0f);
        m_Toge.setDir(Toge::DIR_DOWN);
    } else {
        setPos(0.0f, -300.0f);
        m_Toge.setDir(Toge::DIR_UP);
    }
}

/** Points the tail at the character `chr` and takes its voice. */
void Message::setTargetChr(const wld::chr::ChrHandle& chr) {
    if (chr.get() == nullptr) {
        return;
    }
    // FAKE: a copy of the checked handle, so that the second lookup reads its fields again.
    wld::chr::ChrHandle handle = chr;
    m_Toge.m_TargetChr = handle;
    if (handle.get() != nullptr) {
        m_Toge.m_TargetType = TARGET_CHR;
        m_Toge.m_Visible = true;
    } else {
        m_Toge.m_TargetType = TARGET_POS;
        m_Toge.m_Visible = false;
    }
    setSpeaker(chr.get()->m_Name);
}

// These are functions of their own for msg::pm2::PrintCore (see msg/pm2.h).
namespace pm2 {

/** Points the tail of `message` at the battle unit `unit`, the counterpart of Message::setTargetChr. */
void SetTargetUnit(msg::Message& message, const wld::btl::unit::UnitHandle& unit) {
    if (unit.get() == nullptr) {
        return;
    }
    wld::btl::unit::UnitHandle handle = unit;
    message.m_Toge.m_TargetUnit = handle;
    if (handle.get() != nullptr) {
        message.m_Toge.m_TargetType = msg::Message::TARGET_UNIT;
        message.m_Toge.m_Visible = true;
    } else {
        message.m_Toge.m_TargetType = msg::Message::TARGET_POS;
        message.m_Toge.m_Visible = false;
    }
}

/** Points the tail of `message` at a position. */
void PointTogeAt(msg::Message* message, math::Vec3 pos) {
    math::Vec3 target = pos;
    message->m_Toge.m_Target = target;
    message->m_Toge.m_TargetSet = true;
    message->m_Toge.m_Visible = true;
}

/** Where the tail of a message that `unit` speaks points, from the unit's position on the screen. */
void GetUnitTogeOffset(const wld::btl::unit::BTLUNIT* unit, f32* x, f32* y, f32* z) {
    math::Vec3 sum = unit->m_UnitData->m_TogeOffset + unit->m_TogeOffset;
    f32 facing = static_cast<f32>(unit->m_FaceDirection) * sum.get_x();
    f32 scale = wld::btl::ui::g_DispScale;
    *x = scale * facing;
    *y = scale * sum.get_y();
    *z = scale * sum.get_z();
}

}  // namespace pm2

/** Whether the window has the style "Echo" or "Ending". */
bool Message::isEchoOrEnding() const {
    const char* name = m_Style->name;
    return strcmp(name, "Echo") == 0 || strcmp(name, "Ending") == 0;
}

/** Whether the whole text has been shown. */
bool Message::isTextEnd() const {
    return m_State == STATE_TEXT_END;
}

/** Whether the window waits for the key inside or at the end of the text. */
bool Message::isPageKeyWait() const {
    if (m_Star.m_KeyLock > 0) {
        return false;
    }
    return m_State == STATE_PAGE_KEY || m_State == STATE_KEY;
}

/** Whether the window waits for the key, also before a new page. */
bool Message::isKeyWait() const {
    if (m_Star.m_KeyLock > 0) {
        return false;
    }
    return m_State == STATE_PAGE_KEY || m_State == STATE_KEY || m_State == STATE_NEXT_KEY;
}

/** Whether the window waits to turn the page or turns it. */
bool Message::isNextPageWait() const {
    return m_State == STATE_NEXT_KEY || m_State == STATE_NEXT_PAGE;
}

/** Whether the window has closed. */
bool Message::isFinish() const {
    return m_State == STATE_FINISH;
}

/** Whether a selection that the text opened is running. */
bool Message::isSelect() const {
    return m_State == STATE_SELECT_WAIT || m_State == STATE_SELECT;
}

/** Where the line after the one at `text` starts: behind the line feed or the terminator. */
static inline const u16* NextLine(const u16* text) {
    nn::font::CharStrmReader reader = font::g_Manager->m_Font.GetCharStrmReader(0);
    reader.Set(text);
    for (;;) {
        switch (reader.Next()) {
        case 0:
        case '\n':
            return static_cast<const u16*>(reader.GetCurrentPos());
        case LMS_CHAR_TAG: {
            reader.Next();
            reader.Next();
            u32 size = reader.Next();
            for (u32 n = size / 2; n != 0; n--) {
                reader.Next();
            }
            break;
        }
        case LMS_CHAR_TAG_END:
            reader.Next();
            reader.Next();
            break;
        }
    }
}

/** Reads the first three lines of the text with this label, as UTF-8: a motion and two animation names. */
void Message::Lines::load(const char* label) {
    count = 0;
    const u16* text = g_Manager->getText(label);
    s32 size = g_Manager->getTextSize(label);
    if (size >= 2) {
        s32 left = size / 2;
        do {
            const u16* next = NextLine(text);
            u16 line[0x100];
            g_Manager->copyText(line, sizeof(line), text, static_cast<s32>(next - text - 1) * sizeof(u16), false,
                                false);
            char utf8[0x100];
            nn::util::ConvertStringUtf16NativeToUtf8(utf8, sizeof(utf8), line);
            if (count < MAX) {
                lines[count++] = utf8;
            }
            left -= next - text;
            text = next;
        } while (left > 0);
    }
}

/** Sets the speaker's motion; a character starts it at once. */
void Message::setMotion(const std::string& motion) {
    // FAKE: whether the speaker is there (its character or unit still lives, or the position was set) is written out in
    // each function: as an inline function the switch compiles differently.
    bool found;
    switch (m_Toge.m_TargetType) {
    case TARGET_POS:
        found = m_Toge.m_TargetSet;
        break;
    case TARGET_CHR:
        found = m_Toge.m_TargetChr.get() != nullptr;
        break;
    case TARGET_UNIT:
        found = m_Toge.m_TargetUnit.get() != nullptr;
        break;
    default:
        found = true;
        break;
    }
    if (found) {
        m_Toge.m_Motion = motion.c_str();
        if (!m_Toge.m_Motion.empty()) {
            const char* name = m_Toge.m_Motion.c_str();
            if (m_Toge.m_TargetType == TARGET_CHR) {
                wld::chr::Chr* chr = m_Toge.m_TargetChr.get();
                if (chr != nullptr) {
                    chr->changeMotion(name);
                }
            }
        }
    }
}

/** The animations the speaker plays while talking and while waiting. */
void Message::setChrAnime(const char* talkAnime, const char* stayAnime) {
    // Whether the speaker is there; written out as in setMotion.
    bool found;
    switch (m_Toge.m_TargetType) {
    case TARGET_POS:
        found = m_Toge.m_TargetSet;
        break;
    case TARGET_CHR:
        found = m_Toge.m_TargetChr.get() != nullptr;
        break;
    case TARGET_UNIT:
        found = m_Toge.m_TargetUnit.get() != nullptr;
        break;
    default:
        found = true;
        break;
    }
    if (found) {
        m_Toge.m_StayAnime = stayAnime;
        m_Toge.m_TalkAnime = talkAnime;
    }
}

/** Stops the speaker's talk animation and the voice. */
void Message::stopTalk() {
    // Whether the speaker is there; written out as in setMotion.
    bool found;
    switch (m_Toge.m_TargetType) {
    case TARGET_POS:
        found = m_Toge.m_TargetSet;
        break;
    case TARGET_CHR:
        found = m_Toge.m_TargetChr.get() != nullptr;
        break;
    case TARGET_UNIT:
        found = m_Toge.m_TargetUnit.get() != nullptr;
        break;
    default:
        found = true;
        break;
    }
    if (found) {
        stopTalkAnime();
    }
    if (m_PeraChara != nullptr) {
        stopTalkAnime();
    }
    if (m_VoiceHandle.isValid()) {
        snd::se::Stop(m_VoiceHandle, snd::Fade(0.0f));
    }
}

/** Points the tail at `pos` and shows it. */
void Toge::setTarget(math::Vec3 pos) {
    m_TargetSet = true;
    m_Visible = true;
    m_Target = pos;
}

/** Points the tail in direction `dir` and turns it if it exists already. */
void Toge::setDir(s32 dir) {
    m_Dir = dir;
    if (!m_Created) {
        return;
    }
    if (m_Owner->m_Style->fixedToge) {
        updateFixed();
    } else {
        updateFree();
    }
}

/** The character after the one at `text`, skipping a tag. */
const u16* NextChar(const u16* text) {
    nn::font::CharStrmReader reader = font::g_Manager->m_Font.GetCharStrmReader(0);
    reader.Set(text);
    for (;;) {
        u32 c = reader.Next();
        if (c == LMS_CHAR_TAG) {
            reader.Next();
            reader.Next();
            u32 size = reader.Next();
            for (u32 n = size / 2; n != 0; n--) {
                reader.Next();
            }
        } else if (c == LMS_CHAR_TAG_END) {
            reader.Next();
            reader.Next();
        } else {
            break;
        }
    }
    return static_cast<const u16*>(reader.GetCurrentPos());
}

/** Whether character `count` of the text with this label (line feeds not counted) is white space. */
bool IsSpace(const char* label, s32 count) {
    const u16* text = g_Manager->getText(label);
    s32 size = g_Manager->getTextSize(label);
    bool space = false;
    if (size >= 2) {
        s32 index = 0;
        s32 left = size / 2;
        do {
            space = iswspace(*text) && index == count;
            if (space) {
                break;
            }
            const u16* next = NextChar(text);
            left -= next - text;
            if (*text != '\n') {
                index++;
            }
            text = next;
        } while (left > 0);
    }
    return space;
}

// The text measuring helpers of the UI (they print into a copy of a writer).

namespace {

/** The font index of style `index` of the project, or 0. */
inline s32 StyleFontIndex(const LMS_ProjectBinary* prj, u32 index) {
    if (prj->syl3 == -1) {
        return 0;
    }
    const LMS_StyleTable* table = static_cast<const LMS_StyleTable*>(prj->common.blocks[prj->syl3].data);
    if (index >= table->count) {
        return 0;
    }
    s32 font = table->styles[index].fontIndex;
    return font < 0 ? 0 : font;
}

/** Where the character after the one at `text` starts; a whole tag counts as one character. */
inline const u16* SkipChar(const u16* text) {
    u16 c = text[0];
    s64 step = c == LMS_CHAR_TAG ? text[3] / 2 + 4 : 1;
    return text + step + (c == LMS_CHAR_TAG_END ? 2 : 0);
}

/** Whether `text` starts with a page break tag. */
inline bool IsPageBreak(const u16* text) {
    return (text[1] == TAG_GROUP_SYSTEM) & (text[2] == TAG_PAGE_BREAK);
}

/**
 * Prints `length` units of `text` into a copy of `writer`, gives the writer the copy's cursor and returns the
 * width printed.
 */
inline f32 MeasureText(TextWriter* writer, const u16* text, s32 length) {
    nn::font::TextWriterBase<u16> copy = writer->copyBase();
    f32 width = copy.PrintImpl(text, length, 0, nullptr, nullptr);
    writer->SetCursor(copy.GetCursorX(), copy.GetCursorY());
    return width;
}

}  // namespace

/** Sets the writer's font, size, colour and line space to the text style of `label`. */
// FAKE: always_inline: SetTextStyle's text is inlined in this file and called as a function from the others.
static __attribute__((always_inline)) inline void ApplyTextStyle(TextWriter* writer,
                                                                 const char* label) {
    const UIStyleData* style = g_Manager->getStyleData(label);
    f32 size = style->fontSize;
    writer->SetFontSize(size);
    writer->SetScale(size * (writer->m_BaseScaleX * writer->m_WidthRatio), size * writer->m_BaseScaleY);
    writer->m_Pane->m_NarrowStyle = style->widthRate < 100.0f;
    Manager* manager = g_Manager;
    u32 styleIndex = manager->getStyleIndex(label);
    s32 fontIndex = StyleFontIndex(manager->m_Project->m_Binary, styleIndex);
    writer->SetFont(font::g_Manager->getFont(fontIndex));
    writer->SetTextColor(g_Manager->getTextColor(label));
    writer->SetLineSpace(static_cast<f32>(-style->lineSpace));
}

/** Gives the writer the font, size, colour and line space of the style of the text with this label. */
void SetTextStyle(TextWriter* writer, const char* label) {
    ApplyTextStyle(writer, label);
}

/** Makes the writer's colour the project's "WHITE". */
void SetTextColorWhite(TextWriter* writer) {
    LMS_Color color;
    LMS_GetColorByLabel(g_Manager->m_Project->m_Binary, "WHITE", &color);
    nn::util::Color4u8 white;
    white.r = color.r;
    white.g = color.g;
    white.b = color.b;
    white.a = color.a;
    writer->SetTextColor(white);
}

namespace {

/** The colour called `label` in the message project. */
inline nn::util::Color4u8 GetLabelColor(const char* label) {
    Manager* manager = g_Manager;
    LMS_Color color;
    LMS_GetColorByLabel(manager->m_Project->m_Binary, label, &color);
    nn::util::Color4u8 result;
    result.r = color.r;
    result.g = color.g;
    result.b = color.b;
    result.a = color.a;
    return result;
}

}  // namespace

/** The project's "BLACK" or "WHITE". */
nn::util::Color4u8 GetBlackOrWhite(bool black) {
    return black ? GetLabelColor("BLACK") : GetLabelColor("WHITE");
}

/** The project's colour `label`. */
// FAKE: a function of its own, not inline: ui::SetupTextUI then ends in a jump to its last call, as in the
// original.
nn::util::Color4u8 GetColorByLabel(const char* label) {
    return GetLabelColor(label);
}

/** The width of `count` lines of `text` (`length` units) from line `first`, printed with `writer`. */
f32 CalcLinesWidth(TextWriter* writer, const u16* text, s32 length, s32 first, s32 count) {
    // Find the start of line `first` (a page break ends a line too).
    const u16* start = text;
    s32 line = 0;
    if (first != 0) {
        const u16* p = text;
        for (;;) {
            u16 c = *p;
            start = p + 1;
            if (c == '\n') {
                line++;
                p = start;
            } else {
                if (c == 0) {
                    break;
                }
                if (c == LMS_CHAR_TAG) {
                    line += (p[1] == TAG_GROUP_SYSTEM) & (p[2] == TAG_PAGE_BREAK);
                }
                start = p = SkipChar(p);
            }
            if (line == first) {
                break;
            }
        }
    }
    // Measure up to the end of line `first + count - 1`.
    const u16* end = text + length;
    const u16* p = start;
    s32 printLength;
    for (;;) {
        if (end <= p) {
            printLength = p - start;
            break;
        }
        const u16* next = p + 1;
        u16 c = *p;
        if (c == '\n') {
            if (first + count < line + 2) {
                printLength = next - start - 1;
                break;
            }
            line++;
            p = next;
            continue;
        }
        if (c == LMS_CHAR_TAG) {
            if (IsPageBreak(p)) {
                if (first + count < line + 2) {
                    printLength = next - start - 1;
                    break;
                }
                line++;
            }
        } else if (c == 0) {
            printLength = next - start;
            break;
        }
        p = SkipChar(p);
    }
    return MeasureText(writer, start, printLength);
}

/** Stores `text` as insert value `i`. */
// FAKE: a function of its own: written in place, its Value takes another place on the stack.
static inline void SetTextValue(pm2::InsertValues& values, s32 i, const char* text) {
    values.values[i] = Message::Value(text);
}

/** The width of lines `first` to `first + count - 1` of the text with this label, with two texts inserted. */
f32 CalcLabelLinesWidth(TextWriter* writer, const char* label, s32 first, s32 count, const char* text0,
                        const char* text1) {
    ApplyTextStyle(writer, label);
    char16_t text[0x400];
    pm2::InsertValues values;
    SetTextValue(values, 0, text0);
    SetTextValue(values, 1, text1);
    s32 length = pm2::ExpandText(values, text, 0x800, label);
    return CalcLinesWidth(writer, AsU16(text), length, first, count);
}

/** The width of page `page` of `text`. */
f32 CalcPageWidth(TextWriter* writer, const u16* text, s32 length, s32 page) {
    // Find the start of page `page`.
    const u16* start = text;
    if (page != 0) {
        s32 pages = 0;
        const u16* p = text;
        do {
            u16 c = *p;
            start = p + 1;
            if (c == LMS_CHAR_TAG) {
                pages += IsPageBreak(p);
            } else if (c == 0) {
                break;
            }
            start = p = SkipChar(p);
        } while (pages != page);
    }
    // Measure up to the next page break.
    const u16* p = start;
    const u16* end = text + length;
    s32 printLength;
    while (true) {
        if (end <= p) {
            // FAKE: extra uses of `p`, which change nothing: with them the compiler treats `p` and `end` as in the
            // original.
            FAKE_USE_VOLATILE(p);
            FAKE_USE_VOLATILE(p);
            FAKE_USE_VOLATILE(p);
            printLength = p - start;
            break;
        }
        const u16* cur = p;
        u16 c = *p++;
        if (c == LMS_CHAR_TAG) {
            if (IsPageBreak(cur)) {
                printLength = (p - start) - 1;
                break;
            }
        } else if (c == 0) {
            printLength = p - start;
            break;
        }
        p = SkipChar(cur);
    }
    return MeasureText(writer, start, printLength);
}

/**
 * Prints the text of `label` in its own style, moves the writer's cursor behind it and returns its width. The
 * writer keeps that style.
 */
// FAKE: SetTextStyle and MeasureText written out, with the font size, scale, font and cursor stored by their
// offsets in the TextWriter: the original reaches these fields from the derived object, not from its base.
f32 PrintLabel(TextWriter* writer, const char* label) {
    u8* raw = reinterpret_cast<u8*>(writer);
    const UIStyleData* style = g_Manager->getStyleData(label);
    f32 fontSize = style->fontSize;
    *reinterpret_cast<f32*>(raw + 0x2c) = fontSize;  // SetFontSize
    f32 scaleX = fontSize * (writer->m_BaseScaleX * writer->m_WidthRatio);
    f32 scaleY = fontSize * writer->m_BaseScaleY;
    *reinterpret_cast<f32*>(raw + 0x14) = scaleX;  // SetScale
    *reinterpret_cast<f32*>(raw + 0x18) = scaleY;
    writer->m_Pane->m_NarrowStyle = style->widthRate < 100.0f;
    Manager* manager = g_Manager;
    u32 styleIndex = manager->getStyleIndex(label);
    s32 fontIndex = StyleFontIndex(manager->m_Project->m_Binary, styleIndex);
    *reinterpret_cast<const nn::font::Font**>(raw + 0x30) = font::g_Manager->getFont(fontIndex);  // SetFont
    writer->SetTextColor(g_Manager->getTextColor(label));
    writer->SetLineSpace(static_cast<f32>(-style->lineSpace));
    const u16* text = g_Manager->getText(label);
    s32 size = g_Manager->getTextSize(label);
    s32 length = size / 2;
    nn::font::TextWriterBase<u16> copy = writer->copyBase();
    f32 width = copy.PrintImpl(text, length, 0, nullptr, nullptr);
    *reinterpret_cast<f32*>(raw + 0x1c) = copy.GetCursorX();  // SetCursor
    *reinterpret_cast<f32*>(raw + 0x20) = copy.GetCursorY();
    return width;
}

/** The width of character `index` of the text with this label, with the number `value` inserted. */
f32 CalcCharWidth(TextWriter* writer, const char* label, s32 index, s32 value) {
    char16_t buffer[0x100];
    pm2::InsertValues values;
    values.values[0] = Value(value);
    s32 left = pm2::ExpandText(values, buffer, 0x200, label);
    const u16* text = AsU16(buffer);
    if (left > 0 && index > 0) {
        do {
            const u16* next = NextChar(text);
            left -= static_cast<s32>(next - text);
            if (*text != '\n') {
                index--;
            }
            text = next;
        } while (left > 0 && index > 0);
    }
    const u16* end = NextChar(text);
    return MeasureText(writer, text, end - text);
}

/** The width and height of the text of `label` in the writer's present style. */
// FAKE: noinline: the original calls it as a function at all four places.
__attribute__((noinline)) math::Vec2 CalcTextSize(TextWriter* writer, const char* label) {
    nn::font::Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
    const u16* text = g_Manager->getText(label);
    writer->CalcStringRect(&rect, text, g_Manager->getTextSize(label) / 2);
    return math::Vec2(rect.GetWidth(), rect.GetHeight());
}

/** Where the line through the points `fromVec` and `toVec` meets the plane y = -`height`, for Message::update. */
// FAKE: a second IntersectPlane that takes the points as plain vectors, as the original passes them here.
__attribute__((noinline)) static void IntersectPlaneVec(math::Vec3* out, float32x4_t fromVec,
                                                        float32x4_t toVec, f32 height) {
    math::Vec3 from(fromVec);
    math::Vec3 to(toVec);
    math::Vec3 dir = to - from;
    dir.Normalize();
    const math::Vec3 up(0.0f, 1.0f, 0.0f);
    f32 t = -(from.Dot(up) + height) / dir.Dot(up);
    out->_v = (from + dir * t)._v;
}

/** Where the line through `from` and `to` meets the plane y = -`height`. */
void IntersectPlane(math::Vec3 from, math::Vec3 to, f32 height, math::Vec3* out) {
    math::Vec3 dir = to - from;
    dir.Normalize();
    const math::Vec3 up(0.0f, 1.0f, 0.0f);
    f32 t = -(from.Dot(up) + height) / dir.Dot(up);
    *out = from + dir * t;
}

namespace {

/** The world position `p` of a locator as a math::Vec3. */
inline const math::Vec3& WorldPosVec(const math::Vec3& p) {
    return p;
}

/** The part of `unit` that speaks: the one set for talking, else its body. */
inline wld::btl::unit::UNITPARTS* GetTalkParts(wld::btl::unit::BTLUNIT* unit) {
    s32 id = unit->m_TalkBodyId;
    if (id == -1) {
        for (wld::btl::unit::UNITPARTS* parts = unit->m_Parts; parts != nullptr;
             parts = parts->m_Next) {
            if (parts->m_Attribute & wld::btl::unit::PARTSATTR_Body) {
                id = parts->getId();
                break;
            }
        }
    }
    wld::btl::unit::UNITPARTS* parts = unit->getParts(id);
    // FAKE: an empty asm hides `parts`; otherwise the compiler takes it as never null and drops tests that the
    // original keeps.
    FAKE_VALUE(parts);
    return parts;
}

}  // namespace

/**
 * Starts the speaker's talk animation: the character's or battle unit's, or the paper model's in the window.
 */
void Message::startTalk() {
    // Whether the speaker is there; written out as in setMotion.
    bool found;
    switch (m_Toge.m_TargetType) {
    case TARGET_POS:
        found = m_Toge.m_TargetSet;
        break;
    case TARGET_CHR:
        found = m_Toge.m_TargetChr.get() != nullptr;
        break;
    case TARGET_UNIT:
        found = m_Toge.m_TargetUnit.get() != nullptr;
        break;
    default:
        found = true;
        break;
    }
    if (found) {
        m_TalkEndState = TALK_PLAY;
        const char* anime = m_Toge.m_TalkAnime.c_str();
        if (m_Toge.m_TargetType == TARGET_CHR) {
            // FAKE: makes the compiler read the target handle again for the second lookup.
            FAKE_CLOBBER();
            wld::chr::Chr* chr = m_Toge.m_TargetChr.get();
            if (chr != nullptr && chr->hasTalkAnime(anime)) {
                m_Toge.m_TargetChr.get()->startTalk(anime);
                m_Toge.m_TalkWait = static_cast<s32>(m_Toge.m_TargetChr.get()->getMainAnimeEndFrame() * 0.5f * 1.5f);
            }
        } else if (m_Toge.m_TargetType == TARGET_UNIT) {
            // FAKE: makes the compiler read the target handle again for the second lookup.
            FAKE_CLOBBER();
            wld::btl::unit::BTLUNIT* unit = m_Toge.m_TargetUnit.get();
            if (unit != nullptr) {
                GetTalkParts(unit)->changeTalkPose(anime, 0, true);
            }
        }
        m_TalkState = TALK_PLAY;
    }
    if (m_PeraChara != nullptr) {
        if (m_PeraAnime != "N_TalkA1") {
            m_PeraAnime = "N_TalkA1";
            m_PeraChara->m_AnimSet->play("N_TalkA1", 0, 0);
        }
        m_TalkEndState = TALK_PLAY;
        gfx::ModelAnim* anim = m_PeraChara->m_AnimSet->m_Anims[0].get();
        s32 wait = 0;
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            wait = static_cast<s32>(anim->m_FrameCtrl->m_EndFrame * 0.5f * 1.5f);
        }
        m_PeraTalkWait = wait;
        m_TalkState = TALK_PLAY;
    }
}

/**
 * Plays the window's voice, or the system sound when there is none. The voices SE_SYS_MSG_KAG* start with
 * the ghost's sound, once.
 */
void Message::playVoice() {
    if (m_Skip) {
        return;
    }
    if (m_VoiceDisabled) {
        m_VoicePlayed = true;
        return;
    }
    // The SE_SYS_MSG_KAG voices start with the ghost's sound, once.
    if (m_VoiceCount == 0 && (m_Voice == "SE_SYS_MSG_KAG" || m_Voice == "SE_SYS_MSG_KAG_PCHBK")) {
        snd::se::Play("", "SE_SYS_MSG_KAG_Ghost", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    m_VoiceCount++;
    m_VoicePlayed = true;
    if (m_Voice.empty()) {
        snd::VoiceHandle handle = snd::se::Play("", "SE_SYS_MSG_System", snd::Fade(0.0f), 0.0f, 1.0f);
        if (m_VoicePan != 0.0f) {
            snd::se::SetPan(handle, m_VoicePan, 0.0f);
        }
        return;
    }
    if (m_Voice == "SE_SYS_MSG_Letter") {
        // The letter sound plays to its end before it starts again.
        if (m_VoiceHandle.isValid()) {
            return;
        }
        m_VoiceHandle = snd::se::Play("", m_Voice.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        return;
    }
    snd::VoiceHandle handle = snd::se::Play("", m_Voice.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    if (m_VoicePan != 0.0f) {
        snd::se::SetPan(handle, m_VoicePan, 0.0f);
    }
}

namespace {

/** The names of the tail's locators, by direction. */
const char* const TAIL_NAMES[] = {"Tail_U", "Tail_D", "Tail_L", "Tail_R"};

}  // namespace

/**
 * Finds the window's Tail_U, Tail_D, Tail_L and Tail_R locators that are not found yet, and hooks a
 * MulTranslateVec3 callback on each.
 */
void Toge::createTails() {
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 4; i++) {
        if (m_TailLocators[i] != nullptr) {
            continue;
        }
        const nn::g3d::SkeletonObj* skeleton =
            static_cast<nn::g3d::ModelObj*>(m_Owner->m_Model->getG3dModel())->GetSkeleton();
        if (gfx::lct::FindBoneIndex(skeleton, TAIL_NAMES[i]) == -1) {
            continue;
        }
        m_TailLocators[i] = m_Owner->m_Model->m_Locators->find(TAIL_NAMES[i]);
        if (m_TailLocators[i] != nullptr) {
            m_TailLocators[i]->m_IsEnabled = true;
            m_TailOrders[i] = m_TailLocators[i]->createSrtOrder_MulTranslateVec3(nullptr);
        }
    }
}

namespace {

/** Shows or hides a tail locator. */
inline void ShowTail(gfx::lct::Locator* locator, bool show) {
    if (show) {
        if (!locator->m_IsVisible) {
            if (!locator->m_IsEnabled) {
                locator->m_IsEnabled = true;
            }
            locator->m_IsVisible = true;
        }
    } else {
        if (!locator->m_IsEnabled) {
            locator->m_IsEnabled = true;
        }
        locator->m_IsVisible = false;
    }
}

/** The frame of the Tail_Pos animation for a fixed tail's place `fix` (Toge::m_Fix). */
// FAKE: annotations: each test reads the place anew, so that the tests are not turned into a table.
inline s32 TogeFixFrame(s32 fix) {
    s32 frame = 1;
    if (__builtin_annotation(fix, "fake") == Toge::FIX_RIGHT)
        frame = 4;
    if (__builtin_annotation(fix, "fake") == Toge::FIX_MIDDLE_LEFT)
        frame = 2;
    if (__builtin_annotation(fix, "fake") == Toge::FIX_MIDDLE_RIGHT)
        frame = 3;
    // FAKE: annotations, as above.
    if (__builtin_annotation(fix, "fake") == Toge::FIX_CENTER)
        frame = 2;
    if (__builtin_annotation(fix, "fake") == Toge::FIX_SIDE_LEFT)
        frame = 0;
    if (__builtin_annotation(fix, "fake") == Toge::FIX_SIDE_RIGHT)
        frame = 5;
    if (__builtin_annotation(fix, "fake") == Toge::FIX_UP_LEFT)
        frame = 9;
    // FAKE: annotations, as above.
    if (__builtin_annotation(fix, "fake") == Toge::FIX_UP_RIGHT)
        frame = 6;
    if (__builtin_annotation(fix, "fake") == Toge::FIX_UP_MIDDLE_LEFT)
        frame = 8;
    if (__builtin_annotation(fix, "fake") == Toge::FIX_UP_MIDDLE_RIGHT)
        frame = 7;
    return frame;
}

}  // namespace

/**
 * Turns and shows the tail of the styles with a fixed one: its place is a frame of the window's Tail_Pos
 * animation.
 */
void Toge::updateFixed() {
    if (m_ShownDir != m_Dir) {
        m_ShownDir = m_Dir;
        gfx::ModelAnimSet* animSet = m_Owner->m_Model->m_AnimSet;
        if (animSet->hasAnime("Tail_Pos")) {
            s32 frame;
            // FAKE: annotation: as in TogeFixFrame.
            if (__builtin_annotation(m_Fix, "fake") != FIX_AUTO) {
                frame = TogeFixFrame(m_Fix);
            } else {
                // Left, middle or right of the window by where the target is on screen.
                union TargetBuf {
                    math::Vec3 v;
                    TargetBuf() {}
                } targetBuf;
                math::Vec3& target = targetBuf.v;
                math::Vec3 pos(0.0f, 0.0f, 0.0f);
                static const math::Vec3 s_ScreenCenter = nn::util::Vector3f::ConstantZero;
                gfx::Camera* camera = GetCamera3d();
                target.Set(0.0f, 0.0f, 0.0f);
                getTargetPos(&target);
                pos.Set(0.0f, 0.0f, 0.0f);
                if (camera != nullptr) {
                    if (camera->calcScreenPosForMessage(&pos, target)) {
                        f32 x = pos.get_x() * 1920.0f * 0.5f + s_ScreenCenter.get_x();
                        f32 y = pos.get_y() * 1080.0f * 0.5f + s_ScreenCenter.get_y();
                        // FAKE: an empty asm hides `y` from the optimiser.
                        FAKE_VALUE_FP(y);
                        f32 cx = std::fmin(std::fmax(x, -960.0f), 960.0f);
                        f32 cy = std::fmin(std::fmax(y, -360.0f), 360.0f);
                        pos.set_x(cx);
                        pos.set_y(cy);
                    } else {
                        pos.set_x(-3840.0f);
                        pos.set_y(-2160.0f);
                    }
                }
                f32 windowX = m_Owner->m_Pos.get_x();
                Manager* mgr = g_Manager;
                // FAKE: an empty asm hides `mgr` from the optimiser.
                FAKE_VALUE(mgr);
                if (windowX < pos.get_x()) {
                    f32 margin = static_cast<f32>(mgr->m_TogeAutoMargin);
                    frame = windowX + margin < pos.get_x() ? 4 : 3;
                } else {
                    f32 margin = static_cast<f32>(mgr->m_TogeAutoMargin);
                    frame = windowX - margin > pos.get_x() ? 1 : 2;
                }
            }
            m_Owner->m_Model->m_AnimSet->play("Tail_Pos", 1, 0);
            if (m_Owner->m_Model->m_AnimSet->m_Anims[1] != nullptr) {
                if (m_Owner->m_Model->m_AnimSet->m_Anims[1]->m_FrameCtrl != nullptr) {
                    m_Owner->m_Model->m_AnimSet->m_Anims[1]->setFrame(static_cast<f32>(frame));
                }
            }
            if (m_Owner->m_Model->m_AnimSet->m_Anims[1] != nullptr) {
                m_Owner->m_Model->m_AnimSet->m_Anims[1]->m_Speed = 0.0f;
            }
        }
    }
    gfx::lct::Locator* locator = m_TailLocator;
    if (locator != nullptr) {
        ShowTail(locator, m_Visible);
    }
}

/** Turns and shows the tail of the other styles, which have a locator for each direction. */
void Toge::updateFree() {
    if (m_ShownDir == m_Dir) {
        for (s32 i = 0; i < 4; i++) {
            gfx::lct::Locator* locator = m_TailLocators[i];
            if (locator != nullptr) {
                ShowTail(locator, m_ShownDir == i && m_Visible);
            }
        }
        return;
    }
    m_ShownDir = m_Dir;
    if (!m_Owner->m_Style->tailAnime) {
        return;
    }
    for (s32 i = 0; i < 4; i++) {
        gfx::lct::Locator* locator = m_TailLocators[i];
        if (locator != nullptr) {
            ShowTail(locator, m_ShownDir == i && m_Visible);
        }
    }
    if (m_Owner->m_Model->m_AnimSet->hasAnime(TAIL_NAMES[m_ShownDir])) {
        m_Owner->m_Model->m_AnimSet->play(TAIL_NAMES[m_ShownDir], 1, 0);
    } else if (m_Owner->m_Model->m_AnimSet->hasAnime("Tail_Off")) {
        m_Owner->m_Model->m_AnimSet->play("Tail_Off", 1, 0);
    }
}

/** The box of a text pane's text. */
void CalcPaneBox(gfx::shapes::TextPane* pane, math::Vec3* min, math::Vec3* max);

/** The page break and the text addText appends. */
static char16_t s_AddText[0x2000];

/** Stores `v` as insert value `n`. */
// FAKE: a function of its own that takes the value by value: the copy then has the place on the stack it has in the
// original.
static inline void SetValue(pm2::InsertValues& values, s32 n, Value v) {
    values.values[n] = v;
}

/**
 * Appends a page break and the expanded text of `param`'s label to the text, taking its insert values; the
 * text scrolls on to it.
 */
void Message::addText(const MessageParam& param) {
    nn::util::Vector3fType min;
    nn::util::Vector3fType max;
    nn::util::Strlcpy(m_Label, param.label != nullptr ? param.label : "<noname>", sizeof(m_Label));
    m_Skippable = false;
    if (!isSmallTalk() && GetSkipFlag(m_Label)) {
        m_Skippable = true;
    }
    SetReadFlag(param.label);
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 n = 0; n < 8; n++) {
        SetValue(m_Values, n, param.values.values[n]);
    }
    // A page break, then the expanded text.
    s_AddText[0] = LMS_CHAR_TAG;
    s_AddText[1] = TAG_GROUP_SYSTEM;
    s_AddText[2] = TAG_PAGE_BREAK;
    s_AddText[3] = 0;
    size_t length = pm2::ExpandText(m_Values, &s_AddText[4], 0x1ffc, m_Label);
    // Drop the pages already shown, then append.
    std::memcpy(m_Text, &m_Text[m_PageTop], (m_TextLength - m_PageTop) * sizeof(u16));
    s32 top = m_PageTop;
    m_PageTop = 0;
    m_TextLength -= top;
    m_TextPos -= top;
    std::memcpy(&m_Text[m_TextLength], s_AddText, (length + 4) * sizeof(u16));
    m_TextLength += length + 4;
    m_Text[m_TextLength] = 0;
    m_TextPos += 4;
    if (isEchoOrEnding()) {
        m_State = STATE_SCROLL_OUT;
        return;
    }
    if (m_Model != nullptr) {
        // Scroll the text up by the height of the text pane.
        getTextPane()->m_Locator->getShapeBounds(&min, &max);
        f32 height = max._v[1] - min._v[1];
        if (m_ScrollTo != height) {
            // Everything is read before the first store.
            Manager* manager = g_Manager;
            hid::Manager* input = hid::g_Manager;
            s32 num = m_ScrollFrameNum;
            s32 add = manager->m_AddScrollFrames;
            bool hold = input->m_Hold.b;
            m_ScrollFrom = m_ScrollY;
            m_ScrollFrame = 0.0f;
            s32 frames = std::min(num, add);
            if (hold) {
                frames = 0;
            }
            m_ScrollFrames = static_cast<f32>(frames);
            m_ScrollInterp = math::MOVE_TYPE_SIN;
            m_ScrollTo = height;
        }
        m_VoiceCount = 0;
    }
    m_State = STATE_NEXT_PAGE;
}

/** The object `handle` names, as the handle table keeps it (as::HandlePtr); null when it is gone. */
// FAKE: stands in for as::Handle<T>::get with its cast left out, so that the null test before the use of
// m_Parent stays.
static inline as::HandlePtr* GetHandlePtr(const as::ContextHandle& handle) {
    if (handle.m_Index == as::HandlePtr::INVALID_INDEX) {
        return nullptr;
    }
    as::HandleEntry& entry = as::g_HandleTable[handle.m_Index];
    if (entry.ptr == nullptr) {
        return nullptr;
    }
    return entry.serial == handle.m_Serial ? entry.ptr : nullptr;
}

/**
 * Runs the script function `decl` ("void name(void)") of the script `context` runs, or of the script of its
 * function's module when that has none, in a child context that takes over the context's characters and work
 * variables.
 */
static void RunCallback(as::Context* context, const char* decl) {
    as::ScriptHandle script(context->m_Script.get());
    as::Manager* manager = as::g_Manager;
    as::Script* caller = static_cast<as::Script*>(context->m_Module->GetCustomPointer());
    if (manager->findFunction(script.get(), decl, caller, false) == nullptr) {
        const char* module = context->m_ScriptContext->GetFunction(0)->GetModuleName();
        script = as::g_Manager->findScript(module);
    }
    as::Script* target = script.get();
    if (target == nullptr) {
        return;
    }
    as::ContextHandle child;
    {
        as::ContextHandle created = as::g_Manager->createContext(
            target->m_Name, script, decl, context->m_Priority, context->m_RunCtrl, as::CONTEXT_MAIN_THREAD);
        memcpy(&child, &created, sizeof(child));
    }
    as::Context* run = child.get();
    if (run == nullptr) {
        return;
    }
    run->m_Gmap = context->m_Gmap;
    run->m_Player = context->m_Player;
    run->m_Npc = context->m_Npc;
    run->m_Party = context->m_Party;
    run->m_Mobj = context->m_Mobj;
    run->m_Item = context->m_Item;
    run->m_BattleUnitId = context->m_BattleUnitId;
    run->m_InheritWork[0].setVariable(context->m_InheritWork[0]);
    run->m_InheritWork[1].setVariable(context->m_InheritWork[1]);
    run->m_InheritData = context->m_InheritData;
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < as::LOCAL_WORK_COUNT; i++) {
        child.get()->m_LocalWork[i].setVariable(context->m_LocalWork[i]);
    }
    static_cast<as::Context*>(GetHandlePtr(child))->m_Parent = as::ContextHandle(context);
    child.get()->m_Flags |= as::Context::FLAG_CHILD;
}

namespace {

/** The end of the page at `text`: the start of its page break, or the character after its terminator. */
inline const u16* FindPageEnd(const u16* text, const nn::font::Font& font) {
    nn::font::CharStrmReader reader = font.GetCharStrmReader(0);
    reader.Set(text);
    for (;;) {
        const u16* pos = static_cast<const u16*>(reader.GetCurrentPos());
        u32 ch = reader.Next();
        if (ch == 0) {
            return static_cast<const u16*>(reader.GetCurrentPos());
        }
        if (ch == LMS_CHAR_TAG) {
            u32 group = reader.Next();
            u32 type = reader.Next();
            u32 size = reader.Next();
            for (u32 n = size / 2; n != 0; n--) {
                reader.Next();
            }
            if (group == TAG_GROUP_SYSTEM && type == TAG_PAGE_BREAK) {
                return pos;
            }
        } else if (ch == LMS_CHAR_TAG_END) {
            reader.Next();
            reader.Next();
        }
    }
}

/** Where the line at `text` ends: behind its line feed, its page break or the terminator. */
inline const u16* FindLineEnd(nn::font::CharStrmReader& reader, const u16* text) {
    reader.Set(text);
    for (;;) {
        u32 ch = reader.Next();
        switch (ch) {
        case 0:
        case '\n':
            return static_cast<const u16*>(reader.GetCurrentPos());
        case LMS_CHAR_TAG_END:
            reader.Next();
            reader.Next();
            break;
        case LMS_CHAR_TAG: {
            u32 group = reader.Next();
            u32 type = reader.Next();
            u32 size = reader.Next();
            for (u32 n = size / 2; n != 0; n--) {
                reader.Next();
            }
            if (group == TAG_GROUP_SYSTEM && type == TAG_PAGE_BREAK) {
                return static_cast<const u16*>(reader.GetCurrentPos());
            }
            break;
        }
        }
    }
}

/** Fills `rect` with the rectangle the `length` units at `text` take printed by `writer`. */
inline void TextRect(nn::font::Rectangle* rect, const nn::font::TextWriterBase<u16>& writer, const u16* text,
                     s32 length) {
    *rect = {0.0f, 0.0f, 0.0f, 0.0f};
    writer.CalcStringRect(rect, text, length);
}

/** The width of `length` units of `text` printed with `writer`, in whole pixels. */
inline s32 TextWidth(const nn::font::TextWriterBase<u16>& writer, const u16* text, s32 length) {
    nn::font::Rectangle rect;
    TextRect(&rect, writer, text, length);
    return static_cast<s32>(rect.right - rect.left);
}

/** The height of `length` units of `text` printed with `writer`, in whole pixels. */
inline s32 TextHeight(const nn::font::TextWriterBase<u16>& writer, const u16* text, s32 length) {
    nn::font::Rectangle rect;
    TextRect(&rect, writer, text, length);
    return static_cast<s32>(rect.bottom - rect.top);
}

}  // namespace

/**
 * Where the window's text starts: at the style's place, with the page centred vertically and a small talk's first line
 * centred horizontally where the message asks for it.
 */
void Message::calcTextPos(f32* x, f32* y) {
    const f32* srcX;
    const f32* srcY;
    switch (sys::g_Language) {
    case nn::settings::Language_AmericanEnglish:
    case nn::settings::Language_French:
    case nn::settings::Language_German:
    case nn::settings::Language_Italian:
    case nn::settings::Language_Spanish:
    case nn::settings::Language_Dutch:
    case nn::settings::Language_Portuguese:
    case nn::settings::Language_Russian:
    case nn::settings::Language_BritishEnglish:
    case nn::settings::Language_CanadianFrench:
    case nn::settings::Language_LatinAmericanSpanish:
        srcX = &m_Style->textXAlt;
        srcY = &m_Style->textYAlt;
        break;
    default:
        srcX = &m_Style->textX;
        srcY = &m_Style->textY;
        break;
    }
    f32 posX = *srcX;
    f32 posY;
    if (!m_CenterLines && !m_CenterPage) {
        posY = *srcY;
    } else {
        // Centre the page vertically.
        s32 height;
        {
            const u16* page = &m_Text[m_PageTop];
            const u16* end = FindPageEnd(page, font::g_Manager->m_Font);
            nn::font::Rectangle rect;
            TextRect(&rect, *getTextWriter(), &m_Text[m_PageTop], static_cast<s32>(end - page) - 1);
            height = static_cast<s32>(rect.bottom - rect.top);
        }
        s32 lineOffset = 0;
        if (g_Manager->m_CenterByLineHeight) {
            // The tallest character of each line, printed by a copy of the writer.
            TextWriter writer(*getTextWriter());
            s32 lineHeights[16] = {};
            const u16* text = &m_Text[m_PageTop];
            nn::font::CharStrmReader reader = font::g_Manager->m_Font.GetCharStrmReader(0);
            reader.Set(text);
            s32 line = 0;
            for (;;) {
                u32 ch = reader.Next();
                if (ch == '\n') {
                    line++;
                } else if (ch == 0) {
                    break;
                }
                s32& lineHeight = lineHeights[line];
                if (static_cast<u32>(line) > 15) {
                    goto overflow;
                }
                if (iswprint(ch)) {
                    f32 h = writer.GetFontHeight();
                    if (h < 0.0f) {
                        h = -h;
                    }
                    if (h > static_cast<f32>(lineHeight)) {
                        lineHeight = static_cast<s32>(h);
                    }
                }
                if (ch == LMS_CHAR_TAG) {
                    u32 group = reader.Next();
                    u32 type = reader.Next();
                    u32 size = reader.Next();
                    const u16* params = static_cast<const u16*>(reader.GetCurrentPos());
                    for (u32 n = size / 2; n != 0; n--) {
                        reader.Next();
                    }
                    if (group == TAG_GROUP_SYSTEM && type == TAG_PAGE_BREAK) {
                        break;
                    }
                    if (group == TAG_GROUP_SYSTEM && type == TAG_SIZE) {
                        f32 scale = static_cast<f32>(params[0]) * 0.01f;
                        bool plusX = writer.GetScaleX() >= 0.0f;
                        bool plusY = writer.GetScaleY() >= 0.0f;
                        writer.m_BaseScaleX = plusX ? scale : -scale;
                        writer.m_BaseScaleY = plusY ? scale : -scale;
                        writer.SetScale(writer.GetFontSize() * (writer.m_BaseScaleX * writer.m_WidthRatio),
                                        writer.GetFontSize() * writer.m_BaseScaleY);
                    } else if (group == TAG_GROUP_SYSTEM && type == TAG_FONT) {
                        u32 fontIndex = params[0];
                        writer.SetFont(font::g_Manager->getFont(fontIndex));
                    }
                } else if (ch == LMS_CHAR_TAG_END) {
                    reader.Next();
                    reader.Next();
                }
            }
            // The last line moves the text up by a quarter of what it is taller than the first.
            if (lineHeights[line] >= 1) {
                lineOffset = (lineHeights[line] - lineHeights[0]) / 4;
            }
        overflow:;
        }
        posY = static_cast<f32>(lineOffset + height / 2);
    }
    if (isSmallTalk()) {
        // Centre the first line horizontally.
        TextWriter* writer = getTextWriter();
        nn::font::CharStrmReader reader = writer->GetFont()->GetCharStrmReader(0);
        const u16* line = &m_Text[m_PageTop];
        const u16* end = FindLineEnd(reader, line);
        nn::font::Rectangle rect;
        TextRect(&rect, *writer, line, static_cast<s32>(end - line));
        posX = rect.GetWidth() * -0.5f;
    }
    *x = posX;
    *y = posY;
}

/** The number of message window styles in the UI data. */
static inline s32 MessageStyleCount() {
    wld::res::ResElf* elf = g_Wld->m_UiData.getAs<wld::res::ResElf>();
    if (elf->m_File == nullptr) {
        return 0;
    }
    const MessageStyle* styles =
        static_cast<const MessageStyle*>(elf->getSymbol("wld::fld::data::s_uiMessageData"));
    if (styles == nullptr) {
        return 0;
    }
    s32 count = 0;
    for (const MessageStyle* style = styles; style->name != nullptr; style++) {
        count++;
    }
    return count;
}

/** Message window style `index` of the UI data, or null. */
static inline const MessageStyle* FindMessageStyle(s32 index) {
    wld::res::ResElf* elf = g_Wld->m_UiData.getAs<wld::res::ResElf>();
    if (elf->m_File != nullptr) {
        const MessageStyle* styles =
            static_cast<const MessageStyle*>(elf->getSymbol("wld::fld::data::s_uiMessageData"));
        if (styles != nullptr) {
            s32 count = 0;
            for (const MessageStyle* style = styles; style->name != nullptr; style++) {
                count++;
            }
            if (index < count) {
                return &styles[index];
            }
        }
    }
    return nullptr;
}

namespace {

/** The width of `length` units of `text` printed with `writer`. */
inline f32 CalcStringWidth(const TextWriter& writer, const char16_t* text, s32 length) {
    nn::font::Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
    writer.CalcStringRect(&rect, AsU16(text), length);
    return rect.GetWidth();
}
/** The height of `length` units of `text` printed with `writer`. */
inline f32 CalcStringHeight(const TextWriter& writer, const char16_t* text, s32 length) {
    nn::font::Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
    writer.CalcStringRect(&rect, AsU16(text), length);
    return rect.GetHeight();
}

/** The distance from a line of a window's text to the next. */
inline f32 GetLineDistance() {
    switch (sys::g_Language) {
    case nn::settings::Language_Japanese:
    case nn::settings::Language_Chinese:
    case nn::settings::Language_Korean:
    case nn::settings::Language_Taiwanese:
    case nn::settings::Language_SimplifiedChinese:
    case nn::settings::Language_TraditionalChinese:
        return -70.0f;
    default:
        return -56.0f;
    }
}

/** The field's 3D camera. */
inline gfx::Camera* FindCamera3d() {
    for (gfx::Camera* camera : gfx::g_Manager->m_Cameras) {
        if (strcmp(camera->m_Name, "camera3d") == 0) {
            return camera;
        }
    }
    return nullptr;
}

/** Where a window goes for `target`: above it on screen, or the centre when it is not on screen. */
inline math::Vec2 CalcWindowScreenPos(math::Vec3 target) {
    f32 y = 0.0f;
    f32 x = 0.0f;
    gfx::Camera* camera = FindCamera3d();
    math::Vec3 screen;
    if (camera != nullptr && camera->calcScreenPosForMessage(&screen, target)) {
        x = screen.get_x() * 1920.0f * 0.5f;
        f32 above = screen.get_y() * 1080.0f * 0.5f;
        y = above + 100.0f;
    }
    return math::Vec2(x, y);
}

}  // namespace

/**
 * Gives a window that shows the text with this label its size and its place above `target` (or in the middle
 * when the target is not on screen).
 */
void CalcWindow(math::Vec2& pos, math::Vec2& size, math::Vec3 target, const char* label) {
    // The expanded text.
    char16_t text[0x1000];
    // A writer of the message font with its own tag processor, to measure the text.
    TagProcessor tagProcessor;
    pm2::InsertValues values;
    std::string baseLabel = BaseLabel(label);
    TextWriter writer;
    writer.SetTagProcessor(&tagProcessor);
    writer.SetFont(&font::g_Manager->m_Font);
    writer.m_BaseScaleX = 1.0f;
    writer.m_BaseScaleY = -1.0f;
    writer.SetScale(writer.GetFontSize() * writer.m_WidthRatio, -writer.GetFontSize());
    f32 lineDistance = GetLineDistance();
    f32 lineFeed = static_cast<f32>(writer.GetFont()->GetLineFeed());
    writer.SetLineSpace(lineDistance - writer.GetScaleY() * lineFeed);
    s32 length = pm2::ExpandText(values, text, 0x2000, baseLabel.c_str());
    const MessageStyle* style = FindMessageStyle(g_Manager->getStyleIndex(baseLabel.c_str()));
    f32 height;
    f32 width;
    if (style->autoDepth) {
        // The text is measured once for the width and once for the height.
        s32 textWidth = CalcStringWidth(writer, text, length);
        s32 textHeight = CalcStringHeight(writer, text, length);
        width = textWidth + 74;
        height = textHeight + 35;
    } else {
        width = 1152.0f;
        height = 384.0f;
    }
    math::Vec2 screen = CalcWindowScreenPos(target);
    size.set_x(width);
    size.set_y(height);
    // The window stays 50 pixels inside the screen's sides.
    s32 halfWidth = width * 0.5f + 50.0f;
    f32 left = halfWidth - 960;
    f32 right = 960 - halfWidth;
    pos.set_x(std::fmin(std::fmax(screen.get_x(), left), right));
    pos.set_y(std::fmin(std::fmax(screen.get_y(), -360.0f), 360.0f));
}

/**
 * Moves the writer's cursor to the start of the next line (nn::font::TagProcessorBase::ProcessLinefeed of the
 * SDK). It reads the context's writer again, after the rectangle's stores.
 */
static inline void LinefeedCursor(nn::font::PrintContext<u16>* context) {
    nn::font::TextWriterBase<u16>& writer = *context->writer;
    const f32 x = context->xOrigin;
    const f32 y = writer.GetCursorY() + writer.GetLineHeight();
    writer.SetCursor(x, y);
}

/** Swaps the sides of `rect` that are the wrong way round (nn::font::Rectangle::Normalize). */
static inline void NormalizeRect(nn::font::Rectangle* rect) {
    const f32 l = rect->left;
    const f32 t = rect->top;
    const f32 r = rect->right;
    const f32 b = rect->bottom;
    rect->left = r - l >= 0.0f ? l : r;
    rect->right = r - l >= 0.0f ? r : l;
    rect->top = b - t >= 0.0f ? t : b;
    rect->bottom = b - t >= 0.0f ? b : t;
}

/**
 * The rectangle that a tag or a line feed takes while a text is measured: alignment, size, page break and line
 * feed.
 */
TagProcessor::Operation TagProcessor::CalculateRect(nn::font::Rectangle* rect, nn::font::PrintContext<u16>* context,
                                                    u32 code) {
    nn::font::CharStrmReader reader = context->writer->GetFont()->GetCharStrmReader(0);
    reader.Set(context->str);
    if (code == LMS_CHAR_TAG) {
        u32 group = reader.Next();
        u32 type = reader.Next();
        u32 size = reader.Next();
        const u16* params = static_cast<const u16*>(reader.GetCurrentPos());
        if (size >= 2) {
            u32 count = size >> 1;
            do {
                reader.Next();
            } while (--count != 0);
        }
        context->str = static_cast<const u16*>(reader.GetCurrentPos());
        switch (group) {
        case TAG_GROUP_ALIGN:
            if (type <= TAG_ALIGN_RIGHT) {
                // The text up to the matching end tag decides where the line starts.
                const u16* text = context->str;
                s32 length = 0;
                while (text[length] != LMS_CHAR_TAG_END || text[length + 1] != TAG_GROUP_ALIGN ||
                       text[length + 2] != type) {
                    length++;
                }
                f32 width = context->writer->CalcStringWidth(text, length);
                switch (type) {
                case TAG_ALIGN_CENTER: {
                    f32 x = width * -0.5f;
                    context->writer->SetCursorX(x);
                    break;
                }
                case TAG_ALIGN_LEFT:
                    context->writer->SetCursorX(context->xOrigin);
                    break;
                case TAG_ALIGN_RIGHT:
                    context->writer->SetCursorX(-context->xOrigin - width);
                    break;
                }
            }
            break;
        case TAG_GROUP_SYSTEM:
            if (type == TAG_SIZE) {
                // The size keeps the sign of each scale. Both scales are read before the font size.
                f32 scale = static_cast<f32>(params[0]) * 0.01f;
                f32 scaleX = context->writer->GetScaleX();
                f32 scaleY = context->writer->GetScaleY();
                f32 posScale = scale * context->writer->GetFontSize();
                f32 negScale = -posScale;
                context->writer->SetScale(scaleX >= 0.0f ? posScale : negScale, scaleY >= 0.0f ? posScale : negScale);
            } else if (type == TAG_FONT) {
                u16 id = params[0];
                context->writer->SetFont(font::g_Manager->getFont(id));
            } else if (type == TAG_PAGE_BREAK) {
                return CalculateRect(rect, context, '\n');
            }
            break;
        }
    } else if (code == LMS_CHAR_TAG_END) {
        reader.Next();
        reader.Next();
        context->str = static_cast<const u16*>(reader.GetCurrentPos());
    } else if (code == '\n') {
        // A line feed: the rectangle runs from the cursor to the start of the next line.
        const nn::font::TextWriterBase<u16>& writer = *context->writer;
        rect->right = writer.GetCursorX();
        rect->top = writer.GetCursorY();
        LinefeedCursor(context);
        rect->left = writer.GetCursorX();
        rect->bottom = writer.GetCursorY() + context->writer->GetFontHeight();
        NormalizeRect(rect);
        return Operation_NextLine;
    }
    return nn::font::TagProcessorBase<u16>::CalculateRect(rect, context, code);
}

namespace pm2 {

/** Destroys the values' texts, last first. */
InsertValuesBase::~InsertValuesBase() = default;

/** All values empty. */
// FAKE: defined here, not in the class: see include/msg/message.h.
InsertValues::InsertValues() : InsertValuesBase() {}

/** All values empty. */
// FAKE: defined here, not in the class: see include/msg/pm2.h.
PrintValues::PrintValues() : values() {}

/** Whether the language writes digits full width: Japanese and Chinese. */
static inline bool FullwidthDigits() {
    s32 language = sys::g_Language;
    return language == nn::settings::Language_Japanese || language == nn::settings::Language_Chinese ||
           language == nn::settings::Language_Taiwanese || language == nn::settings::Language_SimplifiedChinese ||
           language == nn::settings::Language_TraditionalChinese;
}

/** Formats `value` as `fmt` says and writes it at `p`, in full-width digits when the language uses them; the
 * position after it. */
static inline char16_t* EmitNumber(char16_t* p, char16_t* out, size_t size, char* buf, size_t bufSize, const char* fmt,
                                   s32 value) {
    s32 n = nn::util::SNPrintf(buf, bufSize, fmt, value);
    int length = 0;
    nn::util::GetLengthOfConvertedStringUtf8ToUtf16Native(&length, buf, n);
    nn::util::ConvertStringUtf8ToUtf16Native(AsU16(p), static_cast<s32>(size - (p - out)), buf);
    if (FullwidthDigits()) {
        for (s32 k = 0; k < n; k++) {
            if (p[k] >= '0' && p[k] <= '9') {
                p[k] += 0xfee0;
            }
        }
    }
    return p + length;
}

/** Formats `value` as `fmt` says and writes it at `p`; returns the position after it. */
static inline char16_t* EmitNumber(char16_t* p, char16_t* out, size_t size, char* buf, size_t bufSize, s32 value,
                                   std::string fmt) {
    return EmitNumber(p, out, size, buf, bufSize, fmt.c_str(), value);
}

/** Makes the first letter of the `len` units at `s` a small one (Dutch "IJ" as a pair); true when there is none. */
static inline bool LowerFirstLetter(char16_t* s, s32 len) {
    s32 language = sys::g_Language;
    for (s32 i = 0; i < len; i++) {
        u16 c = s[i];
        if (c == LMS_CHAR_TAG) {
            i += 3;
            i += s[i];  // BUG: the size is in bytes, but as many units are skipped
            continue;
        }
        if (c == LMS_CHAR_TAG_END) {
            i += 2;
            continue;
        }
        if (c == 0 || !iswalpha(c)) {
            break;
        }
        // FAKE: __builtin_constant_p is 0 here but is only resolved late, so that i + 1 is computed apart
        // from i.
        s32 at = i - __builtin_constant_p(i);
        if (s[i] >= 'A' && s[i] <= 'Z') {
            if (language == nn::settings::Language_Dutch && at + 1 < len && s[i] == 'I' && s[at + 1] == 'J') {
                s[i] = 'i';
                s[at + 1] = 'j';
            } else {
                s[i] = s[i] + 0x20;
            }
        }
        return false;
    }
    return true;
}

/** Makes the first letter of the `len` units at `s` a capital (Dutch "ij" as a pair); true when there is none. */
static inline bool UpperFirstLetter(char16_t* s, s32 len) {
    s32 language = sys::g_Language;
    for (s32 i = 0; i < len; i++) {
        u16 c = s[i];
        if (c == LMS_CHAR_TAG) {
            i += 3;
            i += s[i];  // BUG: the size is in bytes, but as many units are skipped
            continue;
        }
        if (c == LMS_CHAR_TAG_END) {
            i += 2;
            continue;
        }
        if (c == 0 || !iswalpha(c)) {
            break;
        }
        // FAKE: __builtin_constant_p is 0, as in LowerFirstLetter.
        s32 at = i - __builtin_constant_p(i);
        if (s[i] >= 'a' && s[i] <= 'z') {
            if (language == nn::settings::Language_Dutch && at + 1 < len && s[i] == 'i' && s[at + 1] == 'j') {
                s[i] = 'I';
                s[at + 1] = 'J';
            } else {
                s[i] = s[i] - 0x20;
            }
        }
        return false;
    }
    return true;
}

/** A picture of the message font that TAG_BUTTON_ICON names, and its character. */
struct ExpandIcon {
    const char* name;
    u16 code;
};
/** The pictures of TAG_BUTTON_ICON: the pad's buttons and sticks, a heart and a star. */
static const ExpandIcon s_ExpandIcons[14] = {
    {"PAD_A", 0xe0e0},
    {"PAD_B", 0xe0e1},
    {"STICK", 0xe101},
    {"HM", 0x2665},
    {"PAD_X_ON", 0xe0e2},
    {"PAD_Y_ON", 0xe0e3},
    {"PAD_Z_OFF", 0xe0e7},
    {"BUTTON_L", 0xe0e4},
    {"BUTTON_R", 0xe0e5},
    {"ANM_PAD_A", 0xe0e0},
    {"ANM_PAD_START", 0xe0f1},
    {"ANM_STICK_RIGHT", 0xe101},
    {"AC_ON", 0x2605},
    {"black_key", 0x2605},
};

/** Writes the character of the picture called `name` at `p`; nothing when there is none. */
static inline void LookupIcon(char16_t* p, const u16* name) {
    char name8[0x40];
    nn::util::ConvertStringUtf16NativeToUtf8(name8, 0x40, name);
    s32 idx = -1;
    for (s32 i = 0; i < 13; i++) {
        if (std::strcmp(s_ExpandIcons[i].name, name8) == 0) {
            idx = i;
            break;
        }
    }
    // FAKE: the last icon is compared apart, as an unlikely one. The stated chance only
    // steers the compiler in ExpandText, where this is inlined.
    if (idx == -1 && __builtin_expect_with_probability(std::strcmp(s_ExpandIcons[13].name, name8) == 0, 1, 0.009)) {
        idx = 13;
    }
    if (idx != -1) {
        *p = s_ExpandIcons[idx].code;
    }
}

/** Writes the Yoshi's name in font 1, then the tag back to font 0; returns the position of its parameter. */
static inline char16_t* EmitYoshi(char16_t* p) {
    p[0] = LMS_CHAR_TAG;
    p[1] = TAG_GROUP_SYSTEM;
    p[2] = TAG_FONT;
    p[3] = 2;
    p[4] = 1;
    char16_t* name = p + 5;
    const char* yoshi = pouch::g_PouchData->getYoshiNameText();
    int length = 0;
    nn::util::GetLengthOfConvertedStringUtf8ToUtf16Native(&length, yoshi, std::strlen(yoshi));
    nn::util::ConvertStringUtf8ToUtf16Native(AsU16(name), 0x40, yoshi, std::strlen(yoshi));
    p = name + length;
    p[0] = LMS_CHAR_TAG;
    p[1] = TAG_GROUP_SYSTEM;
    p[2] = TAG_FONT;
    p[3] = 2;
    p[4] = 0;
    return p + 4;
}

// The labels of the articles in German (De), French (Fr), Spanish (Es) and Dutch (Nl), by the gender of the name
// (GenderOfTag). In German 0 is masculine, 1 feminine and 2 neuter, and 3 to 5 are the plurals.
static const char* const s_DeEinLower[6] = {"Article_ein", "Article_eine", "Article_ein"};
static const char* const s_DeEinenUpper[6] = {"Article_Einen", "Article_Eine", "Article_Ein"};
static const char* const s_DeEinem[6] = {"Article_einem", "Article_einer", "Article_einem",
                                         "Article_den", "Article_den", "Article_den"};
static const char* const s_FrUpper[6] = {"Article_Un", "Article_Une", "Article_Les", "Article_Des"};
static const char* const s_FrLower[6] = {"Article_un", "Article_une", "Article_les", "Article_des"};
static const char* const s_EsUpper[6] = {"Article_Un", "Article_Una", nullptr, nullptr, "Article_Unos", "Article_Unas"};
static const char* const s_EsLower[6] = {"Article_un", "Article_una", nullptr, nullptr, "Article_unos", "Article_unas"};
static const char* const s_NlDe[6] = {"Article_de", "Article_de", "Article_het", "Article_de"};
static const char* const s_NlEen[6] = {"Article_een", "Article_een", "Article_een"};
static const char* const s_DeEinUpper[6] = {"Article_Ein", "Article_Eine", "Article_Ein",
                                            "Article_Die", "Article_Die", "Article_Die"};
static const char* const s_DeEinenLower[6] = {"Article_einen", "Article_eine", "Article_ein",
                                              "Article_die", "Article_die", "Article_die"};

/**
 * The gender that the tag `type` of the group TAG_GROUP_GRAMMAR gives a name, an index into the tables of articles;
 * `gender` for the types that give none. These types only stand in the names; which language uses which is unknown.
 */
static inline s32 GenderOfTag(u16 type, s32 gender) {
    switch (type) {
    case 6:
        return 0;
    case 7:
    case 28:
        return 1;
    case 8:
    case 9:
    case 13:
        return 2;
    case 10:
    case 14:
    case 22:
    case 25:
        return 3;
    case 11:
    case 15:
        return 4;
    case 12:
        return 5;
    case 16:
        return 5;
    default:
        return gender;
    }
}

/** The grammatical gender of the text with this label, which its own tags give. */
static inline s32 ReadGender(const char* label) {
    const u16* p = g_Manager->getText(label);
    s32 gender = 0;
    while (*p != 0) {
        u16 c = *p;
        u32 n = 1;
        if (c == LMS_CHAR_TAG) {
            n = 4 + p[3] / 2;
            if (p[1] == TAG_GROUP_GRAMMAR) {
                gender = GenderOfTag(p[2], gender);
            }
        }
        p += n;
        if (c == LMS_CHAR_TAG_END) {
            p += 2;
        }
    }
    return gender;
}

/** GenderOfTag for the tags of a name a text inserts (ReadValueGender). */
// FAKE: the same function again with tag 28 in a block of its own, where GenderOfTag has tag 16: it keeps the
// two gender loops apart as in the original.
static inline s32 GenderOfValueTag(u16 type, s32 gender) {
    switch (type) {
    case 6:
        return 0;
    case 7:
        return 1;
    case 8:
    case 9:
    case 13:
        return 2;
    case 10:
    case 14:
    case 22:
    case 25:
        return 3;
    case 11:
    case 15:
        return 4;
    case 12:
    case 16:
        return 5;
    case 28:
        return 1;
    default:
        return gender;
    }
}

/** The grammatical gender of the text with this label, for a value of the message (ExpandText). */
static inline s32 ReadValueGender(const char* label) {
    const u16* p = g_Manager->getText(label);
    s32 gender = 0;
    while (*p != 0) {
        u16 c = *p;
        u32 n = 1;
        if (c == LMS_CHAR_TAG) {
            n = 4 + p[3] / 2;
            if (p[1] == TAG_GROUP_GRAMMAR) {
                gender = GenderOfValueTag(p[2], gender);
            }
        }
        p += n;
        if (c == LMS_CHAR_TAG_END) {
            p += 2;
        }
    }
    return gender;
}

/** Reads a string parameter of a tag (its size in bytes, then its characters) into a new buffer. */
static inline u16* ReadParamString(const u16** q) {
    u16 size = **q;
    *q += 1;
    u16* text = static_cast<u16*>(mem::g_Manager->Alloc((size / 2 + 1) * sizeof(u16), 0x10, 0));
    std::memset(text, 0, (size / 2 + 1) * sizeof(u16));
    std::memcpy(text, *q, size);
    text[size] = 0;  // BUG: `size` is in bytes: this is behind the buffer, which has size / 2 + 1 units
    *q = reinterpret_cast<const u16*>(reinterpret_cast<const u8*>(*q) + size);
    return text;
}

/** Copies the text at `from` without its end; returns its length. */
static inline s32 CopyUnits(char16_t* to, const u16* from) {
    s32 n = 0;
    while (*from != 0) {
        *to++ = *from++;
        n++;
    }
    return n;
}

/**
 * Whether the particle is the Korean pair U+C73C U+B85C / U+B85C ("euro" / "ro"), which takes its short form
 * after a final U+3139 ("l") too.
 */
static inline bool IsRoParticle(const u16* first, const u16* second) {
    if (first[0] == 0xc73c && first[1] == 0xb85c && second[0] == 0xb85c) {
        return true;
    }
    return false;
}

/** Whether the particle after the number `value` is the one after a vowel (`second`). */
static inline bool UseVowelParticle(s32 value, const u16* first, const u16* second) {
    switch (value % 10) {
    case 1:
    case 7:
    case 8:
        return IsRoParticle(first, second);
    case 0:
    case 3:
    case 6:
        return false;
    default:
        return true;
    }
}

/** Whether the particle after a text that ends with the character `last` is the one after a vowel (`second`). */
static inline bool UseVowelParticle(u16 last, const u16* first, const u16* second) {
    if (last >= '0' && last <= '9') {
        switch (last) {
        case '0':
        case '3':
        case '6':
            return false;
        case '2':
        case '4':
        case '5':
        case '9':
            return true;
        default:
            return IsRoParticle(first, second);
        }
    }
    if (last >= 0xac00 && last <= 0xd7a3) {
        s32 batchim = (last - 0xac00) % 28;
        if (batchim == 8) {
            return IsRoParticle(first, second);
        }
        return batchim == 0;
    }
    return true;
}

/**
 * Writes the text of `label` to `out` with its value tags replaced by `values`; articles and word forms are
 * made to agree with them. Returns the length.
 */
// FAKE: noinline, with a parameter that nothing reads: the original calls it with an unused null pointer.
__attribute__((noinline)) size_t ExpandText(const InsertValues& values, char16_t* out, size_t size, const char* label,
                                            const void* reserved) {
    (void)reserved;
    const u16* text = g_Manager->getText(label);

    // The first text value's label (the subject of the articles), every text value's label and
    // the gender its text's tags give.
    std::string name;
    std::string subLabels[8];
    s32 subGenders[8] = {};
    for (s32 i = 0; i < 8; i++) {
        if (*values.values[i].type == typeid(std::string)) {
            name = values.values[i].text;
            subLabels[i] = values.values[i].text;
            subGenders[i] = ReadGender(subLabels[i].c_str());
            break;
        }
    }
    for (s32 i = 0; i < 8; i++) {
        if (*values.values[i].type == typeid(std::string)) {
            subLabels[i] = values.values[i].text;
            subGenders[i] = ReadValueGender(subLabels[i].c_str());
        }
    }

    s32 firstInt = 0;
    for (s32 i = 0; i < 8; i++) {
        if (*values.values[i].type == typeid(s32)) {
            firstInt = values.values[i].intValue;
            break;
        }
    }
    s64 nameGender = ReadGender(name.c_str());

    // The tags in effect, written again after each page break; the colours are set only when hasColor is.
    bool wave = false;
    u8 color0, color1, color2, color3;
    bool hasColor = false;
    bool shake = false;
    f32 grow = 1.0f;
    bool aligned = false;
    char16_t* p = out;
    u8 lower = false;
    u16 scale = 100;
    u8 upper = false;
    for (;; p++, text++) {
        if (aligned && *text == '\n') {
            text++;
            p[0] = '\n';
            p[1] = LMS_CHAR_TAG;
            p[2] = TAG_GROUP_LINE;
            p[3] = 0;
            p[4] = 0;
            p += 5;
        }
        u16 ch = *text;
        *p = ch;
        if (ch == LMS_CHAR_TAG) {
            u16 paramUnits = text[3] / 2;
            s32 written;
            switch (text[1]) {
            case TAG_GROUP_SYSTEM:
                switch (text[2]) {
                case TAG_COLOR: {
                    const u8* bytes = reinterpret_cast<const u8*>(&text[4]);
                    color0 = bytes[0];
                    color1 = bytes[1];
                    color2 = bytes[2];
                    color3 = bytes[3];
                    hasColor = true;
                    break;
                }
                case TAG_SIZE:
                    scale = text[4];
                    break;
                }
                break;
            case TAG_GROUP_ALIGN:
                if (text[2] <= TAG_ALIGN_RIGHT) {
                    aligned = true;
                }
                break;
            case TAG_GROUP_VALUE: {
                u16 type = text[2];
                if (type == TAG_SHAKE) {
                    shake = TagParam<u32>(&text[4]) != 0;
                } else if (type == TAG_GROW) {
                    std::memcpy(&grow, &text[4], sizeof(f32));
                } else if (type == TAG_WAVE) {
                    wave = TagParam<u32>(&text[4]) != 0;
                }
                if (type == TAG_LOWER_CASE) {
                    lower = true;
                }
                if (type == TAG_UPPER_CASE) {
                    upper = true;
                }
                break;
            }
            case TAG_GROUP_GRAMMAR: {
                const u16* nameText = g_Manager->getText(name.c_str());
                switch (sys::g_Language) {
                case nn::settings::Language_AmericanEnglish:
                case nn::settings::Language_BritishEnglish: {
                    const char16_t* en;
                    if (g_Manager->getTextSize(name.c_str()) != 0 &&
                        (nameText[0] == 'A' || nameText[0] == 'E' || nameText[0] == 'I' || nameText[0] == 'O' ||
                         nameText[0] == 'U' || nameText[0] == 'a' || nameText[0] == 'e' || nameText[0] == 'i' ||
                         nameText[0] == 'o' || nameText[0] == 'u')) {
                        en = u"an ";
                    } else {
                        en = u"a ";
                    }
                    switch (text[2]) {
                    case TAG_ARTICLE:
                        if (nameGender == 0) {
                            for (const char16_t* a = en; *a != 0; a++) {
                                *p++ = *a;
                            }
                        }
                        goto inserted;
                    case TAG_ARTICLE_NAME:
                        if (nameGender == 0) {
                            for (const char16_t* a = en; *a != 0; a++) {
                                *p++ = *a;
                            }
                        }
                        for (const u16* n = nameText; *n != 0; n++) {
                            *p++ = *n;
                        }
                        goto inserted;
                    case TAG_NAME:
                        p += g_Manager->copyLabelCaseText(p, 100, name.c_str(), lower != 0,
                                                          upper != 0);
                        upper = false;
                        lower = false;
                        goto inserted;
                    }
                    break;
                }
                case nn::settings::Language_German:
                    switch (text[2]) {
                    case TAG_NAME:
                        p += g_Manager->copyLabelCaseText(p, 100, name.c_str(), lower != 0,
                                                          upper != 0);
                        upper = false;
                        lower = false;
                        goto inserted;
                    case TAG_EINEN_UPPER:
                        written = g_Manager->copyLabelCaseText(p, 100,
                                                               s_DeEinenUpper[nameGender], false, false);
                        goto copied;
                    case TAG_EIN_UPPER_NAME:
                        p += g_Manager->copyLabelCaseText(p, 100, s_DeEinUpper[nameGender],
                                                          false, false);
                        written =
                            g_Manager->copyLabelCaseText(p, 100, name.c_str(), false, false);
                        goto copied;
                    case TAG_EIN_NAME:
                        p += g_Manager->copyLabelCaseText(p, 100, s_DeEinLower[nameGender],
                                                          false, false);
                        written =
                            g_Manager->copyLabelCaseText(p, 100, name.c_str(), false, false);
                        goto copied;
                    case TAG_EINEN_UPPER_NAME:
                        p += g_Manager->copyLabelCaseText(p, 100, s_DeEinenUpper[nameGender],
                                                          false, false);
                        written =
                            g_Manager->copyLabelCaseText(p, 100, name.c_str(), false, false);
                        goto copied;
                    case TAG_EINEN_NAME:
                        p += g_Manager->copyLabelCaseText(p, 100, s_DeEinenLower[nameGender],
                                                          false, false);
                        written =
                            g_Manager->copyLabelCaseText(p, 100, name.c_str(), false, false);
                        goto copied;
                    case TAG_EINEM:
                        written = g_Manager->copyLabelCaseText(p, 100, s_DeEinem[nameGender],
                                                               false, false);
                        goto copied;
                    case TAG_EINEM_NAME:
                        p += g_Manager->copyLabelCaseText(p, 100, s_DeEinem[nameGender], false,
                                                          false);
                        written =
                            g_Manager->copyLabelCaseText(p, 100, name.c_str(), false, false);
                        goto copied;
                    case TAG_EINEM_OF:
                        written = g_Manager->copyLabelCaseText(p, 100,
                                                               s_DeEinem[subGenders[text[4]]], false, false);
                        goto copied;
                    case TAG_NAME_OF: {
                        s32 index = text[4];
                        p += g_Manager->copyLabelCaseText(p, 100, subLabels[index].c_str(),
                                                          lower != 0, upper != 0);
                        upper = false;
                        lower = false;
                        goto inserted;
                    }
                    }
                    break;
                case nn::settings::Language_French:
                case nn::settings::Language_CanadianFrench:
                    switch (text[2]) {
                    case TAG_NAME:
                        p += g_Manager->copyLabelCaseText(p, 100, name.c_str(), lower != 0,
                                                          upper != 0);
                        upper = false;
                        lower = false;
                        goto inserted;
                    case TAG_UN:
                        written = g_Manager->copyLabelCaseText(p, 100, s_FrLower[nameGender],
                                                               false, false);
                        goto copied;
                    case TAG_UN_NAME:
                        p += g_Manager->copyLabelCaseText(p, 100, s_FrLower[nameGender], false,
                                                          false);
                        written =
                            g_Manager->copyLabelCaseText(p, 100, name.c_str(), false, false);
                        goto copied;
                    case TAG_UN_UPPER_NAME:
                        p += g_Manager->copyLabelCaseText(p, 100, s_FrUpper[nameGender], false,
                                                          false);
                        written =
                            g_Manager->copyLabelCaseText(p, 100, name.c_str(), false, false);
                        goto copied;
                    case TAG_UN_OF:
                        written = g_Manager->copyLabelCaseText(p, 100,
                                                               s_FrLower[subGenders[text[4]]], false, false);
                        goto copied;
                    case TAG_NAME_OF: {
                        s32 index = text[4];
                        p += g_Manager->copyLabelCaseText(p, 100, subLabels[index].c_str(),
                                                          lower != 0, upper != 0);
                        upper = false;
                        lower = false;
                        goto inserted;
                    }
                    }
                    break;
                case nn::settings::Language_Italian:
                    if (text[2] == TAG_NAME) {
                        p += g_Manager->copyLabelCaseText(p, 100, name.c_str(), lower != 0,
                                                          upper != 0);
                        upper = false;
                        lower = false;
                        goto inserted;
                    }
                    break;
                case nn::settings::Language_Spanish:
                case nn::settings::Language_LatinAmericanSpanish:
                    switch (text[2]) {
                    case TAG_NAME:
                        p += g_Manager->copyLabelCaseText(p, 100, name.c_str(), lower != 0,
                                                          upper != 0);
                        upper = false;
                        lower = false;
                        goto inserted;
                    case TAG_UN:
                        written = g_Manager->copyLabelCaseText(p, 100, s_EsLower[nameGender],
                                                               false, false);
                        goto copied;
                    case TAG_UN_NAME:
                        p += g_Manager->copyLabelCaseText(p, 100, s_EsLower[nameGender], false,
                                                          false);
                        written =
                            g_Manager->copyLabelCaseText(p, 100, name.c_str(), false, false);
                        goto copied;
                    case TAG_UN_UPPER_NAME:
                        p += g_Manager->copyLabelCaseText(p, 100, s_EsUpper[nameGender], false,
                                                          false);
                        written =
                            g_Manager->copyLabelCaseText(p, 100, name.c_str(), false, false);
                        goto copied;
                    case TAG_UN_OF:
                        written = g_Manager->copyLabelCaseText(p, 100,
                                                               s_EsLower[subGenders[text[4]]], false, false);
                        goto copied;
                    case TAG_NAME_OF: {
                        s32 index = text[4];
                        p += g_Manager->copyLabelCaseText(p, 100, subLabels[index].c_str(),
                                                          lower != 0, upper != 0);
                        upper = false;
                        lower = false;
                        goto inserted;
                    }
                    }
                    break;
                case nn::settings::Language_Dutch:
                    switch (text[2]) {
                    case TAG_DE:
                        p += g_Manager->copyLabelCaseText(p, 100, s_NlDe[nameGender], false,
                                                          false);
                        goto inserted;
                    case TAG_EEN:
                        p += g_Manager->copyLabelCaseText(p, 100, s_NlEen[nameGender], false,
                                                          false);
                        goto inserted;
                    case TAG_NAME:
                        p += g_Manager->copyLabelCaseText(p, 100, name.c_str(), lower != 0,
                                                          upper != 0);
                        upper = false;
                        lower = false;
                        goto inserted;
                    }
                    break;
                }
                break;
            }
            case TAG_GROUP_NUMBER: {
                switch (text[2]) {
                case TAG_NUMBER: {
                    char buf[0x100];
                    p = EmitNumber(p, out, size, buf, sizeof(buf), "%d", firstInt);
                    goto inserted;
                }
                case TAG_COINS:
                    if (firstInt == 1) {
                        p += g_Manager->copyLabelCaseText(p, 100, "Plural_COIN", false, false);
                        goto inserted;
                    }
                    p += g_Manager->copyLabelCaseText(p, 100, "Plural_COINS", false, false);
                    goto inserted;
                case TAG_POINTS:
                    if (firstInt == 1) {
                        p += g_Manager->copyLabelCaseText(p, 100, "Plural_POINT", false, false);
                        goto inserted;
                    }
                    p += g_Manager->copyLabelCaseText(p, 100, "Plural_POINTS", false, false);
                    goto inserted;
                case TAG_PLURAL_S:
                    if (firstInt != 1) {
                        written =
                            g_Manager->copyLabelCaseText(p, 100, "Plural_S", false, false);
                        goto copied;
                    }
                    break;
                case TAG_PLURAL_X:
                    if (firstInt != 1) {
                        written =
                            g_Manager->copyLabelCaseText(p, 100, "Plural_X", false, false);
                        goto copied;
                    }
                    break;
                }
                break;
            }
            }
            switch (text[1]) {
            case TAG_GROUP_CONTROL:
                if (text[2] == TAG_BUTTON_ICON) {
                    size_t nameUnits = text[4] / 2;
                    u16 wide[0x40];
                    for (u16 k = 0; k < nameUnits; k++) {
                        wide[k] = text[5 + k];
                    }
                    wide[nameUnits] = 0;
                    LookupIcon(p, wide);
                    text += 3;
                    text += paramUnits;
                    continue;
                }
                break;
            case TAG_GROUP_VALUE:
                switch (text[2]) {
                case TAG_GAME_VALUE: {
                    s32 kind = static_cast<u8>(text[4]);
                    s32 paramLength = text[5] / 2;
                    char paramName[0x100] = {};
                    nn::util::ConvertStringUtf16NativeToUtf8(paramName, 0x100, &text[6], paramLength);
                    s32 val = wld::fld::data::GetMessageValue(label, kind, paramName);
                    char num[0x40];
                    p = EmitNumber(p, out, size, num, 0x40, val, std::string("%d")) - 1;
                    text += 3;
                    text += paramUnits;
                    continue;
                }
                case TAG_JUMP_RECORD: {
                    char buf[0x40];
                    p = EmitNumber(p, out, size, buf, 0x40, pouch::g_PouchData->renzokuJumpRecord, std::string("%d")) -
                        1;
                    text += 3;
                    text += paramUnits;
                    continue;
                }
                case TAG_TWENTY: {
                    char buf[0x40];
                    p = EmitNumber(p, out, size, buf, 0x40, 20, std::string("%d")) - 1;
                    text += 3;
                    text += paramUnits;
                    continue;
                }
                case TAG_LOTTERY_NUMBER: {
                    char buf[0x40];
                    p = EmitNumber(p, out, size, buf, 0x40, pouch::g_PouchData->lottery.buynum, std::string("%04d")) -
                        1;
                    text += 3;
                    text += paramUnits;
                    continue;
                }
                case TAG_YOSHI_NAME: {
                    if (!values.set) {
                        p[0] = LMS_CHAR_TAG;
                        p[1] = TAG_GROUP_SYSTEM;
                        p[2] = TAG_FONT;
                        p[3] = 2;
                        p[4] = 1;
                        p += 5;
                    }
                    const char* yoshi = pouch::g_PouchData->getYoshiNameText();
                    int length = 0;
                    nn::util::GetLengthOfConvertedStringUtf8ToUtf16Native(&length, yoshi, std::strlen(yoshi));
                    nn::util::ConvertStringUtf8ToUtf16Native(AsU16(p), 0x40, yoshi,
                                                             std::strlen(yoshi));
                    p += length - 1;
                    if (!values.set) {
                        p[1] = LMS_CHAR_TAG;
                        p[2] = TAG_GROUP_SYSTEM;
                        p[3] = TAG_FONT;
                        p[4] = 2;
                        p[5] = 0;
                        p += 5;
                    }
                    text += 3;
                    text += paramUnits;
                    continue;
                }
                case TAG_VALUE:
                case TAG_VALUE2: {
                    s32 idx = TagParam<s32>(&text[4]);
                    s32 width = std::min(TagParam<s32>(&text[6]), 6);
                    const Value& value = values.values[idx];
                    if (*value.type == typeid(s32)) {
                        s32 number = value.intValue;
                        std::string fmt = "%d";
                        if (width >= 1) {
                            fmt = "%0" + std::to_string(width) + "d";
                        }
                        char buf[0x100];
                        p = EmitNumber(p, out, size, buf, sizeof(buf), fmt.c_str(), number) - 1;
                    } else if (*value.type == typeid(f32)) {
                        std::string fmt = "%.2f";
                        if (width >= 1) {
                            fmt = "%0" + std::to_string(width) + ".2f";
                        }
                        char buf[0x100];
                        s32 n = nn::util::SNPrintf(buf, sizeof(buf), fmt.c_str(),
                                                   static_cast<double>(value.floatValues[1]));
                        int length = 0;
                        nn::util::GetLengthOfConvertedStringUtf8ToUtf16Native(&length, buf, n);
                        nn::util::ConvertStringUtf8ToUtf16Native(AsU16(p),
                                                                 static_cast<s32>(size - (p - out)), buf);
                        p += length - 1;
                    } else if (*value.type == typeid(std::string)) {
                        const std::string& s = value.text;
                        if (!s.empty()) {
                            if (s == "name_party3_naming") {
                                p = EmitYoshi(p);
                            } else {
                                const u16* sub = g_Manager->getText(s.c_str());
                                size_t bytes = g_Manager->getTextSize(s.c_str());
                                std::memcpy(p, sub, bytes);
                                if (lower) {
                                    lower = LowerFirstLetter(p, static_cast<s32>(bytes) >> 1);
                                }
                                if (upper) {
                                    upper = UpperFirstLetter(p, static_cast<s32>(bytes) >> 1);
                                }
                                p += bytes / 2 - 1;
                            }
                        } else {
                            p--;
                        }
                    }
                    text += 3;
                    text += paramUnits;
                    continue;
                }
                default:
                    if (sys::g_Language == nn::settings::Language_Korean && text[2] == TAG_KOREAN_PARTICLE) {
                        // Korean particle: the form after a final consonant, or the one after a vowel.
                        s32 idx = TagParam<s32>(&text[4]);
                        const u16* q = &text[6];
                        u16* first = ReadParamString(&q);
                        u16* second = ReadParamString(&q);
                        bool vowel;
                        // FAKE: __builtin_constant_p is 0 here but is only resolved late; until then the compiler
                        // does not see that an index below 8 can't be -1, a test that the original keeps.
                        if (static_cast<u32>(idx) < 8 && *values.values[idx].type == typeid(std::string)
                                ? (values.values[idx].text == "name_party3_naming") |
                                      (idx - __builtin_constant_p(idx) == -1)
                                : idx - __builtin_constant_p(idx) == -1) {
                            const char* name8 = pouch::g_PouchData->getYoshiNameText();
                            int length = 0;
                            nn::util::GetLengthOfConvertedStringUtf8ToUtf16Native(&length, name8, std::strlen(name8));
                            u16 wide[0x100];
                            nn::util::ConvertStringUtf8ToUtf16Native(wide, 0x40, name8, std::strlen(name8));
                            vowel = UseVowelParticle(wide[length - 1], first, second);
                        } else if (*values.values[idx].type == typeid(s32)) {
                            vowel = UseVowelParticle(values.values[idx].intValue, first, second);
                        } else if (*values.values[idx].type == typeid(std::string)) {
                            u16 wide[0x100];
                            s32 n = g_Manager->copyLabelText(wide, 0x200, values.values[idx].text.c_str(), false, false,
                                                             false);
                            // FAKE: an empty asm: `n` is converted to s32 on its own, not together with its use.
                            FAKE_VALUE(n);
                            vowel = UseVowelParticle(wide[n - 1], first, second);
                        } else {
                            vowel = true;
                        }
                        if (vowel) {
                            p += CopyUnits(p, second) - 1;
                        } else {
                            p += CopyUnits(p, first) - 1;
                        }
                        mem::g_Manager->Free(second);
                        text += 3;
                        text += paramUnits;
                        mem::g_Manager->Free(first);
                        continue;
                    }
                    break;
                }
            }
            goto copyTag;
        copied:  // a label's text was written at p
            p += written;
        inserted:  // p is behind the text of a grammar or number tag
            text += 3;
            text += paramUnits;
            p--;
            continue;
        copyTag:
            // Any other tag is copied; after a page break the tags in effect are written again.
            p[1] = text[1];
            p[2] = text[2];
            p[3] = paramUnits * 2;
            p += 3;
            const u16* src = text + 3;
            for (u16 k = 0; k < paramUnits; k++) {
                *++p = *++src;
            }
            if (text[1] == TAG_GROUP_SYSTEM && text[2] == TAG_PAGE_BREAK && hasColor) {
                p[1] = LMS_CHAR_TAG;
                p[2] = TAG_GROUP_SYSTEM;
                p[3] = TAG_COLOR;
                p[4] = 4;
                u8* bytes = reinterpret_cast<u8*>(&p[5]);
                bytes[0] = color0;
                bytes[1] = color1;
                bytes[2] = color2;
                bytes[3] = color3;
                p += 6;
            }
            if (text[1] == TAG_GROUP_SYSTEM && text[2] == TAG_PAGE_BREAK && scale != 100) {
                p[1] = LMS_CHAR_TAG;
                p[2] = TAG_GROUP_SYSTEM;
                p[3] = TAG_SIZE;
                p[4] = 2;
                p[5] = scale;
                p += 5;
            }
            if (text[1] == TAG_GROUP_SYSTEM && text[2] == TAG_PAGE_BREAK && shake) {
                p[1] = LMS_CHAR_TAG;
                p[2] = TAG_GROUP_VALUE;
                p[3] = TAG_SHAKE;
                p[4] = 2;
                p[5] = 1;
                p += 5;
            }
            if (text[1] == TAG_GROUP_SYSTEM && text[2] == TAG_PAGE_BREAK && wave) {
                p[1] = LMS_CHAR_TAG;
                p[2] = TAG_GROUP_VALUE;
                p[3] = TAG_WAVE;
                p[4] = 2;
                p[5] = 1;
                p += 5;
            }
            if (text[1] == TAG_GROUP_SYSTEM && text[2] == TAG_PAGE_BREAK && grow != 1.0f) {
                p[1] = LMS_CHAR_TAG;
                p[2] = TAG_GROUP_VALUE;
                p[3] = TAG_GROW;
                // BUG: the factor has four bytes, but the tag counts two and the next character overwrites the others.
                p[4] = 2;
                std::memcpy(&p[5], &grow, sizeof(f32));
                p += 5;
            }
            text = src;
            continue;
        }
        if (ch == LMS_CHAR_TAG_END) {
            p[1] = text[1];
            p[2] = text[2];
            if (text[1] == TAG_GROUP_ALIGN) {
                if (text[2] <= TAG_ALIGN_RIGHT) {
                    aligned = false;
                }
            }
            p += 2;
            text += 2;
            continue;
        }
        if (ch == 0) {
            break;
        }
        if (lower) {
            lower = LowerFirstLetter(p, 1);
        }
        if (upper) {
            upper = UpperFirstLetter(p, 1);
        }
    }
    return p - out;
}

}  // namespace pm2

/** How a letter is drawn (nn::font::CharWriter's m_DrawFlags, which gfx::shapes::TextPane reads for each letter). */
static const u8 LETTER_TILT = 0x1;
static const u8 LETTER_RAINBOW = 0x2;
static const u8 LETTER_SHADOW = 0x4;
static const u8 LETTER_RUBY = 0x8;
static const u8 LETTER_SHAKE = 0x20;
static const u8 LETTER_WAVE = 0x40;
static const u8 LETTER_GROW = 0x80;

/**
 * Carries out a tag, or a line feed, while a text is printed (`code` is the character the writer has met): the ruby,
 * font, size and colour, the alignment, the look of the letters and the place of the cursor.
 */
TagProcessor::Operation TagProcessor::Process(u32 code, nn::font::PrintContext<u16>* context) {
    nn::font::CharStrmReader reader = context->writer->GetFont()->GetCharStrmReader(0);
    reader.Set(context->str);
    if (code == LMS_CHAR_TAG) {
        u32 group = reader.Next();
        u32 type = reader.Next();
        u32 size = reader.Next();
        const u16* params = static_cast<const u16*>(reader.GetCurrentPos());
        if (size >= 2) {
            u32 count = size >> 1;
            do {
                reader.Next();
            } while (--count != 0);
        }
        context->str = static_cast<const u16*>(reader.GetCurrentPos());
        switch (group) {
        case TAG_GROUP_VALUE:
            if (type == TAG_SHAKE) {
                context->writer->SetDrawFlags(LETTER_SHAKE, TagParam<u32>(params) != 0);
            } else if (type == TAG_WAVE) {
                context->writer->SetDrawFlags(LETTER_WAVE, TagParam<u32>(params) != 0);
            } else if (type == TAG_GROW) {
                if (TagParam<f32>(params) == 1.0f) {
                    context->writer->ClearDrawFlags(LETTER_GROW);
                } else {
                    context->writer->SetDrawFlagsRaw(context->writer->GetDrawFlags() | LETTER_GROW);
                }
            }
            break;
        case TAG_GROUP_SYSTEM:
            switch (type) {
            case TAG_RUBY: {
                if (!m_RubyEnabled) {
                    break;
                }
                // A ruby: the text above the base text after it.
                u16 baseLen = params[0] >> 1;
                u16 rubyLen = params[1] >> 1;
                const u16* text = params + 2;
                const u16* baseText = text + rubyLen;
                f32 rubyScale = m_RubyScale;
                if (rubyScale == 1.0f) {
                    rubyScale = g_Manager->m_RubyScale;
                }
                nn::font::TextWriterBase<u16> rubyWriter(*context->writer);
                f32 x = context->writer->GetCursorX();
                f32 yCur = context->writer->GetCursorY();
                rubyWriter.SetCharSpace(0.0f);
                rubyWriter.SetScale(rubyWriter.GetScaleX() * rubyScale, rubyWriter.GetScaleY() * rubyScale);
                f32 baseWidth = context->writer->CalcStringWidth(baseText, baseLen);
                f32 rubyWidth = rubyWriter.CalcStringWidth(text, rubyLen);
                rubyWriter.SetDrawFlag(DRAW_FLAG_ORIGIN_BASELINE);
                f32 diff = baseWidth - rubyWidth;
                if (diff > 0.0f) {
                    if (!g_Manager->m_RubyStretch) {
                        f32 charSpace = diff / static_cast<f32>(rubyLen);
                        x += charSpace * 0.5f;
                        rubyWriter.SetCharSpace(charSpace);
                    } else {
                        x += diff * 0.5f;
                    }
                } else if (diff < 0.0f) {
                    f32 spacing = (baseWidth / static_cast<f32>(baseLen)) * g_Manager->m_RubySpacing;
                    spacing += spacing;
                    f32 shift;
                    if (!(rubyWidth > baseWidth + spacing)) {
                        shift = rubyWidth - baseWidth;
                    } else {
                        shift = spacing;
                        rubyWriter.SetScale(((baseWidth + spacing) / rubyWidth) * rubyWriter.GetScaleX(),
                                            rubyWriter.GetScaleY());
                    }
                    x += shift * -0.5f;
                }
                f32 y = (yCur - context->writer->GetFontAscent()) +
                        g_Manager->m_RubyOffsetY * context->writer->GetFontHeight();
                u8 oldFlags = rubyWriter.GetDrawFlags();
                rubyWriter.SetDrawFlagsRaw(oldFlags | LETTER_RUBY);
                rubyWriter.SetCursorX(x);
                rubyWriter.SetCursorY(y);
                rubyWriter.Print(text, rubyLen);
                rubyWriter.SetDrawFlagsRaw(oldFlags);
                break;
            }
            case TAG_FONT: {
                const nn::font::Font* oldFont = context->writer->GetFont();
                u16 id = params[0];
                const nn::font::Font* newFont = font::g_Manager->getFont(id);
                f32 scaleY = context->writer->GetScaleY();
                f32 offsetY = g_Manager->m_FontOffsetY;
                f32 oldOffset = scaleY * (offsetY * static_cast<f32>(oldFont->GetHeight()));
                f32 newOffset = scaleY * (offsetY * static_cast<f32>(newFont->GetHeight()));
                f32 delta = (newOffset - oldOffset) * 0.5f;
                context->writer->SetCursorY(context->writer->GetCursorY() + delta);
                context->writer->SetFont(newFont);
                break;
            }
            case TAG_SIZE: {
                f32 scale = static_cast<f32>(params[0]) * 0.01f;
                f32 oldScaleX = context->writer->GetScaleX();
                f32 oldScaleY = context->writer->GetScaleY();
                f32 fontSize = context->writer->GetFontSize();
                const nn::font::Font* font = context->writer->GetFont();
                f32 offsetY = g_Manager->m_SizeOffsetY;
                f32 lineOffset = static_cast<f32>(static_cast<s32>(offsetY * static_cast<f32>(font->GetHeight())));
                f32 posScale = scale * fontSize;
                f32 negScale = -posScale;
                f32 newScaleY = oldScaleY >= 0.0f ? posScale : negScale;
                f32 delta = (newScaleY - oldScaleY) * lineOffset * 0.5f;
                context->writer->SetCursorY(context->writer->GetCursorY() + delta);
                context->writer->SetScale(oldScaleX >= 0.0f ? posScale : negScale, newScaleY);
                break;
            }
            case TAG_COLOR:
                context->writer->SetTextColor(TagParam<nn::util::Color4u8>(params));
                break;
            case TAG_PAGE_BREAK:
                return Process('\n', context);
            }
            break;
        case TAG_GROUP_ALIGN:
            if (type <= TAG_ALIGN_RIGHT) {
                // The text up to the matching end tag decides where the line starts.
                const u16* text = context->str;
                s32 length = 0;
                while (text[length] != LMS_CHAR_TAG_END || text[length + 1] != TAG_GROUP_ALIGN ||
                       text[length + 2] != type) {
                    length++;
                }
                f32 width = context->writer->CalcStringWidth(text, length);
                switch (type) {
                case TAG_ALIGN_CENTER:
                    context->writer->SetCursorX(width * -0.5f);
                    m_LineX = width * -0.5f;
                    m_Aligned = true;
                    break;
                case TAG_ALIGN_LEFT:
                    context->writer->SetCursorX(context->xOrigin);
                    m_LineX = context->xOrigin;
                    m_Aligned = true;
                    break;
                case TAG_ALIGN_RIGHT:
                    context->writer->SetCursorX(-context->xOrigin - width);
                    m_LineX = -context->xOrigin - width;
                    m_Aligned = true;
                    break;
                }
            }
            break;
        }
        if (group == TAG_GROUP_CONTROL && type == TAG_CURSOR_POS) {
            const s32* position = &TagParam<s32>(params);
            s32 x = position[0];
            s32 y = -position[1];
            context->writer->SetCursorX(static_cast<f32>(x));
            context->writer->SetCursorY(static_cast<f32>(y));
        }
        if (group == TAG_GROUP_LINE && type == TAG_LINE_START) {
            context->writer->SetCursorX(m_LineX);
        }
    } else if (code == LMS_CHAR_TAG_END) {
        u32 group = reader.Next();
        u32 type = reader.Next();
        context->str = static_cast<const u16*>(reader.GetCurrentPos());
        switch (group) {
        case TAG_GROUP_VALUE:
            if (type == TAG_TILT) {
                context->writer->ClearDrawFlags(LETTER_TILT);
            } else if (type == TAG_RAINBOW) {
                context->writer->ClearDrawFlags(LETTER_RAINBOW);
            } else if (type == TAG_SHADOW) {
                context->writer->ClearDrawFlags(LETTER_SHADOW);
                // Back to the writer as it was saved. Nothing in the game saves it.
                if (m_SavedFont != nullptr) {
                    context->writer->SetCursorX(m_SavedCursorX);
                    context->writer->SetCursorY(m_SavedCursorY);
                    context->writer->SetFont(m_SavedFont);
                    context->writer->SetTextColors(m_SavedColor, m_SavedColor);
                    context->str = m_SavedStr;
                    m_SavedFont = nullptr;
                    m_SavedStr = nullptr;
                }
            }
            break;
        case TAG_GROUP_ALIGN:
            if (type <= TAG_ALIGN_RIGHT) {
                m_Aligned = false;
            }
            break;
        }
    }
    return nn::font::TagProcessorBase<u16>::Process(code, context);
}

}  // namespace msg

namespace as {

/** Takes a script object handle as the variable's value (setVariable's case TYPE_HANDLE). */
void Variable::setHandle(const ContextHandle& handle) {
    refHandle() = handle;
}

/**
 * Copies the value of `variable`, whatever its type. The types are tested one by one, not in a switch: with
 * a switch the code differs from the original.
 */
void Variable::setVariable(const Variable& variable) {
    if (variable.isInt()) {
        setInt(variable.m_Value.i);
    } else if (variable.isHex()) {
        setHex(variable.m_Value.hex);
    } else if (variable.isFloat()) {
        setFloat(variable.m_Value.f);
    } else if (variable.isString()) {
        refString() = *variable.m_Value.str;
    } else if (variable.isBool()) {
        setBool(variable.m_Value.boolean);
    } else if (variable.isPointer()) {
        refPointer() = variable.m_Value.pointer;
    } else if (variable.isAny()) {
        setAny(*variable.m_Value.any);
    } else if (variable.m_Type == TYPE_HANDLE) {
        setHandle(variable.getHandle());
    }
}

}  // namespace as

namespace msg {
namespace {

/** The place of item `id`'s name (an index into the item table) in the message sort table. */
inline u32 ItemSortIndex(s16 id) {
    const wld::fld::item::ItemData* table = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    const wld::fld::item::ItemData* data = table != nullptr ? &table[id] : nullptr;
    return data->labelName != nullptr ? g_Manager->getSortIndex(data->labelName) : 0;
}

}  // namespace

/**
 * Orders two items (by index in the item table) by their names' places in the message sort table, first to
 * last.
 */
s32 CompareItemSortIndex(const void* a, const void* b) {
    s16 idA = *static_cast<const s16*>(a);
    s16 idB = *static_cast<const s16*>(b);
    u32 indexA = ItemSortIndex(idA);
    u32 indexB = ItemSortIndex(idB);
    if (indexA > indexB) {
        return 1;
    }
    if (indexA < indexB) {
        return -1;
    }
    return 0;
}

/** Orders two items (by index in the item table) by their names' places in the message sort table, last to first. */
s32 CompareItemSortIndexReverse(const void* a, const void* b) {
    s16 idA = *static_cast<const s16*>(a);
    s16 idB = *static_cast<const s16*>(b);
    u32 indexA = ItemSortIndex(idA);
    u32 indexB = ItemSortIndex(idB);
    if (indexA > indexB) {
        return -1;
    }
    if (indexA < indexB) {
        return 1;
    }
    return 0;
}

/** Makes the window for `param`: takes the style of the label, and the speaker's voice and place for the tail. */
Message::Message(Manager* manager, const MessageParam& param)
    : m_Icons(),
      m_Manager(manager),
      m_Stopped(false),
      m_Scene(param.scene),
      m_Label{},
      m_TagProcessor(),
      m_SelectFilter(~0u),
      m_SelectResult(-1),
      m_SelectIndex(-1),
      m_LayoutFile(nullptr),
      m_SpeakerIconFile(nullptr),
      m_Model(nullptr),
      m_SpeakerIconModel(nullptr),
      m_SpeakerIconLocator(nullptr),
      m_PeraCharaFile(nullptr),
      m_PeraChara(nullptr),
      m_PeraAnime(),
      m_PeraCharaLocator(nullptr),
      m_PeraTalkWait(0),
      m_Node(nullptr),
      m_TextLocator(nullptr),
      m_SubTextLocator(nullptr),
      m_Text{},
      m_TextLength(0),
      m_TextPos(0),
      m_PageTop(0),
      m_Page(0),
      m_State(STATE_LOAD),
      m_StateDelay(0),
      m_PageTimerStart(),
      m_PageTimerMsec(0),
      m_SelectWaitFrame(g_Manager->m_DefaultPrintWait),
      m_SelectDefaultCursor(0),
      m_SelectDefaultCursorSet(false),
      m_Toge(this),
      m_Star(this),
      m_ShakeCount(0),
      m_ShakeAmpX(0.0f),
      m_ShakeAmpY(0.0f),
      m_Scissor{},
      m_ScissorTopLocator(nullptr),
      m_ScissorBottomLocator(nullptr),
      m_Style(nullptr),
      m_Follow(false),
      m_FollowStarted(false),
      m_FollowOffset(0.0f, 100.0f, 0.0f),
      m_CenterLines(false),
      m_CenterPage(false),
      m_CenteringY(false),
      m_FollowClamp(false),
      m_PosZSet(false),
      m_Billboard(false),
      m_PageWaitMsec(-1),
      m_PageTimerExtraMsec(0.0f),
      m_ScrollFrame(0.0f),
      m_ScrollFrames(0.0f),
      m_ScrollFrom(0.0f),
      m_ScrollTo(0.0f),
      m_ScrollY(0.0f),
      m_ScrollInterp(math::MOVE_TYPE_SIN),
      m_OpenRequest(false),
      m_CloseRequest(false),
      m_StopOnFinish(false),
      m_Pos(0.0f, 350.0f, 10.0f),
      m_Scale(1.0f, 1.0f, 1.0f),
      m_Rot(0.0f, 0.0f, 0.0f),
      m_Priority(false),
      m_TextColor(nn::util::Color4u8::ConstantWhite),
      m_PrintSpeed(NORMAL_PRINT_SPEED),
      m_PrintAccum(0.0f),
      m_WindowIndex(-1),
      m_Callback(param.callback),
      m_Values(pm2::InsertValuesBase(param.values)),
      m_SelectMessage(),
      m_Selector(nullptr),
      m_Voice(),
      m_Holder(),
      m_FaceState(),
      m_VoicePan(0.0f),
      m_SmallVoice(false),
      m_VoiceDisabled(false),
      m_FaceLeft(false),
      m_FaceRight(false),
      m_Skip(false),
      m_Skippable(false),
      m_HintMode(false),
      m_TextOnly(false),
      m_TextClip(true),
      m_AutoHide(true),
      m_SmallVoice2DMode(false),
      m_TalkAnimeFrame(0),
      m_KeyX(false),
      m_SkipLocked(false),
      m_NextKeyWait(false),
      m_Toge4(false),
      m_ScrollFrameNum(12),
      m_TalkScript(),
      m_StayScript(),
      m_TalkState(TALK_NONE),
      m_TalkEndState(TALK_NONE),
      m_OpenSE(),
      m_CloseSE(),
      m_PageSE(),
      m_PageLastSE(),
      m_ScrollSE(),
      reserved_29b0(),
      m_ClipScroll(param.clipScroll),
      m_VoiceCount(0) {
    const char* label = param.label != nullptr ? param.label : "<noname>";
    nn::util::Strlcpy(m_Label, label, sizeof(m_Label));
    m_ScrollFrameNum = g_Manager->m_AddScrollFrames;

    s32 styleIdx = static_cast<s32>(g_Manager->getStyleIndex(m_Label));
    Manager* styleManager = g_Manager;
    // FAKE: hides the pointer, so that the file list is read again for the second lookup, also when the first one
    // found the list empty.
    FAKE_VALUE(styleManager);
    styleIdx -= static_cast<s32>(styleManager->getStyleIndex("Style_Normal"));
    if (styleIdx < 0) {
        styleIdx = 0;
    }
    if (!(MessageStyleCount() > styleIdx)) {
        styleIdx = 0;
    }
    m_Style = FindMessageStyle(styleIdx);

    bool isLastPage = true;
    {
        std::vector<std::string> parts;
        util::Split(parts, std::string(m_Label), '#');
        if (parts.size() >= 2) {
            s32 page;
            std::sscanf(parts[1].c_str(), "%d", &page);
            if (page > 0) {
                page--;
            }
            m_Page = page;
            nn::util::Strlcpy(m_Label, parts[0].c_str(), sizeof(m_Label));
            isLastPage = (page == GetPageNum(m_Label) - 1);
        }
    }

    if (!isSmallTalk() && GetSkipFlag(m_Label)) {
        m_Skippable = true;
    }
    if (isLastPage) {
        SetReadFlag(m_Label);
    }

    if (m_Style->printAtOnce) {
        m_PrintSpeed = 0;
        m_PrintAtOnce = true;
    }
    if (m_Style->openSE != nullptr) {
        m_OpenSE = m_Style->openSE;
    }
    if (m_Style->closeSE != nullptr) {
        m_CloseSE = m_Style->closeSE;
    }
    if (m_Style->pageSE != nullptr) {
        m_PageSE = m_Style->pageSE;
    }
    if (m_Style->pageLastSE != nullptr) {
        m_PageLastSE = m_Style->pageLastSE;
    }

    if (param.speaker.get() != nullptr) {
        wld::chr::ChrHandle handle = param.speaker;
        m_Toge.m_TargetChr = handle;
        if (handle.get() != nullptr) {
            m_Toge.m_TargetType = TARGET_CHR;
            m_Toge.m_Visible = true;
        } else {
            m_Toge.m_TargetType = TARGET_POS;
            m_Toge.m_Visible = false;
        }
        setSpeaker(param.speaker.get()->m_Name);
    } else if (const char* voice = g_Manager->getVoice(m_Label)) {
        setVoice(voice);
    }

    if (param.unit.get() != nullptr) {
        wld::btl::unit::UnitHandle handle = param.unit;
        m_Toge.m_TargetUnit = handle;
        if (handle.get() != nullptr) {
            m_Toge.m_TargetType = TARGET_UNIT;
            m_Toge.m_Visible = true;
        } else {
            m_Toge.m_TargetType = TARGET_POS;
            m_Toge.m_Visible = false;
        }
    }

    m_Follow = m_Style->autoDepth;
    m_FollowClamp = false;
    const MessageStyle* style = m_Style;
    switch (sys::g_Language) {
    case nn::settings::Language_AmericanEnglish:
        m_CenterLines = style->centerUsEnglish;
        break;
    case nn::settings::Language_French:
        m_CenterLines = style->centerFrench;
        break;
    case nn::settings::Language_German:
        m_CenterLines = style->centerGerman;
        break;
    case nn::settings::Language_Italian:
        m_CenterLines = style->centerItalian;
        break;
    case nn::settings::Language_Spanish:
        m_CenterLines = style->centerSpanish;
        break;
    case nn::settings::Language_Chinese:
    case nn::settings::Language_SimplifiedChinese:
        m_CenterLines = style->centerSimplifiedChinese;
        break;
    case nn::settings::Language_Korean:
        m_CenterLines = style->centerKorean;
        break;
    case nn::settings::Language_Dutch:
        m_CenterLines = style->centerDutch;
        break;
    case nn::settings::Language_Portuguese:
    case nn::settings::Language_Russian:
    case nn::settings::Language_BritishEnglish:
        m_CenterLines = style->centerEuEnglish;
        break;
    case nn::settings::Language_Taiwanese:
    case nn::settings::Language_TraditionalChinese:
        m_CenterLines = style->centerTraditionalChinese;
        break;
    case nn::settings::Language_CanadianFrench:
        m_CenterLines = style->centerUsFrench;
        break;
    case nn::settings::Language_LatinAmericanSpanish:
        m_CenterLines = style->centerUsSpanish;
        break;
    default:
        m_CenterLines = style->centerJapanese;
        break;
    }
    if (std::strcmp(m_Style->name, "FaceSmallTalk") == 0) {
        m_FaceLeft = true;
        m_FaceRight = false;
        if (const char* voice = g_Manager->getVoice(m_Label)) {
            setVoice(voice);
        }
    }
    if (std::strcmp(m_Style->name, "small_3d") == 0) {
        m_Toge.m_FixRotate = true;
        m_Toge.m_FixRotateDeg = 0.0f;
    }

    if (isSmallTalk()) {
        const u16* text = g_Manager->getText(m_Label);
        s32 len = g_Manager->getTextSize(m_Label);
        bool hasWaitTag = false;
        for (s64 i = 0; i != len; i++) {
            u16 ch = *text;
            if (ch == 0) {
                break;
            }
            if (ch == LMS_CHAR_TAG_END) {
                text += 2;
            } else if (ch == LMS_CHAR_TAG) {
                text += 3;
                if ((text[-2] == TAG_GROUP_CONTROL) & (text[-1] == TAG_WAIT)) {
                    hasWaitTag = true;
                }
                text += text[0] / 2;
            }
            text++;
        }
        if (!hasWaitTag) {
            // A small talk without a pause of its own goes on after a second.
            m_PageWaitMsec = 1000;
        }
    }

    for (s32 i = 0; i < 2; i++) {
        m_Icons[i].name.clear();
    }
}

Message::~Message() {
    if (m_VoiceHandle.isValid()) {
        snd::se::Stop(m_VoiceHandle, snd::Fade(0.0f));
    }
    // Stops the selection window that the text opened.
    // Kept (possibly original): the likely hint; without it the handle table's address is loaded later.
    if (__builtin_expect(m_SelectMessage.m_Index != util::HANDLE_INDEX_NONE, 1)) {
        util::HandleSlot& slot = util::g_HandleSlots[m_SelectMessage.m_Type][m_SelectMessage.m_Index];
        if (slot.object != nullptr && slot.serial == m_SelectMessage.m_Serial) {
            static_cast<SelectMessage*>(static_cast<msg::HandlePtr*>(slot.object))->m_Stopped = true;
        }
    }
    if (m_Selector != nullptr) {
        m_Selector->close();
        m_Selector = nullptr;
    }
    if (m_Node != nullptr && m_TextLocator != nullptr) {
        m_Node->removeUI(m_TextLocator);
        // FAKE: an empty asm keeps this branch apart from the next test, so that m_Node is read as often as in the
        // original.
        FAKE_BARRIER();
    }
    if (m_Node != nullptr && m_SubTextLocator != nullptr) {
        m_Node->removeUI(m_SubTextLocator);
        FAKE_BARRIER();
    }
    if (m_Node != nullptr) {
        ui::g_SceneNodes->removeNode(m_Node);
    }
    if (m_Model != nullptr) {
        m_Model->destroy();
    }
    if (m_LayoutFile != nullptr) {
        m_LayoutFile->m_Manager->release(m_LayoutFile);
    }
    if (m_SpeakerIconModel != nullptr) {
        m_SpeakerIconModel->destroy();
    }
    if (m_SpeakerIconFile != nullptr) {
        m_SpeakerIconFile->m_Manager->release(m_SpeakerIconFile);
    }
    if (m_PeraChara != nullptr) {
        m_PeraChara->destroy();
    }
    if (m_PeraCharaFile != nullptr) {
        m_PeraCharaFile->m_Manager->release(m_PeraCharaFile);
    }
    if (m_WindowIndex >= 0) {
        ui::hud::MessageWindow& win = ui::hud::g_MessageWindowManager->m_Windows[m_WindowIndex];
        if ((win.m_Flags & ui::hud::MessageWindow::FLAG_OPEN) != 0) {
            if (ui::hud::MessageWindowOwner** owner = win.m_Owner) {
                if (*owner != nullptr) {
                    delete *owner;
                }
                *owner = nullptr;
                ui::hud::WorkBlockOf(owner)->lifetime = wld::WORK_BLOCK_FREE;
            }
            win.m_Flags = 0;
            win.m_Owner = nullptr;
        }
    }
}

namespace {

/** The random numbers that tilt and shake the letters (gfx::shapes::TextPane::m_ShaderParams). */
const f32 SHADER_PARAMS[0x20] = {
    -0.204906f,
    -0.314239f,
    0.622509f,
    0.874008f,
    -0.632071f,
    0.684859f,
    -0.452685f,
    -0.911474f,
    -0.197121f,
    -0.067316f,
    0.958105f,
    -0.985369f,
    0.420201f,
    -0.682914f,
    0.246397f,
    0.485023f,
    -0.782744f,
    0.918651f,
    -0.88661f,
    0.834292f,
    0.181486f,
    0.882374f,
    0.614207f,
    -0.999501f,
    -0.988523f,
    0.059364f,
    0.763762f,
    0.49934f,
    -0.301624f,
    0.233806f,
    -0.241339f,
    -0.632147f,
};

/** The paper model of a partner that speaks in a window with a face. */
struct PeraCharaInfo {
    const char* holder;   // the speaker's name
    const char* locator;  // where the window has the model
    const char* model;
};

/** The paper models of the seven partners. */
const PeraCharaInfo s_PeraCharaInfos[7] = {
    {"Cloud", "Lct_CLDA", "CLDA"},
    {"Barrel", "Lct_BOMB", "BOMB"},
    {"Christine", "Lct_KURS", "KURS"},
    {"Nokotaro", "Lct_NOKT", "NOKT"},
    {"Chuchulina", "Lct_TYUR", "TYUR"},
    {"Vivian", "Lct_VVA", "VVA"},
    {"Yoshi", "Lct_YOSB", "YOSB"},
};

/** The icon of a speaker. */
struct SpeakerIconInfo {
    const char* holder;  // the speaker's name
    const char* texture;
};

/** The icons of the seven partners. */
const SpeakerIconInfo s_SpeakerIconInfos[7] = {
    {"Cloud", "Fullbody_CLDA"},
    {"Barrel", "Fullbody_BOMB"},
    {"Christine", "Fullbody_KURS"},
    {"Nokotaro", "Fullbody_NOKT"},
    {"Chuchulina", "Fullbody_TYUR"},
    {"Vivian", "Fullbody_VVA"},
    {"Yoshi", "Fullbody_YOSB01"},
};

/** The front, back and spots models of the Yoshi, by its colour (pouch::PARTY_COLOR_*). */
const char* const s_YoshiColorModels[7][3] = {
    {"YOSB", "YOSB_Back", "YOSB_Dot"},
    {"YOSBR", "YOSBR_Back", "YOSBR_Dot"},
    {"YOSBB", "YOSBB_Back", "YOSBB_Dot"},
    {"YOSBO", "YOSBO_Back", "YOSBO_Dot"},
    {"YOSBP", "YOSBP_Back", "YOSBP_Dot"},
    {"YOSBBL", "YOSBBL_Back", "YOSBBL_Dot"},
    {"YOSBW", "YOSBW_Back", "YOSBW_Dot"},
};

/**
 * Sets up the tail of a new message window: finds its locators and hides those of a fixed tail's four directions.
 * Outside a battle a speech window whose voice is on but has no name gets the height scale 0 on the balloon's
 * locator ("Bln").
 */
// FAKE: a helper on the tail: the original reaches the window through the tail's m_Owner here.
inline void SetUpToge(Toge& toge) {
    toge.m_BalloonLocator = toge.m_Owner->m_Model->m_Locators->find("Bln");
    if (toge.m_BalloonLocator != nullptr) {
        toge.m_BalloonLocator->m_IsEnabled = true;
        if (toge.m_BalloonLocator != nullptr) {
            Message* owner = toge.m_Owner;
            wld::fld::Manager* field = wld::fld::g_Manager;
            if (field == nullptr || !field->isBattle()) {
                const std::string& voice = owner->m_Voice;
                if (!owner->m_VoiceDisabled) {
                    const char* name = owner->m_Style->name;
                    if (strcmp(name, "normal") == 0 || strcmp(name, "boss") == 0 ||
                        strcmp(name, "tec") == 0 || strcmp(name, "majo") == 0 ||
                        strcmp(name, "scream") == 0 || strcmp(name, "ghost") == 0 ||
                        strcmp(name, "scream_ghost") == 0) {
                        if (voice.empty()) {
                            toge.m_BalloonLocator->m_Scale->setY(0.0f);
                        }
                    }
                }
            }
        }
    }

    bool fixed = toge.m_Owner->m_Style->fixedToge;
    toge.createTails();
    if (fixed) {
        for (gfx::lct::Locator* loc : toge.m_TailLocators) {
            if (loc != nullptr) {
                if (!loc->m_IsEnabled) {
                    loc->m_IsEnabled = true;
                }
                loc->m_IsVisible = false;
            }
        }
        if (toge.m_TailLocator == nullptr &&
            gfx::lct::FindBoneIndex(
                static_cast<const nn::g3d::ModelObj*>(toge.m_Owner->m_Model->getG3dModel())->GetSkeleton(),
                "Lct_Rotate_Tail") != -1) {
            toge.m_TailLocator = toge.m_Owner->m_Model->m_Locators->find("Lct_Rotate_Tail");
            if (toge.m_TailLocator != nullptr) {
                toge.m_TailLocator->m_IsEnabled = true;
            }
        }
    }
}

}  // namespace

/** Builds the window from its style: model, texts, tail, star and scissors. */
void Message::stateCreate() {
    if (!m_LayoutFile->isFlag(fs::File::FLAG_READY)) {
        return;
    }
    bool left = m_FaceLeft;
    bool right = m_FaceRight;
    if ((left || right) && !m_SpeakerIconFile->isFlag(fs::File::FLAG_READY)) {
        return;
    }
    gfx::models::DefaultObj::CreateArg arg;
    if (m_Star.m_File != nullptr) {
        if (!m_Star.m_File->isFlag(fs::File::FLAG_READY)) {
            return;
        }
        arg.m_MemoryPoolSet = nullptr;
        arg.m_Flags = 0;
        arg.m_File = m_Star.m_File;
        arg.m_Option = nullptr;
        arg.m_Name = "message::KeyStar";
        gfx::SceneObj* scene = m_Scene;
        gfx::models::DefaultObj* starModel =
            new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
        scene->addModel(starModel);
        m_Star.m_Model = starModel;
        starModel->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    }

    {
        arg.m_MemoryPoolSet = nullptr;
        arg.m_File = m_LayoutFile;
        arg.m_Option = nullptr;
        arg.m_Flags = 0;
        arg.m_Name = "message";
        gfx::SceneObj* scene = m_Scene;
        gfx::models::DefaultObj* model =
            new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
        scene->addModel(model);
        m_Model = model;
        model->setTranslate(m_Pos);
        m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        m_Model->m_VisibilityAnimToScale = true;
        if (m_Billboard) {
            m_Model->m_Srt->setBillboardType(1);
            m_Model->m_Srt->setBillboard(g_Wld->m_GfxObj->getCamera3d());
        }
        if (m_Style->faceSmallTalk) {
            m_Model->m_AnimSet->play("Icon_Speaker_Off", 4, 0);
        }
    }

    m_Node = ui::g_SceneNodes->addNode("message");
    m_Node->addUIs(m_Model, 0xff);

    if (m_FaceLeft || m_FaceRight) {
        if (m_FaceLeft) {
            m_SpeakerIconLocator = m_Model->m_Locators->find("Pos_IconLeft");
        } else if (m_FaceRight) {
            m_SpeakerIconLocator = m_Model->m_Locators->find("Pos_IconRight");
        }
        if (m_SpeakerIconLocator != nullptr) {
            gfx::models::DefaultObj::CreateArg iconArg;
            iconArg.m_MemoryPoolSet = nullptr;
            iconArg.m_Flags = 0;
            iconArg.m_Name = "FaceIcon";
            iconArg.m_Option = nullptr;
            iconArg.m_File = m_SpeakerIconFile;
            gfx::SceneObj* scene = m_Scene;
            gfx::models::DefaultObj* iconModel =
                new gfx::models::DefaultObj(*scene->m_Manager, scene, iconArg);
            scene->addModel(iconModel);
            m_SpeakerIconModel = iconModel;
            iconModel->setTranslate(m_SpeakerIconLocator->m_WorldPos);
            m_SpeakerIconModel->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
            m_Node->addUIs(m_SpeakerIconModel);
        }
    }

    m_TextLength = static_cast<s64>(pm2::ExpandText(
        m_Values, AsChar16(m_Text), sizeof(m_Text), m_Label));
    m_TextPos = 0;
    m_PageTop = 0;
    m_TextColor = g_Manager->getTextColor(m_Label);

    if (sys::g_Language == nn::settings::Language_Japanese && strcmp(m_Style->name, "SignBoard") == 0) {
        m_AnimeLines.load(m_Label);
        m_AnimeLines.count = 0;
    }

    gfx::models::DefaultObj* owner = m_Model;
    ui::UI* ui = m_Node->m_UIs;
    if (owner == nullptr) {
        while (strcmp(ui->m_Name, "Txt_") != 0) {
            ui = ui->m_Next;
        }
    } else {
        while (ui->m_Owner != owner || strcmp(ui->m_Name, "Txt_") != 0) {
            ui = ui->m_Next;
        }
    }
    m_TextLocator = ui;
    ui->m_IsEnabled = true;

    f32 textZ = m_Style->textZ;
    if (textZ != 0.0f) {
        gfx::SrtOrderVec3* rotate = m_TextLocator->m_Rotate;
        rotate->setX(0.0f);
        rotate->setY(0.0f);
        rotate->setZ(textZ);
    }

    {
        gfx::shapes::TextPane* pane = getTextPane();
        std::memset(pane->m_CharScales, 0, sizeof(pane->m_CharScales));
        // FAKE: the address goes through an integer, so that the compiler does not reorder the copy with the load
        // of g_Manager.
        std::memcpy(reinterpret_cast<f32*>(reinterpret_cast<uintptr_t>(getTextPane()) +
                                           offsetof(gfx::shapes::TextPane, m_Jitter)),
                    SHADER_PARAMS, sizeof(SHADER_PARAMS));
        TextWriter* writer = getTextWriter();
        ApplyTextStyle(writer, m_Label);
        writer->SetCharSpace(static_cast<f32>(g_Manager->m_CharSpace));
        getTextPane()->m_Clip = false;
    }

    nn::font::CharStrmReader reader = getTextWriter()->GetFont()->GetCharStrmReader(0);
    reader.Set(m_Text);
    bool end = false;
    while (!end) {
        switch (reader.Next()) {
        case 0:
        case '\n':
            end = true;
            break;
        case LMS_CHAR_TAG: {
            u32 group = reader.Next();
            u32 type = reader.Next();
            u32 byteSize = reader.Next();
            const s32* posArgs = static_cast<const s32*>(reader.GetCurrentPos());
            for (u32 i = 0; i < byteSize / 2; i++) {
                reader.Next();
            }
            if (group == TAG_GROUP_CONTROL && type == TAG_WINDOW_POS) {
                s32 x = posArgs[0];
                s32 y = posArgs[1];
                m_Pos.set_x(static_cast<f32>(x));
                m_Pos.set_y(static_cast<f32>(y));
            }
            break;
        }
        case LMS_CHAR_TAG_END:
            reader.Next();
            reader.Next();
            break;
        }
    }
    SetUpToge(m_Toge);
    m_Toge.m_Created = true;
    updateWindowPos();
    if (m_OpenRequest) {
        m_State = STATE_OPEN;
    } else if (m_CloseRequest) {
        m_State = STATE_FINISH;
    } else {
        m_State = STATE_READY;
    }
}

namespace {

/** The locator and the model file of the paper model of the speaker `holder`. */
inline void FindPeraChara(const char* holder, std::string& locName, std::string& bfresPath) {
    if (holder == nullptr) {
        return;
    }
    for (const PeraCharaInfo& info : s_PeraCharaInfos) {
        if (strcmp(info.holder, holder) == 0) {
            locName = info.locator;
            std::string modelName = info.model;
            if (std::string(holder) == "Yoshi") {
                modelName = s_YoshiColorModels[pouch::g_PouchData->party[pouch::PARTY_YOSHI].color][0];
            }
            bfresPath = "contents:/character/pera/" + modelName + ".bfres";
        }
    }
}

/** The icon texture of the speaker `holder`, or null. */
inline const char* FindSpeakerIcon(const char* holder) {
    if (holder != nullptr) {
        for (s32 i = 0; i < 7; i++) {
            if (strcmp(s_SpeakerIconInfos[i].holder, holder) == 0) {
                return s_SpeakerIconInfos[i].texture;
            }
        }
    }
    return nullptr;
}

/** Creates the window's scissor objects and the speaker's paper model for a small talk with a face. */
inline void SetUpFaceSmallTalk(Message& message) {
    if (message.m_Style->faceSmallTalk && !message.m_Holder.empty()) {
        gfx::models::DefaultObj* model = message.m_Model;
        if (message.m_Scissor.top == nullptr) {
            gfx::models::ScissorObj::InitArg arg;
            arg.m_Name = "ScissorObj";
            arg.m_Scissor[0] = 0;
            arg.m_Scissor[1] = 0;
            arg.m_Scissor[2] = 1920;
            arg.m_Scissor[3] = 1080;
            arg.m_Enable = false;

            {
                gfx::SceneObj* scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
                gfx::models::ScissorObj* obj =
                    new gfx::models::ScissorObj(scene->m_Manager, scene, arg);
                scene->addModel(obj);
                message.m_Scissor.top = obj;
            }
            {
                gfx::SceneObj* scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
                gfx::models::ScissorObj* obj =
                    new gfx::models::ScissorObj(scene->m_Manager, scene, arg);
                scene->addModel(obj);
                message.m_Scissor.bottom = obj;
            }
        }
        message.m_Scissor.top->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
        message.m_Scissor.bottom->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;

        if (gfx::lct::FindBoneIndex(model->m_Locators->m_Skeleton, "Lct_ScissorTop") != -1 &&
            gfx::lct::FindBoneIndex(model->m_Locators->m_Skeleton, "Lct_ScissorBottom") != -1) {
            message.m_ScissorTopLocator = model->m_Locators->find("Lct_ScissorTop");
            message.m_ScissorBottomLocator = model->m_Locators->find("Lct_ScissorBottom");
            model->calcLocators();
        }

        {
            std::string locName;
            std::string bfresPath;
            FindPeraChara(message.m_Holder.c_str(), locName, bfresPath);

            message.m_PeraCharaFile = fs::g_Manager->openNow<fs::ResFile>(bfresPath.c_str(), &fs::g_Memory);
            gfx::SceneObj* scene = message.m_Scene;
            gfx::models::DefaultObj::CreateArg arg;
            arg.m_File = message.m_PeraCharaFile;
            arg.m_Option = nullptr;
            arg.m_MemoryPoolSet = nullptr;
            arg.m_Flags = 0;
            arg.m_Name = "message::PeraChara";
            gfx::models::PeraChara* pera =
                new gfx::models::PeraChara(*scene->m_Manager, scene, arg);
            scene->addModel(pera);
            message.m_PeraChara = pera;
            pera->m_AnimSet->play("N_WaitA1", 0, 0);
            if (!message.m_PeraChara->m_KeepsYFlipBits) {
                message.m_PeraChara->m_YFlipBits[7] = true;
            }
            message.m_PeraChara->m_MenuDrawMode = gfx::models::DefaultObj::MENU_DRAW_MODE;
            message.m_PeraChara->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
            gfx::models::DefaultObj* window = message.m_Model;
            const char* name = locName.c_str();
            message.m_PeraCharaLocator = window->m_Locators->find(name);
        }

        message.m_Model->m_AnimSet->play("Icon_Speaker_On", 4, 0);
        ui::g_Manager->setIconTexture(message.m_Model->getG3dModel(), "Mt_Icon_Speaker", "Cmn_Dummy_AM",
                                      FindSpeakerIcon(message.m_Holder.c_str()));
    }
}

/** The width of the first `length` characters of `text`. */
inline f32 CalcTextWidth(TextWriter* writer, const u16* text, s32 length) {
    nn::font::Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
    writer->CalcStringRect(&rect, text, length);
    return rect.right - rect.left;
}

}  // namespace

/** Places the window and starts its opening animation and sound. */
void Message::stateOpen() {
    if (strcmp(m_Style->name, "FaceSmallTalk") == 0 && m_Follow) {
        bool valid = true;
        switch (m_Toge.m_TargetType) {
        case TARGET_POS:
            valid = m_Toge.m_TargetSet;
            break;
        case TARGET_CHR:
            valid = m_Toge.m_TargetChr.get() != nullptr;
            break;
        case TARGET_UNIT:
            valid = m_Toge.m_TargetUnit.get() != nullptr;
            break;
        }
        if (!valid) {
            m_Follow = false;
            m_FollowClamp = false;
            m_Toge.m_Visible = false;
            m_Pos.set_x(0.0f);
            m_Pos.set_y(-400.0f);
        }
    }

    SetUpFaceSmallTalk(*this);

    if (m_TextOnly) {
        if (gfx::lct::Locator* loc = m_Model->m_Locators->find("Bln")) {
            if (!loc->m_IsEnabled) {
                loc->m_IsEnabled = true;
            }
            loc->m_IsVisible = false;
        }
        if (gfx::lct::Locator* loc = m_Model->m_Locators->find("Bln_White")) {
            if (!loc->m_IsEnabled) {
                loc->m_IsEnabled = true;
            }
            loc->m_IsVisible = false;
        }
        if (gfx::lct::Locator* loc = m_Model->m_Locators->find("Window")) {
            if (!loc->m_IsEnabled) {
                loc->m_IsEnabled = true;
            }
            loc->m_IsVisible = false;
        }
        m_Toge.m_Visible = false;
        m_Star.m_KeyWaitDisabled = true;
    }

    if (m_Model->m_AnimSet->hasAnime("Tail4_Off")) {
        m_Model->m_AnimSet->play(m_Toge4 ? "Tail4_On" : "Tail4_Off", 6, 0);
    }

    {
        TextWriter* writer = getTextWriter();
        bool& visible = writer->GetDispStringBuffer()->m_Visible;
        visible = m_TextClip;
        writer->GetDispStringBuffer()->m_Alpha = 0.5f;
    }

    if (!m_OpenSE.empty()) {
        snd::se::Play("", m_OpenSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }

    if (m_Style->widthChange) {
        s32 length = static_cast<s32>(m_TextLength);
        f32 textWidth = CalcTextWidth(getTextWriter(), m_Text, length);
        if (m_Model->m_AnimSet->hasAnime("WidthChange")) {
            s32 width = static_cast<s32>(textWidth);
            s32 delta = width > 0x30 ? width - 0x30 : 0;
            m_Model->m_AnimSet->play("WidthChange", 2, 0);
            if (gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[2].get()) {
                if (anim->m_FrameCtrl != nullptr) {
                    anim->setFrame(static_cast<f32>(delta));
                }
            }
            if (gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[2].get()) {
                anim->m_Speed = 0.0f;
            }
        }
    }

    if (m_Style->inAnime != nullptr) {
        m_Model->m_AnimSet->play(m_Style->inAnime, 0, 0);
    }

    updateWindowPos();
    m_Model->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;

    s32 page = m_Page;
    if (page >= 1) {
        const u16* pageStart = &m_Text[m_PageTop];
        nn::font::CharStrmReader reader = font::g_Manager->m_Font.GetCharStrmReader(0);
        reader.Set(pageStart);
        s32 pages = 0;
        while (pages != page) {
            u32 ch = reader.Next();
            if (ch == 0) {
                break;
            }
            if (ch == LMS_CHAR_TAG) {
                u32 group = reader.Next();
                u32 type = reader.Next();
                u32 byteSize = reader.Next();
                for (u32 i = 0; i < byteSize / 2; i++) {
                    reader.Next();
                }
                if (group == TAG_GROUP_SYSTEM && type == TAG_PAGE_BREAK) {
                    pages++;
                }
            }
            if (ch == LMS_CHAR_TAG_END) {
                reader.Next();
                reader.Next();
            }
        }
        s32 advance = static_cast<s32>(
            static_cast<const u16*>(reader.GetCurrentPos()) - pageStart);
        m_PageTop += advance;
        m_TextPos = m_PageTop;
    }

    if (isSmallTalk()) {
        nn::font::CharStrmReader reader = getTextWriter()->GetFont()->GetCharStrmReader(0);
        reader.Set(&m_Text[m_TextPos]);
        for (;;) {
            u32 ch = reader.Next();
            if (ch == 0 || iswprint(ch)) {
                break;
            }
            if (ch == LMS_CHAR_TAG) {
                u32 group = reader.Next();
                u32 type = reader.Next();
                u32 byteSize = reader.Next();
                const s32* speedArg = static_cast<const s32*>(reader.GetCurrentPos());
                for (u32 i = 0; i < byteSize / 2; i++) {
                    reader.Next();
                }
                if (group == TAG_GROUP_SYSTEM && type == TAG_PAGE_BREAK) {
                    break;
                }
                if (group == TAG_GROUP_CONTROL && type == TAG_SPEED) {
                    m_PrintSpeed = *speedArg;
                    if (m_PrintSpeed == 0) {
                        m_PrintAtOnce = true;
                        break;
                    }
                }
            } else if (ch == LMS_CHAR_TAG_END) {
                reader.Next();
                reader.Next();
            }
        }
    }

    m_State = m_PrintAtOnce ? STATE_PRINT : STATE_OPEN_WAIT;
}

namespace {
/** Plays the sound effect `name` without a position. */
inline void playSe2D(const char* name) {
    snd::se::Play("", name, snd::Fade(0.0f), 0.0f, 1.0f);
}

}  // namespace

/** Whether printing `c` is a pause in the voice (full stop, ellipsis, middle dot). */
static inline bool IsSilentMark(u16 c) {
    return c == '.' || c == 0x30fb || c == 0x2026;
}

/**
 * Whether the page goes on after the character `ch`: when it is a pause mark, the marks and tags that follow
 * it in `lookahead` are skipped to see if the text ends there. A page break and a change of the font count as the end.
 */
static inline bool HasTextAhead(nn::font::CharStrmReader lookahead, u32 ch) {
    if (ch == '.' || ch == 0x2026 || ch == 0x30fb || ch == 0x3000) {
        for (;;) {
            u16 nc = static_cast<u16>(lookahead.Next());
            if (nc == '.' || nc == 0x2026 || nc == 0x30fb || nc == 0x3000 || nc == '\n') {
                continue;
            }
            if (nc == 0) {
                return false;
            }
            if (nc == LMS_CHAR_TAG) {
                u16 group = static_cast<u16>(lookahead.Next());
                u16 type = static_cast<u16>(lookahead.Next());
                u16 byteSize = static_cast<u16>(lookahead.Next());
                for (u32 n = byteSize >> 1; n > 0; n--) {
                    lookahead.Next();
                }
                if (group == TAG_GROUP_SYSTEM && (type == TAG_FONT || type == TAG_PAGE_BREAK)) {
                    return false;
                }
                continue;
            }
            if (nc == LMS_CHAR_TAG_END) {
                lookahead.Next();
                lookahead.Next();
                continue;
            }
            return true;
        }
    }
    return true;
}

/** Plays the short voice of a small talk for one printed character, at the speaker's place when it has one. */
static inline void PlaySmallTalkVoice(Message* msg) {
    std::string se = "SE_SYS_MSG_System_Mini";
    if (!msg->m_Voice.empty()) {
        se = msg->m_Voice + "_Mini";
    }
    if (msg->m_SmallVoice2DMode ||
        (msg->m_Toge.m_TargetType == Message::TARGET_POS && !msg->m_Toge.m_TargetSet)) {
        if (!msg->isSmallTalk() ||
            (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) == 0 ||
            !msg->m_AutoHide) {
            playSe2D(se.c_str());
        }
    } else {
        math::Vec3 pos(0.0f, 0.0f, 0.0f);
        msg->m_Toge.getTargetPos(&pos);
        if (!msg->isSmallTalk() ||
            (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) == 0 ||
            !msg->m_AutoHide) {
            snd::se::PlayPos("", se.c_str(), pos.get_x(), pos.get_y(), pos.get_z(), snd::Fade(0.0f), 0.0f,
                             1.0f);
        }
    }
}

/** Plays the short voice of a page that is printed at once. */
static inline void PlayShortVoice(const Message* msg) {
    if (msg->m_Voice.empty()) {
        playSe2D("SE_SYS_MSG_System_Short");
    } else {
        playSe2D((msg->m_Voice + std::string("_Short")).c_str());
    }
}

/** Takes the event icons of the page from its tags up to the text printed so far, and plays the first one's sound. */
static inline void SetUpIcons(Message& message, bool& iconSePlayed) {
    message.clearIcons();
    nn::font::CharStrmReader iconReader = font::g_Manager->m_Font.GetCharStrmReader(0);
    iconReader.Set(&message.m_Text[message.m_PageTop]);
    if (message.m_PageTop != message.m_TextPos) {
        do {
            u16 ch = static_cast<u16>(iconReader.Next());
            if (ch == LMS_CHAR_TAG) {
                u16 group = static_cast<u16>(iconReader.Next());
                u16 type = static_cast<u16>(iconReader.Next());
                u16 byteSize = static_cast<u16>(iconReader.Next());
                const u16* params = static_cast<const u16*>(iconReader.GetCurrentPos());
                for (u32 n = byteSize >> 1; n > 0; n--) {
                    iconReader.Next();
                }
                if (group == TAG_GROUP_CONTROL && type == TAG_EVENT_ICON) {
                    u16 nameBytes = *params++;
                    s32 nameUnits = nameBytes >> 1;
                    const u16* textEnd = params + nameUnits;
                    u16 textBytes = *textEnd++;
                    const s32* iconArgs = &TagParam<s32>(textEnd + (textBytes >> 1));
                    s32 iconX = iconArgs[0];
                    s32 iconY = iconArgs[1];
                    f32 iconParam = *reinterpret_cast<const f32*>(&iconArgs[2]);
                    s32 len = 0;
                    nn::util::GetLengthOfConvertedStringUtf16NativeToUtf8(&len, params, nameUnits);
                    char nameBuf[0x40];
                    nn::util::ConvertStringUtf16NativeToUtf8(nameBuf, sizeof(nameBuf), params, nameUnits);
                    nameBuf[len] = '\0';

                    f32 x = static_cast<f32>(iconX);
                    f32 y = static_cast<f32>(iconY);
                    f32 posZ = message.m_Pos.get_z() + 50.0f;
                    f32 posX = x - 350.0f + x;  // BUG: x twice; nothing reads the place, so it does no harm
                    f32 posY = y - 150.0f;
                    for (s32 i = 0; i < 2; i++) {
                        if (message.m_Icons[i].name.empty()) {
                            message.m_Icons[i].name = nameBuf;
                            message.m_Icons[i].param = iconParam;
                            message.m_Icons[i].pos = math::Vec3(posX, posY, posZ);
                            const IconData* iconData = SearchIconData(nameBuf);
                            if (iconData != nullptr && iconData->se != nullptr && !iconSePlayed) {
                                iconSePlayed = true;
                                playSe2D(iconData->se);
                            }
                            break;
                        }
                    }
                }
            } else if (ch == LMS_CHAR_TAG_END) {
                iconReader.Next();
                iconReader.Next();
            } else if (ch == 0) {
                break;
            }
        } while (iconReader.GetCurrentPos() != &message.m_Text[message.m_TextPos]);
    }
}

/** Prints `length` characters of `text` and moves the writer's cursor to their end. */
static inline void PrintText(TextWriter* writer, const u16* text, s32 length) {
    nn::font::TextWriterBase<u16> copy = writer->copyBase();
    copy.PrintImpl(text, length, 0, nullptr, nullptr);
    writer->SetCursor(copy.GetCursorX(), copy.GetCursorY());
}

/** The project's colour `label`. */
static inline nn::util::Color4u8 GetProjectColor(const char* label) {
    LMS_Color source;
    LMS_GetColorByLabel(g_Manager->m_Project->m_Binary, label, &source);
    nn::util::Color4u8 color;
    color.r = source.r;
    color.g = source.g;
    color.b = source.b;
    color.a = source.a;
    return color;
}

// The set-up of the selector a selection tag opens.

/** Moves the selector's cells to `pos`. */
static inline void SetSelectorPos(ui::hud::Selector* selector, const math::Vec3& pos) {
    selector->m_CellPos = pos;
    for (ui::hud::Selector::Cell* cell : selector->m_Cells) {
        const math::Vec3& p = selector->m_CellPos;
        cell->m_Pos = math::Vec3(p.get_x(), p.get_y(), p.get_z());
    }
}

/**
 * The frames the selector waits: `waitFrame` before it answers, `keyLock` before it can be decided (2 when
 * negative).
 */
static inline void SetSelectorKeyWait(ui::hud::Selector* selector, s32 keyLock, s32 waitFrame) {
    selector->m_CellsActive = true;
    selector->m_StateActive = true;
    selector->m_Answered = false;
    selector->m_Decided = true;
    selector->m_DecideWait = keyLock < 0 ? 2 : keyLock;
    selector->m_AnswerWait = waitFrame;
    selector->m_SkipOpenAnim = false;
}

/**
 * Makes B pick the choice `choice`, which is turned into its place among the offered choices; with a negative one B
 * does nothing.
 */
static inline void SetSelectorCancelChoice(ui::hud::Selector* selector, s32 choice) {
    selector->m_CanCancel = choice >= 0;
    if (choice >= 0) {
        u32 mask = selector->m_Choices;
        s32 index = -1;
        for (s32 i = 0; i <= choice; i++) {
            if ((mask >> i) & 1) {
                index++;
            }
        }
        choice = index;
    }
    selector->m_CancelRow = choice;
}

/** Puts the cursor on row `row`, kept inside the list. */
static inline void SetSelectorCursorRow(ui::hud::Selector* selector, s32 row) {
    if (!selector->m_Cells.empty()) {
        selector->m_CursorRow = std::min(std::max(row, 0), static_cast<s32>(selector->m_Cells.size()) - 1);
    }
}

/** Lets the list scroll when it has more than six rows. */
static inline void SetSelectorScrolls(ui::hud::Selector* selector) {
    selector->m_Scrolls = selector->m_RowCount > 6;
}

/** Prints the text, character by character at its speed or at once, and carries out its tags. */
void Message::statePrint() {
    if (!m_Skip) {
        if (m_Style->nextKeyWait && hid::g_Manager->m_Hold.b) {
            m_Skip = true;
        }
        if (m_Skippable && !m_SkipLocked) {
            bool key = (hid::g_Manager->m_PadTrigger &
                        (m_KeyX ? hid::PAD_A | hid::PAD_B | hid::PAD_X : hid::PAD_A | hid::PAD_B)) != 0;
            // Both states of the hint mode are tested, with the same answer, as in isNext.
            if (((!m_HintMode || key) && m_HintMode) || key) {
                m_Skip = true;
            }
        }
    }

    s32* waitMsec = &m_CharWaitMsec;
    s32& printSpeed = m_PrintSpeed;
    f32& printAccum = m_PrintAccum;
    bool& iconSePlayed = m_IconSePlayed;

    auto printPage = [&]() {
        nn::os::Tick totalTicks = {sys::time::g_TimeManager->m_Timers[MESSAGE_TIMER].m_TotalTicks};
        if (m_PageTimerMsec != 0) {
            nn::os::Tick elapsed = {totalTicks.m_Value - m_PageTimerStart.m_Value};
            if (nn::os::ConvertToTimeSpan(elapsed).GetMilliSeconds() < m_PageTimerMsec) {
                return;
            }
        }
        m_PageTimerMsec = 0;

        if (*waitMsec != 0 && !m_Skip) {
            nn::os::Tick elapsed = {totalTicks.m_Value - m_PageTimerStart.m_Value};
            if (nn::os::ConvertToTimeSpan(elapsed).GetMilliSeconds() < *waitMsec) {
                return;
            }
        }
        *waitMsec = 0;

        f32 step = 1.0f;
        if (printSpeed != 0) {
            if (printSpeed == NORMAL_PRINT_SPEED) {
                step = g_Manager->m_DefaultStep;
            } else if (printSpeed <= NORMAL_PRINT_SPEED) {
                step = static_cast<f32>(NORMAL_PRINT_SPEED) / static_cast<f32>(printSpeed);
            }
        }
        if (printAccum < step) {
            printAccum += step;
        }

        gfx::shapes::TextPane* pane = getTextPane();
        TextWriter* writer = pane->m_Writer.get();
        nn::font::CharStrmReader reader = writer->GetFont()->GetCharStrmReader(0);
        reader.Set(&m_Text[m_TextPos]);
        Lines& lines = m_AnimeLines;
        {
            bool skipStop = false;
            for (;;) {
                u32 ch = reader.Next();
                if (ch == 0) {
                    stopTalk();
                    if (!m_NextKeyWait || !m_Style->nextKeyWait || m_Star.m_KeyWaitDisabled) {
                        if (!(m_PageWaitMsec < 1)) {
                            m_PageTimerMsec = m_PageWaitMsec;
                            m_State = STATE_PAGE_TIMER;
                        } else {
                            m_State = STATE_TEXT_END;
                        }
                    } else {
                        s32 keyLock;
                        if (m_Style->printAtOnce) {
                            const char* name = m_Style->name;
                            if ((strcmp(name, "SignBoard") == 0 || strcmp(name, "Ancient") == 0 ||
                                 strcmp(name, "Scrap") == 0) &&
                                !m_Skippable) {
                                keyLock = KEY_LOCK_SIGN;
                            } else {
                                keyLock = KEY_LOCK_AT_ONCE;
                            }
                        } else {
                            keyLock = g_Manager->m_KeyLockFrames;
                        }
                        m_Star.m_KeyLock = keyLock;
                        m_Star.m_State = std::bind(&Star::stateIn, &m_Star);
                        m_State = STATE_PAGE_KEY;
                    }
                    goto CharLoopEnd;
                }

                if (iswprint(ch)) {
                    m_NextKeyWait = true;
                    if (!m_Skip) {
                        if (printSpeed > 0) {
                            u16 c = static_cast<u16>(ch);
                            *waitMsec = printSpeed;
                            if (isSmallTalk()) {
                                if (!IsSilentMark(ch)) {
                                    if (iswgraph(c)) {
                                        startTalk();
                                        if (!m_Skip && !m_VoiceDisabled) {
                                            PlaySmallTalkVoice(this);
                                        }
                                    } else if (c == 0x30fb || c == '.') {
                                        stopTalk();
                                    }
                                } else {
                                    stopTalk();
                                }
                            } else {
                                if (!IsSilentMark(ch)) {
                                    if (iswgraph(c)) {
                                        if (m_TalkState == TALK_NONE) {
                                            startTalk();
                                        }
                                        playVoice();
                                    } else if (c == 0x30fb || c == '.') {
                                        stopTalk();
                                    }
                                } else {
                                    stopTalk();
                                }
                            }
                            f32 rate = sys::time::g_TimeManager->m_Timers[MESSAGE_TIMER].m_Rate;
                            if (rate <= 1.0f) {
                                rate = 1.0f;
                            }
                            printAccum = std::fmax(0.0f, printAccum + -2.0f / rate);
                            if (!(printAccum >= 1.0f)) {
                                goto CharLoopEnd;
                            }
                        }
                    } else {
                        if (!isSmallTalk() && !skipStop) {
                            if (m_VoiceCount != 0) {
                                playVoice();
                                skipStop = true;
                            } else {
                                if (HasTextAhead(reader, ch)) {
                                    startTalk();
                                    if (!m_VoiceDisabled && !m_Style->printAtOnce) {
                                        m_VoicePlayed = true;
                                        PlayShortVoice(this);
                                    }
                                }
                                skipStop = true;
                            }
                        }
                    }
                }

                if (ch == LMS_CHAR_TAG) {
                    u32 group = reader.Next();
                    u32 type = reader.Next();
                    u32 byteSize = reader.Next();
                    const u16* params = static_cast<const u16*>(reader.GetCurrentPos());
                    for (u32 i = 0; i < byteSize / 2; i++) {
                        reader.Next();
                    }

                    if (group == TAG_GROUP_SYSTEM && type == TAG_PAGE_BREAK) {
                        m_VoiceCount = 0;
                        if (lines.count <= 0 && !isEchoOrEnding()) {
                            stopTalk();
                            if (m_Model != nullptr) {
                                nn::util::Vector3fType min;
                                nn::util::Vector3fType max;
                                getTextPane()->m_Locator->getShapeBounds(&min, &max);
                                f32 height = max._v[1] - min._v[1];
                                if (m_ScrollTo != height) {
                                    s32 addFrames = g_Manager->m_AddScrollFrames;
                                    bool hold = hid::g_Manager->m_Hold.b;
                                    s32 frames = std::min(m_ScrollFrameNum, addFrames);
                                    if (hold) {
                                        frames = 0;
                                    }
                                    m_ScrollFrame = 0.0f;
                                    m_ScrollInterp = math::MOVE_TYPE_SIN;
                                    f32 scrollFrames = static_cast<f32>(frames);
                                    m_ScrollFrames = scrollFrames;
                                    m_ScrollFrom = m_ScrollY;
                                    m_ScrollTo = height;
                                }
                                m_VoiceCount = 0;
                            }
                            if (m_NextKeyWait && m_Style->nextKeyWait && !m_Star.m_KeyWaitDisabled) {
                                s32 keyLock;
                                if (m_Style->printAtOnce) {
                                    const char* name = m_Style->name;
                                    if ((strcmp(name, "SignBoard") == 0 || strcmp(name, "Ancient") == 0 ||
                                         strcmp(name, "Scrap") == 0) &&
                                        !m_Skippable) {
                                        keyLock = KEY_LOCK_SIGN;
                                    } else {
                                        keyLock = KEY_LOCK_AT_ONCE;
                                    }
                                } else {
                                    keyLock = g_Manager->m_KeyLockFrames;
                                }
                                m_Star.m_KeyLock = keyLock;
                                m_Star.m_State = std::bind(&Star::stateIn, &m_Star);
                            }
                            m_State = STATE_NEXT_KEY;
                        } else {
                            stopTalk();
                            s32 keyLock;
                            if (m_Style->printAtOnce) {
                                const char* name = m_Style->name;
                                if ((strcmp(name, "SignBoard") == 0 || strcmp(name, "Ancient") == 0 ||
                                     strcmp(name, "Scrap") == 0) &&
                                    !m_Skippable) {
                                    keyLock = KEY_LOCK_SIGN;
                                } else {
                                    keyLock = KEY_LOCK_AT_ONCE;
                                }
                            } else {
                                keyLock = g_Manager->m_KeyLockFrames;
                            }
                            m_Star.m_KeyLock = keyLock;
                            if (!m_Star.m_KeyWaitDisabled) {
                                m_Star.m_State = std::bind(&Star::stateIn, &m_Star);
                            }
                            m_State = STATE_SCROLL_KEY;
                        }
                        goto CharLoopEnd;
                    }

                    if (group == TAG_GROUP_CONTROL) {
                        switch (type) {
                        case TAG_WAIT: {
                            m_NextKeyWait = false;
                            if (!m_Skip) {
                                stopTalk();
                                s32 wait = TagParam<s32>(params);
                                m_PageTimerMsec =
                                    isSmallTalk() ? static_cast<s32>(static_cast<f32>(wait) * 1.3f) : wait;
                            }
                            goto CharLoopEnd;
                        }
                        case TAG_STOP:
                            m_NextKeyWait = false;
                            stopTalk();
                            m_State = STATE_IDLE;
                            goto CharLoopEnd;
                        case TAG_CALLBACK: {
                            if (m_Callback) {
                                m_Callback(TagParam<s32>(params));
                            }
                            break;
                        }
                        case TAG_SPEED: {
                            s32 speed = TagParam<s32>(params);
                            printSpeed = speed < 0 ? NORMAL_PRINT_SPEED : speed;
                            break;
                        }
                        case TAG_NO_KEY_WAIT:
                            m_NextKeyWait = false;
                            goto CharLoopEnd;
                        default:
                            // FAKE: the choice is tested before the other tags, outside their switch.
                            if (type == TAG_SELECT) {
                                stopTalk();
                                u16 strBytes = *params++;
                                char labelBuf[0x100] = {};
                                nn::util::ConvertStringUtf16NativeToUtf8(labelBuf, sizeof(labelBuf), params,
                                                                         strBytes >> 1);
                                const s32* afterStr =
                                    reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(params) + strBytes);
                                s32 cancelChoice = afterStr[0];
                                s32 cursorRow = m_SelectDefaultCursorSet ? m_SelectDefaultCursor : afterStr[1];
                                const MessageStyle* style = m_Style;
                                math::Vec3 pos = m_Pos + math::Vec3(style->selectX, style->selectY, 0.0f);
                                s32 ix = static_cast<s32>(pos.get_x());
                                // The selection stays within 660 units of the middle of the screen.
                                if (ix < -659) {
                                    ix = -660;
                                }
                                if (ix > 659) {
                                    ix = 660;
                                }
                                math::Vec3 selPos = pos;
                                selPos.set_x(static_cast<f32>(ix));

                                ui::hud::Manager* uiMgr = ui::g_Manager;
                                ui::hud::Selector* selector = new ui::hud::Selector(uiMgr);
                                uiMgr->m_Items.push_back(*selector);
                                m_Selector = selector;
                                selector->setup(labelBuf, &m_Values, m_SelectFilter);

                                // m_Selector is read again for each of these.
                                SetSelectorPos(m_Selector, selPos);
                                SetSelectorKeyWait(m_Selector, g_Manager->m_KeyLockFrames, m_SelectWaitFrame);
                                SetSelectorCancelChoice(m_Selector, cancelChoice);
                                SetSelectorCursorRow(m_Selector, cursorRow);
                                SetSelectorScrolls(m_Selector);
                                m_Toge.m_Shrink = true;
                                m_Toge.m_ShrinkDelay = TOGE_SHRINK_DELAY;
                                m_State = STATE_SELECT_WAIT;
                                goto CharLoopEnd;
                            }
                            switch (type) {
                            case TAG_KEY: {
                                m_NextKeyWait = false;
                                stopTalk();
                                s32 keyLock;
                                if (m_Style->printAtOnce) {
                                    const char* name = m_Style->name;
                                    if ((strcmp(name, "SignBoard") == 0 || strcmp(name, "Ancient") == 0 ||
                                         strcmp(name, "Scrap") == 0) &&
                                        !m_Skippable) {
                                        keyLock = KEY_LOCK_SIGN;
                                    } else {
                                        keyLock = KEY_LOCK_AT_ONCE;
                                    }
                                } else {
                                    keyLock = g_Manager->m_KeyLockFrames;
                                }
                                m_Star.m_KeyLock = keyLock;
                                if (!m_Star.m_KeyWaitDisabled) {
                                    m_Star.m_State = std::bind(&Star::stateIn, &m_Star);
                                }
                                m_State = STATE_KEY;
                                goto CharLoopEnd;
                            }
                            case TAG_MOTION: {
                                u16 strBytes = *params++;
                                char buf[0x100] = {};
                                nn::util::ConvertStringUtf16NativeToUtf8(buf, sizeof(buf), params, strBytes >> 1);
                                lines.load(buf);
                                break;
                            }
                            case TAG_KEY_X:
                                m_KeyX = true;
                                goto CharLoopEnd;
                            case TAG_NO_CLOSE_SE:
                                m_CloseSE = "";
                                goto CharLoopEnd;
                            case TAG_NO_SKIP:
                                m_Skip = false;
                                m_SkipLocked = true;
                                goto CharLoopEnd;
                            case TAG_VOICE: {
                                u16 strBytes = *params++;
                                s32 len = 0;
                                nn::util::GetLengthOfConvertedStringUtf16NativeToUtf8(&len, params, strBytes >> 1);
                                char buf[0x40];
                                nn::util::ConvertStringUtf16NativeToUtf8(buf, sizeof(buf), params, strBytes >> 1);
                                buf[len] = '\0';
                                if (buf[0] != '\0') {
                                    setVoice(buf);
                                }
                                goto CharLoopEnd;
                            }
                            default:
                                break;
                            }
                            break;
                        }
                    } else if (group == TAG_GROUP_ALIGN && type == TAG_ALIGN_MIDDLE) {
                        m_CenteringY = true;
                    }
                } else if (ch == LMS_CHAR_TAG_END) {
                    u32 group = reader.Next();
                    u32 type = reader.Next();
                    if (group == TAG_GROUP_CONTROL && type == TAG_NO_SKIP) {
                        m_SkipLocked = false;
                        goto CharLoopEnd;
                    }
                }
            }
        }
    CharLoopEnd:

        m_PageTimerStart = totalTicks;
        m_TextPos = static_cast<s32>(static_cast<const u16*>(reader.GetCurrentPos()) - m_Text);
        m_CenterPage = m_CenteringY;

        f32 posX;
        f32 posY;
        calcTextPos(&posX, &posY);

        writer->setOrigin(posX, posY);
        writer->SetTextColors(m_TextColor, m_TextColor);
        writer->SetDrawFlag(m_Style->drawFlag);
        writer->StartPrint();
        PrintText(writer, &m_Text[m_PageTop], m_TextPos - m_PageTop);
        writer->EndPrint();

        if (m_SubTextLocator != nullptr) {
            TextWriter* subWriter = m_SubTextLocator->m_TextPane->m_Writer.get();
            subWriter->setOrigin(posX, posY);
            subWriter->SetTextColor(GetProjectColor("BLACK"));
            subWriter->SetDrawFlag(m_Style->drawFlag);
            subWriter->StartPrint();
            PrintText(subWriter, &m_Text[m_PageTop], m_TextPos - m_PageTop);
            subWriter->EndPrint();
        }
    };
    do {
        printPage();
    } while (m_PageTimerMsec <= 0 && m_Skip && m_State == STATE_PRINT);

    SetUpIcons(*this, iconSePlayed);
    m_Skip = false;
}

namespace {

/** Lets the tail grow or shrink to `targetScale` in four frames, unless it is on its way there already. */
inline void SetTogeScaleTarget(Toge& toge, f32 targetScale) {
    if (toge.m_ScaleTo != targetScale) {
        toge.m_ScaleFrame = 0.0f;
        toge.m_ScaleFrames = 4.0f;
        toge.m_ScaleFrom = toge.m_Scale;
        toge.m_ScaleTo = targetScale;
        toge.m_ScaleInterp = math::MOVE_TYPE_SIN;
    }
}

/** Puts the screen position of the tail's target in `screen`, in the 1920 x 1080 layout; off the screen when hidden. */
inline void CalcTargetScreenPos(Toge& toge, math::Vec3* screen) {
    static const math::Vec3 s_ScreenCenter(nn::util::Vector3f::ConstantZero);
    gfx::Camera* cam = GetCamera3d();
    math::Vec3 targetPos(0.0f, 0.0f, 0.0f);
    toge.getTargetPos(&targetPos);
    screen->Set(0.0f, 0.0f, 0.0f);
    if (cam != nullptr) {
        if (cam->calcScreenPosForMessage(screen, targetPos)) {
            f32 x = screen->get_x() * 1920.0f * 0.5f + s_ScreenCenter.get_x();
            f32 y = screen->get_y() * 1080.0f * 0.5f + s_ScreenCenter.get_y();
            screen->set_x(x);
            screen->set_y(y);
        } else {
            screen->set_x(-3840.0f);
            screen->set_y(-2160.0f);
        }
    }
}

/** Lets the debug drawing use `color` and draw shapes that are not filled. */
inline void SetDebugColor(dbg::DrawManager::Style* style, const nn::util::Color4f& color) {
    style->m_Enabled = false;
    *reinterpret_cast<nn::util::Float4*>(&style->m_Color) =
        *reinterpret_cast<const nn::util::Float4*>(&color);
}

/** Sets the 2D debug style for the tail's target: black without a target, else gray. */
inline void SetTogeDebugStyle(Toge& toge, const Message& message) {
    if (toge.m_Owner->m_Style->tailAnime && !message.hasTarget()) {
        SetDebugColor(dbg::g_DrawManager->m_Style2D.get(), nn::util::Color4f::ConstantBlack);
    } else {
        math::Vec3 dbgPos(0.0f, 0.0f, 0.0f);
        toge.getTargetPos(&dbgPos);
        GetCamera3d();
        dbg::DrawManager::Style* style = dbg::g_DrawManager->m_Style2D.get();
        style->m_Width = 10.0f;
        SetDebugColor(style, nn::util::Color4f::ConstantGray);
    }
}

/** Advances the animation of `model` now; it is not advanced a second time in this frame. */
inline void CalcAnimAndSkip(gfx::models::DefaultObj* model) {
    model->calcAnim();
    model->m_SkipsAnim = true;
}

/** Advances the animation of the window's model now, so that its locators are where they will be drawn. */
inline void CalcOwnerAnim(Message* owner) {
    // FAKE: an empty asm makes the compiler read the model through `owner` again.
    FAKE_VALUE(owner);
    CalcAnimAndSkip(owner->m_Model);
}

/** The style of the message the tail belongs to. */
inline const MessageStyle* GetTogeStyle(Message* message) {
    return message->m_Toge.m_Owner->m_Style;
}

}  // namespace

/** The function of each state, in the order of Message::State. */
static void (Message::* const s_StateFuncs[Message::STATE_COUNT])() = {
    &Message::stateLoad,
    &Message::stateCreate,
    &Message::stateReady,
    &Message::stateOpen,
    &Message::stateOpenWait,
    &Message::statePrint,
    &Message::statePageKey,
    &Message::statePageDelay,
    &Message::stateKey,
    &Message::statePageTimer,
    &Message::stateTextEnd,
    &Message::stateClose,
    &Message::stateCloseWait,
    &Message::stateFinish,
    &Message::stateNextKey,
    &Message::stateNextDelay,
    &Message::stateNextPage,
    &Message::stateIdle,
    &Message::stateSelectWait,
    &Message::stateSelect,
    &Message::stateScrollKey,
    &Message::stateScrollDelay,
    &Message::stateScrollOut,
    &Message::stateScrollOutWait,
    &Message::stateScroll,
    &Message::stateScrollIn,
    &Message::stateScrollInWait,
};

/**
 * One frame of the window: runs its state, then points the tail at the speaker, runs the star that asks for the key
 * and the scripts of the talk animation, shows the event icon, ends the speaker's talk animation and places the
 * area that cuts the speaker's paper model.
 */
void Message::update() {
    if (m_Stopped) {
        return;
    }
    m_VoicePlayed = false;
    updateWindowPos();

    if (m_State >= STATE_READY && m_CloseRequest) {
        m_CloseRequest = false;
        m_State = STATE_CLOSE;
    }

    if (m_StateDelay == 0 || --m_StateDelay == 0) {
        (this->*s_StateFuncs[static_cast<u32>(m_State)])();
    }

    if (m_Toge.m_Created) {
        Toge& toge = m_Toge;
        if (toge.m_TalkWait > 0) {
            toge.m_TalkWait--;
        }
        if (toge.m_Owner->m_PeraTalkWait > 0) {
            toge.m_Owner->m_PeraTalkWait--;
        }
        for (s32 i = 0; i < 4; i++) {
            if (toge.m_TailLocators[i] != nullptr) {
                toge.m_TailLocators[i]->m_Scale->set(
                    math::Vec3(toge.m_Scale, toge.m_Scale, 1.0f));
            }
        }
        if (toge.m_ScaleFrame < toge.m_ScaleFrames) {
            f32 frame = toge.m_ScaleFrame + 1.0f;
            if (toge.m_ScaleFrames < frame) {
                frame = toge.m_ScaleFrames;
            }
            toge.m_ScaleFrame = frame;
            toge.m_Scale = intplGetValue(toge.m_ScaleInterp, toge.m_ScaleFrom,
                                         toge.m_ScaleTo, frame, toge.m_ScaleFrames);
        } else {
            toge.m_Scale = toge.m_ScaleTo;
        }

        if (toge.m_Auto) {
            math::Vec3 screen(0.0f, 0.0f, 0.0f);
            CalcTargetScreenPos(toge, &screen);
            bool vis;
            switch (toge.m_TargetType) {
            case TARGET_CHR: {
                wld::chr::Chr* chr = toge.m_TargetChr.get();
                vis = chr != nullptr && chr->isVisible();
                break;
            }
            case TARGET_UNIT:
                vis = toge.m_TargetUnit.get() != nullptr;
                break;
            case TARGET_FIXED:
                vis = true;
                break;
            case TARGET_POS:
            default:
                vis = toge.m_TargetSet;
                break;
            }
            if (vis) {
                vis = false;
                if (!(screen.get_x() < -960.0f || screen.get_x() > 960.0f)) {
                    vis = !(screen.get_y() < -540.0f) & !(screen.get_y() > 540.0f);
                }
            }
            toge.m_Visible = vis;
        }

        if (toge.m_Owner->m_Style->fixedToge) {
            toge.updateFixed();
        } else {
            toge.updateFree();
        }

        if (toge.m_Visible) {
            gfx::lct::Locator* tailLoc = toge.m_TailLocator != nullptr
                                             ? toge.m_TailLocator
                                             : toge.m_TailLocators[toge.m_ShownDir];
            if (tailLoc != nullptr) {
                math::Vec3 targetPos(0.0f, 0.0f, 0.0f);
                toge.getTargetPos(&targetPos);
                gfx::Camera* cam = GetCamera3d();
                math::Vec3 screenPos(0.0f, 0.0f, 0.0f);
                if (cam != nullptr && cam->calcScreenPosForMessage(&screenPos, targetPos)) {
                    screenPos.set_x(screenPos.get_x() * 1920.0f * 0.5f);
                    screenPos.set_y(screenPos.get_y() * 1080.0f * 0.5f);
                }

                f32 speed0 = toge.m_Owner->m_Model->m_AnimSet->m_Anims[0] != nullptr
                                 ? toge.m_Owner->m_Model->m_AnimSet->m_Anims[0]->m_Speed
                                 : 1.0f;
                f32 speed3 = toge.m_Owner->m_Model->m_AnimSet->m_Anims[3] != nullptr
                                 ? toge.m_Owner->m_Model->m_AnimSet->m_Anims[3]->m_Speed
                                 : 1.0f;
                if (toge.m_Owner->m_Model->m_AnimSet->m_Anims[0] != nullptr) {
                    toge.m_Owner->m_Model->m_AnimSet->m_Anims[0]->m_Speed = 0.0f;
                }
                if (toge.m_Owner->m_Model->m_AnimSet->m_Anims[3] != nullptr) {
                    toge.m_Owner->m_Model->m_AnimSet->m_Anims[3]->m_Speed = 0.0f;
                }
                CalcOwnerAnim(toge.m_Owner);

                math::Vec3 blnWorld(WorldPosVec(toge.m_BalloonLocator->m_WorldPos));
                math::Vec3 tailWorld(WorldPosVec(tailLoc->m_WorldPos));
                if (!GetTogeStyle(this)->autoDepth && !GetTogeStyle(this)->fixedToge) {
                    if (toge.m_ShownDir == Toge::DIR_UP || toge.m_ShownDir == Toge::DIR_DOWN) {
                        math::Vec3 from = blnWorld;
                        from.set_z(0.0f);
                        // FAKE: raw storage: a Vec3 would be cleared first, unlike in the original.
                        nn::util::Vector3f hitBuf;
                        math::Vec3* hit = reinterpret_cast<math::Vec3*>(&hitBuf);
                        f32 height = -tailWorld.get_y();
                        IntersectPlaneVec(hit, from._v, screenPos._v, height);
                        *hit -= from;
                        math::Vec3& offset = *hit;
                        f32 offsetX = offset.get_x();
                        s32 sign = toge.m_DirSign;
                        if (sign == 0) {
                            sign = (offsetX > 0.0f) - (offsetX < 0.0f);
                        }
                        f32 threshold = static_cast<f32>(-sign);
                        if (offsetX < threshold) {
                            offsetX = std::min(std::max(offsetX, -320.0f), -200.0f);
                            offset.set_x(offsetX);
                        }
                        if (offsetX >= threshold) {
                            offsetX = std::min(std::max(offsetX, 200.0f), 320.0f);
                            offset.set_x(offsetX);
                        }
                        toge.m_DirSign = (offsetX > 0.0f) - (offsetX < 0.0f);
                        switch (toge.m_Fix) {
                        case Toge::FIX_LEFT:
                            offset.set_x(-320.0f);
                            break;
                        case Toge::FIX_RIGHT:
                            offset.set_x(320.0f);
                            break;
                        case Toge::FIX_MIDDLE_LEFT:
                            offset.set_x(-200.0f);
                            break;
                        case Toge::FIX_MIDDLE_RIGHT:
                            offset.set_x(200.0f);
                            break;
                        case Toge::FIX_CENTER:
                            offset.set_x(0.0f);
                            break;
                        default:
                            break;
                        }
                        toge.m_TailOrders[toge.m_ShownDir]->setX(offset.get_x());
                        if (toge.m_Shrink && toge.m_ShownDir == Toge::DIR_DOWN && offset.get_x() >= 200.0f) {
                            if (toge.m_ShrinkDelay > 0) {
                                toge.m_ShrinkDelay--;
                            } else {
                                SetTogeScaleTarget(toge, 0.7f);
                            }
                        } else {
                            SetTogeScaleTarget(toge, 1.0f);
                        }
                    } else if (toge.m_ShownDir == Toge::DIR_LEFT || toge.m_ShownDir == Toge::DIR_RIGHT) {
                        SetTogeScaleTarget(toge, 1.0f);
                    }
                }
                CalcAnimAndSkip(toge.m_Owner->m_Model);

                math::Vec3 tailPos(WorldPosVec(tailLoc->m_WorldPos));
                f32 deg = nn::util::RadianToDegree(
                    atan2f(screenPos.get_y() - tailPos.get_y(), screenPos.get_x() - tailPos.get_x()));
                switch (toge.m_ShownDir) {
                case Toge::DIR_UP:
                    deg -= 90.0f;
                    break;
                case Toge::DIR_DOWN:
                    deg -= 270.0f;
                    break;
                case Toge::DIR_LEFT:
                    deg -= 180.0f;
                    break;
                default:
                    break;
                }
                while (deg < -180.0f) {
                    deg += 360.0f;
                }
                while (deg >= 180.0f) {
                    deg -= 360.0f;
                }
                if (toge.m_ShownDir == Toge::DIR_UP || toge.m_ShownDir == Toge::DIR_DOWN) {
                    switch (toge.m_Fix) {
                    case Toge::FIX_SIDE_LEFT:
                        deg = std::min(std::max(deg, -115.0f), -65.0f);
                        break;
                    case Toge::FIX_SIDE_RIGHT:
                        deg = std::min(std::max(deg, 65.0f), 115.0f);
                        break;
                    case Toge::FIX_UP_LEFT:
                    case Toge::FIX_UP_RIGHT:
                    case Toge::FIX_UP_MIDDLE_LEFT:
                    case Toge::FIX_UP_MIDDLE_RIGHT:
                        if (deg >= 0.0f) {
                            deg = std::min(std::max(deg, 135.0f), 180.0f);
                        } else {
                            deg = std::min(std::max(deg, -180.0f), -135.0f);
                        }
                        break;
                    default:
                        deg = std::min(std::max(deg, -45.0f), 45.0f);
                        break;
                    }
                    tailLoc->m_Rotate->setZ(deg);
                } else if (toge.m_ShownDir == Toge::DIR_LEFT || toge.m_ShownDir == Toge::DIR_RIGHT) {
                    deg = std::min(std::max(deg, -25.0f), 25.0f);
                    tailLoc->m_Rotate->setZ(deg);
                }
                if (toge.m_FixRotate) {
                    tailLoc->m_Rotate->setZ(toge.m_FixRotateDeg);
                }

                if ((g_Manager->m_TogeScaleAlways || toge.m_TargetCheckCount < 2) &&
                    toge.m_TailLocator != nullptr) {
                    f32 dist = math::Vec3Static::XY_Distance(tailPos, screenPos);
                    const Manager* manager = g_Manager;
                    bool longTail = false;
                    wld::chr::Chr* chr = toge.m_TargetChr.get();
                    if (chr != nullptr) {
                        gfx::lct::Manager* lct =
                            chr->m_ModelLoads.m_Model.get()->getObj()->m_Locators;
                        s32 boneIdx = gfx::lct::FindBoneIndex(lct->m_Skeleton, "Lct_Balloontarget");
                        if (boneIdx >= 0 && boneIdx < lct->m_Skeleton->GetBoneCount() &&
                            lct->m_Skeleton->GetWorldMtxArray() != nullptr) {
                            longTail = true;
                        } else {
                            manager = g_Manager;
                        }
                    }
                    gfx::lct::Locator* scaleLoc;
                    f32 scaleY;
                    if (!(longTail || dist <= static_cast<f32>(manager->m_TogeNearDist))) {
                        scaleLoc = toge.m_TailLocator;
                        scaleY = 1.0f;
                    } else {
                        bool fixLong = toge.m_FixLong;
                        scaleLoc = toge.m_TailLocator;
                        if (fixLong) {
                            scaleY = 1.0f;
                        } else {
                            scaleY = g_Manager->m_TogeNearScale;
                        }
                    }
                    scaleLoc->m_Scale->setY(scaleY);
                    toge.m_TargetCheckCount++;
                }

                if (toge.m_Owner->m_Model->m_AnimSet->m_Anims[0] != nullptr) {
                    toge.m_Owner->m_Model->m_AnimSet->m_Anims[0]->m_Speed = speed0;
                }
                if (toge.m_Owner->m_Model->m_AnimSet->m_Anims[3] != nullptr) {
                    toge.m_Owner->m_Model->m_AnimSet->m_Anims[3]->m_Speed = speed3;
                }
                CalcOwnerAnim(toge.m_Owner);

                if (g_Manager->m_DebugDraw) {
                    SetTogeDebugStyle(toge, *this);
                }
            }
        }
    }

    if (m_Star.m_KeyLock != 0) {
        m_Star.m_KeyLock--;
    } else {
        m_Star.m_State();
    }

    if (m_TalkState == TALK_PLAY) {
        if (!m_TalkScript.empty()) {
            char decl[256];
            sprintf(decl, "void %s(void)", m_TalkScript.c_str());
            RunCallback(m_ScriptContext, decl);
        }
    } else if (m_TalkState == TALK_STOP) {
        if (!m_StayScript.empty()) {
            char decl[256];
            sprintf(decl, "void %s(void)", m_StayScript.c_str());
            RunCallback(m_ScriptContext, decl);
        }
        m_TalkState = TALK_NONE;
    }

    if (m_Style->eventIcon) {
        s32 count = 0;
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
        for (s32 i = 0; i < 2; i++) {
            if (!m_Icons[i].name.empty()) {
                const IconData* data = SearchIconData(m_Icons[i].name.c_str());
                const char* iconFile = wld::fld::data::GetIconFile(data->iconId);
                gfx::lct::Manager* locMgr = m_Model->m_Locators;
                s32 boneIdx = gfx::lct::FindBoneIndex(locMgr->m_Skeleton, "Lct_Icon_Event");
                gfx::lct::LocatorList::iterator locIt = std::find_if(
                    locMgr->m_Locators.begin(), locMgr->m_Locators.end(),
                    [boneIdx](const gfx::lct::Locator& l) { return l.m_BoneIndex == boneIdx; });
                gfx::lct::Locator* loc =
                    locIt == locMgr->m_Locators.end() ? nullptr : &*locIt;
                if (loc == nullptr) {
                    loc = m_Model->m_Locators->find("Lct_Icon_Event");
                    loc->m_IsEnabled = true;
                }
                ui::hud::Manager* uiMgr = ui::g_Manager;
                void* texFile = nn::gfx::ResTextureFile::ResCast(uiMgr->m_Files[0]->getData());
                const nn::gfx::TextureInfo* texInfo =
                    static_cast<const nn::gfx::TextureInfo*>(uiMgr->findTexture(texFile, iconFile));
                f32 w = static_cast<f32>(texInfo->GetWidth());
                f32 h = static_cast<f32>(texInfo->GetHeight());
                gfx::SrtOrderVec3* scale = loc->m_Scale;
                scale->setX(w);
                scale->setY(h);
                scale->setZ(1.0f);
                loc->m_Translate->set(data->offset);
                ui::g_Manager->setIconTexture(m_Model->getG3dModel(), "Mt_Icon_Event",
                                              "Cmn_Dummy_AM", iconFile);
                count++;
            }
        }
        if (m_Model != nullptr) {
            m_Model->m_AnimSet->play(count > 0 ? "Icon_Event_On" : "Icon_Event_Off", 5, 0);
        }
    }

    if (m_TalkEndState == TALK_STOP) {
        bool found;
        switch (m_Toge.m_TargetType) {
        case TARGET_POS:
            found = m_Toge.m_TargetSet;
            break;
        case TARGET_CHR: {
            wld::chr::Chr* chr = m_Toge.m_TargetChr.get();
            if (chr != nullptr && (m_Toge.m_TalkWait > 0 || chr->getMainAnimeLooped() == 0.0f)) {
                goto DoneTalkEnd;
            }
            found = chr != nullptr;
            break;
        }
        case TARGET_UNIT:
            found = m_Toge.m_TargetUnit.get() != nullptr;
            break;
        default:
            found = true;
            break;
        }
        if (found) {
            const char* anime = m_Toge.m_StayAnime.c_str();
            if (m_Toge.m_TargetType == TARGET_CHR) {
                wld::chr::Chr* chr = m_Toge.m_TargetChr.get();
                if (chr != nullptr && chr->hasTalkAnime(anime)) {
                    m_Toge.m_TargetChr.get()->startTalkLoop(anime);
                }
            } else if (m_Toge.m_TargetType == TARGET_UNIT) {
                wld::btl::unit::BTLUNIT* unit = m_Toge.m_TargetUnit.get();
                if (unit != nullptr) {
                    GetTalkParts(unit)->changeTalkPose(anime, false, false);
                }
            }
            m_TalkEndState = TALK_NONE;
        } else if (m_PeraChara != nullptr && m_PeraTalkWait <= 0) {
            gfx::ModelAnim* anim = m_PeraChara->m_AnimSet->m_Anims[0].get();
            if (anim == nullptr || anim->m_IsLooped) {
                m_PeraTalkWait = 0;
                if (m_PeraAnime.size() != 8 ||
                    m_PeraAnime.compare(0, std::string::npos, "N_WaitA1", 8) != 0) {
                    m_PeraChara->m_AnimSet->play("N_WaitA1", 0, 0);
                    m_PeraAnime = "N_WaitA1";
                }
                m_TalkEndState = TALK_NONE;
            }
        }
    }
DoneTalkEnd:

    if (m_Scissor.top != nullptr && m_ScissorTopLocator != nullptr &&
        m_ScissorBottomLocator != nullptr) {
        if (m_ScissorTopLocator->m_IsVisible && m_ScissorBottomLocator->m_IsVisible) {
            m_Scissor.top->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
        } else {
            m_Scissor.top->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        }
        math::Vec3 topPos(WorldPosVec(m_ScissorTopLocator->m_WorldPos));
        math::Vec3 bottomPos(WorldPosVec(m_ScissorBottomLocator->m_WorldPos));
        f32 w;
        f32 x = topPos.get_x() + 960.0f;
        f32 y = bottomPos.get_y() + 540.0f;
        w = bottomPos.get_x() - topPos.get_x();
        f32 h = topPos.get_y() - bottomPos.get_y();
        if (x < 0.0f) {
            w = x + w;
            x = 0.0f;
        } else if (x + w >= 1920.0f) {
            w = 1920.0f - x;
        }
        if (y < 0.0f) {
            h += y;
            y = 0.0f;
        } else if (y + h >= 1080.0f) {
            h = 1080.0f - y;
        }
        // Each destination is looked up before its value is converted.
        s32& scissorX = m_Scissor.top->m_Scissor[0];
        scissorX = static_cast<s32>(x);
        s32& scissorW = m_Scissor.top->m_Scissor[2];
        scissorW = static_cast<s32>(w);
        s32& scissorY = m_Scissor.top->m_Scissor[1];
        scissorY = static_cast<s32>(y);
        s32& scissorH = m_Scissor.top->m_Scissor[3];
        scissorH = static_cast<s32>(h);
        auto calcDepth = [](gfx::Camera* cam, const math::Vec3& p) -> f32 {
            math::Mtx43 view(cam->m_ViewMtx);
            math::Mtx44 vp = view * math::Mtx44(cam->m_ProjMtx);
            return p.get_x() * vp.get_axis_x().get_z() + p.get_y() * vp.get_axis_y().get_z() +
                   p.get_z() * vp.get_axis_z().get_z() + vp.get_axis_w().get_z();
        };
        m_Scissor.top->m_ElementDepth = calcDepth(m_Scissor.top->m_Scene->m_Camera, bottomPos);
        m_Scissor.bottom->m_ElementDepth = calcDepth(m_Scissor.bottom->m_Scene->m_Camera, topPos);
    }
}

namespace {

/** The sine and cosine of each element of `radian`: the SDK's VectorSinCosEst, which computes the cosine first. */
inline void VectorSinCosEst(float32x4_t* pOutSin, float32x4_t* pOutCos, float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(::nn::util::detail::FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-::nn::util::detail::FloatPi), x), x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t s = vdupq_n_f32(-SinCoefficients[0]);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[1]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[2]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[3]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[4]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(1.0f), s, x2);
    s = vmulq_f32(x, s);
    float32x4_t c = vdupq_n_f32(-CosCoefficients[0]);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[1]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[2]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[3]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[4]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(1.0f), c, x2);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    *pOutSin = s;
    *pOutCos = c;
}

/** The matrix that rotates by `radian` about x, then y, then z: the SDK's MatrixSetRotateXyz. */
inline float32x4x4_t MatrixSetRotateXyz(float32x4_t radian) {
    float32x4_t s, c;
    VectorSinCosEst(&s, &c, radian);
    float32x4x4_t m;
    float32x2_t cy = vdup_n_f32(vgetq_lane_f32(c, 1));
    float32x2_t cy_cy = vset_lane_f32(vgetq_lane_f32(c, 1), cy, 1);
    float32x2_t c_hi = vget_high_f32(c);
    float32x2_t czsz = vget_low_f32(vzip2q_f32(c, s));
    float32x2_t s_hi = vget_high_f32(s);
    float32x2_t row0_lo = vmul_f32(czsz, cy_cy);
    float32x2_t sy = vdup_n_f32(vgetq_lane_f32(s, 1));
    float32x2_t sy_0 = vset_lane_f32(0.0f, sy, 1);
    float32x2_t row0_hi = vmul_f32(sy_0, float32x2_t{-1.0f, 0.0f});
    m.val[0] = vcombine_f32(row0_lo, row0_hi);
    float32x2_t sy_sy = vset_lane_f32(vgetq_lane_f32(s, 1), sy, 1);
    float32x2_t q_lo = vmul_f32(sy_sy, czsz);
    float32x2_t cy_0 = vset_lane_f32(0.0f, cy, 1);
    float32x2_t q_hi = vmul_f32(cy_0, float32x2_t{1.0f, 0.0f});
    float32x4_t q = vcombine_f32(q_lo, q_hi);
    float32x2_t szcz2 = vzip1_f32(s_hi, c_hi);
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x4_t q_sx = vmulq_laneq_f32(q, s, 0);
    float32x4_t szcz_cx = vmulq_laneq_f32(szcz, c, 0);
    float32x4_t szcz_cx_n = vmulq_f32(szcz_cx, float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f});
    m.val[1] = vaddq_f32(szcz_cx_n, q_sx);
    float32x4_t szcz_sx = vmulq_laneq_f32(szcz, s, 0);
    float32x4_t szcz_sx_n = vmulq_f32(szcz_sx, float32x4_t{1.0f, -1.0f, 0.0f, 0.0f});
    float32x4_t q_cx = vmulq_laneq_f32(q, c, 0);
    m.val[2] = vaddq_f32(szcz_sx_n, q_cx);
    m.val[3] = vdupq_n_f32(0.0f);
    return m;
}

/** The matrix that scales by `scale`, then rotates by `radian` about x, y and z: the SDK's MatrixSetScaleRotateXyz. */
inline float32x4x4_t MatrixSetScaleRotateXyz(float32x4_t scale, float32x4_t radian) {
    float32x4_t s, c;
    VectorSinCosEst(&s, &c, radian);
    float32x4x4_t m;
    float32x2_t cy = vdup_n_f32(vgetq_lane_f32(c, 1));
    float32x2_t cy_cy = vset_lane_f32(vgetq_lane_f32(c, 1), cy, 1);
    float32x2_t c_hi = vget_high_f32(c);
    float32x2_t czsz = vget_low_f32(vzip2q_f32(c, s));
    float32x2_t s_hi = vget_high_f32(s);
    float32x2_t row0_lo = vmul_f32(czsz, cy_cy);
    float32x2_t sy = vdup_n_f32(vgetq_lane_f32(s, 1));
    float32x2_t sy_0 = vset_lane_f32(0.0f, sy, 1);
    float32x2_t row0_hi = vmul_f32(sy_0, float32x2_t{-1.0f, 0.0f});
    m.val[0] = vmulq_laneq_f32(vcombine_f32(row0_lo, row0_hi), scale, 0);
    float32x2_t sy_sy = vset_lane_f32(vgetq_lane_f32(s, 1), sy, 1);
    float32x2_t q_lo = vmul_f32(sy_sy, czsz);
    float32x2_t cy_0 = vset_lane_f32(0.0f, cy, 1);
    float32x2_t q_hi = vmul_f32(cy_0, float32x2_t{1.0f, 0.0f});
    float32x4_t q = vcombine_f32(q_lo, q_hi);
    float32x2_t szcz2 = vzip1_f32(s_hi, c_hi);
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x4_t q_sx = vmulq_laneq_f32(q, s, 0);
    float32x4_t szcz_cx = vmulq_laneq_f32(szcz, c, 0);
    float32x4_t szcz_cx_n = vmulq_f32(szcz_cx, float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f});
    m.val[1] = vaddq_f32(szcz_cx_n, q_sx);
    float32x4_t szcz_sx = vmulq_laneq_f32(szcz, s, 0);
    float32x4_t q_cx = vmulq_laneq_f32(q, c, 0);
    float32x4_t szcz_sx_n = vmulq_f32(szcz_sx, float32x4_t{1.0f, -1.0f, 0.0f, 0.0f});
    m.val[2] = vaddq_f32(szcz_sx_n, q_cx);
    m.val[3] = vdupq_n_f32(0.0f);
    return m;
}

}  // namespace

/** The balloon's text size: measured once for the width and once for the height. */
inline void CalcTextSize(TextWriter* writer, const u16* text, s32 length, s32* width, s32* height) {
    nn::font::Rectangle rect = {};
    writer->CalcStringRect(&rect, text, length);
    *width = static_cast<s32>(rect.right - rect.left);
    rect = nn::font::Rectangle{0.0f, 0.0f, 0.0f, 0.0f};
    writer->CalcStringRect(&rect, text, length);
    *height = static_cast<s32>(rect.bottom - rect.top);
}

/**
 * Places the window's model: at its target when it follows one, shaking, or out of sight for a small talk while the
 * menu is open; then the speaker's icon and paper model in it.
 */
void Message::updateWindowPos() {
    if (m_Model == nullptr) {
        return;
    }
    if (strcmp(m_Style->name, "small_3d") == 0) {
        if (m_Follow) {
            // Whether the target is there; written out as in setMotion.
            bool valid = true;
            switch (m_Toge.m_TargetType) {
            case TARGET_POS:
                valid = m_Toge.m_TargetSet;
                break;
            case TARGET_CHR:
                valid = m_Toge.m_TargetChr.get() != nullptr;
                break;
            case TARGET_UNIT:
                valid = m_Toge.m_TargetUnit.get() != nullptr;
                break;
            default:
                break;
            }
            if (!valid) {
                return;
            }
            math::Vec3 targetPos(0.0f, 0.0f, 0.0f);
            m_Toge.getTargetPos(&targetPos);
            m_Pos = targetPos;
            math::Mtx43 scaleMtx = math::Mtx43::Identity();
            scaleMtx.SetScale(m_Scale);
            scaleMtx.SetTranslate(m_Pos);
            math::Mtx43 rotMtx = math::Mtx43::Identity();
            rotMtx.SetRotate(m_Rot);
            m_Model->setMatrixLate(rotMtx * scaleMtx);
        }
    } else {
        if (m_Follow) {
            // Whether the target is there; written out as in setMotion.
            bool valid = true;
            switch (m_Toge.m_TargetType) {
            case TARGET_POS:
                valid = m_Toge.m_TargetSet;
                break;
            case TARGET_CHR:
                valid = m_Toge.m_TargetChr.get() != nullptr;
                break;
            case TARGET_UNIT:
                valid = m_Toge.m_TargetUnit.get() != nullptr;
                break;
            default:
                break;
            }
            if (valid) {
                math::Vec3 screenPos;
                f32 halfW;
                if (m_Style->autoDepth) {
                    const u16* text = m_Text;
                    s32 width;
                    s32 height;
                    CalcTextSize(getTextWriter(), text, m_TextLength, &width, &height);
                    halfW = static_cast<f32>(width + 0x4a) * 0.5f + 50.0f;
                } else {
                    halfW = 626.0f;
                }
                if (hasSpeakerIcon()) {
                    halfW += 120.0f;
                }
                bool clamp = m_FollowClamp;
                gfx::Camera* cam = GetCamera3d();
                math::Vec3 targetPos(0.0f, 0.0f, 0.0f);
                m_Toge.getTargetPos(&targetPos);
                screenPos = math::Vec3(0.0f, 0.0f, 0.0f);
                if (cam != nullptr) {
                    if (cam->calcScreenPosForMessage(&screenPos, targetPos)) {
                        f32 x = screenPos.get_x() * 1920.0f * 0.5f + m_FollowOffset.get_x();
                        f32 y = screenPos.get_y() * 1080.0f * 0.5f + m_FollowOffset.get_y();
                        if (clamp) {
                            f32 minX = -960.0f + halfW;
                            f32 maxX = 960.0f - halfW;
                            x = std::fmin(std::fmax(x, minX), maxX);
                            y = std::fmin(std::fmax(y, -360.0f), 360.0f);
                        }
                        screenPos.set_x(x);
                        screenPos.set_y(y);
                    } else {
                        screenPos.set_x(-3840.0f);
                        screenPos.set_y(-2160.0f);
                    }
                }
                m_Pos = math::Vec3(screenPos.get_x(), screenPos.get_y(), m_Pos.get_z());
            }
            m_FollowStarted = true;
        }
        math::Mtx43 scaleMtx = math::Mtx43::Identity();
        scaleMtx.SetScale(m_Scale);
        math::Vec3 pos = m_Pos;
        if (m_ShakeCount > 0) {
            m_ShakeCount--;
            if (m_ShakeCount == 0) {
                m_ShakeCount = 0;
                m_ShakeAmpY = 0.0f;
                m_ShakeAmpX = 0.0f;
            } else {
                pos.set_x(pos.get_x() + math::Randf(-m_ShakeAmpX, m_ShakeAmpX));
                pos.set_y(pos.get_y() + math::Randf(-m_ShakeAmpY, m_ShakeAmpY));
            }
        }
        if (m_Model != nullptr && isSmallTalk() && (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) != 0 &&
            m_AutoHide) {
            m_PageTimerExtraMsec += sys::time::g_TimeManager->m_Timers[MESSAGE_TIMER].m_Rate * 16.666666f;
            pos.set_x(pos.get_x() + 10000.0f);
            pos.set_y(pos.get_y() + 10000.0f);
        }
        scaleMtx.SetTranslate(pos);
        math::Mtx43 rotMtx = math::Mtx43::Identity();
        rotMtx.SetRotate(m_Rot);
        m_Model->setMatrixLate(rotMtx * scaleMtx);

        if (hasSpeakerIcon() && m_SpeakerIconModel != nullptr) {
            if (m_State >= STATE_PRINT) {
                gfx::models::DefaultObj* model = m_Model;
                model->calcAnim();
                model->m_SkipsAnim = true;
            }
            u32 hidden = (m_Model->m_HideFlags & gfx::RenderObj::HIDE_MASK) != 0;
            m_SpeakerIconModel->m_HideFlags = (m_SpeakerIconModel->m_HideFlags & ~gfx::RenderObj::HIDE_BY_SCRIPT) |
                                              hidden;
            // The SDK's MatrixSetScaleRotateXyz: the rotation's rows times the scale; the bone's
            // translation stays. The icon is mirrored on the right side.
            math::Mtx43 iconMtx(
                m_SpeakerIconLocator->m_Skeleton->GetWorldMtxArray()[m_SpeakerIconLocator->m_BoneIndex]._m);
            math::Vec3 scale(m_FaceLeft ? 1.0f : -1.0f, 1.0f, 1.0f);
            float32x4x4_t rot = MatrixSetScaleRotateXyz(scale._v, math::Vec3(0.0f, 0.0f, 0.0f)._v);
            iconMtx._m.val[0] = rot.val[0];
            iconMtx._m.val[1] = rot.val[1];
            iconMtx._m.val[2] = rot.val[2];
            m_SpeakerIconModel->setMatrixLate(iconMtx);
        }
        if (m_PeraChara != nullptr) {
            if (m_State >= STATE_PRINT) {
                gfx::models::DefaultObj* model = m_Model;
                model->calcAnim();
                model->m_SkipsAnim = true;
            }
            u32 hidden = (m_Model->m_HideFlags & gfx::RenderObj::HIDE_MASK) != 0;
            m_PeraChara->m_HideFlags = (m_PeraChara->m_HideFlags & ~gfx::RenderObj::HIDE_BY_SCRIPT) | hidden;
            math::Mtx43 boneMtx(
                m_PeraCharaLocator->m_Skeleton->GetWorldMtxArray()[m_PeraCharaLocator->m_BoneIndex]._m);
            math::Mtx43 rotMtx;
            rotMtx._m.val[3] = nn::util::neon::VectorZero();
            float32x4x4_t rot = MatrixSetRotateXyz(math::Vec3(0.0f, 0.0f, 0.0f)._v);
            rotMtx._m.val[0] = rot.val[0];
            rotMtx._m.val[1] = rot.val[1];
            rotMtx._m.val[2] = rot.val[2];
            m_PeraChara->setMatrixLate(rotMtx * boneMtx);
        }
    }
}

}  // namespace msg
