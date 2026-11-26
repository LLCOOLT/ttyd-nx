// msg::Message: the states of a message window and the queries on them.

#include "msg/message.h"
#include "msg/manager.h"

#include <string.h>

#include <algorithm>
#include <wctype.h>

#include "font/manager.h"
#include "gfx/camera.h"
#include "gfx/manager.h"
#include "pouch/pouch.h"
#include "wld/btl/ui/ui.h"
#include "wld/fld/manager.h"
#include "fs/crc32.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "math/interp.h"
#include "nn/util/util_CharacterEncoding.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "util/split.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/handle.h"
#include "ui/hud/hud_3.h"
#include "wld/fld/item/data.h"
#include "wld/manager.h"
#include "wld/res/res.h"

namespace msg {

// The tag of a page break: group 0 (the system tags), type 4.
static const u16 TAG_GROUP_SYSTEM = 0;
static const u16 TAG_PAGE_BREAK = 4;

// The timer the page timer reads.
static const s32 MESSAGE_TIMER = 1;

static IconData s_IconData[] = {
    {"black_key", "ICON_ID_EVENT_BLACK_KEY", 10.0f, 40.0f, {}, nullptr, {}},
    {"c_kuri_h", "ICON_ID_C_KURI_H", -10.0f, -20.0f, {}, nullptr, {}},
    {"c_peach", "ICON_ID_C_PEACH", -10.0f, -45.0f, {}, nullptr, {}},
    {"c_puni", "ICON_ID_C_PUNI", -10.0f, 0.0f, {}, nullptr, {}},
    {"c_m_ojo", "ICON_ID_C_M_OJO_WAKA", -20.0f, -30.0f, {}, nullptr, {}},
    {"c_m_waka", "ICON_ID_C_M_OJO_WAKA", -20.0f, -30.0f, {}, nullptr, {}},
    {"star_point", "ICON_ID_C_SP", 0.0f, 10.0f, {}, "SE_EVT_gor_StarPoint_Hint_Icon", {}},
    {"monoshiri_x", "ICON_ID_MONOSHIRI_X", 0.0f, 10.0f, {}, nullptr, {}},
};

const IconData* SearchIconData(const char* name) {
    for (IconData& data : s_IconData) {
        if (strcmp(data.name, name) == 0) {
            return &data;
        }
    }
    return nullptr;
}

// The 3D camera of the scene on screen: the battle's during a battle, else the field's.
static inline gfx::Camera* GetCamera3d() {
    const char* name = "btlCamera3d";
    if (!(wld::fld::g_Manager != nullptr &&
          (wld::fld::g_Manager->m_InBattle || pouch::g_PouchData->gameoverNoCheck))) {
        name = "camera3d";
    }
    for (gfx::Camera* camera : gfx::g_Manager->m_Cameras) {
        if (strcmp(camera->m_Name, name) == 0) {
            return camera;
        }
    }
    return nullptr;
}

f32 Message::getTargetDistance() {
    gfx::Camera* camera = GetCamera3d();
    math::Vec3 pos;
    m_Toge.getTargetPos(&pos);
    return math::Vec3Static::Distance(camera->m_View->m_Eye, pos);
}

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

// How far the star sits from the window when the window has no locator for it.
static const math::Vec3 STAR_OFFSET(450.0f, -140.0f, 0.0f);

void Message::Star::stateSetup() {
    if (m_Owner->m_Model == nullptr) {
        return;
    }
    if (gfx::lct::FindBoneIndex(static_cast<nn::g3d::ModelObj*>(m_Owner->m_Model->getG3dModel())->GetSkeleton(), "Pos_Star") != -1) {
        m_Locator = m_Owner->m_Model->m_Locators->find("Pos_Star");
        hideLocator();
    }
    if (m_Locator == nullptr) {
        if (gfx::lct::FindBoneIndex(static_cast<nn::g3d::ModelObj*>(m_Owner->m_Model->getG3dModel())->GetSkeleton(), "Lct_KeyStar") != -1) {
            m_Locator = m_Owner->m_Model->m_Locators->find("Lct_KeyStar");
            hideLocator();
        }
    }
    m_State = std::bind(&Star::stateSetup, this);
}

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

void Message::Star::stateOut() {
    if (m_Model != nullptr) {
        playAnime("Star_Out", "Info_KeyStar_Out");
    }
    showLocator();
    m_State = std::bind(&Star::stateOutWait, this);
}

void Message::Star::stateNone() {}

void Message::Star::stateInWait() {
    if (m_Model != nullptr) {
        gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[0];
        if (anim != nullptr && !anim->isEnd()) {
            return;
        }
    }
    gfx::ModelAnim* textAnim = m_Owner->m_Model->m_AnimSet->m_Anims[OWNER_ANIM_CHANNEL];
    if (textAnim != nullptr && !textAnim->isEnd()) {
        return;
    }
    if (m_Model != nullptr) {
        playAnime("Star_Wait", "Info_KeyStar_Wait");
    }
    m_State = std::bind(&Star::stateNone, this);
}

void Message::Star::stateOutWait() {
    if (m_Model != nullptr) {
        gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[0];
        if (anim != nullptr && !anim->isEnd()) {
            return;
        }
        m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    gfx::ModelAnim* textAnim = m_Owner->m_Model->m_AnimSet->m_Anims[OWNER_ANIM_CHANNEL];
    if (textAnim != nullptr && !textAnim->isEnd()) {
        return;
    }
    hideLocator();
    m_State = std::bind(&Star::stateNone, this);
}

void Message::setValue(s32 no, const char* text) { m_Values[no] = Value(text); }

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

void Message::stateReady() {
    if (m_OpenRequest) {
        m_State = STATE_OPEN;
    } else if (m_CloseRequest) {
        m_State = STATE_FINISH;
    }
}

void Message::stateOpenWait() {
    gfx::ModelAnimSet* animSet = m_Model->m_AnimSet;
    gfx::ModelAnim* anim = animSet->m_Anims[0];
    if (anim != nullptr && !anim->isEnd()) {
        return;
    }
    if (m_Style->waitAnime != nullptr) {
        animSet->play(m_Style->waitAnime, 0, 0);
    }
    m_State = STATE_PRINT;
}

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

void Message::statePageTimer() {
    if (m_PageTimerMsec != 0) {
        nn::os::Tick elapsed = {sys::time::g_TimeManager->m_Timers[MESSAGE_TIMER].m_TotalTicks - m_PageTimerStart.m_Value};
        s64 msec = nn::os::ConvertToTimeSpan(elapsed).GetMilliSeconds();
        if (msec < m_PageTimerExtraMsec + m_PageTimerMsec) {
            return;
        }
    }
    m_PageTimerMsec = 0;
    m_State = STATE_TEXT_END;
}

void Message::stateTextEnd() {}

void Message::stateClose() {
    clearIcons();
    if (m_Style->outAnime != nullptr) {
        m_Model->m_AnimSet->play(m_Style->outAnime, 0, 0);
    }
    m_State = STATE_CLOSE_WAIT;
}

void Message::stateCloseWait() {
    gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[0];
    if (anim != nullptr && !anim->isEnd()) {
        return;
    }
    m_Model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
    m_State = STATE_FINISH;
}

void Message::stateFinish() {
    if (m_StopOnFinish) {
        m_StopOnFinish = false;
        m_Stopped = true;
    }
}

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

void Message::stateNextDelay() {
    if (m_WaitFrame == 0) {
        clearIcons();
        m_State = STATE_NEXT_PAGE;
        return;
    }
    m_WaitFrame--;
}

void Message::stateNextPage() {
    if (!m_Skip) {
        if (m_Style->nextKeyWait && hid::g_Manager->m_Hold.b) {
            m_Skip = true;
        }
        if (m_Skippable && !m_SkipLocked) {
            bool key = (hid::g_Manager->m_PadTrigger &
                        (m_KeyX ? hid::PAD_A | hid::PAD_B | hid::PAD_X : hid::PAD_A | hid::PAD_B)) != 0;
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
    bool scrolling = m_ScrollFrame < m_ScrollFrames;
    gfx::shapes::TextPane* pane = getTextPane();
    if (scrolling) {
        pane->m_Clip = m_ClipScroll;
        return;
    }
    // The page is in place: print on from it.
    pane->m_Clip = false;
    memset(getTextPane()->m_CharWork, 0, sizeof(gfx::shapes::TextPane::m_CharWork));
    m_ScrollY = 0.0f;
    m_ScrollFrame = 0.0f;
    m_ScrollFrames = 0.0f;
    m_ScrollFrom = 0.0f;
    m_ScrollTo = 0.0f;
    m_ScrollInterp = math::MOVE_TYPE_SIN;
    m_CenteringY = false;
    m_PageTop = m_TextPos;
    m_State = STATE_PRINT;
}

void Message::stateIdle() {}

void Message::stateSelectWait() {
    SelectMessage* select = m_SelectMessage.get();
    if (select != nullptr && !select->isFinish()) {
        return;
    }
    if (m_Selector != nullptr && m_Selector->m_State != SELECTOR_CLOSED) {
        return;
    }
    m_State = STATE_SELECT;
    m_StateDelay = 8;
}

void Message::stateSelect() {
    if (SelectMessage* select = m_SelectMessage.get()) {
        m_SelectResult = select->m_Result;
        SelectMessage* message = m_SelectMessage.operator->();
        message->m_Manager->m_Messages.erase(*message);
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
        return;
    }
    m_State = STATE_TEXT_END;
}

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

void Message::stateScrollDelay() {
    if (m_WaitFrame != 0) {
        m_WaitFrame--;
        return;
    }
    m_State = STATE_SCROLL_OUT;
}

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

void Message::stateScrollOutWait() {
    gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[0];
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
        m_StateDelay = 8;
    }
    m_State = STATE_SCROLL;
}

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
    m_StateDelay = 8;
    m_State = STATE_SCROLL_IN;
}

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

void Message::stateScrollInWait() {
    gfx::ModelAnimSet* animSet = m_Model->m_AnimSet;
    gfx::ModelAnim* anim = animSet->m_Anims[0];
    if (anim != nullptr && !anim->isEnd()) {
        return;
    }
    if (m_Style->waitAnime != nullptr) {
        animSet->play(m_Style->waitAnime, 0, 0);
    }
    m_State = STATE_PRINT;
}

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

bool Message::isSmallTalk() const {
    const char* name = m_Style->name;
    return strcmp(name, "FaceSmallTalk") == 0 || strcmp(name, "Audience") == 0 || strcmp(name, "small") == 0 ||
           strcmp(name, "small_ghost") == 0 || strcmp(name, "small_3d") == 0 || strcmp(name, "SmallTalk") == 0;
}

// The hash a flag name is kept under in the switch's list.
static inline u32 FlagHash(const char* name) { return crc32(0, name, strlen(name)); }

// Whether `name` has only ASCII characters.
static inline bool IsAscii(const std::string& name) {
    for (char c : name) {
        if (c < 0) {
            return false;
        }
    }
    return true;
}

bool GetSkipFlag(const char* label) {
    // The game flag of the label.
    std::string name;
    name = "GF_MSG_";
    name += BaseLabel(label);
    pouch::detail::vector<u32>& hashes = pouch::g_Switch->m_MessageFlagHashes;
    u32 hash = FlagHash(name.c_str());
    return std::find(hashes.begin(), hashes.end(), hash) != hashes.end();
}

void SetReadFlag(const char* label) {
    // The game flag of the label.
    std::string name;
    name = "GF_MSG_";
    name += BaseLabel(label);
    if (!IsAscii(name)) {
        return;
    }
    pouch::g_Switch->setGswf(name.c_str(), true);
    pouch::detail::vector<u32>& hashes = pouch::g_Switch->m_MessageFlagHashes;
    u32 hash = FlagHash(name.c_str());
    if (std::find(hashes.begin(), hashes.end(), hash) == hashes.end()) {
        hashes.push_back(hash);
    }
}

std::string BaseLabel(const char* label) {
    std::vector<std::string> parts;
    util::Split(parts, std::string(label), '#');
    if (parts.empty()) {
        return std::string();
    }
    return parts[0];
}

void ClearSkipFlag(const char* label) {
    // The game flag of the label.
    std::string name;
    name = "GF_MSG_";
    name += BaseLabel(label);
    if (!IsAscii(name)) {
        return;
    }
    pouch::detail::vector<u32>& hashes = pouch::g_Switch->m_MessageFlagHashes;
    u32 hash = FlagHash(name.c_str());
    auto it = std::find(hashes.begin(), hashes.end(), hash);
    if (it != hashes.end()) {
        hashes.erase(it);
    }
}

bool GetReadFlag(const char* label) {
    // The game flag of the label.
    std::string name;
    name = "GF_MSG_";
    name += BaseLabel(label);
    return pouch::g_Switch->getGswf(name.c_str());
}

void ClearReadFlag(const char* label) {
    // The game flag of the label.
    std::string name;
    name = "GF_MSG_";
    name += BaseLabel(label);
    pouch::g_Switch->setGswf(name.c_str(), false);
}

void Message::setSpeaker(const char* name) {
    wld::fld::player::PlayerHandle player = wld::fld::player::GetHandle(name, wld::fld::player::PlayerHandle());
    wld::fld::npc::NpcHandle npc = wld::fld::npc::GetHandle(name, wld::fld::npc::NpcHandle());
    wld::fld::party::PartyHandle party = wld::fld::party::GetHandle(name, wld::fld::party::PartyHandle());
    const char* voice;
    if (player.get() != nullptr) {
        voice = g_Manager->getVoice(m_Label);
    } else {
        // What the characters' slot 80 returns for an NPC or a partner is their voice's name.
        wld::chr::Chr* chr = npc.get();
        if (chr == nullptr) {
            chr = party.get();
            if (chr == nullptr) {
                return;
            }
        }
        voice = static_cast<const char*>(chr->getKeyControl());
    }
    if (voice != nullptr) {
        setVoice(voice);
    }
}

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
        m_Toge.setDir(1);
    } else {
        setPos(0.0f, -300.0f);
        m_Toge.setDir(0);
    }
}

