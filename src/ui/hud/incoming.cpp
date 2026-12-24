// ui::hud::Incoming, the "new mail" notice.

#include "ui/hud/items.h"

#include <cmath>
#include <cstring>

#include "gfx/anim/anim_set.h"
#include "math/vector.h"
#include "msg/text_writer.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "sys/system.h"
#include "sys/time.h"
#include "ui/hud/hud.h"
#include "ui/manager.h"
#include "ui/ui.h"
#include "wld/fld/data/ui_mail_data.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/state.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "gfx/shapes/text_pane.h"
#include "script/field.h"

namespace msg {
/** The width and height of the text with this label. */
math::Vec2 CalcTextSize(TextWriter* writer, const char* label);
}  // namespace msg

namespace ui {
namespace hud {

namespace {

/** The entry of s_UIMailData called `id`, or null. */
inline const wld::fld::data::UIMailData* FindMail(const char* id) {
    if (id == nullptr) {
        return nullptr;
    }
    fs::ElfFile* file = g_Wld->m_UiData.getAs<wld::res::ResElf>()->m_File;
    if (file == nullptr) {
        return nullptr;
    }
    const wld::fld::data::UIMailData* mail =
        static_cast<const wld::fld::data::UIMailData*>(file->getSymbol("wld::fld::data::s_UIMailData"));
    if (mail == nullptr) {
        return nullptr;
    }
    for (; mail->name != nullptr; mail++) {
        if (strcmp(mail->name, id) == 0) {
            return mail;
        }
    }
    return nullptr;
}

/** Prints the mail's title (and its sender) on Txt_SenderTitle, `x` from the left. */
inline void PrintSenderTitle(Layer& layer, const wld::fld::data::UIMailData* mail, f32 x) {
    if (mail->title != nullptr) {
        layer.setText("Txt_SenderTitle", "Info_NewMail_SenderTitle", mail->title, mail->subject, nullptr, nullptr, x,
                      0.0f);
    } else {
        layer.setText("Txt_SenderTitle", "Info_NewMail_Title", mail->subject, nullptr, nullptr, nullptr, x, 0.0f);
    }
}

}  // namespace

// The steps of Incoming::update.
// FAKE: they are not static, as the original's code asks for.

/** Nothing shows: drops the mail read already or kept too long, then lets the notice open. */
void UpdateWait(Incoming* self) {
    if (self->m_Items.empty()) {
        return;
    }
    if (pouch::g_PouchData->getMailState(std::string(std::string(self->m_Items.front().m_Id).c_str())) ==
        pouch::MAIL_OPENED) {
        // Read already: dropped.
        self->m_Items.erase(self->m_Items.begin());
        return;
    }
    s32 limit = static_cast<s32>(GetParameter("UI_PARAM_INCOMING_OPEN_TIME_LIMIT", 0)->m_Float);
    if (self->m_Items.front().m_Time < limit) {
        self->m_Items.erase(self->m_Items.begin());
        return;
    }
    s32 pay = static_cast<s32>(GetParameter("UI_PARAM_INCOMING_OPEN_TIME_PAY", 0)->m_Float);
    s32 time = self->m_Items.front().m_Time;
    self->m_Items.front().m_Time = time > pay ? time - pay : 0;
    if (!self->isBlocked()) {
        self->m_State = INCOMING_STATE_OPEN;
    }
}

/** Fills in the notice for the first mail and brings it in. */
void UpdateOpen(Incoming* self) {
    if (self->m_Items.empty()) {
        self->m_State = INCOMING_STATE_WAIT;
        return;
    }
    Incoming::DisplayItem& item = self->m_Items.front();
    {
        std::string id = item.m_Id;
        if (const wld::fld::data::UIMailData* mail = FindMail(id.c_str())) {
            // A sender title wider than the notice scrolls.
            if (UI* ui = self->m_Layer.findUI("Txt_SenderTitle")) {
                self->m_TextWidth = 0.0f;
                ui->m_TextPane.get()->m_Clip = true;
                msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
                if (mail->subject != nullptr) {
                    self->m_TextWidth += std::fabs(msg::CalcTextSize(writer, mail->subject).x);
                }
                if (mail->title != nullptr) {
                    self->m_TextWidth += std::fabs(msg::CalcTextSize(writer, "Info_NewMail_SenderTitle").x);
                    self->m_TextWidth += std::fabs(msg::CalcTextSize(writer, mail->title).x);
                }
            }
            PrintSenderTitle(self->m_Layer, mail, 10.0f);
            // The letter's kind.
            const char* type;
            if (mail->flags & wld::fld::data::UI_MAIL_COMP_ENEMY) {
                type = "Info_NewMail_Type_Comp_List_Enemy";
            } else if (mail->flags & wld::fld::data::UI_MAIL_COMP_BADGE) {
                type = "Info_NewMail_Type_Comp_List_Badge";
            } else if (mail->flags & wld::fld::data::UI_MAIL_COMP_COOK) {
                type = "Info_NewMail_Type_Comp_List_Cook";
            } else if (mail->flags & wld::fld::data::UI_MAIL_COMP_ALL) {
                type = "Info_NewMail_Type_Comp_List_All";
            } else {
                type = "Info_NewMail_Type_Normal";
            }
            self->m_Layer.playAnim(type, 2, false, false, false);
        }
    }
    bool first = item.m_First;
    self->m_Layer.show();
    self->m_Layer.playAnim("Info_NewMail_In", 0, false, false, false);
    if (first) {
        snd::ff::Play("FF_Incoming_Call_3", 0.0f, 0.0f, 1.0f);
        snd::se::Play("", "VIB_SYS_Receive_Mail", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    item.m_First = false;
    self->m_State = INCOMING_STATE_OPENING;
}

/** Scrolls the sender title while it is wider than the notice. */
void ScrollTitle(Incoming* self) {
    self->m_ScrollCount--;
    if (self->m_TextWidth > 430.0f && self->m_Scroll < self->m_TextWidth - 430.0f) {
        if (const wld::fld::data::UIMailData* mail = FindMail(std::string(self->m_Items.front().m_Id).c_str())) {
            f32 scroll = self->m_Scroll;
            self->m_Scroll = scroll + 2.0f;
            PrintSenderTitle(self->m_Layer, mail, 10.0f - (scroll + 2.0f));
            return;
        }
    }
    if (self->m_ScrollCount < 0) {
        self->m_Scroll = 0.0f;
        self->m_ScrollState = INCOMING_SCROLL_END;
        self->m_ScrollCount = 45;
    }
}

/** While the notice shows: counts the mail's time down and scrolls its title, then takes the notice out. */
void UpdateScroll(Incoming* self) {
    if (self->m_DemoMode == INCOMING_DEMO_HOLD) {
        return;
    }
    s32 time = self->m_Items.front().m_Time;
    s32 elapsed = static_cast<s32>(sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate * (1000.0f / 60.0f));
    self->m_Items.front().m_Time = time > elapsed ? time - elapsed : 0;
    switch (self->m_ScrollState) {
    case INCOMING_SCROLL_WAIT:
        // Waits, then scrolls a title too long for the notice.
        if (self->m_ScrollCount-- < 1) {
            self->m_ScrollState = INCOMING_SCROLL_RUN;
            self->m_ScrollCount = 30;
        }
        break;
    case INCOMING_SCROLL_RUN:
        ScrollTitle(self);
        break;
    case INCOMING_SCROLL_END:
        if (self->m_ScrollCount > 0) {
            self->m_ScrollCount--;
            break;
        }
        // Done: the next mail.
        self->m_Items.erase(self->m_Items.begin());
        self->m_ScrollCount = 0;
        self->m_Layer.playAnim("Info_NewMail_Out", 0, false, false, false);
        self->m_State = INCOMING_STATE_CLOSING;
        break;
    }
}

Incoming::Incoming(Manager* manager) : Item(manager), m_Node(nullptr) {
    m_Node = g_SceneNodes->addNode("Incoming");
    m_Layer.setup("Info_NewMail", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

/** Frees the notice's layout and takes its node off the scene. */
// FAKE: noinline: the original calls it as a function when the object is deleted.
__attribute__((noinline)) Incoming::~Incoming() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Asks the HUD manager to delete the notice. */
void Incoming::close() {
    m_Destroy = true;
}

/** Builds the notice's layout once it has loaded; true when that is done. */
bool Incoming::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    m_Layer.playAnim("Info_NewMail_Loop", 1, false, false, false);
    m_Layer.hideOutOfLine();
    m_Prepared = true;
    return true;
}

/** Shows the queued letters one after another, scrolling a long sender title. */
void Incoming::update() {
    if (!prepare()) {
        return;
    }
    if (isBlocked()) {
        // Put away while something else has the screen.
        if (m_State != INCOMING_STATE_WAIT) {
            m_Layer.playAnim("Info_NewMail_Off", 0, false, false, false);
            m_Layer.hideOutOfLine();
            m_State = INCOMING_STATE_WAIT;
        }
        m_Layer.update();
        return;
    }
    switch (m_State) {
    case INCOMING_STATE_WAIT:
        UpdateWait(this);
        break;
    case INCOMING_STATE_OPEN:
        UpdateOpen(this);
        break;
    case INCOMING_STATE_OPENING:
        // Waits for the notice to come in.
        if (!m_Layer.m_Parts.empty()) {
            gfx::ModelAnim* anim = m_Layer.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
            if (anim != nullptr && !anim->isEnd()) {
                break;
            }
        }
        m_State = INCOMING_STATE_SHOWN;
        m_ScrollState = INCOMING_SCROLL_WAIT;
        m_ScrollCount = 45;
        break;
    case INCOMING_STATE_SHOWN:
        UpdateScroll(this);
        break;
    case INCOMING_STATE_CLOSING:
        if (!m_Layer.m_Parts.empty()) {
            gfx::ModelAnim* anim = m_Layer.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
            if (anim != nullptr && !anim->isEnd()) {
                break;
            }
        }
        m_DemoMode = INCOMING_DEMO_NONE;
        m_Layer.hideOutOfLine();
        m_State = INCOMING_STATE_WAIT;
        break;
    default:
        break;
    }
    m_Layer.update();
}

/** Whether the notice must wait: a menu is open, Mario is busy or the coins are shown. */
bool Incoming::isBlocked() {
    if (m_DemoMode == INCOMING_DEMO_HOLD) {
        return false;
    }
    if (pouch::g_PouchData->side != 0) {
        return true;
    }
    if (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) {
        return true;
    }
    if (m_DemoMode == INCOMING_DEMO_PASS) {
        return false;
    }
    if (wld::fld::g_Manager->m_StateManager->m_Current->m_Id != wld::fld::STATE_FIELD_MAIN) {
        return true;
    }
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager != nullptr
                                          ? wld::fld::g_Manager->m_PlayerManager->find("mario")
                                          : nullptr;
    if (mario != nullptr) {
        wld::fld::player::StopWait* stop = mario->m_StopWait.get();
        if (stop->isStop() || stop->request) {
            return true;
        }
    }
    if (wld::fld::player::g_Manager != nullptr && wld::fld::player::g_Manager->find("mario") != nullptr &&
        wld::fld::player::g_Manager->find("mario")->m_MinigameMode) {
        return true;
    }
    if (!(g_StatusWork.flags & STATUS_COIN_HOLD)) {
        if (g_Manager->m_Status->m_TokenState == 0) {
            return false;
        }
    }
    return true;
}

/** A mail in the queue; `first` for one that has not been announced yet. */
inline Incoming::DisplayItem::DisplayItem(std::string id, bool first) {
    m_Id = id;
    m_First = first;
    m_Time = static_cast<s32>(GetParameter("UI_PARAM_INCOMING_OPEN_TIME", 0)->m_Float);
}

/** Queues mail `id` for the notice. */
void Incoming::show(const char* id) {
    bool first = m_Items.empty();
    m_Items.emplace_back(std::string(id), first);
}

Incoming::DisplayItem::~DisplayItem() {}

}  // namespace hud
}  // namespace ui
