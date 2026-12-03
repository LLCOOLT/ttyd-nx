// msg::Message: the states of a message window and the queries on them.

#include "msg/message.h"
#include "msg/manager.h"
#include "msg/text_writer.h"

#include <string.h>

#include <algorithm>
#include <cstring>
#include <new>
#include <wctype.h>

#include "as/context.h"
#include "as/manager.h"
#include "as/script.h"
#include "font/manager.h"
#include "gfx/lct/locator.h"
#include "gfx/models/pera_chara.h"
#include "gfx/models/scissor_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/shapes/text_pane.h"
#include "gfx/camera.h"
#include "gfx/manager.h"
#include "pouch/pouch.h"
#include "ui/manager.h"
#include "wld/gfx_obj.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/fld/manager.h"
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

// 0x71002a4a84
TextWriter::~TextWriter() {}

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

// 0x7100298718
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

// 0x7100298b6c
void Message::stateSelect() {
    if (SelectMessage* select = m_SelectMessage.get()) {
        m_SelectResult = select->m_Result;
        SelectMessage* message = m_SelectMessage.operator->();
        Manager* manager = message->m_Manager;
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

// 0x710029a994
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

// 0x710029b670
std::string BaseLabel(const char* label) {
    std::vector<std::string> parts;
    util::Split(parts, std::string(label), '#');
    if (parts.empty()) {
        return std::string();
    }
    return parts[0];
}

// 0x710029b820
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

// 0x710029ab38
void Message::setSpeaker(const char* name) {
    wld::fld::player::PlayerHandle player = wld::fld::player::GetHandle(name, wld::fld::player::PlayerHandle());
    wld::fld::npc::NpcHandle npc = wld::fld::npc::GetHandle(name, wld::fld::npc::NpcHandle());
    wld::fld::party::PartyHandle party = wld::fld::party::GetHandle(name, wld::fld::party::PartyHandle());
    const char* voice;
    if (player.get() != nullptr) {
        voice = g_Manager->getVoice(m_Label);
    } else {
        // What the characters' slot 80 returns for an NPC or a partner is their voice's name.
        wld::chr::Chr* chr = party.get();
        if (chr == nullptr) {
            chr = npc.get();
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

// 0x71002a2588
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
        m_Toge.m_StayAnime = stayAnime;
        m_Toge.m_TalkAnime = talkAnime;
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

// The text measuring helpers of the UI (they print into a copy of a writer).

namespace {

// The font index of style `index` of the project, or 0.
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

// The unit after the character at `text`, a whole tag counting as one character.
inline const u16* SkipChar(const u16* text) {
    u16 c = text[0];
    s64 step = c == LMS_CHAR_TAG ? text[3] / 2 + 4 : 1;
    return text + step + (c == LMS_CHAR_TAG_END ? 2 : 0);
}

// Whether `text` starts with a page break tag.
inline bool IsPageBreak(const u16* text) {
    return text[1] == TAG_GROUP_SYSTEM && text[2] == TAG_PAGE_BREAK;
}

// Prints `length` units of `text` into a copy of `writer`, gives the writer the copy's cursor and
// returns the width printed.
inline f32 MeasureText(TextWriter* writer, const u16* text, s32 length) {
    nn::font::TextWriterBase<u16> copy = writer->copyBase();
    f32 width = copy.PrintImpl(text, length, 0, nullptr, nullptr);
    writer->SetCursor(copy.GetCursorX(), copy.GetCursorY());
    return width;
}

}  // namespace

// 0x71002a2f38
void SetTextStyle(TextWriter* writer, const char* label) {
    const UIStyleData* style = g_Manager->getStyleData(label);
    f32 size = style->fontSize;
    writer->SetFontSize(size);
    writer->SetScale(size * writer->m_BaseScaleX * writer->m_WidthRatio, size * writer->m_BaseScaleY);
    writer->m_Pane->m_NarrowStyle = style->widthRate < 100.0f;
    u32 styleIndex = g_Manager->getStyleIndex(label);
    writer->SetFont(font::g_Manager->getFont(StyleFontIndex(g_Manager->m_Project->m_Binary, styleIndex)));
    writer->SetTextColor(g_Manager->getTextColor(label));
    writer->SetLineSpace(static_cast<f32>(-style->lineSpace));
}

// 0x71002a5854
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

// 0x71002a4ce8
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
                p = start;
                if (++line == first) {
                    break;
                }
                continue;
            }
            if (c == 0) {
                break;
            }
            if (c == LMS_CHAR_TAG && IsPageBreak(p)) {
                line++;
            }
            start = p = SkipChar(p);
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
        if (p >= end) {
            printLength = p - start;
            break;
        }
        u16 c = *p;
        if (c == '\n' || (c == LMS_CHAR_TAG && IsPageBreak(p))) {
            if (first + count < line + 2) {
                printLength = p - start;
                break;
            }
            line++;
            p = c == '\n' ? p + 1 : SkipChar(p);
            continue;
        }
        if (c == 0) {
            printLength = p + 1 - start;
            break;
        }
        p = SkipChar(p);
    }
    return MeasureText(writer, start, printLength);
}

// 0x71002a4ee4
f32 CalcLabelLinesWidth(TextWriter* writer, const char* label, s32 first, s32 count, const char* arg0,
                        const char* arg1) {
    SetTextStyle(writer, label);
    pm2::InsertValues values;
    values.values[0] = Message::Value(arg0);
    values.values[1] = Message::Value(arg1);
    char16_t text[0x400];
    s32 length = pm2::ExpandText(values, text, 0x800, label);
    return CalcLinesWidth(writer, reinterpret_cast<const u16*>(text), length, first, count);
}

// 0x71002a5210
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
    while (p < end) {
        const u16* cur = p;
        u16 c = *p++;
        if (c == LMS_CHAR_TAG) {
            if (IsPageBreak(cur)) {
                printLength = cur - start;
                return MeasureText(writer, start, printLength);
            }
            p = SkipChar(cur);
        } else if (c == 0) {
            printLength = (p - start) - 1;
            return MeasureText(writer, start, printLength);
        } else if (c == LMS_CHAR_TAG_END) {
            p = SkipChar(cur);
        }
    }
    printLength = p - start;
    return MeasureText(writer, start, printLength);
}

// 0x71002a53ac
f32 CalcLabelWidth(TextWriter* writer, const char* label) {
    SetTextStyle(writer, label);
    const u16* text = g_Manager->getText(label);
    s32 size = g_Manager->getTextSize(label);
    return MeasureText(writer, text, size / 2);
}

// 0x71002a55bc
f32 CalcCharWidth(TextWriter* writer, const char* label, s32 index, s32 value) {
    pm2::InsertValues values;
    values.values[0].intValue = value;
    char16_t buffer[0x100];
    s32 left = pm2::ExpandText(values, buffer, 0x200, label);
    const u16* text = reinterpret_cast<const u16*>(buffer);
    if (left > 0 && index > 0) {
        do {
            const u16* next = NextChar(text);
            left -= next - text;
            if (*text != '\n') {
                index--;
            }
            text = next;
        } while (left > 0 && index > 0);
    }
    const u16* end = NextChar(text);
    return MeasureText(writer, text, end - text);
}

// 0x71002a5780
void CalcTextSize(math::Vec2* size, TextWriter* writer, const char* label) {
    nn::font::Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
    const u16* text = g_Manager->getText(label);
    s32 length = g_Manager->getTextSize(label) / 2;
    writer->CalcStringRect(&rect, text, length);
    size->set_x(rect.GetWidth());
    size->set_y(rect.GetHeight());
}

// 0x71002a43a8
void IntersectPlane(math::Vec3 from, math::Vec3 to, f32 height, math::Vec3* out) {
    math::Vec3 dir = to - from;
    dir.Normalize();
    const math::Vec3 up(0.0f, 1.0f, 0.0f);
    f32 t = -(from.Dot(up) + height) / dir.Dot(up);
    *out = from + dir * t;
}

// 0x71002a3160
void Message::startTalk() {
    switch (m_Toge.m_TargetType) {
    case TARGET_POS:
        if (!m_Toge.m_TargetSet) {
            break;
        }
        m_TalkEndState = TALK_PLAY;
        m_TalkState = TALK_PLAY;
        break;
    case TARGET_CHR: {
        if (m_Toge.m_TargetChr.get() == nullptr) {
            break;
        }
        m_TalkEndState = TALK_PLAY;
        const char* anime = m_Toge.m_TalkAnime.c_str();
        if (m_Toge.m_TargetChr.get()->hasTalkAnime(anime)) {
            m_Toge.m_TargetChr.get()->startTalk(anime);
            m_Toge.m_TalkWait = static_cast<s32>(m_Toge.m_TargetChr.get()->getModelAlpha() * 0.5f * 1.5f);
        }
        m_TalkState = TALK_PLAY;
        break;
    }
    case TARGET_UNIT: {
        if (m_Toge.m_TargetUnit.get() == nullptr) {
            break;
        }
        m_TalkEndState = TALK_PLAY;
        const char* anime = m_Toge.m_TalkAnime.c_str();
        wld::btl::unit::BTLUNIT* unit = m_Toge.m_TargetUnit.get();
        if (unit != nullptr) {
            s32 id = unit->m_TalkBodyId;
            wld::btl::unit::UNITPARTS* parts = id == -1 ? unit->getBodyParts() : unit->getParts(id);
            parts->changeTalkPose(anime, 0, true);
        }
        m_TalkState = TALK_PLAY;
        break;
    }
    default:
        m_TalkEndState = TALK_PLAY;
        m_TalkState = TALK_PLAY;
        break;
    }
    if (m_PeraChara != nullptr) {
        if (m_PeraAnime != "N_TalkA1") {
            m_PeraAnime = "N_TalkA1";
            m_PeraChara->m_AnimSet->play("N_TalkA1", 0, 0);
        }
        m_TalkEndState = TALK_PLAY;
        gfx::ModelAnim* anim = m_PeraChara->m_AnimSet->m_Anims[0];
        s32 wait = 0;
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            wait = static_cast<s32>(anim->m_FrameCtrl->m_EndFrame * 0.5f * 1.5f);
        }
        m_PeraTalkWait = wait;
        m_TalkState = TALK_PLAY;
    }
}

