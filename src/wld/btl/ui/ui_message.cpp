// The battle's message windows (unit wld/btl/ui/ui_message, 0x7100789440).

#include <cstring>

#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/parts.h"
#include "wld/res/res.h"

namespace wld {
namespace btl {
namespace ui {

UIMessage::~UIMessage() {}

namespace {

// The text pane of the explanations, its flags and the size of the text buffer.
const char* const EXPLAIN_TEXT_PANE = "Txt_Explan";
const u32 EXPLAIN_TEXT_FLAGS = 0x20010;
const s32 EXPLAIN_TEXT_SIZE = 0x100;
// The windows that stack (AnnounceMessageArgString's), and the ones that show a number.
const s32 EXPLAIN_STACK_FIRST = 1;
const s32 EXPLAIN_STACK_COUNT = 5;
const s32 EXPLAIN_NUMBER_WINDOW = 6;
const s32 EXPLAIN_NUMBER_WINDOW2 = 8;
// The frame the windows' animations are put at to show them at once.
const f32 ANIME_END_FRAME = 999.0f;

// The value of the battle parameter called `name` (the search has no end: the name must exist).
inline f32 FindParamValue(const char* name) {
    data::ParamData* param =
        static_cast<data::ParamData*>(data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum");
    while (param->m_Name == nullptr || strcmp(param->m_Name, name) != 0) {
        param++;
    }
    return param->m_Value;
}

// A message argument as a pointer or 64-bit integer (0 for a float or none): unit::UnitWork::getPointer
// with the types tested in another order.
// FAKE: main tests UNITWORK_STRING, UNITWORK_INT and UNITWORK_POINTER in that order here; reordering
// UnitWork::getPointer itself loses five battle unit functions.
inline s64 ArgPointer(const unit::UnitWork& value) {
    switch (value.m_Type) {
    case unit::UNITWORK_STRING:
        return reinterpret_cast<s64>(value.m_Value.str);
    case unit::UNITWORK_INT:
        return value.m_Value.i;
    case unit::UNITWORK_POINTER:
        return reinterpret_cast<s64>(value.m_Value.pointer);
    default:
        return 0;
    }
}

}  // namespace

// Creates the window layout and the explanation windows.
// 0x7100789488
void UIMessage::entry() {
    m_State = 0;
    for (s32 i = 0; i < MESSAGE_EXPLAIN_MAX; i++) {
        m_Explains[i].m_Layer = nullptr;
        m_Explains[i].m_State = EXPLAIN_STATE_CLOSED;
        m_Explains[i].m_SkipRequested = false;
    }
    m_Layout = new UILayer(m_Manager);
    addChild(m_Layout);
    m_Layout->load("Command_Layout", "ui/battle", "Command_Layout");
#pragma clang loop unroll(full)
    for (s32 i = 0; i < MESSAGE_EXPLAIN_MAX; i++) {
        m_Explains[i].m_Layer = new UILayer(m_Manager);
        addChild(m_Explains[i].m_Layer);
        m_Explains[i].m_Layer->load("Command_Explain", "ui/battle", "Command_Explain");
    }
    if (!m_Entried) {
        m_Entried = true;
    }
}

// 0x710078a160
void UIMessage::release() {
    UIBase::release();
    m_Layout = nullptr;
    for (s32 i = 0; i < MESSAGE_EXPLAIN_MAX; i++) {
        m_Explains[i].m_State = 0;
    }
    for (s32 i = 0; i < MESSAGE_EXPLAIN_MAX; i++) {
        m_Explains[i].m_Layer = nullptr;
    }
}

// Counts each open window's frames down and closes it when they run out (or, once it has been
// up SYS_MSG_MIN_DISP_FRAME, when A or B is pressed); a window waiting for its delay starts its
// opening when the delay runs out.
// 0x710078a250
void UIMessage::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State != 1) {
        return;
    }
    for (s32 i = 0; i < MESSAGE_EXPLAIN_MAX; i++) {
        Explain& explain = m_Explains[i];
        switch (explain.m_State) {
        case EXPLAIN_STATE_OPEN: {
            Manager::Work& work = m_Manager->m_Works[i];
            if (work.m_Message.m_Delay > 0.0f) {
                work.m_Message.m_Delay -= pouch::g_PouchData->fieldTimeStep;
                if (work.m_Message.m_Delay <= 0.0f) {
                    explain.m_Layer->setAnimeSpeed(1.0f, 0);
                    explain.m_Layer->setAnimeFrame(0.0f, 0);
                }
                continue;
            }
            f32 step = pouch::g_PouchData->fieldTimeStep;
            f32 left = work.m_Message.m_Frames - step;
            work.m_Message.m_Frames = left;
            if (left <= 0.0f) {
                work.m_Message.m_Frames = 0.0f;
                closeExplain(i);
                continue;
            }
            f32 minFrames = FindParamValue("SYS_MSG_MIN_DISP_FRAME");
            // How long it has been up, taken before the pad check (main reads both frames first).
            f32 shown = work.m_Message.m_FramesTotal - work.m_Message.m_Frames;
            if (g_BtlPads[0].m_Trigger[0] & (BTLPAD_A | BTLPAD_B)) {
                explain.m_SkipRequested = true;
            }
            if (shown >= minFrames && explain.m_SkipRequested) {
                f32 skipped = work.m_Message.m_Frames;
                work.m_Message.m_Frames = 0.0f;
                closeExplain(i);
                // The stacked windows still waiting open sooner by the frames skipped.
                if (static_cast<u32>(i - EXPLAIN_STACK_FIRST) < EXPLAIN_STACK_COUNT) {
                    for (s32 j = EXPLAIN_STACK_FIRST; j < EXPLAIN_STACK_FIRST + EXPLAIN_STACK_COUNT; j++) {
                        Manager::Work& other = m_Manager->m_Works[j];
                        if (other.m_Message.m_Delay > 0.0f) {
                            other.m_Message.m_Delay -= skipped;
                        }
                    }
                }
            }
            break;
        }
        case EXPLAIN_STATE_CLOSING:
            if (explain.m_Layer->isAnimeLooped(0)) {
                explain.m_Layer->hide();
                explain.m_State = EXPLAIN_STATE_CLOSED;
            }
            break;
        default:
            break;
        }
    }
}

// Plays the closing of explanation window `index` (put at its end while the action command
// help is shown, which shows again), or hides a window already closing. Inlined twice into
// update in main.
void UIMessage::closeExplain(s32 index) {
    Explain& explain = m_Explains[index];
    if (explain.m_State == EXPLAIN_STATE_CLOSING) {
        explain.m_Layer->hide();
        explain.m_State = EXPLAIN_STATE_CLOSED;
    } else if (explain.m_State == EXPLAIN_STATE_OPEN) {
        UIHelpAC* help = g_BattleWork->m_UIManager->getUI<UIHelpAC>();
        s32 helpState = help->m_State;
        explain.m_Layer->changeAnime("Command_Explain_Out", 0, 0, 0.0f);
        if (helpState == HELP_AC_STATE_SHOWN) {
            explain.m_Layer->setAnimeFrame(ANIME_END_FRAME, 0);
            help->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        }
        explain.m_State = EXPLAIN_STATE_CLOSING;
    }
}

// Writes each open window's message (with its argument) and shows the windows that are open
// and not waiting, then draws the children.
// 0x710078a668
void UIMessage::draw() {
    if (static_cast<u32>(m_State - 1) < 2) {
        for (s32 i = 0; i < MESSAGE_EXPLAIN_MAX; i++) {
            Explain& explain = m_Explains[i];
            Manager::Work& work = m_Manager->m_Works[i];
            if (explain.m_State == EXPLAIN_STATE_CLOSED || work.m_Message.m_Delay > 0.0f) {
                explain.m_Layer->hide();
                continue;
            }
            char16_t* buffer = reinterpret_cast<char16_t*>(work.m_Data2);
            // The work value has the layout of a unit::UnitWork (the type, then the value at +0x8).
            const unit::UnitWork& arg = *reinterpret_cast<const unit::UnitWork*>(&work.m_Values[0]);
            s32 window = work.m_Place.m_Window;
            switch (window) {
            case EXPLAIN_STACK_FIRST:
            case EXPLAIN_STACK_FIRST + 1:
            case EXPLAIN_STACK_FIRST + 2:
            case EXPLAIN_STACK_FIRST + 3:
            case EXPLAIN_STACK_FIRST + 4:
                if (ArgPointer(arg) != 0) {
                    explain.m_Layer->setText(work.m_Message.m_Text, reinterpret_cast<const char*>(ArgPointer(arg)),
                                             buffer, EXPLAIN_TEXT_SIZE, EXPLAIN_TEXT_PANE, EXPLAIN_TEXT_FLAGS, 1.0f);
                }
                break;
            case EXPLAIN_NUMBER_WINDOW:
                explain.m_Layer->setText(work.m_Message.m_Text, arg.getInt(), buffer, EXPLAIN_TEXT_SIZE, EXPLAIN_TEXT_PANE,
                                         EXPLAIN_TEXT_FLAGS, 1.0f);
                break;
            case EXPLAIN_NUMBER_WINDOW2:
                explain.m_Layer->setText(work.m_Message.m_Text, arg.getInt(), buffer, EXPLAIN_TEXT_SIZE, EXPLAIN_TEXT_PANE,
                                         EXPLAIN_TEXT_FLAGS, 1.0f);
                break;
            default:
                explain.m_Layer->setTextLines(work.m_Message.m_Text, EXPLAIN_TEXT_PANE, EXPLAIN_TEXT_FLAGS, 1.0f);
                break;
            }
            explain.m_Layer->m_Position = math::Vec3(0.0f, 100.0f, 20.0f);
            explain.m_Layer->show();
        }
    }
    UIBase::draw();
}

// Opens the windows of the manager's announcements that have frames and are closed: the
// window layout's audience number hides, and each window plays its opening (at its end while
// the action command help is shown, which hides; paused while the announcement waits).
// 0x710078aa38
void UIMessage::announce() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->show();
    m_Layout->hideLocator("Num_Audience");
    m_Layout->changeAnime("Command_Layout_Wdw_Audience_Out", 0, 0, 0.0f);
    m_Layout->setAnimeFrame(999.0f, 0);
    for (s32 i = 0; i < MESSAGE_EXPLAIN_MAX; i++) {
        Manager::Work& work = m_Manager->m_Works[i];
        Explain& explain = m_Explains[i];
        if (work.m_Message.m_Frames == 0.0f || explain.m_State != EXPLAIN_STATE_CLOSED) {
            continue;
        }
        work.m_Message.m_FramesTotal = work.m_Message.m_Frames;
        UIHelpAC* help = g_BattleWork->m_UIManager->getUI<UIHelpAC>();
        s32 helpState = help->m_State;
        explain.m_Layer->changeAnime("Command_Explain_In", 0, 0, 0.0f);
        if (helpState == HELP_AC_STATE_SHOWN) {
            explain.m_Layer->setAnimeFrame(999.0f, 0);
            help->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
        } else if (work.m_Message.m_Delay > 0.0f) {
            explain.m_Layer->setAnimeSpeed(0.0f, 0);
            explain.m_Layer->setAnimeFrame(0.0f, 0);
        }
        m_Layout->setFollow("Lct_Explain", explain.m_Layer, false);
        explain.m_SkipRequested = false;
        explain.m_State = EXPLAIN_STATE_OPEN;
    }
}

// 0x710078ac20
bool UIMessage::isOpen() {
    for (s32 i = 0; i < MESSAGE_EXPLAIN_MAX; i++) {
        if (m_Explains[i].m_State != EXPLAIN_STATE_CLOSED) {
            return true;
        }
    }
    return false;
}

// Once the layouts are loaded, creates the window layout's locators and hides every window.
// 0x710078ac78
void UIMessage::setup() {
    if (!m_Layout->isReady()) {
        return;
    }
    for (s32 i = 0; i < MESSAGE_EXPLAIN_MAX; i++) {
        if (!m_Explains[i].m_Layer->isReady()) {
            return;
        }
    }
    m_Layout->createLocator("Lct_Explain");
    m_Layout->createLocator("Num_Audience");
    m_Layout->hide();
    for (s32 i = 0; i < MESSAGE_EXPLAIN_MAX; i++) {
        m_Explains[i].m_Layer->hide();
    }
    m_State = 1;
    m_Ready = true;
}

void UIMessage::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->show();
}

void UIMessage::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
    for (s32 i = 0; i < MESSAGE_EXPLAIN_MAX; i++) {
        m_Explains[i].m_Layer->hide();
        m_Explains[i].m_State = 0;
    }
}

const UIType* UIMessage::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