void Message::setTargetChr(const wld::chr::ChrHandle& chr) {
    if (chr.get() == nullptr) {
        return;
    }
    m_Toge.m_TargetChr = chr;
    bool found = chr.get() != nullptr;
    m_Toge.m_TargetType = found;
    m_Toge.m_Visible = found;
    setSpeaker(chr.get()->m_Name);
}

bool Message::isEchoOrEnding() const {
    const char* name = m_Style->name;
    return strcmp(name, "Echo") == 0 || strcmp(name, "Ending") == 0;
}

bool Message::isTextEnd() const { return m_State == STATE_TEXT_END; }

bool Message::isPageKeyWait() const {
    if (m_Star.m_KeyLock > 0) {
        return false;
    }
    return m_State == STATE_PAGE_KEY || m_State == STATE_KEY;
}

bool Message::isKeyWait() const {
    if (m_Star.m_KeyLock > 0) {
        return false;
    }
    return m_State == STATE_PAGE_KEY || m_State == STATE_KEY || m_State == STATE_NEXT_KEY;
}

bool Message::isNextPageWait() const { return m_State == STATE_NEXT_KEY || m_State == STATE_NEXT_PAGE; }

bool Message::isFinish() const { return m_State == STATE_FINISH; }

bool Message::isSelect() const { return m_State == STATE_SELECT_WAIT || m_State == STATE_SELECT; }