// 0x71002a36a4
void Message::playVoice() {
    if (m_Skip) {
        return;
    }
    if (m_VoiceDisabled) {
        m_VoicePlayed = true;
        return;
    }
    // The KAG voices start with the ghost's voice once.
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

// The names of the tail's locators, by direction.
const char* const TAIL_NAMES[] = {"Tail_U", "Tail_D", "Tail_L", "Tail_R"};

}  // namespace

// 0x71002a3938
void Toge::createTails() {
    // Unrolled in main, one block per tail.
    for (s32 i = 0; i < 4; i++) {
        if (m_TailLocators[i] != nullptr) {
            continue;
        }
        gfx::models::DefaultObj* model = m_Owner->m_Model;
        const nn::g3d::SkeletonObj* skeleton =
            static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetSkeleton();
        if (gfx::lct::FindBoneIndex(skeleton, TAIL_NAMES[i]) == -1) {
            continue;
        }
        gfx::lct::Locator* locator = model->m_Locators->find(TAIL_NAMES[i]);
        m_TailLocators[i] = locator;
        if (locator != nullptr) {
            locator->m_IsEnabled = true;
            m_TailOrders[i] = locator->createSrtOrder_MulTranslateVec3(nullptr);
        }
    }
}

namespace {

// Shows or hides a tail locator.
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

// The frame of the Tail_Pos animation for each fixed direction (Toge::m_Fix), with the
// automatic one (TOGE_FIX_AUTO) placed by where the target is on screen.
const s32 TOGE_FIX_AUTO = 7;
inline s32 TogeFixFrame(s32 fix) {
    if (fix == 3) return 4;
    if (fix == 4) return 2;
    if (fix == 5) return 3;
    if (fix == 6) return 2;
    if (fix == 8) return 0;
    if (fix == 9) return 5;
    if (fix == 10) return 9;
    if (fix == 11) return 6;
    if (fix == 12) return 8;
    if (fix == 13) return 7;
    return 1;
}

}  // namespace

