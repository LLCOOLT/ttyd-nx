// ui::hud::Incoming, the "new mail" notice (unit ui/hud/incoming, 0x71009b1b1c).

#include "ui/hud/items.h"

#include <cstring>

#include "gfx/anim/anim_set.h"
#include "math/vector.h"
#include "msg/text_writer.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "ui/ui.h"
#include "wld/fld/data/ui_mail_data.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "gfx/shapes/text_pane.h"

// An entry of the field's parameter table and its lookup (src/script/field.cpp). FIXME: declared
// the same way in src/msg/message_file.cpp; move it to a header.
struct FieldData {
    const char* m_Id;
    f32 m_Float;           // 0x8
    const char* m_String;  // 0x10
};
const FieldData* GetParameter(const char* id, s32 offset);

namespace ui {
namespace hud {

namespace {

// The entry of s_UIMailData called `id`, or null.
inline const wld::fld::data::UIMailData* FindMail(const char* id) {
    if (id == nullptr) {
        return nullptr;
    }
    wld::res::ResElf* elf = g_Wld->m_UiData.getAs<wld::res::ResElf>();
    if (elf == nullptr) {
        return nullptr;
    }
    const wld::fld::data::UIMailData* mail =
        static_cast<const wld::fld::data::UIMailData*>(elf->getSymbol("wld::fld::data::s_UIMailData"));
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

// Prints the mail's title (and its sender) on Txt_SenderTitle, `x` from the left.
inline void PrintSenderTitle(Layer& layer, const wld::fld::data::UIMailData* mail, f32 x) {
    if (mail->title == nullptr) {
        layer.setText("Txt_SenderTitle", "Info_NewMail_Title", mail->subject, nullptr, nullptr, nullptr, x, 0.0f);
    } else {
        layer.setText("Txt_SenderTitle", "Info_NewMail_SenderTitle", mail->title, mail->subject, nullptr, nullptr, x,
                      0.0f);
    }
}

// Drops the first mail of the queue.
inline void PopItem(std::vector<Incoming::DisplayItem>& items) {
    items.erase(items.begin());
}

}  // namespace

// 0x71009b1b1c
Incoming::Incoming(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("Incoming");
    m_Layer.setup("Info_NewMail", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

// 0x71009b1cc8
// 0x71009b1eb4: the deleting destructor
Incoming::~Incoming() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

// 0x71009b1ef8
void Incoming::close() { m_Destroy = true; }

// 0x71009b1f04
bool Incoming::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    m_Layer.playAnim("Info_NewMail_Loop", 1, false, false, false);
    m_Layer.hide();
    m_Prepared = true;
    return true;
}

// 0x71009b1fc8
void Incoming::update() {
    if (!prepare()) {
        return;
    }
    if (isBlocked()) {
        // Put away while something else has the screen.
        if (m_State != 0) {
            m_Layer.playAnim("Info_NewMail_Off", 0, false, false, false);
            m_Layer.hide();
            m_State = 0;
        }
        m_Layer.update();
        return;
    }
    switch (m_State) {
    case 0: {
        if (m_Items.empty()) {
            break;
        }
        DisplayItem& item = m_Items.front();
        if (pouch::g_PouchData->getMailState(std::string(item.m_Id.c_str())) == pouch::MAIL_OPENED) {
            // Read already: dropped.
            PopItem(m_Items);
            break;
        }
        if (item.m_Time < static_cast<s32>(GetParameter("UI_PARAM_INCOMING_OPEN_TIME_LIMIT", 0)->m_Float)) {
            PopItem(m_Items);
            break;
        }
        s32 pay = static_cast<s32>(GetParameter("UI_PARAM_INCOMING_OPEN_TIME_PAY", 0)->m_Float);
        s32 time = m_Items.front().m_Time - pay;
        m_Items.front().m_Time = time > 0 ? time : 0;
        if (!isBlocked()) {
            m_State = 1;
        }
        break;
    }
    case 1: {
        if (m_Items.empty()) {
            m_State = 0;
            break;
        }
        DisplayItem& item = m_Items.front();
        std::string id = item.m_Id;
        const wld::fld::data::UIMailData* mail = FindMail(id.c_str());
        if (mail == nullptr) {
            break;
        }
        // The width of the sender title decides whether it scrolls.
        if (m_Layer.m_Model != nullptr && m_Layer.m_Root != nullptr) {
            if (UI* ui = m_Layer.findUI("Txt_SenderTitle")) {
                m_TextWidth = 0.0f;
                // TODO: main sets the text pane's byte at 0x200 first.
                msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer;
                math::Vec2 size;
                if (mail->subject != nullptr) {
                    msg::CalcTextSize(&size, writer, mail->subject);
                    m_TextWidth += size.x < 0.0f ? -size.x : size.x;
                }
                if (mail->title != nullptr) {
                    msg::CalcTextSize(&size, writer, "Info_NewMail_SenderTitle");
                    m_TextWidth += size.x < 0.0f ? -size.x : size.x;
                    msg::CalcTextSize(&size, writer, mail->title);
                    m_TextWidth += size.x < 0.0f ? -size.x : size.x;
                }
            }
        }
        PrintSenderTitle(m_Layer, mail, 10.0f);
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
        m_Layer.playAnim(type, 2, false, false, false);
        bool first = item.m_First;
        m_Layer.show();
        m_Layer.playAnim("Info_NewMail_In", 0, false, false, false);
        if (first) {
            snd::ff::Play("FF_Incoming_Call_3", 0.0f, 0.0f, 1.0f);
            snd::se::Play("", "VIB_SYS_Receive_Mail", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        item.m_First = false;
        m_State = 2;
        break;
    }
    case 2:
        // Waits for the notice to come in.
        if (!m_Layer.m_Parts.empty()) {
            gfx::ModelAnim* anim = m_Layer.m_Model->m_Obj->m_AnimSet->m_Anims[0];
            if (anim != nullptr && !anim->isEnd()) {
                break;
            }
        }
        m_State = 3;
        m_ScrollState = 0;
        m_ScrollCount = 45;
        break;
    case 3: {
        if (m_DemoMode == 1) {
            break;
        }
        // TODO: the frame time is the field's delta (the f32 at 0x68 of the object behind GOT
        // 0x7100f0bea0) times 1000 / 60.
        s32 elapsed = 1;
        s32 time = m_Items.front().m_Time - elapsed;
        m_Items.front().m_Time = time > 0 ? time : 0;
        if (m_ScrollState == 0) {
            // Waits, then scrolls a title too long for the notice.
            if (m_ScrollCount-- < 1) {
                m_ScrollState = 1;
                m_ScrollCount = 30;
            }
            break;
        }
        if (m_ScrollState == 1) {
            m_ScrollCount--;
            if (m_TextWidth > 430.0f && m_Scroll < m_TextWidth - 430.0f) {
                std::string id = m_Items.front().m_Id;
                if (const wld::fld::data::UIMailData* mail = FindMail(id.c_str())) {
                    f32 scroll = m_Scroll;
                    m_Scroll = scroll + 2.0f;
                    PrintSenderTitle(m_Layer, mail, 10.0f - (scroll + 2.0f));
                    break;
                }
            }
            if (m_ScrollCount < 0) {
                m_Scroll = 0.0f;
                m_ScrollState = 2;
                m_ScrollCount = 45;
            }
            break;
        }
        if (m_ScrollState != 2) {
            break;
        }
        if (m_ScrollCount > 0) {
            m_ScrollCount--;
            break;
        }
        // Done: the next mail.
        PopItem(m_Items);
        m_ScrollCount = 0;
        m_Layer.playAnim("Info_NewMail_Out", 0, false, false, false);
        m_State = 4;
        break;
    }
    case 4:
        if (!m_Layer.m_Parts.empty()) {
            gfx::ModelAnim* anim = m_Layer.m_Model->m_Obj->m_AnimSet->m_Anims[0];
            if (anim != nullptr && !anim->isEnd()) {
                break;
            }
        }
        m_DemoMode = 0;
        m_Layer.hide();
        m_State = 0;
        break;
    default:
        break;
    }
    m_Layer.update();
}

// 0x71009b2a6c
bool Incoming::isBlocked() {
    if (m_DemoMode == 1) {
        return true;
    }
    if (pouch::g_PouchData->side != 0) {
        return true;
    }
    // TODO: main also waits while bit 4 of the word at 0x710252081c is set and clear in the one
    // at 0x7102520818 (the system flags).
    if (m_DemoMode == 2) {
        return false;
    }
    // TODO: the field's state (the s32 at 0x48 of the object at 0x20 of wld::fld::g_Manager's
    // 0x10) must be 4.
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager != nullptr
                                          ? wld::fld::g_Manager->m_PlayerManager->find("mario")
                                          : nullptr;
    if (mario != nullptr) {
        wld::fld::player::StopWait* stop = mario->m_StopWait;
        if (stop->stopped && (!stop->restarting || stop->request)) {
            return true;
        }
    }
    // TODO: main then waits while the player of the other player manager (0x7102578e60) has its
    // byte at 0xf29 set, while bit 10 of the word at 0x7102604760 is set, and while the status
    // bar (g_Manager->m_Status) has its s32 at 0x330 set.
    return false;
}

// 0x71009b2b88
void Incoming::show(const char* id) {
    bool first = m_Items.empty();
    m_Items.push_back(DisplayItem(std::string(id), first,
                                  static_cast<s32>(GetParameter("UI_PARAM_INCOMING_OPEN_TIME", 0)->m_Float)));
}

// 0x71009b2f18
// 0x71009b2f5c: the deleting destructor
Incoming::DisplayItem::~DisplayItem() {}

}  // namespace hud
}  // namespace ui