// The character after the end of the line at `text` (a line feed or the terminator).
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

void Message::setMotion(const std::string& motion) {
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
        m_Motion = motion.c_str();
        if (!m_Motion.empty()) {
            const char* name = m_Motion.c_str();
            if (m_Toge.m_TargetType == TARGET_CHR) {
                wld::chr::Chr* chr = m_Toge.m_TargetChr.get();
                if (chr != nullptr) {
                    chr->changeMotion(name);
                }
            }
        }
    }
}

void Message::setChrAnime(const char* talkAnime, const char* stayAnime) {
    // Whether the speaker is there: its character or unit still lives, or the position was set.
    // (Written out in each function: as an inline function the switch is lowered differently.)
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
        m_StayAnime = stayAnime;
        m_TalkAnime = talkAnime;
    }
}

void Message::stopTalk() {
    // Whether the speaker is there: its character or unit still lives, or the position was set.
    // (Written out in each function: as an inline function the switch is lowered differently.)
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

namespace {

// The place of item `id`'s name (an index into the item table) in the message sort table.
inline u32 ItemSortIndex(s16 id) {
    const wld::fld::item::ItemData* table = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    const wld::fld::item::ItemData* data = table != nullptr ? &table[id] : nullptr;
    return data->labelName != nullptr ? g_Manager->getSortIndex(data->labelName) : 0;
}

}  // namespace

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

}  // namespace msg