// 0x71002a3ce4
void Toge::updateFixed() {
    if (m_ShownDir != m_Dir) {
        m_ShownDir = m_Dir;
        gfx::ModelAnimSet* animSet = m_Owner->m_Model->m_AnimSet;
        if (animSet->hasAnime("Tail_Pos")) {
            s32 frame;
            if (m_Fix == TOGE_FIX_AUTO) {
                // Left, middle or right of the window by where the target is on screen.
                static const math::Vec3 s_ScreenCenter = nn::util::Vector3f::Zero();
                gfx::Camera* camera = GetCamera3d();
                math::Vec3 target;
                getTargetPos(&target);
                math::Vec3 pos(0.0f, 0.0f, 0.0f);
                if (camera != nullptr) {
                    math::Vec3 screen;
                    if (camera->calcScreenPosForMessage(&screen, target)) {
                        f32 x = screen.get_x() * 1920.0f * 0.5f + s_ScreenCenter.get_x();
                        f32 y = screen.get_y() * 1080.0f * 0.5f + s_ScreenCenter.get_y();
                        pos.set_x(std::fmin(std::fmax(x, -960.0f), 960.0f));
                        pos.set_y(std::fmin(std::fmax(y, -540.0f), 540.0f));
                    }
                }
                f32 windowX = m_Owner->m_Pos.get_x();
                f32 margin = static_cast<f32>(g_Manager->m_TogeAutoMargin);
                if (windowX < pos.get_x()) {
                    frame = pos.get_x() <= windowX + margin ? 3 : 4;
                } else {
                    frame = pos.get_x() < windowX - margin ? 1 : 2;
                }
            } else {
                frame = TogeFixFrame(m_Fix);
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

// 0x71002a4060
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

// The box of a text pane's text, from 0x7100254c64 on the pane's member at 0x30 (not named yet).
void CalcPaneBox(gfx::shapes::TextPane* pane, math::Vec3* min, math::Vec3* max);

// The page break and the text addText appends (0x7102505c68).
static char16_t s_AddText[0x2000];

// 0x71002a2690
void Message::addText(const MessageParam& param) {
    const char* label = param.label != nullptr ? param.label : "<noname>";
    // The label, cut to the buffer.
    s32 i = 0;
    for (; label[i] != '\0' && i < static_cast<s32>(sizeof(m_Label)) - 1; i++) {
        m_Label[i] = label[i];
    }
    m_Label[i] = '\0';
    m_Skippable = false;
    if (!isSmallTalk() && GetSkipFlag(m_Label)) {
        m_Skippable = true;
    }
    SetReadFlag(param.label);
    for (s32 n = 0; n < 8; n++) {
        m_Values[n] = param.values.values[n];
    }
    // A page break, then the expanded text.
    s_AddText[0] = LMS_CHAR_TAG;
    s_AddText[1] = TAG_GROUP_SYSTEM;
    s_AddText[2] = TAG_PAGE_BREAK;
    s_AddText[3] = 0;
    // FAKE: m_Values is the InsertValues ExpandText reads.
    size_t length = pm2::ExpandText(*reinterpret_cast<const pm2::InsertValues*>(m_Values), &s_AddText[4],
                                    0x1ffc, m_Label);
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
        math::Vec3 min;
        math::Vec3 max;
        CalcPaneBox(getTextPane(), &min, &max);
        f32 height = max.get_y() - min.get_y();
        if (m_ScrollTo != height) {
            s32 frames = g_Manager->m_AddScrollFrames;
            m_ScrollFrom = m_ScrollY;
            m_ScrollFrame = 0.0f;
            m_ScrollTo = height;
            if (m_ScrollFrameNum <= frames) {
                frames = m_ScrollFrameNum;
            }
            if (hid::g_Manager->m_Hold.b) {
                frames = 0;
            }
            m_ScrollInterp = math::MOVE_TYPE_SIN;
            m_ScrollFrames = static_cast<f32>(frames);
        }
        m_VoiceCount = 0;
    }
    m_State = STATE_NEXT_PAGE;
}

// Runs the script function `decl` ("void name(void)") of the script `context` runs, or of the
// script of its function's module when that has none, in a child context that takes over the
// context's characters and work variables (0x710029e500).
// 0x710029e500
static void RunCallback(as::Context* context, const char* decl) {
    as::ScriptHandle script(context->m_Script.get());
    as::Script* caller = static_cast<as::Script*>(context->m_Module->GetUserData());
    if (as::g_Manager->findFunction(script.get(), decl, caller, false) == nullptr) {
        const char* module = context->m_ScriptContext->GetFunction(0)->GetModuleName();
        script = as::g_Manager->findScript(module);
    }
    as::Script* target = script.get();
    if (target == nullptr) {
        return;
    }
    as::ContextHandle child = as::g_Manager->createContext(target->m_Name, script, decl, context->m_Priority,
                                                           context->m_RunCtrl, 2);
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
    for (s32 i = 0; i < as::LOCAL_WORK_COUNT; i++) {
        child.get()->m_LocalWork[i].setVariable(context->m_LocalWork[i]);
    }
    child.get()->m_Parent = as::ContextHandle(context);
    child.get()->m_Flags |= as::Context::FLAG_CHILD;
}

namespace {

// The languages whose windows place the text at the style's second position.
inline bool UsesAltTextPos() {
    return sys::g_Language < 15 && ((1u << sys::g_Language) & 0x773e) != 0;
}

// The unit after the end of the page at `text`: after its page break or its terminator.
inline const u16* FindPageEnd(const u16* text) {
    for (;;) {
        u16 c = *text;
        if (c == 0) {
            return text + 1;
        }
        if (c == LMS_CHAR_TAG && IsPageBreak(text)) {
            return SkipChar(text);
        }
        text = SkipChar(text);
    }
}

// The unit after the end of the line at `text` (a line feed, a page break or the terminator).
inline const u16* FindLineEnd(const u16* text) {
    for (;;) {
        u16 c = *text;
        if (c == 0 || c == '\n') {
            return text + 1;
        }
        if (c == LMS_CHAR_TAG && IsPageBreak(text)) {
            return SkipChar(text);
        }
        text = SkipChar(text);
    }
}

}  // namespace

// 0x71002a1e64
void Message::calcTextPos(f32* x, f32* y) {
    bool alt = UsesAltTextPos();
    f32 posX = alt ? m_Style->textXAlt : m_Style->textX;
    f32 posY;
    if (!m_CenterLines && !m_CenterPage) {
        posY = alt ? m_Style->textYAlt : m_Style->textY;
    } else {
        // Centre the page vertically.
        const u16* page = &m_Text[m_PageTop];
        const u16* end = FindPageEnd(page);
        nn::font::Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
        getTextWriter()->CalcStringRect(&rect, page, static_cast<s32>(end - page) - 1);
        s32 height = static_cast<s32>(rect.bottom - rect.top);
        s32 lineOffset = 0;
        if (g_Manager->m_CenterByLineHeight) {
            // TODO: main walks the page with a copy of the writer, taking the font of each font
            // tag (font::Manager::getFont) and the height of each printable character
            // (iswprint), and uses a quarter of the tallest line's excess over the first.
        }
        posY = static_cast<f32>(lineOffset + height / 2);
    }
    if (isSmallTalk()) {
        // Centre the first line horizontally.
        const u16* line = &m_Text[m_PageTop];
        const u16* end = FindLineEnd(line);
        nn::font::Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
        getTextWriter()->CalcStringRect(&rect, line, static_cast<s32>(end - line));
        posX = rect.GetWidth() * -0.5f;
    }
    *x = posX;
    *y = posY;
}

// 0x710029ec98
void CalcWindow(math::Vec2& pos, math::Vec2& size, math::Vec3 target, const char* label) {
    // A writer of the message font with its own tag processor, to measure the text.
    TagProcessor tagProcessor;
    pm2::InsertValues values;
    std::string baseLabel = BaseLabel(label);
    TextWriter writer;
    writer.SetFont(&font::g_Manager->m_Font);
    writer.SetTagProcessor(&tagProcessor);
    // The first line starts one line below the top, by the font's height.
    f32 top = UsesAltTextPos() ? -70.0f : -56.0f;
    writer.SetCursor(0.0f, top - writer.GetScaleY() * static_cast<f32>(font::g_Manager->m_Font.GetLineFeed()));
    char16_t text[0x1000];
    size_t length = pm2::ExpandText(values, text, 0x2000, baseLabel.c_str());
    u32 style = g_Manager->getStyleIndex(baseLabel.c_str());
    const MessageStyle* styles = static_cast<const MessageStyle*>(
        g_Wld->m_UiData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_uiMessageData"));
    f32 width;
    f32 height;
    if (!styles[style].autoDepth) {
        width = 1152.0f;
        height = 384.0f;
    } else {
        // TODO: main measures the text twice; the first result is not used.
        nn::font::Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
        writer.CalcStringRect(&rect, reinterpret_cast<const u16*>(text), length);
        rect = nn::font::Rectangle{0.0f, 0.0f, 0.0f, 0.0f};
        writer.CalcStringRect(&rect, reinterpret_cast<const u16*>(text), length);
        width = static_cast<f32>(static_cast<s32>(rect.right - rect.left) + 0x4a);
        height = static_cast<f32>(static_cast<s32>(rect.bottom - rect.top) + 0x23);
    }
    // Above the target on screen.
    f32 screenX = 0.0f;
    f32 screenY = 0.0f;
    for (gfx::Camera* camera : gfx::g_Manager->m_Cameras) {
        if (strcmp(camera->m_Name, "camera3d") == 0) {
            math::Vec3 screen;
            if (camera->calcScreenPosForMessage(&screen, target)) {
                screenX = screen.get_x() * 1920.0f * 0.5f;
                screenY = screen.get_y() * 1080.0f * 0.5f + 100.0f;
            }
            break;
        }
    }
    size.set_x(width);
    size.set_y(height);
    pos.set_x(std::min(screenX, static_cast<f32>(960 - static_cast<s32>(width * 0.5f + 50.0f))));
    pos.set_y(std::min(std::max(screenY, -360.0f), 360.0f));
}

// The tags of the message texts the tag processor handles: group 0 (system) type 1 (font),
// type 2 (size, percent), type 4 (page break); group 2 type 0-2 (centre, left and right
// alignment up to the matching 0xf end tag).
static const u16 TAG_FONT = 1;
static const u16 TAG_SIZE = 2;
static const u16 TAG_GROUP_ALIGN = 2;
static const u16 TAG_ALIGN_CENTER = 0;
static const u16 TAG_ALIGN_LEFT = 1;
static const u16 TAG_ALIGN_RIGHT = 2;

// 0x71002a65ec
TagProcessor::Operation TagProcessor::CalculateRect(nn::font::Rectangle* rect, nn::font::PrintContext<u16>* context,
                                                    u16 code) {
    nn::font::CharStrmReader reader = context->writer->GetFont()->GetCharStrmReader(0);
    reader.Set(context->str);
    nn::font::TextWriterBase<u16>* writer = context->writer;
    if (code == '\n') {
        // A line feed: the rectangle runs from the cursor to the start of the next line.
        rect->right = writer->GetCursorX();
        rect->top = writer->GetCursorY();
        f32 lineFeed = writer->GetFont() != nullptr ? static_cast<f32>(writer->GetFont()->GetLineFeed()) : 0.0f;
        writer->SetCursor(context->xOrigin,
                          writer->GetCursorY() + lineFeed * writer->GetScaleY() + writer->GetLineSpace());
        rect->left = writer->GetCursorX();
        f32 bottom = writer->GetCursorY() + writer->GetFontHeight();
        if (rect->right - rect->left < 0.0f) {
            std::swap(rect->left, rect->right);
        }
        if (bottom - rect->top < 0.0f) {
            rect->bottom = rect->top;
            rect->top = bottom;
        } else {
            rect->bottom = bottom;
        }
    }
    if (code == LMS_CHAR_TAG_END) {
        reader.Next();
        reader.Next();
        context->str = static_cast<const u16*>(reader.GetCurrentPos());
    } else if (code == LMS_CHAR_TAG) {
        u16 group = reader.Next();
        u16 type = reader.Next();
        u32 size = reader.Next();
        const u16* params = static_cast<const u16*>(reader.GetCurrentPos());
        for (u32 n = size / 2; n > 0 && size > 1; n--) {
            reader.Next();
        }
        context->str = static_cast<const u16*>(reader.GetCurrentPos());
        if (group == TAG_GROUP_SYSTEM) {
            if (type == TAG_FONT) {
                writer->SetFont(font::g_Manager->getFont(params[0]));
            } else {
                if (type == TAG_PAGE_BREAK) {
                    CalculateRect(rect, context, '\n');
                }
                if (type == TAG_SIZE) {
                    // The size keeps the sign of each scale.
                    f32 scale = static_cast<f32>(params[0]) * 0.01f * writer->GetFontSize();
                    writer->SetScale(writer->GetScaleX() < 0.0f ? -scale : scale,
                                     writer->GetScaleY() < 0.0f ? -scale : scale);
                }
            }
        } else if (group == TAG_GROUP_ALIGN && type <= TAG_ALIGN_RIGHT) {
            // The text up to the matching end tag decides where the line starts.
            const u16* text = context->str;
            s32 length = 0;
            while (text[length] != LMS_CHAR_TAG_END || text[length + 1] != TAG_GROUP_ALIGN ||
                   text[length + 2] != type) {
                length++;
            }
            nn::font::Rectangle span = {0.0f, 0.0f, 0.0f, 0.0f};
            writer->CalcStringRect(&span, text, length);
            if (type == TAG_ALIGN_RIGHT) {
                writer->SetCursorX(-context->xOrigin - span.GetWidth());
            } else if (type == TAG_ALIGN_LEFT) {
                writer->SetCursorX(context->xOrigin);
            } else {
                writer->SetCursorX(span.GetWidth() * -0.5f);
            }
        }
    }
    return nn::font::TagProcessorBase<u16>::CalculateRect(rect, context, code);
}

namespace pm2 {

// Destroys the values' texts, last first.
// 0x710029a3dc
InsertValues::~InsertValues() = default;

// 0x710029f12c
size_t ExpandText(const InsertValues& values, char16_t* out, size_t size, const char* label) {
    // TODO: 0x2be4 bytes; only the outline is drafted. Main reads the text with
    // LMS_GetTextByLabel from the ready message files (" " when none has it) and copies it unit
    // by unit. At each tag it looks at the group: the value tags insert the value they name (the
    // first s32 value with "%d", or the texts of the labels the std::string values hold, read the
    // same way, their own group 6 tags (types 6 to 0x1c) choosing the article, case and number
    // forms); the other tags are copied whole. It keeps the capital after a line feed and at the
    // start of a sentence, and swaps "ij"/"IJ" as a pair in language 8.
    const u16* text = g_Manager->getText(label);
    size_t length = 0;
    while (*text != 0 && length + 1 < size) {
        const u16* next = SkipChar(text);
        for (const u16* p = text; p < next && length + 1 < size; p++) {
            out[length++] = *p;
        }
        text = next;
    }
    out[length] = 0;
    (void)values;
    return length;
}

}  // namespace pm2

// The writer flags the group 3 tags switch (CharWriter::m_DrawFlags).
static const u8 DRAW_FLAG_TAG_2 = 0x1;
static const u8 DRAW_FLAG_TAG_3 = 0x2;
static const u8 DRAW_FLAG_TAG_4 = 0x4;
static const u8 DRAW_FLAG_TAG_9 = 0x20;
static const u8 DRAW_FLAG_TAG_10 = 0x40;
static const u8 DRAW_FLAG_TAG_7 = 0x80;
static const u16 TAG_GROUP_DRAW = 3;
static const u16 TAG_GROUP_CURSOR = 1;
static const u16 TAG_CURSOR_SET = 0xb;
static const u16 TAG_GROUP_LINE = 4;

// 0x71002a5e84
TagProcessor::Operation TagProcessor::Process(u16 code, nn::font::PrintContext<u16>* context) {
    nn::font::CharStrmReader reader = context->writer->GetFont()->GetCharStrmReader(0);
    reader.Set(context->str);
    nn::font::TextWriterBase<u16>* writer = context->writer;
    if (code == LMS_CHAR_TAG_END) {
        u16 group = reader.Next();
        u16 type = reader.Next();
        context->str = static_cast<const u16*>(reader.GetCurrentPos());
        if (group == TAG_GROUP_ALIGN) {
            if (type <= TAG_ALIGN_RIGHT) {
                m_Aligned = false;
            }
        } else if (group == TAG_GROUP_DRAW) {
            if (type == 4) {
                writer->ClearDrawFlags(DRAW_FLAG_TAG_4);
                // The end of a ruby: back to the writer state before it.
                if (m_SavedFont != nullptr) {
                    writer->SetCursor(m_SavedCursorX, m_SavedCursorY);
                    writer->SetFont(m_SavedFont);
                    writer->SetTextColor(m_SavedColor);
                    context->str = m_SavedStr;
                    m_SavedFont = nullptr;
                    m_SavedStr = nullptr;
                }
            } else if (type == 3) {
                writer->ClearDrawFlags(DRAW_FLAG_TAG_3);
            } else if (type == 2) {
                writer->ClearDrawFlags(DRAW_FLAG_TAG_2);
            }
        }
    }
    if (code != LMS_CHAR_TAG) {
        return nn::font::TagProcessorBase<u16>::Process(code, context);
    }
    u16 group = reader.Next();
    u16 type = reader.Next();
    u32 size = reader.Next();
    const u16* params = static_cast<const u16*>(reader.GetCurrentPos());
    for (u32 n = size / 2; n > 0 && size > 1; n--) {
        reader.Next();
    }
    context->str = static_cast<const u16*>(reader.GetCurrentPos());
    const f32* floatParams = reinterpret_cast<const f32*>(params);
    if (group == TAG_GROUP_ALIGN) {
        if (type > TAG_ALIGN_RIGHT) {
            return nn::font::TagProcessorBase<u16>::Process(code, context);
        }
        const u16* text = context->str;
        s32 length = 0;
        while (text[length] != LMS_CHAR_TAG_END || text[length + 1] != TAG_GROUP_ALIGN || text[length + 2] != type) {
            length++;
        }
        nn::font::Rectangle span = {0.0f, 0.0f, 0.0f, 0.0f};
        writer->CalcStringRect(&span, text, length);
        f32 x;
        if (type == TAG_ALIGN_RIGHT) {
            x = -context->xOrigin - span.GetWidth();
        } else if (type == TAG_ALIGN_LEFT) {
            x = context->xOrigin;
        } else {
            x = span.GetWidth() * -0.5f;
        }
        writer->SetCursorX(x);
        m_LineX = x;
        m_Aligned = true;
    } else if (group == TAG_GROUP_DRAW) {
        if (type == 7) {
            writer->SetDrawFlags(DRAW_FLAG_TAG_7, floatParams[0] != 1.0f);
        } else if (type == 10) {
            writer->SetDrawFlags(DRAW_FLAG_TAG_10, floatParams[0] != 0.0f);
        } else if (type == 9) {
            writer->SetDrawFlags(DRAW_FLAG_TAG_9, floatParams[0] != 0.0f);
        }
    } else if (group == TAG_GROUP_CURSOR && type == TAG_CURSOR_SET) {
        writer->SetCursor(static_cast<f32>(static_cast<s32>(floatParams[0])),
                          static_cast<f32>(-static_cast<s32>(floatParams[1])));
    } else if (group == TAG_GROUP_LINE && type == 0) {
        writer->SetCursorX(m_LineX);
    }
    if (type == 0 && m_RubyEnabled) {
        // TODO: the ruby (about 0x300 bytes of main): params[0] is the length of the base text,
        // params[1] the ruby's size; main measures the base and the ruby with copies of the
        // writer scaled by m_RubyScale (msg::Manager + 0x88 when it is 1), spreads the ruby over
        // the base by the manager's spacing at + 0x8c, saves the writer's cursor, font, colour
        // and text in m_Saved* and prints the ruby above the base.
    }
    return nn::font::TagProcessorBase<u16>::Process(code, context);
}

}  // namespace msg

namespace as {

// The TYPE_HANDLE case of setVariable, out of line (0x71002a5bdc).
// 0x71002a5bdc
void Variable::setHandle(const ContextHandle& handle) {
    clear();
    m_Type = TYPE_HANDLE;
    new (&m_Value.handle) ContextHandle(handle);
}

// 0x71002a58c4
void Variable::setVariable(const Variable& variable) {
    switch (variable.m_Type) {
    case TYPE_INT:
        setInt(variable.m_Value.i);
        break;
    case TYPE_HEX:
        setHex(variable.m_Value.hex);
        break;
    case TYPE_FLOAT:
        setFloat(variable.m_Value.f);
        break;
    case TYPE_STRING:
        refString() = *variable.m_Value.str;
        break;
    case TYPE_BOOL:
        setBool(variable.m_Value.boolean);
        break;
    case TYPE_POINTER:
        refPointer() = variable.m_Value.pointer;
        break;
    case TYPE_ANY:
        setAny(*variable.m_Value.any);
        break;
    case TYPE_HANDLE:
        setHandle(variable.getHandle());
        break;
    }
}

}  // namespace as

namespace msg {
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

// 0x7100299374
Message::Message(Manager* manager, const MessageParam& param) {
    m_Manager = manager;
    // TODO (4.2 KB, not written): zeroes the window's state, takes the handle slot, copies the
    // label (param.label) into m_Label, param.target to 0x100, the callback (std::function at
    // 0x2710), the eight insert values (0x2720 ... 0x2860, through a copy the values' destructor
    // 0x710029a3dc frees), sets the white colour at 0x26d1, the tail defaults (0x28e4 = 0x101),
    // the star (Info_KeyStar) and the style from the label's UI style data, and links the window
    // into the manager's list.
    (void)param;
}

// 0x710029ad04 (the deleting destructor 0x710029b62c frees the window after it)
Message::~Message() {
    // TODO (2.3 KB, not written): stops the voice (snd handle at 0x29d0, fade 0), flags the
    // speaker's chr (handle at 0x2870: byte 0xf8 set), closes the selector at 0x2888 (vtable
    // slot 6), unlinks and frees the effect list at 0x1f0 (its emitter sets at 0x1f8 and 0x200),
    // releases the layout files (0x198 ... 0x1c0 through fs::Manager::release, 0x7100303a00, and
    // their models' slot 3), then destroys the members.
}

// 0x7100294aa4
void Message::stateCreate() {
    gfx::SceneObj* scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    if (m_Star.m_File != nullptr) {
        gfx::models::DefaultObj::CreateArg arg = {};
        arg.m_Name = "message::KeyStar";
        arg.m_File = m_Star.m_File;
        arg.m_MemoryPoolSet = scene->m_MemoryPoolSet;
        gfx::models::DefaultObj* starModel =
            new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
        scene->addModel(starModel);
        starModel->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        m_Star.m_Model = starModel;
    }

    if (m_LayoutFile != nullptr) {
        gfx::models::DefaultObj::CreateArg arg = {};
        arg.m_Name = "message";
        arg.m_File = m_LayoutFile;
        arg.m_MemoryPoolSet = scene->m_MemoryPoolSet;
        gfx::models::DefaultObj* model =
            new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
        scene->addModel(model);
        model->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        m_Model = model;
        if (m_Node != nullptr) {
            m_Node->addUIs(m_Model);
        }
    }

    if (m_SpeakerIconFile != nullptr && m_Model != nullptr) {
        const char* iconLoc = m_FaceLeft ? "Pos_IconLeft" : "Pos_IconRight";
        m_SpeakerIconLocator = m_Model->m_Locators->find(iconLoc);

        gfx::models::DefaultObj::CreateArg arg = {};
        arg.m_Name = "FaceIcon";
        arg.m_File = m_SpeakerIconFile;
        arg.m_MemoryPoolSet = scene->m_MemoryPoolSet;
        gfx::models::DefaultObj* iconModel =
            new gfx::models::DefaultObj(*scene->m_Manager, scene, arg);
        scene->addModel(iconModel);
        iconModel->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
        iconModel->m_AnimSet->play("Icon_Speaker_Off", 0, 0);
        m_SpeakerIconModel = iconModel;
        if (m_Node != nullptr) {
            m_Node->addUIs(m_SpeakerIconModel, 0);
        }
    }

    pm2::InsertValues values;
    for (s32 i = 0; i < 8; i++) {
        values.values[i] = m_Values[i];
    }
    values.set = true;
    m_TextLength = static_cast<s64>(pm2::ExpandText(
        values, reinterpret_cast<char16_t*>(m_Text), sizeof(m_Text) / sizeof(u16), m_Label));

    if (strcmp(m_Style->name, "SignBoard") != 0) {
        m_AnimeLines.load(m_Label);
    }

    if (m_Node != nullptr) {
        for (ui::UI* ui = m_Node->m_UIs; ui != nullptr; ui = ui->m_Next) {
            if (ui->m_Name != nullptr && strncmp(ui->m_Name, "Txt_", 4) == 0) {
                if (m_TextLocator == nullptr) {
                    m_TextLocator = ui;
                } else if (m_SubTextLocator == nullptr) {
                    m_SubTextLocator = ui;
                }
            }
        }
    }

    if (gfx::shapes::TextPane* pane = getTextPane()) {
        if (const UIStyleData* styleData = g_Manager->getStyleData(m_Style->name)) {
            if (nn::font::TextWriterBase<u16>* writer = pane->m_Writer) {
                writer->SetFont(&font::g_Manager->m_Font);
                f32 scale = styleData->fontSize / static_cast<f32>(font::g_Manager->m_Font.GetLineFeed());
                writer->SetScale(scale, scale);
                writer->SetLineSpace(static_cast<f32>(-styleData->lineSpace));
            }
        }
    }

    if (m_Model != nullptr) {
        m_Model->m_Locators->find("Bln");
        if (gfx::lct::FindBoneIndex(m_Model->m_Locators->m_Skeleton, "Lct_Rotate_Tail") != -1) {
            m_Toge.m_TailLocator = m_Model->m_Locators->find("Lct_Rotate_Tail");
        }
    }

    m_Toge.createTails();
    updateToge();
    m_State = STATE_READY;
}

// 0x7100295784
void Message::stateOpen() {
    if ((strcmp(m_Style->name, "FaceSmallTalk") == 0 || m_Style->faceSmallTalk) &&
        !m_FaceState.empty()) {
        if (m_ScissorTop == nullptr) {
            gfx::SceneObj* scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
            gfx::models::ScissorObj::InitArg arg;
            arg.m_Name = "ScissorObj";
            arg.m_Scissor[0] = 0;
            arg.m_Scissor[1] = 0;
            arg.m_Scissor[2] = 1920;
            arg.m_Scissor[3] = 1080;
            arg.m_Enable = false;

            m_ScissorTop = new gfx::models::ScissorObj(scene->m_Manager, scene, arg);
            scene->addModel(m_ScissorTop);
            m_ScissorBottom = new gfx::models::ScissorObj(scene->m_Manager, scene, arg);
            scene->addModel(m_ScissorBottom);
            m_ScissorTop->m_HideFlags &= ~1u;
            m_ScissorBottom->m_HideFlags &= ~1u;

            if (gfx::lct::FindBoneIndex(m_Model->m_Locators->m_Skeleton, "Lct_ScissorTop") != -1 &&
                gfx::lct::FindBoneIndex(m_Model->m_Locators->m_Skeleton, "Lct_ScissorBottom") != -1) {
                m_ScissorTopLocator = m_Model->m_Locators->find("Lct_ScissorTop");
                m_ScissorBottomLocator = m_Model->m_Locators->find("Lct_ScissorBottom");
                m_Model->calcLocators();
            }
        }

        if (m_PeraChara == nullptr && !m_FaceState.empty()) {
            std::string path = "contents:/character/pera/";
            if (m_FaceState == "Yoshi") {
                path += m_FaceState;
                path += std::to_string(pouch::g_PouchData->party[pouch::PARTY_YOSHI].color);
            } else {
                path += m_FaceState;
            }
            path += ".bfres";

            if (fs::GfxFile* res = fs::g_Manager->openNow<fs::GfxFile>(path.c_str(), &fs::g_Memory)) {
                gfx::SceneObj* scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
                gfx::models::DefaultObj::CreateArg arg = {};
                arg.m_Name = "message::PeraChara";
                arg.m_File = res;
                arg.m_MemoryPoolSet = scene->m_MemoryPoolSet;
                gfx::models::PeraChara* pera =
                    new gfx::models::PeraChara(*scene->m_Manager, scene, arg);
                scene->addModel(pera);
                pera->m_AnimSet->play("N_WaitA1", 0, 0);
                pera->m_KeepsYFlipBits = true;
                m_PeraChara = pera;
                m_PeraCharaLocator = m_Model->m_Locators->find("Lct_Face");
                m_Model->calcLocators();
            }
        }
    }

    if ((m_FaceLeft || m_FaceRight) && m_SpeakerIconModel != nullptr && !m_FaceState.empty()) {
        m_SpeakerIconModel->m_AnimSet->play("Icon_Speaker_On", 0, 0);
        const char* iconId = nullptr;
        if (m_FaceState == "Cloud") {
            iconId = "ICON_ID_SPEAKER_CLOUD";
        } else if (m_FaceState == "Barrel") {
            iconId = "ICON_ID_SPEAKER_BARREL";
        } else if (m_FaceState == "Christine") {
            iconId = "ICON_ID_SPEAKER_CHRISTINE";
        } else if (m_FaceState == "Nokotaro") {
            iconId = "ICON_ID_SPEAKER_NOKOTARO";
        } else if (m_FaceState == "Chuchulina") {
            iconId = "ICON_ID_SPEAKER_CHUCHULINA";
        } else if (m_FaceState == "Vivian") {
            iconId = "ICON_ID_SPEAKER_VIVIAN";
        } else if (m_FaceState == "Yoshi") {
            iconId = "ICON_ID_SPEAKER_YOSHI";
        }
        if (iconId != nullptr) {
            ui::g_Manager->setIconTexture(m_SpeakerIconModel, "Mt_Icon_Speaker", "Cmn_Dummy_AM",
                                          iconId);
        }
    }

    if (m_TextOnly) {
        static const char* const kHideLocators[] = {"Bln", "Bln_White", "Window"};
        for (const char* locName : kHideLocators) {
            if (gfx::lct::Locator* loc = m_Model->m_Locators->find(locName)) {
                loc->m_IsVisible = true;
                loc->m_IsEnabled = false;
            }
        }
        m_Star.m_KeyWaitDisabled = true;
        m_Star.m_KeyLock = 1;
    }

    if (m_Model->m_AnimSet->hasAnime("Tail4_Off")) {
        m_Model->m_AnimSet->play(m_Toge4 ? "Tail4_On" : "Tail4_Off", 6, 0);
    }

    if (gfx::shapes::TextPane* pane = getTextPane()) {
        pane->m_Clip = m_TextClip;
    }

    if (!m_OpenSE.empty()) {
        snd::se::Play("", m_OpenSE.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
    }

    if (m_Style->widthChange) {
        nn::font::Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
        getTextWriter()->CalcStringRect(&rect, m_Text, static_cast<s32>(m_TextLength));
        if (m_Model->m_AnimSet->hasAnime("WidthChange")) {
            s32 delta = static_cast<s32>(rect.right - rect.left) - 0x30;
            if (delta < 0) {
                delta = 0;
            }
            m_Model->m_AnimSet->play("WidthChange", 2, 0);
            if (gfx::ModelAnim* anim = m_Model->m_AnimSet->m_Anims[2]) {
                anim->setFrame(static_cast<f32>(delta));
                anim->m_Speed = 0.0f;
            }
        }
    }

    if (m_Style->inAnime != nullptr) {
        m_Model->m_AnimSet->play(m_Style->inAnime, 0, 0);
    }

    updateToge();
    m_Model->m_HideFlags &= ~1u;

    if (m_Page >= 1) {
        nn::font::CharStrmReader reader = getTextWriter()->GetFont()->GetCharStrmReader(0);
        reader.Set(&m_Text[m_PageTop]);
        s32 pages = 0;
        while (pages != m_Page) {
            u16 ch = reader.Next();
            if (ch == 0) {
                break;
            }
            if (ch == 0x0e) {
                u16 group = reader.Next();
                u16 type = reader.Next();
                u16 byteSize = reader.Next();
                if (group == TAG_GROUP_SYSTEM && type == TAG_PAGE_BREAK) {
                    pages++;
                }
                for (u16 i = 0; i < byteSize / 2; i++) {
                    reader.Next();
                }
            }
        }
        s32 advance = static_cast<s32>(
            reinterpret_cast<const u16*>(reader.GetCurrentPos()) - &m_Text[m_PageTop]);
        m_PageTop += advance;
        m_TextPos = m_PageTop;
    }

    if (isSmallTalk()) {
        nn::font::CharStrmReader reader = getTextWriter()->GetFont()->GetCharStrmReader(0);
        reader.Set(&m_Text[m_TextPos]);
        while (reader.Next() != 0) {
            // Advance through initial small-talk text check.
        }
    }

    m_State = STATE_OPEN_WAIT;
}

// 0x7100296604
void Message::statePrint() {
    // TODO (6.6 KB, not written): prints the page character by character at the style's speed
    // (faster while the key is held), runs the text's tags (waits, speed, colour, icons,
    // selections, page breaks), plays the voice and talk animation, and moves to the key, page
    // or end states.
}

// 0x710029bbd4
void Message::update() {
    // TODO (6.3 KB, not written): runs the state handler of m_State from the table at
    // 0x7100ebdc58, then updates the star, the tail (updateToge), the position, the scale and
    // alpha animations and the speaker's talk animation.
    updateToge();
}

// 0x710029d484
void Message::updateToge() {
    if (m_Model == nullptr) {
        return;
    }
    static const math::Mtx43 s_Identity(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
    if (strcmp(m_Style->name, "small_3d") == 0) {
        if (m_Follow) {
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
            f32 halfW;
            if (m_Style->autoDepth) {
                nn::font::Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
                nn::font::TextWriterBase<u16>* writer = getTextPane()->m_Writer;
                writer->CalcStringRect(&rect, reinterpret_cast<const u16*>(m_Text), m_TextLength);
                s32 w = static_cast<s32>(rect.right - rect.left);
                rect = nn::font::Rectangle{0.0f, 0.0f, 0.0f, 0.0f};
                writer->CalcStringRect(&rect, reinterpret_cast<const u16*>(m_Text), m_TextLength);
                halfW = static_cast<f32>(w + 0x4a) * 0.5f + 50.0f;
            } else {
                halfW = 626.0f;
            }
            if (m_FaceLeft || m_FaceRight) {
                halfW += 120.0f;
            }
            gfx::Camera* cam = GetCamera3d();
            math::Vec3 targetPos(0.0f, 0.0f, 0.0f);
            m_Toge.getTargetPos(&targetPos);
            math::Vec3 screenPos(0.0f, 0.0f, 0.0f);
            if (cam != nullptr && cam->calcScreenPosForMessage(&screenPos, targetPos)) {
                f32 x = screenPos.get_x() * 1920.0f * 0.5f + m_FollowOffset.get_x();
                f32 y = screenPos.get_y() * 1080.0f * 0.5f + m_FollowOffset.get_y();
                if (m_FollowClamp) {
                    x = std::min(std::max(x, -960.0f + halfW), 960.0f - halfW);
                    y = std::min(std::max(y, -360.0f), 360.0f);
                }
                m_Pos.set_x(x);
                m_Pos.set_y(y);
            } else {
                m_Pos.set_x(0.0f);
                m_Pos.set_y(-2000.0f);
            }
            m_FollowStarted = true;
        }
        math::Vec3 pos = m_Pos;
        if (m_ShakeCount > 0) {
            m_ShakeCount--;
            if (m_ShakeCount == 0) {
                m_ShakeAmpX = 0.0f;
                m_ShakeAmpY = 0.0f;
            } else {
                pos.set_x(pos.get_x() + (math::Randf(0.0f, m_ShakeAmpX * 2.0f) - m_ShakeAmpX));
                pos.set_y(pos.get_y() + (math::Randf(0.0f, m_ShakeAmpY * 2.0f) - m_ShakeAmpY));
            }
        }
        if (isSmallTalk() && (hid::g_Manager->m_PadHold & 0x10) != 0 && m_AutoHide) {
            pos.set_x(pos.get_x() + 10000.0f);
            pos.set_y(pos.get_y() + 10000.0f);
            m_PageTimerExtraMsec += sys::time::g_TimeManager->m_Timers[MESSAGE_TIMER].m_Rate * 16.666666f;
        }
        math::Mtx43 rotMtx = s_Identity;
        rotMtx.SetRotate(m_Rot);
        math::Mtx43 scaleMtx(math::Vec3(m_Scale.get_x(), 0.0f, 0.0f), math::Vec3(0.0f, m_Scale.get_y(), 0.0f),
                             math::Vec3(0.0f, 0.0f, m_Scale.get_z()), math::Vec3(0.0f, 0.0f, 0.0f));
        math::Mtx43 mtx = scaleMtx * rotMtx;
        mtx.set_axis_w(mtx.get_axis_w() + pos);
        m_Model->setMatrix(mtx);

        if ((m_FaceLeft || m_FaceRight) && m_SpeakerIconModel != nullptr) {
            if (m_State >= STATE_PRINT) {
                m_Model->calcAnim();
                m_Model->m_SkipsAnim = true;
            }
            m_SpeakerIconModel->m_HideFlags =
                (m_SpeakerIconModel->m_HideFlags & ~1u) | ((m_Model->m_HideFlags & 7u) != 0);
            math::Mtx43 iconMtx = s_Identity;
            iconMtx.SetRotate(math::Vec3(0.0f, 0.0f, 0.0f));
            iconMtx.SetScale(math::Vec3(m_FaceLeft ? -1.0f : 1.0f, 1.0f, 1.0f));
            math::Mtx43 boneMtx(
                m_SpeakerIconLocator->m_Skeleton->GetWorldMtxArray()[m_SpeakerIconLocator->m_BoneIndex]._m);
            m_SpeakerIconModel->setMatrix(boneMtx * iconMtx);
        }
        if (m_PeraChara != nullptr) {
            if (m_State >= STATE_PRINT) {
                m_Model->calcAnim();
                m_Model->m_SkipsAnim = true;
            }
            m_PeraChara->m_HideFlags =
                (m_PeraChara->m_HideFlags & ~1u) | ((m_Model->m_HideFlags & 7u) != 0);
            math::Mtx43 peraMtx = s_Identity;
            peraMtx.SetRotate(math::Vec3(0.0f, 0.0f, 0.0f));
            math::Mtx43 boneMtx(
                m_PeraCharaLocator->m_Skeleton->GetWorldMtxArray()[m_PeraCharaLocator->m_BoneIndex]._m);
            m_PeraChara->setMatrix(boneMtx * peraMtx);
        }
    } else if (m_Follow) {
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
        math::Mtx43 rotMtx = s_Identity;
        rotMtx.SetRotate(m_Rot);
        math::Mtx43 scaleMtx(math::Vec3(m_Scale.get_x(), 0.0f, 0.0f), math::Vec3(0.0f, m_Scale.get_y(), 0.0f),
                             math::Vec3(0.0f, 0.0f, m_Scale.get_z()), math::Vec3(0.0f, 0.0f, 0.0f));
        math::Mtx43 mtx = scaleMtx * rotMtx;
        mtx.set_axis_w(mtx.get_axis_w() + m_Pos);
        m_Model->setMatrix(mtx);
    }
}

}  // namespace msg
