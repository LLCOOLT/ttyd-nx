// The caption, telop, save mark, explanation, counters, key guides, status bar and select window of the HUD, and
// the pause menu's settings and log pages.

#include "ui/hud/select_window.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

#include "as/manager.h"
#include "as/string.h"
#include "fake.h"
#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/pera_chara.h"
#include "gfx/scene_obj.h"
#include "gfx/ldr_correction_component.h"
#include "gfx/ldr_correction_filter.h"
#include "gfx/shapes/text_pane.h"
#include "gfx/ui_gray_scale_component.h"
#include "hid/joy_vibration.h"
#include "math/bezier.h"
#include "math/interp.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "msg/pm2.h"
#include "msg/text_writer.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "save/data/config.h"
#include "wld/fld/data/item_data.h"
#include "save/manager.h"
#include "script/johoya.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "sys/proc/proc.h"
#include "sys/qqsort.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "ui/hud/hud.h"
#include "ui/hud/win_root.h"
#include "ui/hud/items.h"
#include "ui/hud/monosiri.h"
#include "ui/hud/selector.h"
#include "ui/hud/win_model.h"
#include "ui/manager.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/parts.h"
#include "wld/chr/color.h"
#include "wld/chr/pera_model.h"
#include "wld/fld/item/data.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/player.h"
#include "wld/gfx_obj.h"
#include "wld/gfx_obj_event.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res_script.h"
#include "wld/res/res_texture.h"

namespace ui {
/** The playing anim's name on a part model's channel, or "" (defined in src/ui/ui.cpp). */
const char* GetPartAnimNameOf(BindModel* model, s32 channel);

namespace hud {

/** The scene called `name` of the renderer, or null. Defined at the end of the file. */
gfx::SceneObj* FindScene(const char* name);

namespace {

/** Whether the layout's own animation on channel `channel` is still playing. */
inline bool IsAnimPlaying(Layer& layer, s32 channel = 0) {
    if (layer.m_Parts.empty()) {
        return false;
    }
    gfx::ModelAnim* anim = layer.m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
    return anim != nullptr && !anim->isEnd();
}

/** Prints the first `length` characters of `text` with a copy of `writer` and moves the writer's cursor there. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void PrintTextWriter(msg::TextWriter* writer, const char16_t* text, s32 length) {
    nn::font::TextWriterBase<u16> printer = *writer;
    printer.PrintImpl(msg::AsU16(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
}

/** From this priority on a stop of the player is not a low-priority one (Player::isLowPriorityStop). */
const s32 HIGH_STOP_PRIORITY = 200;

/** Plays the system sound `name`. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void PlaySe(const char* name) {
    snd::se::Play("", name, snd::Fade(0.0f), 0.0f, 1.0f);
}

}  // namespace

Caption::Caption(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("caption");
    m_Layer.setup("Info_Place_Sub", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

Caption::~Caption() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Starts the caption's closing, unless it is held open. */
void Caption::close() {
    if (m_State < CAPTION_STATE_CLOSE && !m_Holding) {
        m_State = CAPTION_STATE_CLOSE;
    }
}

/** Builds the caption's layout once it has loaded; true when that is done. */
bool Caption::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    m_Layer.hide();
    m_Prepared = true;
    return true;
}

/** Sets the message the caption shows, and the one it keeps showing. */
void Caption::setMessage(const char* msgLabel, const char* stayMsgLabel, bool overwrite,
                         bool openRequest) {
    // Messages that replace the one shown without a new request.
    struct Pair {
        const char* from;
        const char* to;
    };
    Pair pairs[] = {
        {"Info_Place_gor01", "Info_Place_gor00"},
        {"Info_Place_gor02", "Info_Place_gor00"},
        {nullptr, nullptr},
    };
    if (m_Stopped) {
        return;
    }
    const char* stay = stayMsgLabel != nullptr ? stayMsgLabel : msgLabel;
    if (pouch::g_PouchData->side != 0) {
        return;
    }
    if (overwrite) {
        m_CourseMsgLabel = msgLabel;
        m_CourseMap = pouch::g_PouchData->mapName.c_str();
    }
    if (msgLabel == nullptr || msgLabel[0] == '\0') {
        m_OpenRequest = false;
        m_MsgLabel.clear();
        return;
    }
    const char* shown = m_MsgLabel.c_str();
    for (const Pair* pair = pairs; pair->from != nullptr; pair++) {
        if (strcmp(shown, pair->from) == 0 && strcmp(msgLabel, pair->to) == 0) {
            m_OpenRequest = false;
            m_MsgLabel = msgLabel;
            m_StayMsgLabel = stay;
            return;
        }
    }
    s32 msgDiff = strcmp(shown, msgLabel);
    s32 stayDiff = strcmp(m_StayMsgLabel.c_str(), stay);
    m_MsgLabel = msgLabel;
    m_StayMsgLabel = stay;
    if (openRequest && !m_OpenRequest && msgDiff != 0 && stayDiff != 0) {
        m_Timer = 0;
        m_OpenRequest = true;
    }
}

/**
 * Opens the caption when it has a message and is not on its way in already; `useStay` shows the message it
 * keeps, and without `force` a held caption opens only on a request.
 */
void Caption::open(bool holding, bool useStay, bool force) {
    if (m_Stopped || pouch::g_PouchData->side != 0) {
        return;
    }
    if (sys::proc::g_Manager->find("ShopMain") != nullptr) {
        return;
    }
    if (m_MsgLabel.empty()) {
        return;
    }
    m_Holding = holding;
    if (!force && holding && !m_OpenRequest) {
        return;
    }
    if (m_State >= CAPTION_STATE_OPEN && m_State <= CAPTION_STATE_SHOWN) {
        return;
    }
    if (useStay) {
        m_MsgLabel = m_StayMsgLabel;
    }
    m_OpenRequest = false;
    m_State = CAPTION_STATE_OPEN;
}

/**
 * The message of the course the map is on: the one a script set for this map, else the map's entry in
 * g_CaptionPlaces.
 */
std::string Caption::getCourseName() {
    const char* map = pouch::g_PouchData->mapName.c_str();
    if (m_CourseMap == std::string(map)) {
        return m_CourseMsgLabel;
    }
    m_CourseMap.clear();
    m_CourseMsgLabel.clear();
    for (const CaptionPlace& place : g_CaptionPlaces) {
        if (strcmp(map, place.map) == 0 && place.msgLabel != nullptr) {
            return std::string(place.msgLabel);
        }
    }
    std::string name("");
    return name;
}

/**
 * Mario stands where the caption may open: he is not stopped by a script (or the stop lets the caption
 * through), or the system holds him for damage.
 */
inline bool CaptionCanOpen(wld::fld::player::Player* mario) {
    wld::fld::player::StopWait* stop = mario->m_StopWait.get();
    wld::base::State<wld::fld::player::Player>* state = mario->m_StateManager->m_Current;
    if (!stop->isStop() && (state == nullptr || state->m_Id != wld::fld::player::STATE_STOP)) {
        return true;
    }
    if (mario->m_SystemCtrl->type == wld::fld::player::SYSTEM_CTRL_DAMAGE) {
        return true;
    }
    if ((stop->flags & wld::fld::player::STOP_WAIT_NO_INTERRUPT) != 0) {
        return true;
    }
    if (stop->priority >= HIGH_STOP_PRIORITY && mario->m_SystemCtrl->type != wld::fld::player::SYSTEM_CTRL_NONE) {
        return true;
    }
    return false;
}

/**
 * Writes the label `label` on the text node `node` of `layer`, to measure it (the caption and the telop print
 * their place this way).
 */
inline void MeasurePlaceText(Layer& layer, const char* node, const char* label, bool white) {
    UI* ui = layer.findUI(node);
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
    writer->resetCursor();
    if (white) {
        msg::SetTextColorWhite(writer);
    }
    writer->StartPrint();
    msg::PrintLabel(writer, label);
    writer->EndPrint();
}

/** One frame of the caption: brings it in when asked, keeps it for its time and takes it out. */
void Caption::update() {
    if (!prepare()) {
        return;
    }
    wld::fld::Manager* field = wld::fld::g_Manager;
    if (field->m_CinemaIsOut) {
        m_OpenRequest = false;
        m_State = CAPTION_STATE_HIDDEN;
        m_Layer.hide();
    }
    switch (m_State) {
        case CAPTION_STATE_HIDDEN:
            if (m_OpenRequest && field->m_PlayerManager->find("mario") != nullptr) {
                wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
                if (CaptionCanOpen(mario)) {
                    open(m_Holding, false, false);
                } else if (mario->m_StopWait->priority == HIGH_STOP_PRIORITY) {
                    open(m_Holding, false, false);
                }
            }
            break;
        case CAPTION_STATE_OPEN: {
            Telop* telop = g_Manager->m_Telop;
            if (telop != nullptr && !telop->m_Layer.m_Parts.empty()) {
                telop->m_Layer.hide();
            }
            if ((sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) != 0) {
                m_OpenRequest = false;
                m_State = CAPTION_STATE_HIDDEN;
                m_Layer.hide();
                break;
            }
            wld::fld::player::Player* mario = field->m_PlayerManager->find("mario");
            if (mario == nullptr || (mario->m_StatusFlags & wld::chr::STATUS_GROUND) == 0) {
                break;
            }
            {
                UI* ui = m_Layer.findUI("Txt_Place");
                msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
                writer->resetCursor();
                msg::SetTextColorWhite(writer);
                writer->StartPrint();
                msg::PrintLabel(writer, m_MsgLabel.c_str());
                writer->EndPrint();
            }
            m_Layer.show();
            m_Layer.playAnim("Info_Place_Sub_In", 0, true, false, false);
            m_State++;
            break;
        }
        case CAPTION_STATE_WAIT_IN:
            if ((sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) != 0) {
                m_OpenRequest = false;
                m_State = CAPTION_STATE_CLOSE;
                break;
            }
            if (!IsAnimPlaying(m_Layer)) {
                m_State = CAPTION_STATE_SHOWN;
                m_Timer = 90;  // a second and a half
            }
            break;
        case CAPTION_STATE_SHOWN:
            if ((sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) != 0) {
                m_OpenRequest = false;
                m_State = CAPTION_STATE_CLOSE;
                break;
            }
            if (!m_Holding) {
                if (!m_OpenRequest) {
                    break;
                }
            } else if (m_Timer > 0) {
                m_Timer--;
                break;
            }
            m_State = CAPTION_STATE_CLOSE;
            break;
        case CAPTION_STATE_CLOSE:
            m_Layer.playAnim("Info_Place_Sub_Out", 0, false, false, false);
            m_State++;
            break;
        case CAPTION_STATE_WAIT_OUT:
            if (IsAnimPlaying(m_Layer)) {
                break;
            }
            m_Layer.hide();
            m_State = CAPTION_STATE_HIDDEN;
            break;
    }
    m_Layer.update();
}

Telop::Telop(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("telop");
    m_Layer.setup("Info_Place", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

Telop::~Telop() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Starts the banner's closing, unless it closes by itself. */
void Telop::close() {
    if (m_State < CAPTION_STATE_CLOSE && !m_Holding) {
        m_State = CAPTION_STATE_CLOSE;
    }
}

/** Builds the banner's layout once it has loaded; true when that is done. */
bool Telop::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    if (m_Layer.m_Model != nullptr) {
        m_Layer.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 20.0f, 0.0f};
    }
    m_Layer.hide();
    m_Prepared = true;
    return true;
}

/** One frame of the banner: prints its text, brings it in, waits and takes it out. */
void Telop::update() {
    if (!prepare()) {
        return;
    }
    if (m_State != CAPTION_STATE_HIDDEN) {
        if ((sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) != 0) {
            m_Layer.hide();
        }
        switch (m_State) {
            case CAPTION_STATE_OPEN: {
                UI* ui = m_Layer.findUI("Txt_Place");
                msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
                writer->resetCursor();
                writer->StartPrint();
                msg::PrintLabel(writer, m_MsgLabel.c_str());
                writer->EndPrint();
                m_Layer.show();
                m_Layer.playAnim(m_PosIndex == 1 ? "Info_Place_Left_In" : "Info_Place_Right_In", 0, true,
                                 false, false);
                // Milliseconds to frames, at 60 a second.
                m_Timer = static_cast<s32>(static_cast<f32>(m_Msec) / 16.666666f);
                m_State++;
                break;
            }
            case CAPTION_STATE_WAIT_IN:
                if (m_Holding && m_Timer > 0) {
                    m_Timer -= static_cast<s32>(sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate);
                }
                if (!IsAnimPlaying(m_Layer)) {
                    m_State = CAPTION_STATE_SHOWN;
                }
                break;
            case CAPTION_STATE_SHOWN:
                if (!m_Holding) {
                    break;
                }
                if (m_Timer > 0) {
                    m_Timer -= static_cast<s32>(sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate);
                    break;
                }
                m_State = CAPTION_STATE_CLOSE;
                break;
            case CAPTION_STATE_CLOSE:
                m_Layer.playAnim(m_PosIndex == 1 ? "Info_Place_Left_Out" : "Info_Place_Right_Out", 0,
                                 true, false, false);
                m_State++;
                break;
            case CAPTION_STATE_WAIT_OUT:
                if (IsAnimPlaying(m_Layer)) {
                    break;
                }
                m_Layer.hide();
                m_State = CAPTION_STATE_HIDDEN;
                break;
        }
    }
    m_Layer.update();
}

SaveEffect::SaveEffect(Manager* manager, bool skipIn) : Item(manager) {
    m_State = SAVE_EFFECT_STATE_OPEN;
    m_EndRequested = false;
    m_Pos = math::Vec2(0.0f, 0.0f);
    m_SkipIn = skipIn;
    m_Node = g_SceneNodes->addNode("SaveEffect");
    m_Layer.setup("Save", m_Node, FindScene("fade_scene"), false);
}

SaveEffect::~SaveEffect() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Does nothing: the mark ends through m_EndRequested. */
void SaveEffect::close() {}

/** Builds the mark's layout and places it once it has loaded; true when that is done. */
bool SaveEffect::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    if (m_Layer.m_Model != nullptr) {
        math::Vec3 pos(m_Pos.x, m_Pos.y, 100.0f);
        m_Layer.m_Model->m_Translate = pos._v;
    }
    auto* model = m_Layer.m_Model;
    // FAKE: an empty asm hides `model`; without it the store below would let the compiler drop the null
    // test above.
    FAKE_VALUE(model);
    model->m_Visible = true;
    m_Prepared = true;
    return true;
}

/** One frame of the mark: in, waiting, out, deleted. */
void SaveEffect::update() {
    if (!prepare()) {
        return;
    }
    switch (m_State) {
        case SAVE_EFFECT_STATE_OPEN:
            if (m_SkipIn) {
                m_Layer.playAnim("Save_Trans_Wait", 0, false, false, false);
                m_State = SAVE_EFFECT_STATE_SHOWN;
            } else {
                m_Layer.playAnim("Save_Trans_In", 0, false, false, false);
                m_State++;
            }
            break;
        case SAVE_EFFECT_STATE_WAIT_IN:
            if (!IsAnimPlaying(m_Layer)) {
                m_Layer.playAnim("Save_Trans_Wait", 0, false, false, false);
                m_State++;
            }
            break;
        case SAVE_EFFECT_STATE_SHOWN:
            if (m_EndRequested) {
                m_State = SAVE_EFFECT_STATE_CLOSE;
            }
            break;
        case SAVE_EFFECT_STATE_CLOSE:
            m_Layer.playAnim("Save_Trans_Out", 0, false, false, false);
            m_State++;
            break;
        case SAVE_EFFECT_STATE_WAIT_OUT:
            if (!IsAnimPlaying(m_Layer)) {
                m_State = SAVE_EFFECT_STATE_DELETE;
            }
            break;
        case SAVE_EFFECT_STATE_DELETE:
            m_State = SAVE_EFFECT_STATE_END;
            m_Destroy = true;
            break;
    }
    m_Layer.update();
}

// ---- The pause menu's settings page.

/** The settings page's buttons with their locators and explanations. */
const s32 WIN_SETTING_VIBE = 0;
const s32 WIN_SETTING_BRIGHT = 1;
const s32 WIN_SETTING_TITLEBACK = 2;
const s32 WIN_SETTING_COUNT = 3;
const char* const g_WinSettingLocators[WIN_SETTING_COUNT] = {"Lct_Vibe", "Lct_Bright", "Lct_TitleBack"};
const char* const g_WinSettingExplains[WIN_SETTING_COUNT] = {
    "msg_menu_setting_vibe", "msg_menu_setting_bright", "msg_menu_setting_titleback"};

/** The locator of button `cursor` of the settings page. */
inline const char* SettingLocator(s32 cursor) {
    switch (cursor) {
    case WIN_SETTING_VIBE:
        return "Lct_Vibe";
    case WIN_SETTING_BRIGHT:
        return "Lct_Bright";
    case WIN_SETTING_TITLEBACK:
        return "Lct_TitleBack";
    default:
        return "";
    }
}

/** Shows the layer and its parts (a copy of Layer::show). */
// FAKE: a copy in this file is inlined earlier than Layer::show itself, so that the fade's m_Model is read again
// after it.
inline void ShowLayer(Layer& layer) {
    for (const std::unique_ptr<BindModel>& part : layer.m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (layer.m_ScissorTop != nullptr) {
        layer.m_ScissorTop->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    if (layer.m_ScissorBottom != nullptr) {
        layer.m_ScissorBottom->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
}

/** Shows the thin black fade over the menu, behind the window that opens (its depth is 140). */
inline void WinFadeThinIn() {
    Layer& fade = g_WinModel.m_Fade;
    if (fade.m_Parts.empty()) {
        return;
    }
    if (!fade.isShown()) {
        ShowLayer(fade);
    }
    if (fade.m_Model != nullptr) {
        fade.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 130.0f, 0.0f};
    }
    fade.playAnim("Fade_Thin_Black_In", 0, false, false, false);
}

/** Puts the animation on channel 0 of `layer` at frame `frame`, as the settings' gauges are. */
inline void SetGaugeFrame(Layer& layer, f32 frame) {
    if (!layer.m_Parts.empty()) {
        layer.setAnimFrame(0, frame);
    }
}

/** Closes the vibration or brightness window, and saves the settings when they changed. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void SettingWindowClose(WinWork* wp) {
    g_WinModel.m_SettingWindow.playAnim("Wdw_Common_Out", 0, false, false, false);
    g_WinModel.m_CursorFinger.playAnim("Cursor_Finger1_Loop", 0, false, false, false);
    if (!g_WinModel.m_Fade.m_Parts.empty()) {
        g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
    }
    if (wp->settingVibeOpen != pouch::g_PouchData->config.configVibe ||
        wp->settingBrightOpen != pouch::g_PouchData->config.configBright) {
        save::g_Manager->m_Config->requestSave();
    }
}

/** Writes the present rumble setting on the settings page. */
// FAKE: weak: its callers still pass `wp`, although nothing here reads it.
__attribute__((weak)) void winSettingVibeTextSet(WinWork* wp) {
    std::string state = "MainMenuLog_Setting_Vibe_State_" + std::to_string(pouch::g_PouchData->config.configVibe + 3);
    g_WinModel.m_Menus[WIN_MENU_SETTING].setText("Txt_Vibe_State", "MainMenuLog_Setting_State", state.c_str(),
                                                  nullptr, nullptr, nullptr);
}

/** Opens the window that chooses the vibration's strength. */
void winSettingVibeOpen(WinWork* wp) {
    g_WinModel.m_SettingWindow.playAnim("Wdw_Common_In", 0, false, false, false);
    g_WinModel.m_SettingBright.hideOutOfLine();
    g_WinWork.flags |= WIN_CURSOR_HIDDEN;
    WinFadeThinIn();
    Layer& vibe = g_WinModel.m_SettingVibe;
    vibe.show();
    if (vibe.m_Model != nullptr) {
        vibe.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 140.0f, 0.0f};
    }
    vibe.setText("Txt_Title", "MainMenuLog_Setting_WdwTitle", "MainMenuLog_Setting_Btn_Vibe", nullptr, nullptr,
                 nullptr);
    for (s32 i = 1; i <= 4; i++) {
        std::string node = "Txt_State_" + std::to_string(i);
        std::string label = "MainMenuLog_Setting_Vibe_State_" + std::to_string(i);
        vibe.setText(node.c_str(), label.c_str());
    }
    vibe.playAnim("Wdw_Setting_Vibe_State", 0, false, false, false);
    if (!vibe.m_Parts.empty()) {
        gfx::ModelAnim* anim = vibe.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr) {
            anim->m_Speed = 0.0f;
        }
    }
    vibe.setAnimFrame(0, static_cast<f32>(pouch::g_PouchData->config.configVibe + 2));
    wp->settingVibeOpen = pouch::g_PouchData->config.configVibe;
    wp->settingBrightOpen = pouch::g_PouchData->config.configBright;
}

/**
 * Freezes and blurs the scene behind the brightness window (the filter of gfx::RequestStopBlurFilter), with the
 * 2D scenes behind the menu hidden.
 */
static void SendBrightDimEvent(wld::GfxObj* gfx) {
    gfx::Renderer* renderer;
    // FAKE: the scenes are hidden inside the initialiser, so that the event is cleared in two parts around it as in
    // the original.
    gfx::SceneDrawEvent ev = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {},
                              (gfx->m_Scenes[0].m_Scene2dEarly->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT,
                               gfx->m_Scenes[1].m_Scene2dEarly->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT,
                               renderer = gfx::g_Manager->m_Renderer, 0)};
    ev.m_Width = 1.0f;
    ev.m_Height = 8.0f;
    ev.m_Param0 = 8.0f;
    ev.m_Param1 = 0.0f;
    ev.m_Param2 = 0.75f;
    ev.m_Param3 = 1.0f;
    ev.m_ParamCount = 6;
    renderer->sendEvent(gfx::Renderer::EVENT_BLUR, &ev);
}

/** The kind of gfx::LdrCorrectionComponent (the key in ModelObj::m_Components). */
const u16 LDR_CORRECTION_COMPONENT = 0x35;

/**
 * Opens the window that chooses the brightness: the scene behind it is blurred, Mario and the partner take the
 * colours of the badges worn, and the "Test" shape of the window shows the correction.
 */
void winSettingBrightOpen(WinWork* wp) {
    g_WinModel.m_SettingWindow.playAnim("Wdw_Common_In", 0, false, false, false);
    g_WinModel.m_SettingVibe.hideOutOfLine();
    g_WinWork.flags |= WIN_CURSOR_HIDDEN;
    g_WinModel.m_CursorFinger.playAnim("Cursor_Finger2_Loop", 0, false, false, false);
    WinFadeThinIn();
    Layer& bright = g_WinModel.m_SettingBright;
    bright.show();
    if (bright.m_Model != nullptr) {
        bright.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 140.0f, 0.0f};
    }
    bright.setText("Txt_Title", "MainMenuLog_Setting_WdwTitle", "MainMenuLog_Setting_Btn_Bright", nullptr,
                   nullptr, nullptr);
    for (s32 level = -4; level != 5; level++) {
        std::string node = "Txt_State_" + std::to_string(level + 5);
        bright.setText(node.c_str(), "MainMenuLog_Setting_Bright_State", level, 0, 0, 0, 0);
    }
    bright.playAnim("Wdw_Setting_Bright_State", 0, false, false, false);
    if (!bright.m_Parts.empty()) {
        gfx::ModelAnim* anim = bright.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr) {
            anim->m_Speed = 0.0f;
        }
        SetGaugeFrame(bright, static_cast<f32>(pouch::g_PouchData->config.configBright + 4));
    }
    wld::GfxObj* gfx = g_Wld->m_GfxObj;
    SendBrightDimEvent(gfx);
    if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
        wld::chr::color::SetBadgeColor(wld::chr::ChrHandle(mario));
    }
    if (wld::fld::party::Party* partner = wld::fld::g_Manager->m_PartyManager->m_Following) {
        wld::chr::color::SetBadgeColor(wld::chr::ChrHandle(partner));
    }
    wld::fld::player::Player* goldMario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    // FAKE: taken before the null test: the compiler then computes it only where the loop starts.
    wld::chr::ModelCtrl* goldCtrl = &goldMario->m_ModelLoads;
    if (goldMario != nullptr) {
        s32 goldCount = 0;
        const std::string* badges = pouch::g_PouchData->equipBadges;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (badges[i] == "ITEM_BADGE_SUPER_EMBLEM_GOLD") {
                goldCount++;
            }
        }
        wld::chr::pera_model::SetEffectEnable(goldCtrl, gfx::models::PeraChara::EFFECT_TYPE_GOLD,
                                              goldCount > 0);
    }
    if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
        wld::chr::color::SetGoldTexture(wld::chr::ChrHandle(mario));
    }
    // The shape on the bone "Test" is drawn with the correction that is being chosen.
    gfx::models::DefaultObj* obj = bright.m_Model->m_Obj;
    auto it = obj->m_Components.find(LDR_CORRECTION_COMPONENT);
    if (it == obj->m_Components.end() || it->second == nullptr) {
        const nn::util::ResDic* dic =
            static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetSkeleton()->GetResource()->GetBoneDic();
        s32 boneIdx = dic != nullptr ? dic->FindIndex("Test") : -1;
        s32 shapeCount = static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetShapeCount();
        for (s32 i = 0; i < shapeCount; i++) {
            if (static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetShape(i)->GetResource()->GetBoneIndex() ==
                boneIdx) {
                gfx::LdrCorrectionComponent* comp = new gfx::LdrCorrectionComponent();
                obj->m_Components.emplace(static_cast<u16>(LDR_CORRECTION_COMPONENT), comp);
                comp->m_Model = obj;
                comp->m_ShapeIndex = i;
                break;
            }
        }
    }
    wp->settingVibeOpen = pouch::g_PouchData->config.configVibe;
    wp->settingBrightOpen = pouch::g_PouchData->config.configBright;
}

/** The steps of the question whether to go back to the title (WinWork::settingTitleBackStep). */
const s32 TITLEBACK_STEP_OPEN = 0;  // three frames pass before the question is looked at
const s32 TITLEBACK_STEP_OPEN2 = 1;
const s32 TITLEBACK_STEP_OPEN3 = 2;
const s32 TITLEBACK_STEP_ASK = 3;     // the choices open once the question is printed
const s32 TITLEBACK_STEP_CHOOSE = 4;
const s32 TITLEBACK_STEP_YES = 5;
const s32 TITLEBACK_STEP_NO = 6;
const s32 TITLEBACK_STEP_WAIT_EXPLAIN = 7;  // after "no": the explanation window comes back
const s32 TITLEBACK_STEP_CLOSE_MENU = 8;    // after "yes": the pause menu closes
const s32 TITLEBACK_STEP_WAIT_MENU = 9;
const s32 TITLEBACK_STEP_LOAD = 10;         // the game-over script loads
const s32 TITLEBACK_STEP_WAIT_LOAD = 11;    // and starts
const s32 TITLEBACK_STEP_LEAVING = 12;
const s32 TITLEBACK_STEP_CANCELLED = 13;

/** Opens the question whether to go back to the title. */
void winSettingTitleBackOpen(WinWork* wp) {
    g_WinWork.flags |= WIN_CURSOR_HIDDEN;
    WinFadeThinIn();
    g_Manager->m_Explain->out(1);
    wp->settingTitleBackStep = TITLEBACK_STEP_OPEN;
    msg::MessageParam param = {};
    param.clipScroll = true;
    param.label = "MainMenuLog_Setting_TitleBack_Confirm";
    param.scene = g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d;
    msg::Manager* manager = msg::g_Manager;
    msg::Message* message = new msg::Message(manager, param);
    manager->m_Messages.push_back(*message);
    // FAKE: the handle is built first and then given the message: its constructor would store the values of a
    // missing message in the other order.
    msg::Handle<msg::Message> handle;
    handle.link(message);
    wp->message = handle;
    wp->message.get()->m_Pos.set_z(140.0f);
    wp->message.get()->m_OpenRequest = true;
}

/**
 * One frame of the settings page: moves the cursor and opens the button's window. Returns -2 to close the menu,
 * -1 and 1 to go to the tab before or after, else 0.
 */
s32 winSettingMain(WinWork* wp) {
    if (IsAnimPlaying(g_WinModel.m_SettingWindow)) {
        return 0;
    }
    Layer& page = g_WinModel.m_Menus[WIN_MENU_SETTING];
    u32 cursor = wp->settingCursor;
    g_WinWork.flags &= ~WIN_CURSOR_HIDDEN;
    if (g_WinWork.sheets[0].state == WIN_SHEET_STATE_SHOWN) {
        u32 trigger = wp->trigger;
        if ((trigger & (WIN_KEY_B | WIN_KEY_CLOSE)) != 0) {
            return -2;
        }
        if ((trigger & WIN_KEY_L) != 0) {
            return -1;
        }
        if ((trigger & WIN_KEY_R) != 0) {
            return 1;
        }
        s32 next = cursor;
        if ((wp->stickRepeat & WIN_KEY_STICK_UP) != 0) {
            if (cursor == WIN_SETTING_VIBE) {
                next = (wp->repeat & WIN_KEY_STICK_UP) != 0 ? WIN_SETTING_TITLEBACK : WIN_SETTING_VIBE;
            } else {
                next = cursor - 1;
            }
        } else if ((wp->stickRepeat & WIN_KEY_STICK_DOWN) != 0) {
            if (cursor == WIN_SETTING_TITLEBACK) {
                next = (wp->repeat & WIN_KEY_STICK_DOWN) != 0 ? WIN_SETTING_VIBE : WIN_SETTING_TITLEBACK;
            } else {
                next = cursor + 1;
            }
        } else if ((trigger & WIN_KEY_A) != 0) {
            switch (cursor) {
                case WIN_SETTING_VIBE:
                    page.playPartAnim("Lct_Vibe", "Btn_Common_Push", 0, true, false, false);
                    snd::se::Play("", "SE_SYS_Menu_Setting_Vibration_Open", snd::Fade(0.0f), 0.0f, 1.0f);
                    wp->settingState = WIN_SETTING_STATE_VIBE;
                    winSettingVibeOpen(wp);
                    return 0;
                case WIN_SETTING_BRIGHT:
                    page.playPartAnim("Lct_Bright", "Btn_Common_Push", 0, true, false, false);
                    snd::se::Play("", "SE_SYS_Menu_Setting_Brightness_Open", snd::Fade(0.0f), 0.0f, 1.0f);
                    wp->settingState = WIN_SETTING_STATE_BRIGHT;
                    winSettingBrightOpen(wp);
                    return 0;
                case WIN_SETTING_TITLEBACK:
                    page.playPartAnim("Lct_TitleBack", "Btn_Common_Push", 0, true, false, false);
                    snd::se::Play("", "SE_SYS_Menu_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                    wp->settingState = WIN_SETTING_STATE_TITLEBACK;
                    winSettingTitleBackOpen(wp);
                    return 0;
                default:
                    page.playPartAnim("", "Btn_Common_Push", 0, true, false, false);
                    return 0;
            }
        }
        if (cursor != next) {
            snd::se::Play("", "SE_SYS_Menu_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            wp->settingCursor = next;
            switch (next) {
                case WIN_SETTING_VIBE:
                    winExplainSet(wp, 0, "msg_menu_setting_vibe", "", "", -1);
                    break;
                case WIN_SETTING_BRIGHT:
                    winExplainSet(wp, 0, "msg_menu_setting_bright", "", "", -1);
                    break;
                case WIN_SETTING_TITLEBACK:
                    winExplainSet(wp, 0, "msg_menu_setting_titleback", "", "", -1);
                    break;
            }
            page.playPartAnim(SettingLocator(next), "Btn_Common_Select", 0, false, false, false);
            page.playPartAnim(SettingLocator(cursor), "Btn_Common_Default", 0, false, false, false);
            cursor = wp->settingCursor;
        }
    }
    winCursorPosSet(wp, page.getLocatorPos(SettingLocator(wp->settingCursor), "Lct_C_"));
    return 0;
}

/** The finger points at the vibration or brightness window's state `state`. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void SettingStateCursor(WinWork* wp, Layer& window, s32 state) {
    std::string lct = "Lct_C_State_" + std::to_string(state);
    gfx::lct::Locator* locator = window.findLocator(lct.c_str());
    nn::util::Vector3f pos = nn::util::Vector3f::ConstantZero;
    if (locator != nullptr) {
        pos = locator->m_WorldPos;
    }
    winCursorPosSet(wp, pos);
}

/** Sets the vibration's strength to `level` (-2 off to 1 strong), in the settings, the pads and the gauge. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void SettingVibeApplyLevel(s32 level) {
    pouch::g_PouchData->config.configVibe = level;
    s32 index = level + 2;
    // FAKE: an empty asm hides that the index is 0 to 3, so that setStrength's own test of it stays.
    FAKE_VALUE(index);
    hid::JoyVibration::setStrengthIndex(hid::g_Manager->m_JoyVibration, index);
    SetGaugeFrame(g_WinModel.m_SettingVibe, static_cast<f32>(index));
}

/** One frame of the vibration window: left and right change the strength, A tries it, B closes the window. */
s32 winSettingVibeMain(WinWork* wp) {
    if (IsAnimPlaying(g_WinModel.m_SettingWindow)) {
        return 0;
    }
    g_WinWork.flags &= ~WIN_CURSOR_HIDDEN;
    s32 prev = pouch::g_PouchData->config.configVibe;
    u32 trigger = wp->trigger;
    s32 step;
    if ((trigger & WIN_KEY_B) != 0) {
        snd::se::Play("", "SE_SYS_Menu_Setting_Vibration_Close", snd::Fade(0.0f), 0.0f, 1.0f);
        wp->settingState = WIN_SETTING_STATE_PAGE;
        winSettingVibeTextSet(wp);
        SettingWindowClose(wp);
        g_WinWork.flags |= WIN_CURSOR_HIDDEN;
    } else if ((trigger & WIN_KEY_CLOSE) != 0) {
        winSettingVibeTextSet(wp);
        SettingWindowClose(wp);
        return -2;
    } else if ((wp->stickRepeat & WIN_KEY_STICK_LEFT) != 0) {
        step = std::min(prev - 1, 1);
        goto apply_vibe;
    } else if ((wp->stickRepeat & WIN_KEY_STICK_RIGHT) != 0) {
        step = prev < 0 ? prev + 1 : 1;
    apply_vibe:
        SettingVibeApplyLevel(std::max(step, -2));
    // FAKE: a branch weight: the calls below are only kept as calls when this branch is a rare one.
    } else if (__builtin_expect_with_probability((trigger & WIN_KEY_A) != 0, 0, 0.75)) {
        hid::g_Manager->m_JoyVibration->setStrength(prev);
        snd::se::Play("", "VIB_Sin_80_W1_FO_V", snd::Fade(0.0f), 0.0f, 1.0f);
        std::string test = "Wdw_Setting_Vibe_Test" + std::to_string(pouch::g_PouchData->config.configVibe + 3);
        g_WinModel.m_SettingVibe.playAnim(test.c_str(), 1, true, false, false);
    }
    s32 level = pouch::g_PouchData->config.configVibe;
    if (level != prev) {
        snd::se::Play("", "SE_SYS_Menu_Setting_Vibration_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    std::string lct = "Lct_C_State_" + std::to_string(level + 3);
    gfx::lct::Locator* locator = g_WinModel.m_SettingVibe.findLocator(lct.c_str());
    nn::util::Vector3f pos = nn::util::Vector3f::ConstantZero;
    if (locator != nullptr) {
        pos = locator->m_WorldPos;
    }
    winCursorPosSet(wp, pos);
    return 0;
}

/** Sets the brightness to `level` (-4 to 4), in the settings, the correction filter and the gauge. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void SettingBrightApplyLevel(s32 level) {
    pouch::g_PouchData->config.configBright = level;
    gfx::LdrCorrectionFilter* filter =
        gfx::g_Manager->m_Renderer->find<gfx::LdrCorrectionFilter>("LdrCorrectionFilter");
    if (filter != nullptr) {
        filter->m_Level = std::min(std::max(level, -4), 4);
    }
    SetGaugeFrame(g_WinModel.m_SettingBright, static_cast<f32>(level + 4));
}

/** One frame of the brightness window: left and right change it, B closes the window. */
s32 winSettingBrightMain(WinWork* wp) {
    if (IsAnimPlaying(g_WinModel.m_SettingWindow)) {
        return 0;
    }
    g_WinWork.flags &= ~WIN_CURSOR_HIDDEN;
    s32 prev = pouch::g_PouchData->config.configBright;
    u32 trigger = wp->trigger;
    Layer& page = g_WinModel.m_Menus[WIN_MENU_SETTING];
    if ((trigger & WIN_KEY_B) != 0) {
        snd::se::Play("", "SE_SYS_Menu_Setting_Brightness_Close", snd::Fade(0.0f), 0.0f, 1.0f);
        wp->settingState = WIN_SETTING_STATE_PAGE;
        page.setText("Txt_Bright_State", "MainMenuLog_Setting_State", pouch::g_PouchData->config.configBright, 0, 0, 0,
                     0);
        SettingWindowClose(wp);
        g_WinWork.flags |= WIN_CURSOR_HIDDEN;
    } else if ((trigger & WIN_KEY_CLOSE) != 0) {
        page.setText("Txt_Bright_State", "MainMenuLog_Setting_State", prev, 0, 0, 0, 0);
        SettingWindowClose(wp);
        return -2;
    } else if ((wp->stickRepeat & WIN_KEY_STICK_LEFT) != 0) {
        SettingBrightApplyLevel(std::max(std::min(prev - 1, 4), -4));
    } else if ((wp->stickRepeat & WIN_KEY_STICK_RIGHT) != 0) {
        SettingBrightApplyLevel(std::min(prev, 3) < -4 ? -4 : std::min(prev, 3) + 1);
    }
    s32 level = pouch::g_PouchData->config.configBright;
    if (level != prev) {
        snd::se::Play("", "SE_SYS_Menu_Setting_Brightness_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    std::string lct = "Lct_C_State_" + std::to_string(level + 5);
    gfx::lct::Locator* locator = g_WinModel.m_SettingBright.findLocator(lct.c_str());
    nn::util::Vector3f pos = nn::util::Vector3f::ConstantZero;
    if (locator != nullptr) {
        pos = locator->m_WorldPos;
    }
    winCursorPosSet(wp, pos);
    return 0;
}

/** The argument of the event that ends the blur behind the menu; ui::hud::Manager sends the same (hud/manager.cpp). */
static gfx::SceneDrawEvent MakeResetSceneDrawEvent(s32 arg) {
    gfx::SceneDrawEvent ev;
    ev.m_Width = 0.0f;
    ev.m_Height = 0.0f;
    ev.m_Param0 = 0.0f;
    ev.m_Param1 = 0.0f;
    ev.m_Param2 = 0.0f;
    ev.m_Param3 = 0.0f;
    ev.pad_18[0] = 0;
    ev.pad_18[1] = 0;
    ev.m_ParamCount = arg;
    return ev;
}

/** One frame of the question whether to go back to the title. */
s32 winSettingTitleBackMain(WinWork* wp) {
    switch (wp->settingTitleBackStep) {
        case TITLEBACK_STEP_OPEN:
            wp->settingTitleBackStep = TITLEBACK_STEP_OPEN2;
            break;
        case TITLEBACK_STEP_OPEN2:
            wp->settingTitleBackStep = TITLEBACK_STEP_OPEN3;
            break;
        case TITLEBACK_STEP_OPEN3:
            wp->settingTitleBackStep = TITLEBACK_STEP_ASK;
            break;
        case TITLEBACK_STEP_ASK: {
            msg::Message* msg = wp->message.get();
            if (msg->m_State == msg::Message::STATE_IDLE) {
                wp->settingTitleBackStep = TITLEBACK_STEP_CHOOSE;
                Manager* mgr = g_Manager;
                Selector* sel = new Selector(mgr);
                mgr->m_Items.push_back(*sel);
                wp->settingSelector = sel;
                sel->setup("MainMenuLog_Setting_TitleBack_yesno", nullptr, -1);
                Selector* s = wp->settingSelector;
                s->m_CellPos = math::Vec3(0.0f, 0.0f, 140.0f);
                for (Selector::Cell* cell : s->m_Cells) {
                    const math::Vec3& p = s->m_CellPos;
                    cell->m_Pos = math::Vec3(p.get_x(), p.get_y(), p.get_z());
                }
                Selector* s2 = wp->settingSelector;
                s2->m_CanCancel = true;
                s2->m_CancelRow = ((s2->m_Choices & 1) + ((s2->m_Choices >> 1) & 1)) - 1;
                Selector* s3 = wp->settingSelector;
                if (!s3->m_Cells.empty()) {
                    s3->m_CursorRow = std::min<s32>(static_cast<s32>(s3->m_Cells.size()) - 1, 1);
                }
                Selector* s4 = wp->settingSelector;
                s4->m_CellsActive = true;
                s4->m_StateActive = true;
                s4->m_Decided = true;
                s4->m_Answered = false;
                s4->m_DecideWait = 2;
                s4->m_AnswerWait = 0;
                s4->m_SkipOpenAnim = false;
            }
            break;
        }
        case TITLEBACK_STEP_CHOOSE: {
            Selector* sel = wp->settingSelector;
            if (sel->m_State == Selector::STATE_CLOSED) {
                wp->settingTitleBackStep = (sel->getChoice() == 0) ? TITLEBACK_STEP_YES : TITLEBACK_STEP_NO;
                wp->settingSelector->close();
                msg::Message* msg = wp->message.operator->();
                msg->close();
                msg->m_StopOnFinish = true;
                if (!g_WinModel.m_Fade.m_Parts.empty()) {
                    g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
                }
            }
            break;
        }
        case TITLEBACK_STEP_YES:
            wp->settingTitleBackStep = TITLEBACK_STEP_CLOSE_MENU;
            break;
        case TITLEBACK_STEP_NO: {
            wp->settingTitleBackStep = TITLEBACK_STEP_WAIT_EXPLAIN;
            Explain* explain = g_Manager->m_Explain;
            explain->m_InRequested = true;
            explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
            explain->m_HeldByMenu = true;
            explain->m_Shown = true;
            break;
        }
        case TITLEBACK_STEP_WAIT_EXPLAIN:
            if (!IsAnimPlaying(g_Manager->m_Explain->m_Layer, 2)) {
                wp->settingState = WIN_SETTING_STATE_PAGE;
                wp->settingTitleBackStep = TITLEBACK_STEP_CANCELLED;
                g_WinWork.flags &= ~WIN_CURSOR_HIDDEN;
            }
            break;
        case TITLEBACK_STEP_CLOSE_MENU: {
            winMenuOut(wp);
            wld::GfxObj* gfx = g_Wld->m_GfxObj;
            gfx::g_Manager->m_Renderer->sendEvent(
                gfx::Renderer::EVENT_BLUR,
                &static_cast<const gfx::SceneDrawEvent&>(MakeResetSceneDrawEvent(1)));
            gfx->m_Scenes[0].m_Scene2dEarly->setHiddenByScript(gfx->m_SceneIndex);
            gfx->m_Scenes[1].m_Scene2dEarly->setHiddenByScript(gfx->m_SceneIndex ^ 1);
            wp->settingTitleBackStep = TITLEBACK_STEP_WAIT_MENU;
            break;
        }
        case TITLEBACK_STEP_WAIT_MENU:
            if (!IsAnimPlaying(g_WinModel.m_Common)) {
                if (wld::WorkBlock* block = wp->workBlock) {
                    if (block->ptr != nullptr) {
                        operator delete(block->ptr);
                    }
                    block->ptr = nullptr;
                    block->lifetime = wld::WORK_BLOCK_FREE;
                    wp->workBlock = nullptr;
                    wp->rootStarted = false;
                }
                wp->settingTitleBackStep = TITLEBACK_STEP_LOAD;
            }
            break;
        case TITLEBACK_STEP_LOAD:
            wld::res::g_ResManager->load<wld::res::ResScript>("contents:/script/wld/fld/evt/evt_gameover.bin", false,
                                                           true);
            wp->settingTitleBackStep = TITLEBACK_STEP_WAIT_LOAD;
            break;
        case TITLEBACK_STEP_WAIT_LOAD:
            if (wld::res::g_ResManager->isLoaded()) {
                as::g_Manager->createNamedContext("gameover_to_title_from_menu", as::ScriptHandle(),
                                                  "void gameover::to_title_from_menu()",
                                                  0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
                wp->settingTitleBackStep = TITLEBACK_STEP_LEAVING;
            }
            break;
    }
    return 0;
}

/** Writes the settings page's texts as the pause menu opens. */
void winSettingSetup(WinWork* wp) {
    wp->settingCursor = 0;
    wp->settingState = WIN_SETTING_STATE_PAGE;
    Layer& page = g_WinModel.m_Menus[WIN_MENU_SETTING];
    page.setPartText("Lct_Vibe", "Txt_Btn", "MainMenuLog_Setting_Btn_Vibe");
    page.setPartText("Lct_Vibe", "Txt_Btn_Sdw", "MainMenuLog_Setting_Btn_Vibe");
    page.setPartText("Lct_Bright", "Txt_Btn", "MainMenuLog_Setting_Btn_Bright");
    page.setPartText("Lct_Bright", "Txt_Btn_Sdw", "MainMenuLog_Setting_Btn_Bright");
    page.setPartText("Lct_TitleBack", "Txt_Btn", "MainMenuLog_Setting_Btn_TitleBack");
    page.setPartText("Lct_TitleBack", "Txt_Btn_Sdw", "MainMenuLog_Setting_Btn_TitleBack");
    winSettingVibeTextSet(wp);
    page.setText("Txt_Bright_State", "MainMenuLog_Setting_State", pouch::g_PouchData->config.configBright, 0, 0, 0,
                     0);
}

/** Shows the settings page's cursor and explanation as its tab opens. */
void winSettingInit(WinWork* wp) {
    wp->settingState = WIN_SETTING_STATE_PAGE;
    Layer& page = g_WinModel.m_Menus[WIN_MENU_SETTING];
    page.playPartAnim("Lct_Vibe", "Btn_Common_Default", 0, false, false, false);
    page.playPartAnim("Lct_Bright", "Btn_Common_Default", 0, false, false, false);
    page.playPartAnim("Lct_TitleBack", "Btn_Common_Default", 0, false, false, false);
    page.playPartAnim(SettingLocator(wp->settingCursor), "Btn_Common_Select", 0, false, false, false);
    switch (wp->settingCursor) {
    case WIN_SETTING_VIBE:
        winExplainSet(wp, 0, "msg_menu_setting_vibe", "", "", -1);
        break;
    case WIN_SETTING_BRIGHT:
        winExplainSet(wp, 0, "msg_menu_setting_bright", "", "", -1);
        break;
    case WIN_SETTING_TITLEBACK:
        winExplainSet(wp, 0, "msg_menu_setting_titleback", "", "", -1);
        break;
    }
}

Explain::~Explain() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Asks the HUD manager to delete the window. */
void Explain::close() { m_Destroy = true; }

/** The stick bits of PouchData::stickTrigger that scroll the explanation up and down. */
const u32 EXPLAIN_SCROLL_UP = 0x100000;
const u32 EXPLAIN_SCROLL_DOWN = 0x200000;

Explain::Explain(Manager* manager) : Item(manager), m_Node(nullptr) {
    m_Node = g_SceneNodes->addNode("Explain");
    m_Layer.setup("Wdw_Explain", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

/** Builds the window's layout once it has loaded; true when that is done. */
bool Explain::prepare() {
    if (m_LayoutReady) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    m_Layer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, 100.0f)._v;
    m_InRequested = true;
    m_Layer.playAnim("Wdw_Explain_Scroll_Move", 0, false, false, false);
    m_InRequested = true;
    m_Layer.playAnim("Wdw_Explain_Scroll_Hide", 1, false, false, false);
    if (!m_Layer.m_Parts.empty()) {
        gfx::ModelAnim* anim = m_Layer.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr) {
            anim->m_Speed = 0.0f;
        }
    }
    static_cast<msg::TagProcessor*>(m_Layer.findUI("Txt_Explain")->m_TextPane.get()->m_Writer.get()->getTagProcessor())
        ->m_RubyScale = 0.5f;
    m_InRequested = false;
    m_LayoutReady = true;
    return true;
}

/** Sets the three texts by label, and the item they explain. */
void Explain::setTexts(const void* owner, const char* label, const char* label1, const char* label2) {
    m_Owner = owner;
    if (m_Texts[0] == std::string(label) && m_Texts[1] == label1 && m_Texts[2] == label2) {
        return;
    }
    m_Texts[0] = label;
    m_Texts[1] = std::string(label1);
    m_Texts[2] = std::string(label2);
    m_Line = 0;
    // The text's lines: one more than its line feeds, the tags skipped.
    const u16* text = msg::g_Manager->getText(label);
    s32 lines = 1;
    while (u16 c = *text) {
        if (c == '\n') {
            text++;
            lines++;
            continue;
        }
        if (c == LMS_CHAR_TAG) {
            text += (text[3] >> 1) + 4;
        } else {
            text++;
        }
        if (c == LMS_CHAR_TAG_END) {
            text += 2;
        }
    }
    m_LineCount = lines;
    if (lines >= 3) {
        if (!m_Scrollable) {
            m_Scrollable = true;
            if (m_HeldByMenu) {
                PlaySe("SE_SYS_Menu_MessageBar_On");
            }
            // FAKE: an empty asm hides the layer, so that the two calls that play a scroll animation are not merged.
            Layer* layer = &m_Layer;
            FAKE_VALUE(layer);
            layer->playAnim("Wdw_Explain_Scroll_In", 1, false, false, false);
        }
    } else {
        // FAKE: an empty asm: m_Scrollable is read in each branch, not once before them.
        FAKE_BARRIER();
        if (m_Scrollable) {
            m_Scrollable = false;
            // The closing sound plays without the test of m_HeldByMenu that the opening one has.
            PlaySe("SE_SYS_Menu_MessageBar_Off");
            m_Layer.playAnim("Wdw_Explain_Scroll_Out", 1, false, false, false);
        }
    }
}

/** Shows the texts set last in the window's parts. */
void Explain::updateTexts() {
    if (m_Layer.m_Parts.empty() || m_Texts[0].empty()) {
        return;
    }
    UI* ui = m_Layer.findUI("Txt_Explain");
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
    writer->resetCursor();
    writer->StartPrint();
    msg::CalcLabelLinesWidth(writer, m_Texts[0].c_str(), m_Line, 2, m_Texts[1].c_str(), m_Texts[2].c_str());
    writer->EndPrint();
    if (m_NeedBp < 0) {
        m_Layer.playAnim("Wdw_Explain_BP_Off", 3, false, false, false);
    } else {
        m_Layer.setText(std::string("Txt_Num_BP"), std::string("Wdw_Explain_NeedBP_Num"), m_NeedBp);
        m_Layer.playAnim("Wdw_Explain_BP_On", 3, false, false, false);
    }
    bool hands = m_Owner != nullptr && m_ShowHands;
    if (!hands) {
        m_Layer.playAnim("Wdw_Explain_Hands_Off", 4, false, false, false);
    } else {
        m_Layer.playAnim("Wdw_Explain_Hands_On", 4, false, false, false);
        m_Layer.setText("Txt_Hands_Num", "Wdw_Explain_Hands_Num",
                        pouch::g_PouchData->checkItem(static_cast<const wld::fld::item::ItemData*>(m_Owner)->id), 0, 0,
                        0, 0);
    }
    m_Layer.playAnim(m_ShowShine ? "Wdw_Explain_Shine_On" : "Wdw_Explain_Shine_Off", 5, false, false, false);
}

/** Takes the window out; one that the pause menu holds open only when bit 0 of `mode` is set. */
void Explain::out(s32 mode) {
    if (m_HeldByMenu) {
        // FAKE: an empty asm keeps this test and the next two branches.
        FAKE_BARRIER();
        if ((mode & 1) == 0) {
            return;
        }
    }
    m_HeldByMenu = false;
    // The window goes out only from its "in" animation (channel 2).
    // FAKE: the name comes from a function of ui.cpp, so that its "" is another string than the one here.
    const char* name = "";
    if (!m_Layer.m_Parts.empty()) {
        name = GetPartAnimNameOf(m_Layer.m_Model, 2);
    }
    if (std::string(name) == std::string("Wdw_Explain_In")) {
        m_Layer.playAnim("Wdw_Explain_Out", 2, false, false, false);
    }
    m_Shown = false;
}

/** The stick scrolls the text two lines at a time. */
inline void ScrollByStick(Explain* explain) {
    if (explain->m_ControlEnabled && explain->m_Shown) {
        u32 stick = pouch::g_PouchData->stickTrigger;
        if ((stick & EXPLAIN_SCROLL_UP) != 0) {
            if (explain->m_Line > 1) {
                snd::se::Play("", "SE_SYS_Menu_MessageBar_Up", snd::Fade(0.0f), 0.0f, 1.0f);
                explain->m_Line -= 2;
                explain->updateTexts();
            }
        } else if ((stick & EXPLAIN_SCROLL_DOWN) != 0 && explain->m_LineCount - explain->m_Line > 2) {
            snd::se::Play("", "SE_SYS_Menu_MessageBar_Down", snd::Fade(0.0f), 0.0f, 1.0f);
            explain->m_Line += 2;
            explain->updateTexts();
        }
    }
}

/** The sound of the scroll bar stopping: at either end, or short of it going down or up. */
inline void PlayScrollStopSe(s32 pos, s32 prevPos) {
    if (pos == 0) {
        snd::se::Play("", "SE_SYS_Menu_MessageBar_UpStop_L", snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (pos == 100) {
        snd::se::Play("", "SE_SYS_Menu_MessageBar_DownStop_L", snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (prevPos < pos) {
        snd::se::Play("", "SE_SYS_Menu_MessageBar_DownStop_S", snd::Fade(0.0f), 0.0f, 1.0f);
    } else {
        snd::se::Play("", "SE_SYS_Menu_MessageBar_UpStop_S", snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

/** Moves the text by the stick and points the scroll bar at the line shown, with its sounds. */
void Explain::updateScroll() {
    ScrollByStick(this);
    if (!m_Layer.m_Parts.empty()) {
        // Where the scroll bar points, in percent of the text.
        s32 pages = (m_LineCount + 1) / 2 - 1;
        s32 page = m_Line / 2;
        s32 target;
        if (m_LineCount >= 3) {
            target = pages == page ? 100 : (100 / pages) * page;
        } else {
            target = 0;
        }
        f32 prevFrame = m_ScrollFrame;
        f32 frames = m_ScrollFrames;
        s32 prevPos = m_ScrollPos;
        s32 pos = target;
        f32 next = 0.0f;
        f32 total = 0.0f;
        bool scrollStep = false;
        if (m_ScrollTo != target) {
            m_ScrollFrom = prevPos;
            m_ScrollFrames = 6.0f;
            m_ScrollTo = target;
            m_ScrollInterp = 4;
            next = 1.0f;
            total = 6.0f;
            scrollStep = true;
        } else if (prevFrame < frames) {
            next = prevFrame + 1.0f;
            total = frames;
            scrollStep = true;
        }
        if (scrollStep) {
            m_ScrollFrame = std::min(next, total);
            pos = static_cast<s32>(intplGetValue(m_ScrollInterp, static_cast<f32>(m_ScrollFrom),
                                                 static_cast<f32>(target), m_ScrollFrame, total));
        }
        m_ScrollPos = pos;
        if (prevFrame < frames && !(m_ScrollFrame < m_ScrollFrames)) {
            PlayScrollStopSe(pos, prevPos);
            pos = m_ScrollPos;
        }
        // The scroll bar's animation (channel 0) is held at frame `pos`.
        m_Layer.setAnimFrame(0, static_cast<f32>(pos));
    }
}

/** One frame of the window: the scroll of its text, then its layout. */
void Explain::update() {
    if (!prepare()) {
        return;
    }
    if (m_InRequested) {
        m_Layer.show();
        updateScroll();
        m_Layer.update();
    } else {
        m_Layer.hide();
        updateScroll();
        m_Layer.update();
    }
}

// ---- The pause menu's log pages: the crystal stars, the map, the tattle log and the badge and recipe lists.

/** The crystal stars, in the order of the star page. */
const char* const g_WinStoneItems[WIN_STONE_COUNT] = {
    "ITEM_KEY_DIAMOND_STAR", "ITEM_KEY_EMERALDSTAR", "ITEM_KEY_GOLD_STAR",   "ITEM_KEY_RUBYSTAR",
    "ITEM_KEY_SAPPHIRESTAR", "ITEM_KEY_GARNETSTAR",  "ITEM_KEY_CRYSTAL_STAR"};

/** The tattle data's enemies and their count. */
inline const MonosiriData* GetMonosiriEntries() {
    return static_cast<const MonosiriData*>(
        wld::btl::data::g_EnemyDataRes.getAs<wld::res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
}
/** The number of enemies in the tattle data. */
inline s32 GetMonosiriEntryCount() {
    return *static_cast<const s32*>(
        wld::btl::data::g_EnemyDataRes.getAs<wld::res::ResElf>()->getSymbol("wld::btl::data::s_DataNum"));
}
/** Whether the enemy of unit kind `kind` was tattled. */
inline bool IsMonosiriKnown(const char* kind) {
    char flag[128];
    std::sprintf(flag, "GSWF_BTL_MONOSIRI_UNITKIND_ENEMY_%s", kind);
    return pouch::g_Switch->getGswf(flag);
}
/** The item table. */
inline const wld::fld::item::ItemData* GetItemTable() {
    return static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
}
/** Whether the item called `id` was ever collected (its save flag). */
inline bool IsItemCollected(const char* id) {
    return wld::fld::item::IsCollected(as::string(id));
}
/** Whether item kind `kind` is one of the badges'. */
inline bool IsBadgeKind(s32 kind) {
    return static_cast<u32>(kind - wld::fld::item::ITEM_KIND_BADGE_JUMP) <
           wld::fld::item::ITEM_KIND_BADGE_OTHER - wld::fld::item::ITEM_KIND_BADGE_JUMP + 1;
}

/** Counts the crystal stars found as the pause menu opens. */
void winLogStarStoneMake(WinWork* wp) {
    wp->stoneCount = 0;
    wp->stoneCursor = 0;
    wp->stoneAngle = 0.0f;
    wp->stonePhase = 0.0f;
    for (s32 i = 0; i < WIN_STONE_COUNT; i++) {
        wp->stoneScales[i] = 1.0f;
        if (pouch::g_PouchData->checkItem(g_WinStoneItems[i]) != 0) {
            wp->stoneCount++;
        }
    }
}

/** The explanation of the crystal star at the front: its item's, or none when not found yet. */
inline void SetStoneExplain(WinWork* wp) {
    s32 stone = wp->stoneCursor;
    if (stone < wp->stoneCount) {
        const wld::fld::item::ItemData* item = wld::fld::data::GetItemData(g_WinStoneItems[stone]);
        if (item == nullptr) {
            return;
        }
        winExplainSet(wp, -1, item->contentsLabel, item->labelName, "", -1);
    } else {
        winExplainSet(wp, -1, "msg_menu_none_explain", "", "", -1);
    }
}

/** Opens the crystal star page on the star under the cursor. */
void winLogStarStoneStart(WinWork* wp) {
    wp->logState = WIN_LOG_STATE_STONE;
    wp->stoneAngle = static_cast<f32>(wp->stoneCursor) * 51.42857f;  // 360 degrees / 7 stars
    winLogStarStoneOpen(wp);
    winLogStarStonePlace(wp, wp->stoneAngle);
    wp->cursorPosZ = 360.0f;
    SetStoneExplain(wp);
    s32 stone = wp->stoneCursor;
    winLogStarStoneNameSet(wp, stone, pouch::g_PouchData->checkItem(g_WinStoneItems[stone]) != 0);
}

/** One frame of the crystal star page: left and right turn the stars, B closes it. */
s32 winLogStarStoneMain(WinWork* wp) {
    s32 prev = wp->stoneCursor;
    u32 trigger = wp->trigger;
    if ((trigger & WIN_KEY_B) != 0) {
        g_WinWork.flags |= WIN_CURSOR_HIDDEN;
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        snd::se::Play("", "SE_SYS_Menu_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
        wp->logState = WIN_LOG_STATE_CLOSING;
        winLogWindowOut(wp);
    } else if ((trigger & WIN_KEY_CLOSE) != 0) {
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        winLogWindowOut(wp);
        return -2;
    } else if ((trigger & WIN_KEY_A) != 0) {
        if (prev < wp->stoneCount) {
            wp->stoneScales[prev] = 0.0f;
            winLogStarStoneVoice(wp, prev);
        } else {
            snd::se::Play("", "SE_SYS_Menu_StarStone_Decide_NG", snd::Fade(0.0f), 0.0f, 1.0f);
        }
    } else if ((wp->stickRepeat & WIN_KEY_STICK_LEFT) != 0) {
        // Turns one star back, wrapping around the seven.
        s32 next = prev - 1;
        while (next < 0) {
            next += WIN_STONE_COUNT;
        }
        wp->stoneCursor = next;
        snd::se::Play("", "SE_SYS_Menu_StarStone_Ring_Turn", snd::Fade(0.0f), 0.0f, 1.0f);
    } else if ((wp->stickRepeat & WIN_KEY_STICK_RIGHT) != 0) {
        s32 next = prev + 1;
        while (next >= WIN_STONE_COUNT) {
            next -= WIN_STONE_COUNT;
        }
        wp->stoneCursor = next;
        snd::se::Play("", "SE_SYS_Menu_StarStone_Ring_Turn", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    if (prev != wp->stoneCursor) {
        SetStoneExplain(wp);
        s32 stone = wp->stoneCursor;
        winLogStarStoneNameSet(wp, stone, pouch::g_PouchData->checkItem(g_WinStoneItems[stone]) != 0);
    }
    winLogStarStoneCursorUpdate(wp);
    return 0;
}

/** Hides what hangs on locator `name` of `layer`; the map page hides its scroll arrows with it. */
// FAKE: noinline: the original calls it as a function from winLogMapMain.
__attribute__((noinline)) void winLogMapHideLocator(Layer* layer, const std::string& name) {
    gfx::lct::Locator* locator = layer->findLocator(name.c_str());
    if (locator != nullptr) {
        if (!locator->m_IsEnabled) {
            locator->m_IsEnabled = true;
        }
        locator->m_IsVisible = false;
    }
}

/** Hides the map page's layouts as the log closes. */
void winLogMapExit(WinWork* wp) {
    g_WinModel.m_LogMap.hideOutOfLine();
    g_WinModel.m_LogMapWorld.hideOutOfLine();
    wp->logEntries.clear();
    g_WinModel.m_LogMapMarioChr.hideOutOfLine();
    g_Manager->m_Explain->m_Layer.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 130.0f, 0.0f};
}

/** Whether every enemy has been tattled. */
bool IsCompleteMonosiri() {
    for (s32 i = 0; i < GetMonosiriEntryCount(); i++) {
        const MonosiriData& entry = GetMonosiriEntries()[i];
        if (entry.logText != nullptr && !IsMonosiriKnown(entry.kind)) {
            return false;
        }
    }
    return true;
}


/** The tattle log's cursor sound: a pencil stroke, or the refusal when the cursor cannot move. */
void winLogEnemyCursorSe(bool ok) {
    if (ok) {
        snd::se::Play("", "SE_SYS_Menu_Pencil_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
    } else {
        snd::se::Play("", "SE_SYS_Menu_Pencil_Cursor_NG", snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

/**
 * The badge or recipe list's cursor a row down from `cursor` of `count` (seven to a row); from the last row
 * it goes to the first only when `wrap`. Plays the cursor sound when it moves.
 */
s32 winLogListCursorDown(s32 cursor, s32 count, bool wrap) {
    s32 next = cursor + 7;
    if (count <= next) {
        next = count - 1;
        s32 rowStart = (next / 7) * 7;
        if (rowStart <= cursor) {
            next = (cursor + 7) % (rowStart + 7);
        }
    }
    s32 result = wrap ? next : cursor;
    if (cursor <= next) {
        result = next;
    }
    if (result != cursor) {
        PlaySe("SE_SYS_Menu_Cursor_S");
    }
    return result;
}

/** Opens the sort window over the badge (`list` 0) or recipe (1) list. */
void winLogListSortOpen(WinWork* wp, s32 list) {
    s32 kind;
    if (list == 0) {
        kind = WIN_SORT_KIND_LOG_BADGE;
    } else if (list == 1) {
        kind = WIN_SORT_KIND_LOG_FOOD;
    } else {
        return;
    }
    winSortEntry(wp, kind, -310.0f, 150.0f);
    wp->logMenu = wp->logState;
    wp->logState = WIN_LOG_STATE_LIST_SORT;
    winLogListCursorAnim(wp, list, -1);
}

/** Whether item `item` is a badge of the log's list: the gold emblem only once collected. */
bool winLogBadgeIsListed(const wld::fld::item::ItemData* item) {
    if (!IsBadgeKind(item->kind) || item->kindOrder < 0) {
        return false;
    }
    if (strcmp(item->id, "ITEM_BADGE_SUPER_EMBLEM_GOLD") == 0 && !IsItemCollected(item->id)) {
        return false;
    }
    return true;
}

/** Whether every badge has been collected. */
bool IsCompleteBadge() {
    const wld::fld::item::ItemData* items = GetItemTable();
    // Every badge up to the table's end must be collected. `last` is the index of the table's last entry; an
    // empty table has none.
    size_t last = -1;
    bool more = false;
    if (items != nullptr && items[0].id != nullptr) {
        do {
            last++;
        } while (items[last + 1].id != nullptr);
        more = true;
    }
    size_t i = 0;
    while (more) {
        const wld::fld::item::ItemData* item = &GetItemTable()[i];
        if (item != nullptr && IsBadgeKind(item->kind) && item->kindOrder >= 0 &&
            !(strcmp(item->id, "ITEM_BADGE_SUPER_EMBLEM_GOLD") == 0 && !IsItemCollected(item->id)) &&
            !IsItemCollected(item->id)) {
            break;
        }
        more = i++ < last;
    }
    return !more;
}

/** Whether every dish has been cooked (or found) at least once. */
bool IsCompleteCooking() {
    const wld::fld::item::ItemData* items = GetItemTable();
    // `last` is the index of the table's last entry; an empty table has none.
    size_t last = -1;
    bool more = false;
    if (items != nullptr && items[0].id != nullptr) {
        do {
            last++;
        } while (items[last + 1].id != nullptr);
        more = true;
    }
    size_t i = 0;
    while (more) {
        const wld::fld::item::ItemData* item = &GetItemTable()[i];
        if (item != nullptr && item->kind == wld::fld::item::ITEM_KIND_USE_COOK && !IsItemCollected(item->id)) {
            break;
        }
        more = i++ < last;
    }
    return !more;
}

/** Selects unit `row` of the log list (`list` 0 badges, 1 recipes), whose selected unit was `*selected`. */
inline void LogListSelectUnit(s32 list, u32 row) {
    s32& selected = list == 0 ? g_WinWork.logBadgeView.selected : g_WinWork.logFoodView.selected;
    u32 prev = static_cast<u32>(selected);
    if (row >= WIN_LOG_LIST_UNIT_COUNT) {
        if (!(prev >= WIN_LOG_LIST_UNIT_COUNT)) {
            g_WinModel.m_LogListUnits[prev].playAnim("Unit_List_Icon_Default", 2, false, false, false);
        }
    } else {
        if (prev < WIN_LOG_LIST_UNIT_COUNT) {
            g_WinModel.m_LogListUnits[prev].playAnim("Unit_List_Icon_Default", 2, false, false, false);
        }
        g_WinModel.m_LogListUnits[row].playAnim("Unit_List_Icon_Select", 2, false, false, false);
    }
    selected = row;
}

/** Opens the log's badge list. */
void winLogBadgeListOpen(WinWork* wp) {
    wp->logState = WIN_LOG_STATE_BADGE;
    winLogListPreviewSet(wp, 0, 7);
    LogListSelectUnit(0, wp->logBadgeView.cursor - wp->logBadgeView.top * 7 + 7);
    winLogListPreviewShow(wp, wp->logBadgeIds[wp->logBadgeView.cursor]);
    winLogListUnitsUpdate(wp, 0, wp->logBadgeView.top, 7);
    winLogListScrollBar(wp, wp->logBadgeView.topPrev, (wp->logBadgeCount - 1) / 7 + 1, 3);
}

/** Opens the log's recipe list. */
void winLogFoodListOpen(WinWork* wp) {
    wp->logState = WIN_LOG_STATE_FOOD;
    winLogListPreviewSet(wp, 1, 7);
    LogListSelectUnit(1, wp->logFoodView.cursor - wp->logFoodView.top * 7 + 7);
    winLogListPreviewShow(wp, wp->logFoodIds[wp->logFoodView.cursor]);
    winLogListUnitsUpdate(wp, 1, wp->logFoodView.top, 7);
    winLogListScrollBar(wp, wp->logFoodView.topPrev, (wp->logFoodCount - 1) / 7 + 1, 3);
}

/** Shows the page of the badge list the cursor is on, with its scroll bar. */
// FAKE: noinline: the original calls it as a function from winLogListUpdate.
__attribute__((noinline)) void winLogBadgeListUpdate(WinWork* wp) {
    winLogListUnitsUpdate(wp, 0, wp->logBadgeView.top, 7);
    winLogListScrollBar(wp, wp->logBadgeView.top, (wp->logBadgeCount - 1) / 7 + 1, 3);
}

/** Shows the page of the recipe list the cursor is on, with its scroll bar. */
// FAKE: noinline: the original calls it as a function from winLogListUpdate.
__attribute__((noinline)) void winLogFoodListUpdate(WinWork* wp) {
    winLogListUnitsUpdate(wp, 1, wp->logFoodView.top, 7);
    winLogListScrollBar(wp, wp->logFoodView.top, (wp->logFoodCount - 1) / 7 + 1, 3);
}

/**
 * Fills and sorts the log's badge and recipe lists as the pause menu opens, their cursors at the top. Returns
 * whether any dish has been collected, without which the recipe page can't be opened.
 */
bool winLogFoodEnabled(WinWork* wp) {
    wp->logBadgeCount = 0;
    wp->sortTypes[WIN_SORT_KIND_LOG_BADGE] = 2;  // the second button, by kind
    wp->sortTypes[WIN_SORT_KIND_LOG_FOOD] = 2;
    wp->logFoodCount = 0;
    bool anyRecipe = false;
    const wld::fld::item::ItemData* items = GetItemTable();
    // `last` is the index of the table's last entry; an empty table has none.
    size_t last = -1;
    bool more = false;
    if (items != nullptr && items[0].id != nullptr) {
        do {
            last++;
        } while (items[last + 1].id != nullptr);
        more = true;
    }
    size_t id = 0;
    while (more) {
        const wld::fld::item::ItemData* item = &GetItemTable()[id];
        if (item != nullptr && item->kindOrder >= 0 &&
            !(strcmp(item->id, "ITEM_BADGE_SUPER_EMBLEM_GOLD") == 0 && !IsItemCollected(item->id))) {
            if (IsBadgeKind(item->kind)) {
                wp->logBadgeIds[wp->logBadgeCount++] = static_cast<s16>(id);
            } else if (item->kind == wld::fld::item::ITEM_KIND_USE_COOK) {
                anyRecipe = IsItemCollected(item->id) || anyRecipe;
                wp->logFoodIds[wp->logFoodCount++] = static_cast<s16>(id);
            }
        }
        more = id++ < last;
    }
    qqsort(wp->logBadgeIds, wp->logBadgeCount, sizeof(wp->logBadgeIds[0]), winCompKindItem);
    qqsort(wp->logFoodIds, wp->logFoodCount, sizeof(wp->logFoodIds[0]), winCompKindItem2);
    std::memset(&wp->logBadgeView, 0, sizeof(wp->logBadgeView));
    std::memset(&wp->logFoodView, 0, sizeof(wp->logFoodView));
    return anyRecipe;
}

/** Shows or hides the arrow on locator `name` of the map page, which points to a part left off the screen. */
static inline void SetMapArrow(Layer& map, const std::string& name, bool show) {
    gfx::lct::Locator* locator = map.findLocator(name.c_str());
    if (locator == nullptr) {
        return;
    }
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

/** Moves the map to `pos`, kept inside its edges, and shows the arrows towards the parts off the screen. */
void winLogMapScrollSet(WinWork* wp, const math::Vec3& pos) {
    // The overshoot of `pos` past the map's edge (830 across, 380 up and 180 down).
    bool zoomed = wp->logMapZoomed;
    math::Vec3 scroll = wp->logMapScroll;
    math::Vec3 target = pos;
    math::Vec3 over = math::Vec3Static::Zero();
    if (target.get_x() > 830.0f) {
        over.set_x(target.get_x() - 830.0f);
    } else if (target.get_x() < -830.0f) {
        over.set_x(target.get_x() + 830.0f);
    }
    if (target.get_y() > 380.0f) {
        over.set_y(target.get_y() - 380.0f);
    } else if (target.get_y() < -180.0f) {
        over.set_y(target.get_y() + 180.0f);
    }
    math::Vec3 from = target - over;
    if (zoomed) {
        scroll -= over;
        // The zoomed map scrolls 420 across and 500 up and down at most.
        math::Vec3 clamp = math::Vec3Static::Zero();
        if (scroll.get_x() > 420.0f) {
            clamp.set_x(scroll.get_x() - 420.0f);
        } else if (scroll.get_x() < -420.0f) {
            clamp.set_x(scroll.get_x() + 420.0f);
        }
        if (scroll.get_y() > 500.0f) {
            clamp.set_y(scroll.get_y() - 500.0f);
        } else if (scroll.get_y() < -500.0f) {
            clamp.set_y(scroll.get_y() + 500.0f);
        }
        scroll -= clamp;
        Layer& map = g_WinModel.m_LogMap;
        f32 y = scroll.get_y();
        f32 x = scroll.get_x();
        SetMapArrow(map, "Arrow_Up", y > -500.0f);
        SetMapArrow(map, "Arrow_Down", y < 500.0f);
        SetMapArrow(map, "Arrow_Right", x > -420.0f);
        SetMapArrow(map, "Arrow_Left", x < 420.0f);
    }
    wp->logMapScroll = scroll;
    wp->logMapZoomFrom = from;
}

/** One frame of the map's zoom in or out. */
s32 winLogMapZoomMain(WinWork* wp) {
    math::Vec3 from = wp->logMapZoomFrom;
    math::Vec3 to = wp->logMapZoomTo;
    bool zoomed = wp->logMapZoomed;
    f32 curve = math::bezier::Curve(wp->logMapZoomTime, 1.0f,
                                    math::bezier::EasingParam(math::bezier::CurveType_Quintic,
                                                              math::bezier::EaseType_EaseOut));
    f32 ease = zoomed ? curve : 1.0f - curve;
    // FAKE: the annotation hides `wp`, so that logMapScroll is read again below when the zoom has ended.
    math::Vec3 scroll =
        reinterpret_cast<WinWork*>(__builtin_annotation(reinterpret_cast<uintptr_t>(wp), "fake"))->logMapScroll;
    f32 dt = pouch::g_PouchData->fieldTimeStep * 0.05f;
    wp->logMapZoomTime = wp->logMapZoomTime + dt;
    math::Vec3 center;
    f32 scale;
    if (wp->logMapZoomTime >= 1.0f) {
        wp->logMapState = WIN_LOG_MAP_STATE_MOVE;
        wp->logMapZooming = false;
        scale = zoomed ? 1.0f : 0.4f;
        if (zoomed) {
            scroll = wp->logMapScroll;
        } else {
            scroll = math::Vec3Static::Zero();
        }
        center = wp->logMapZoomTo;
        wp->logMapZoomFrom = wp->logMapZoomTo;
        winLogMapScrollSet(wp, wp->logMapZoomFrom);
    } else {
        center = from + (to - from) * curve;
        scale = ease * 0.6f + 0.4f;
        scroll *= ease;
    }
    gfx::lct::Locator* zoom = g_WinModel.m_LogMapWorld.findLocator("Lct_Zoom");
    if (zoom != nullptr) {
        zoom->m_Scale->setX(scale);
        zoom->m_Scale->setY(scale);
    }
    if (g_WinModel.m_LogMapWorld.m_Model != nullptr) {
        g_WinModel.m_LogMapWorld.m_Model->m_Translate = scroll._v;
    }
    winCursorPosSet(wp, center);
    return 0;
}

/** Whether the layout's own animation on channel `channel` has ended, or there is none. */
// FAKE: this helper and the next two are not known from the original, which has their code in place.
static inline bool IsLayerAnimEnd(Layer& layer, s32 channel) {
    if (layer.m_Parts.empty()) {
        return true;
    }
    gfx::ModelAnim* anim = layer.m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
    if (anim == nullptr) {
        return true;
    }
    return anim->isEnd();
}

/** How many percent of the star pieces of area `area` are found, -100 when it has none. */
static inline s32 GetStarpiecePercent(const std::string& area) {
    s32 index = wld::fld::data::GetAreaIndex(area);
    s32 total = wld::fld::data::GetStarpieceCount(index);
    if (total == 0) {
        return -100;
    }
    s32 got = wld::fld::data::GetStarpieceGotCount(index);
    if (got == 0) {
        return 0;
    }
    return static_cast<s32>(static_cast<f32>(got) / static_cast<f32>(total) * 100.0f);
}
/** How many percent of the shine sprites of area `area` are found, -100 when it has none. */
static inline s32 GetShinePercent(const std::string& area) {
    s32 index = wld::fld::data::GetAreaIndex(area);
    s32 total = wld::fld::data::GetShineCount(index);
    if (total == 0) {
        return -100;
    }
    s32 got = wld::fld::data::GetShineGotCount(index);
    if (got == 0) {
        return 0;
    }
    return static_cast<s32>(static_cast<f32>(got) / static_cast<f32>(total) * 100.0f);
}

/** Gives `to` the x and y of `from`. */
inline void SetXY(math::Vec3& to, const math::Vec3& from) {
    to._v = vcombine_f32(vget_low_f32(from._v), vget_high_f32(to._v));
}

/** One frame of the map page: moves the cursor, scrolls and zooms the map and shows the place's name. */
s32 winLogMapMain(WinWork* wp) {
    bool zoomed = wp->logMapZoomed;
    u32 trigger = wp->trigger;

    if ((trigger & WIN_KEY_B) != 0) {
        wp->cursorPosZ = 160.0f;
        g_WinWork.flags |= WIN_CURSOR_HIDDEN;
        g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
        PlaySe("SE_SYS_Menu_Record_Window_Out");
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        snd::se::Play("", "SE_SYS_Menu_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
        wp->logState = WIN_LOG_STATE_CLOSING;
    } else if ((trigger & WIN_KEY_CLOSE) != 0) {
        g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
        PlaySe("SE_SYS_Menu_Record_Window_Out");
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        return -2;
    } else if ((trigger & WIN_KEY_Y) != 0) {
        // The Y button: starts zooming in or out.
        wp->logMapZoomed = zoomed ^ 1;
        wp->logMapState = WIN_LOG_MAP_STATE_ZOOM;
        wp->logMapZoomTime = 0.0f;
        math::Vec3 from = wp->logMapZoomFrom;
        math::Vec3 scroll = wp->logMapScroll;
        gfx::lct::Locator* mapLct = g_WinModel.m_LogMap.findLocator("Lct_Map");
        math::Vec3 mapPos = mapLct != nullptr ? mapLct->m_WorldPos : nn::util::Vector3f::ConstantZero;
        if (wp->logMapZoomed) {
            math::Vec3 diff = -from + mapPos;
            math::Vec3 scaled = diff * 2.5f - diff;
            SetXY(scroll, scaled);
            math::Vec3 over = math::Vec3Static::Zero();
            if (scroll.get_x() > 420.0f) {
                over.set_x(scroll.get_x() - 420.0f);
            } else if (scroll.get_x() < -420.0f) {
                over.set_x(scroll.get_x() + 420.0f);
            }
            if (scroll.get_y() > 500.0f) {
                over.set_y(scroll.get_y() - 500.0f);
            } else if (scroll.get_y() < -500.0f) {
                over.set_y(scroll.get_y() + 500.0f);
            }
            scroll -= over;
            from -= over;
            wp->logMapScroll = scroll;
            snd::se::Play("", "SE_SYS_Menu_Map_ZoomIn", snd::Fade(0.0f), 0.0f, 1.0f);
        } else {
            from -= scroll;
            from *= 0.4f;
            math::Vec3 scaled = (mapPos * 2.5f - mapPos) * 0.4f;
            SetXY(from, from + scaled);
            winLogMapHideLocator(&g_WinModel.m_LogMap, "Arrow_Up");
            winLogMapHideLocator(&g_WinModel.m_LogMap, "Arrow_Down");
            winLogMapHideLocator(&g_WinModel.m_LogMap, "Arrow_Right");
            winLogMapHideLocator(&g_WinModel.m_LogMap, "Arrow_Left");
            snd::se::Play("", "SE_SYS_Menu_Map_ZoomOut", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        math::Vec3 over = math::Vec3Static::Zero();
        if (from.get_x() > 830.0f) {
            over.set_x(from.get_x() - 830.0f);
        } else if (from.get_x() < -830.0f) {
            over.set_x(from.get_x() + 830.0f);
        }
        if (from.get_y() > 380.0f) {
            over.set_y(from.get_y() - 380.0f);
        } else if (from.get_y() < -180.0f) {
            over.set_y(from.get_y() + 180.0f);
        }
        wp->logMapZoomTo = from - over;
        g_WinModel.m_LogMap.playPartAnim("Lct_Zoom", "Info_Zoom_Push", 0, true, false, false);
        goto end;
    }

    if (!wp->logMapOpen) {
        math::Vec3 from = wp->logMapZoomFrom;
        s8 stickX = pouch::g_PouchData->stickX[0];
        s8 stickY = pouch::g_PouchData->stickY[0];
        if (stickX != 0 || stickY != 0) {
            math::Vec3 move = math::Vec3Static::Zero();
            move.set_x(stickX);
            move.set_y(stickY);
            from += move * 0.3f;
            winLogMapScrollSet(wp, from);
            wp->logMapZooming = true;
        } else if (wp->logMapZooming) {
            // Drifts to the nearest place.
            math::Vec3 center = wp->logMapZoomFrom;
            const wld::fld::data::UIMapData* best = nullptr;
            f32 bestDist = -1.0f;
            for (size_t i = 0; i < wp->logEntries.size(); i++) {
                gfx::lct::Locator* lct = g_WinModel.m_LogMapWorld.findLocator(wp->logEntries[i].locator);
                const nn::util::Vector3f& pos = lct != nullptr ? lct->m_WorldPos : nn::util::Vector3f::ConstantZero;
                f32 dist = (math::Vec3(pos) - center).XY_Length();
                if (std::isnan(dist)) {
                    dist = 0.0f;
                }
                // FAKE: branch weights, here and in the loop below: they put the code in the original's order.
                if (__builtin_expect_with_probability(dist < 100.0f, 1, 0.6) &&
                    (__builtin_expect_with_probability(best == nullptr, 1, 0.3) ||
                     __builtin_expect_with_probability(!(bestDist >= 0.0f), 1, 0.3) || dist < bestDist)) {
                    // FAKE: three empty asms: they do nothing, but the compiler then stores its values as the original
                    // does.
                    bestDist = dist;
                    FAKE_VALUE_FP(bestDist);
                    FAKE_VALUE_FP(bestDist);
                    FAKE_VALUE_FP(bestDist);
                    best = &wp->logEntries.at(i);
                }
            }
            if (best != nullptr) {
                gfx::lct::Locator* lct = g_WinModel.m_LogMapWorld.findLocator(best->locator);
                const nn::util::Vector3f& pos = lct != nullptr ? lct->m_WorldPos : nn::util::Vector3f::ConstantZero;
                math::Vec3 move = math::Vec3(pos) - from;
                move.set_x(std::fmin(std::fmax(move.get_x(), -20.0f), 20.0f));
                move.set_y(std::fmin(std::fmax(move.get_y(), -20.0f), 20.0f));
                from += move;
                winLogMapScrollSet(wp, from);
            }
        }
    }

    for (size_t i = 0; i < wp->logEntries.size(); i++) {
        g_WinModel.m_LogMapWorld.playPartAnim(wp->logEntries[i].locator, "Map_Place_Default", 0, false, false, false);
    }

    if (!g_WinModel.m_LogWindow.m_Parts.empty() && IsLayerAnimEnd(g_WinModel.m_LogWindow, 0)) {
        wp->logMapOpen = false;
        math::Vec3 center = wp->logMapZoomFrom;
        s32 bestIndex = wp->logMapCursor;
        const wld::fld::data::UIMapData* best = nullptr;
        f32 bestDist = -1.0f;
        for (size_t i = 0; i < wp->logEntries.size(); i++) {
            gfx::lct::Locator* lct = g_WinModel.m_LogMapWorld.findLocator(wp->logEntries[i].locator);
            const nn::util::Vector3f& pos = lct != nullptr ? lct->m_WorldPos : nn::util::Vector3f::ConstantZero;
            f32 dist = (math::Vec3(pos) - center).XY_Length();
            if (std::isnan(dist)) {
                dist = 0.0f;
            }
            // FAKE: branch weights: they put the code in the original's order.
            if (__builtin_expect_with_probability(dist < 50.0f, 1, 0.6) &&
                (__builtin_expect_with_probability(best == nullptr, 1, 0.3) ||
                 __builtin_expect_with_probability(!(bestDist >= 0.0f), 1, 0.3) || dist < bestDist)) {
                best = &wp->logEntries.at(i);
                bestDist = dist;
                bestIndex = static_cast<s32>(i);
            }
        }

        if (best != nullptr) {
            if (wp->logMapCursor != bestIndex) {
                if (wp->logMapCursor != -1) {
                    snd::se::Play("", "SE_SYS_Menu_Map_Point", snd::Fade(0.0f), 0.0f, 1.0f);
                }
                wp->logMapCursor = bestIndex;
            }
            g_WinModel.m_LogMapWorld.playPartAnim(best->locator, "Map_Place_Select", 0, false, false, false);
            if (wp->logMapPlateState == WIN_LOG_MAP_PLATE_OUT || wp->logMapPlateState == WIN_LOG_MAP_PLATE_GOING_OUT) {
                snd::se::Play("", "SE_SYS_Menu_Map_Plate_Up", snd::Fade(0.0f), 0.0f, 1.0f);
                g_WinModel.m_LogMap.playAnim("MainMenu_Log_Map_BaseKey_In", 1, false, false, false);
                wp->logMapPlateState = WIN_LOG_MAP_PLATE_COMING_IN;
            } else if (wp->logMapPlateState == WIN_LOG_MAP_PLATE_COMING_IN && IsLayerAnimEnd(g_WinModel.m_LogMap, 1)) {
                snd::se::Play("", "SE_SYS_Menu_Map_Plate_UpStop", snd::Fade(0.0f), 0.0f, 1.0f);
                wp->logMapPlateState = WIN_LOG_MAP_PLATE_IN;
            }

            // The place's title and explanation.
            const char* const* texts = best->texts;
            // Two places stay unnamed while the story has only just opened them.
            // FAKE: CompareNo never reads its object, and the original passes none.
            const pouch::GswEvent* event;
            s32 openCount = pouch::g_Switch->getGsw("GSW_LOG_MAP_OPEN");
            s32 order = 0;
            {
                std::string area(best->name);
                if (openCount == 9 ? area == "hou" : openCount == 24 && area == "aji") {
                    const char* place = openCount == 9 ? "STG2_05" : "STG7_08";
                    order = event->CompareNo(as::string(place).c_str());
                }
            }
            if (order == -1) {
                g_WinModel.m_LogMap.setText("Txt_Placename", "MainMenuLog_Map_Title_unknown");
                winExplainSet(wp, 0, "msg_menu_none_explain", "", "", -1);
            } else {
                g_WinModel.m_LogMap.setText("Txt_Placename", texts[0]);
                winExplainSet(wp, 0, texts[1], texts[0], "", -1);
            }

            s32 starpieces = GetStarpiecePercent(best->name);
            if (starpieces >= 0) {
                g_WinModel.m_LogMap.setText("Txt_StarPiece_Percent", "MainMenuLog_Map_Num_00", starpieces, 0, 0, 0, 0);
                g_WinModel.m_LogMap.setText("Txt_StarPiece_Percent_Sdw", "MainMenuLog_Map_Num_00", starpieces, 0, 0, 0,
                                            0);
            } else {
                g_WinModel.m_LogMap.setText("Txt_StarPiece_Percent", "MainMenuLog_Map_Unopen");
                g_WinModel.m_LogMap.setText("Txt_StarPiece_Percent_Sdw", "MainMenuLog_Map_Unopen");
            }
            s32 shines = GetShinePercent(best->name);
            if (shines >= 0) {
                g_WinModel.m_LogMap.setText("Txt_Shine_Percent", "MainMenuLog_Map_Num_00", shines, 0, 0, 0, 0);
                g_WinModel.m_LogMap.setText("Txt_Shine_Percent_Sdw", "MainMenuLog_Map_Num_00", shines, 0, 0, 0, 0);
            } else {
                g_WinModel.m_LogMap.setText("Txt_Shine_Percent", "MainMenuLog_Map_Unopen");
                g_WinModel.m_LogMap.setText("Txt_Shine_Percent_Sdw", "MainMenuLog_Map_Unopen");
            }
        } else {
            wp->logMapCursor = -999;
            if (wp->logMapPlateState == WIN_LOG_MAP_PLATE_COMING_IN || wp->logMapPlateState == WIN_LOG_MAP_PLATE_IN) {
                snd::se::Play("", "SE_SYS_Menu_Map_Plate_Down", snd::Fade(0.0f), 0.0f, 1.0f);
                g_WinModel.m_LogMap.playAnim("MainMenu_Log_Map_BaseKey_Out", 1, false, false, false);
                wp->logMapPlateState = WIN_LOG_MAP_PLATE_GOING_OUT;
            } else if (wp->logMapPlateState == WIN_LOG_MAP_PLATE_GOING_OUT && IsLayerAnimEnd(g_WinModel.m_LogMap, 1)) {
                snd::se::Play("", "SE_SYS_Menu_Map_Plate_DownStop", snd::Fade(0.0f), 0.0f, 1.0f);
                wp->logMapPlateState = WIN_LOG_MAP_PLATE_OUT;
            }
            winExplainSet(wp, 0, wp->logTexts[0].text.c_str(), "", "", -1);
        }
    } else if (wp->logMapOpen) {
        // Starts over the place the player is at.
        s32 area = wld::fld::data::GetCurrentAreaIndex();
        const wld::res::ResElf* elf = g_Wld->m_UiData.getAs<wld::res::ResElf>();
        const wld::fld::data::UIMapData* mapData =
            elf->m_File != nullptr
                ? static_cast<const wld::fld::data::UIMapData*>(elf->getSymbol("wld::fld::data::s_UIMapData"))
                : nullptr;
        if (mapData != nullptr) {
            if (area == wld::fld::data::AREA_NUM) {
                area = 0;
            }
            gfx::lct::Locator* lct = g_WinModel.m_LogMapWorld.findLocator(mapData[area].locator);
            math::Vec3 pos = lct != nullptr ? lct->m_WorldPos : nn::util::Vector3f::ConstantZero;
            gfx::lct::Locator* exportLct = g_WinModel.m_LogMapWorld.findLocator("Export");
            math::Vec3 scroll =
                pos - math::Vec3(exportLct != nullptr ? exportLct->m_WorldPos : nn::util::Vector3f::ConstantZero);
            math::Vec3 over = math::Vec3Static::Zero();
            if (scroll.get_x() > 420.0f) {
                over.set_x(scroll.get_x() - 420.0f);
            } else if (scroll.get_x() < -420.0f) {
                over.set_x(scroll.get_x() + 420.0f);
            }
            if (scroll.get_y() > 500.0f) {
                over.set_y(scroll.get_y() - 500.0f);
            } else if (scroll.get_y() < -500.0f) {
                over.set_y(scroll.get_y() + 500.0f);
            }
            wp->logMapScroll = (-(scroll - over)).XY();
            wp->logMapZoomFrom = pos.XY();
        }
    }

    winCursorPosSet(wp, wp->logMapZoomFrom);
    if (zoomed && g_WinModel.m_LogMapWorld.m_Model != nullptr) {
        reinterpret_cast<nn::util::Vector3fType&>(g_WinModel.m_LogMapWorld.m_Model->m_Translate) = wp->logMapScroll;
        return 0;
    }
end:
    // FAKE: an empty asm keeps the shared `return 0` a block of its own.
    FAKE_BARRIER();
    return 0;
}

namespace {

/** Hides the scroll arrow on locator `name` until the map can scroll that way. */
inline void ResetArrow(Layer* layer, const std::string& name) {
    if (gfx::lct::Locator* locator = layer->findLocator(name.c_str())) {
        locator->m_IsVisible = false;
        locator->m_IsEnabled = true;
    }
}

/** How many badges `id` Mario has on. */
inline s32 CountEquippedBadges(const char* id) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 count = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch->equipBadges[i] == id) {
            count++;
        }
    }
    return count;
}

}  // namespace

/**
 * Opens the map page: lists the places the story has opened, shows the crystal stars found so far on the map and
 * puts Mario, in the clothes of his emblem badge, on the area he is in.
 */
void winLogMapOpen(WinWork* wp) {
    wp->logMapPlateState = WIN_LOG_MAP_PLATE_OUT;
    wp->logMapState = WIN_LOG_MAP_STATE_MOVE;
    wp->logState = WIN_LOG_STATE_MAP;
    wp->logMapOpen = true;
    wp->logMapScroll = math::Vec3Static::Zero();
    wp->logMapZoomFrom = math::Vec3Static::Zero();
    // FAKE: the zero is read after the flags are set.
    const math::Vec3& zero = math::Vec3Static::Zero();
    wp->logMapZoomed = true;
    wp->logMapZooming = true;
    wp->logMapCursor = -1;
    wp->logMapZoomTo = zero;

    winLogPagesHide(wp);
    g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_In", 0, false, false, false);
    PlaySe("SE_SYS_Menu_Record_Window_In");

    g_WinModel.m_LogMap.show();
    if (g_WinModel.m_LogMap.m_Model != nullptr) {
        g_WinModel.m_LogMap.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 121.0f, 0.0f};
    }

    ResetArrow(&g_WinModel.m_LogMap, "Arrow_Up");
    ResetArrow(&g_WinModel.m_LogMap, "Arrow_Down");
    ResetArrow(&g_WinModel.m_LogMap, "Arrow_Left");
    ResetArrow(&g_WinModel.m_LogMap, "Arrow_Right");
    g_WinModel.m_LogMap.playAnim("MainMenu_Log_Map_Arrows", 0, false, false, false);
    g_WinModel.m_LogMap.playAnim("MainMenu_Log_Map_BaseKey_Out", 1, true, true, false);

    g_WinModel.m_LogMapWorld.show();
    if (gfx::lct::Locator* lct = g_WinModel.m_LogMapWorld.findLocator("Lct_Zoom")) {
        lct->m_IsEnabled = true;
        lct->m_Scale->setX(1.0f);
        lct->m_Scale->setY(1.0f);
    }
    g_WinModel.m_LogMapWorld.playAnim("Map_World_Open_Map", 0, false, false, false);
    g_WinModel.m_LogMapWorld.playAnim("Map_World_Open_Stage", 1, false, false, false);
    g_WinModel.m_LogMapWorld.playAnim("Map_World_Open_StarStone", 2, false, false, false);

    for (s32 ch = 0; ch < 3; ch++) {
        g_WinModel.m_LogMapWorld.setAnimSpeed(ch, 0.0f);
    }

    s32 openCount = pouch::g_Switch->getGsw("GSW_LOG_MAP_OPEN");
    bool skipMri = false;
    // FAKE: CompareNo works on the global pouch and never reads its object, and the original passes none.
    const pouch::GswEvent* event;
    if (openCount == 9 && event->CompareNo(as::string("STG2_03").c_str()) == -1) {
        g_WinModel.m_LogMapWorld.playAnim("Map_World_Open_Map_hom", 0, false, false, false);
        skipMri = true;
    } else {
        g_WinModel.m_LogMapWorld.setAnimFrame(0, static_cast<f32>(openCount));
    }

    wp->logEntries.clear();
    for (s32 i = 0; i <= openCount; i++) {
        // The field's map table is looked up again for each place.
        const wld::fld::data::UIMapData* entry = wld::fld::data::GetUIMapData(i);
        if (skipMri && std::string(entry->name) == "mri") {
            continue;
        }
        wp->logEntries.emplace_back(*entry);
    }

    // From event openEvent on a star shows on the map, from clearEvent on as one that Mario has.
    struct StarStoneInfo {
        const char* openEvent;
        const char* clearEvent;
    };
    static const StarStoneInfo s_StarStones[7] = {
        {"STG0_15", "STG1_16"},    {"STG1_30", "STG2_25"}, {"STG2_40", "STG3_32"},
        {"STG3_50", "STG4_15_02"}, {"STG4_30", "STG5_33"}, {"STG5_60", "STG6_53"},
        {"STG6_70", "STG7_20"},
    };
    static const char* const s_StarStoneParts[7] = {
        "Lct_S_Diamond",  "Lct_S_Emerald", "Lct_S_Gold",   "Lct_S_Ruby",
        "Lct_S_Sapphire", "Lct_S_Garnet",  "Lct_S_Crystal",
    };
    static const char* const s_StarStoneAnims[7] = {
        "Map_StarStone_Type_Diamond", "Map_StarStone_Type_Emerald",
        "Map_StarStone_Type_Gold",    "Map_StarStone_Type_Ruby",
        "Map_StarStone_Type_Sapphire","Map_StarStone_Type_Garnet",
        "Map_StarStone_Type_Crystal",
    };

    f32 starStoneFrame = 0.0f;
    for (s32 i = 0; i < 7; i++) {
        if (static_cast<u32>(event->CompareNo(as::string(s_StarStones[i].openEvent).c_str())) > 1) {
            break;
        }
        const char* part = s_StarStoneParts[i];
        g_WinModel.m_LogMapWorld.playPartAnim(part, s_StarStoneAnims[i], 0, false, false, false);
        u32 cleared = event->CompareNo(as::string(s_StarStones[i].clearEvent).c_str());
        g_WinModel.m_LogMapWorld.playPartAnim(part, cleared < 2 ? "Map_StarStone_Clear" : "Map_StarStone_First", 1,
                                              false, false, false);
        starStoneFrame += 1.0f;
    }

    if (static_cast<u32>(event->CompareNo(as::string("STG7_52").c_str())) < 2) {
        u32 cleared = event->CompareNo(as::string("STG8_END").c_str());
        g_WinModel.m_LogMapWorld.playPartAnim("Lct_Door", cleared < 2 ? "Map_Door_Clear" : "Map_Door_First", 1, false,
                                              false, false);
        starStoneFrame += 1.0f;
    }

    g_WinModel.m_LogMapWorld.setAnimFrame(1, starStoneFrame);
    g_WinModel.m_LogMapWorld.setAnimFrame(2, starStoneFrame);

    s32 area = wld::fld::data::GetCurrentAreaIndex();
    if (area == wld::fld::data::AREA_NUM) {
        area = 0;
    }
    if (const wld::fld::data::UIMapData* place = wld::fld::data::GetUIMapPlace(area)) {
        g_WinModel.m_LogMapMarioChr.show();
        g_WinModel.m_LogMapWorld.attach(place->locator, &g_WinModel.m_LogMapMarioChr, math::Vec3(0.0f, 0.0f, 10.0f));
    }

    gfx::models::DefaultObj* obj = g_WinModel.m_LogMapMarioChr.m_Model->m_Obj;
    obj->setTextureFile(0, nullptr);
    // Every material takes its own textures back.
    nn::g3d::ModelObj* g3dModel = &obj->m_G3dModel;
    s32 materialCount = g3dModel->GetMaterialCount();
    for (s32 i = 0; i < materialCount; i++) {
        nn::g3d::MaterialObj* mat = g3dModel->GetMaterial(i);
        const nn::g3d::ResMaterial* res = mat->GetResource();
        s32 textureCount = res->GetTextureCount();
        for (s32 j = 0; j < textureCount; j++) {
            const nn::g3d::ResMaterial* own = mat->GetResource();
            // FAKE: an empty asm: it does nothing, but the compiler then stores its values as the original does.
            FAKE_VALUE(own);
            mat->SetTexture(j, own->GetTexture(j));
        }
    }

    bool hasTexture = false;
    const char* texPath = nullptr;
    bool isDefault = true;  // Mario wears the texture of his own model
    if (pouch::g_PouchData->isLWEmblemEquipped()) {
        texPath = "contents:/character/pera/MAR.WL.bntx";
        hasTexture = true;
        isDefault = false;
    } else if (CountEquippedBadges("ITEM_BADGE_SUPER_EMBLEM_L") > 0) {
        texPath = "contents:/character/pera/MAR.L.bntx";
        hasTexture = true;
        isDefault = false;
    } else if (CountEquippedBadges("ITEM_BADGE_SUPER_EMBLEM_W") > 0) {
        texPath = "contents:/character/pera/MAR.W.bntx";
        hasTexture = true;
        isDefault = false;
    }

    if (g_WinModel.m_Res0.get() != nullptr) {
        wld::res::ResTexture* curTex = g_WinModel.m_Res0.getAs<wld::res::ResTexture>();
        if (isDefault || strcmp(curTex->m_Name, texPath) != 0) {
            if (wld::res::Res* old = g_WinModel.m_Res1.get()) {
                wld::res::ReleaseHandle(wld::res::g_ResManager, wld::res::ResHandle(old));
            }
            g_WinModel.m_Res1 = g_WinModel.m_Res0;
            g_WinModel.m_Res0 = wld::res::ResHandle();
        }
    }

    bool load = g_WinModel.m_Res0.get() == nullptr && hasTexture;
    if (load) {
        g_WinModel.m_Res0 = wld::res::g_ResManager->loadNow<wld::res::ResTexture>(texPath);
    }

    if (g_WinModel.m_Res0.get() != nullptr) {
        wld::res::ResTexture* tex = g_WinModel.m_Res0.getAs<wld::res::ResTexture>();
        obj->setTextureFile(0, nn::gfx::ResTextureFile::ResCast(tex->m_File->getData()));
    }

    s32 goldCount = 0;
    const std::string* equipped = pouch::g_PouchData->equipBadges;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (equipped[i] == "ITEM_BADGE_SUPER_EMBLEM_GOLD") {
            goldCount++;
        }
    }
    gfx::models::PeraChara* pera = static_cast<gfx::models::PeraChara*>(obj);
    if (!pera->m_KeepsYFlipBits) {
        pera->m_YFlipBits[6] = goldCount > 0;
    }

    if (!g_WinModel.m_LogMapMarioChr.m_Parts.empty()) {
        if (g_WinModel.m_LogMapMarioChr.m_Model->m_SoundSignal.GetPtr() != nullptr) {
            snd::SoundSignal::StartAnime(
                g_WinModel.m_LogMapMarioChr.m_Model->m_SoundSignal.Get<snd::SoundSignal>(),
                g_WinModel.m_LogMapMarioChr.m_Model->m_SignalTarget, "N_WaitA1", 0);
        }
        g_WinModel.m_LogMapMarioChr.m_Model->m_Obj->m_AnimSet->play("N_WaitA1", 0, 0);
    }

    g_Manager->m_Explain->m_Layer.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 170.0f, 0.0f};
    wp->cursorPosZ = 170.0f;
}

/**
 * Hides the map page as the log closes, gives its Mario model back its own textures and idle animation, and
 * releases the emblem textures it wore.
 */
void winLogMonosiriExit(WinWork* wp) {
    winLogMapExit(wp);
    gfx::models::DefaultObj* obj = g_WinModel.m_LogMapMarioChr.m_Model->m_Obj;
    obj->setTextureFile(0, nullptr);
    nn::g3d::ModelObj& g3dModel = obj->m_G3dModel;
    s32 matCount = g3dModel.GetMaterialCount();
    for (s32 i = 0; i < matCount; i++) {
        nn::g3d::MaterialObj* mat = g3dModel.GetMaterial(i);
        s32 texCount = mat->GetResource()->GetTextureCount();
        for (s32 j = 0; j < texCount; j++) {
            mat->SetTexture(j, mat->GetResource()->GetTexture(j));
        }
    }
    Layer& model = g_WinModel.m_LogMapMarioChr;
    if (!model.m_Parts.empty()) {
        if (model.m_Model->m_SoundSignal.GetPtr() != nullptr) {
            snd::SoundSignal::StartAnime(model.m_Model->m_SoundSignal.Get<snd::SoundSignal>(),
                                         model.m_Model->m_SignalTarget, "N_WaitA1", 0);
        }
        model.m_Model->m_Obj->m_AnimSet->play("N_WaitA1", 0, 0);
    }
    if (g_WinModel.m_Res0.isValid()) {
        wld::res::ReleaseHandle(wld::res::g_ResManager, wld::res::ResHandle(g_WinModel.m_Res0.get()));
        g_WinModel.m_Res0 = wld::res::ResHandle();
    }
    if (g_WinModel.m_Res1.isValid()) {
        wld::res::ReleaseHandle(wld::res::g_ResManager, wld::res::ResHandle(g_WinModel.m_Res1.get()));
        g_WinModel.m_Res1 = wld::res::ResHandle();
    }
}

/** Opens the tattle log's list of enemies. */
void winLogEnemyPageStart(WinWork* wp) {
    wp->logState = WIN_LOG_STATE_ENEMY;
    Layer* page = &g_WinModel.m_LogListEnemy;
    setLayerText(page, std::string("Txt_Num1"), std::string("MainMenuLog_List03"), wp->logEnemyKnown);
    setLayerText(page, std::string("Txt_Num1_Sdw"), std::string("MainMenuLog_List03"), wp->logEnemyKnown);
    setLayerText(page, std::string("Txt_Num2"), std::string("MainMenuLog_List04"), wp->logEnemyCount);
    setLayerText(page, std::string("Txt_Num2_Sdw"), std::string("MainMenuLog_List04"), wp->logEnemyCount);
    winLogEnemyInfoUpdate(wp);
    winLogEnemyListUpdate(wp);
    for (s32 i = 1; i <= 16; i++) {
        char name[0x40];
        sprintf(name, "Lct_EnemyNum%02d", i);
        page->playPartAnim(name, "Unit_List_Enemy_Default", 0, false, false, false);
    }
    winLogEnemyCursorAnim(wp, -1, wp->logEnemyCursor);
    winLogEnemyListOpen(wp);
    g_Manager->m_Explain->out(1);
}

/** An empty string that is never destroyed, for the text of the enemy's information. */
// FAKE: raw storage in place of the string: the original calls no destructor for it.
class UndestroyedEmptyText {
public:
    UndestroyedEmptyText() { new (m_Storage) std::string(""); }
    // The empty string.
    const std::string& text() const { return *reinterpret_cast<const std::string*>(m_Storage); }

private:
    alignas(std::string) u8 m_Storage[sizeof(std::string)];
};

/** HP, attack and defence values that the tattle log prints with a message of their own instead of the number. */
const s32 MONOSIRI_VALUE_UNKNOWN = 999;  // MainMenuLog_List_Enemy16
const s32 MONOSIRI_VALUE_NONE = 888;     // MainMenuLog_List_Enemy17

/** Shows the enemy under the cursor: name, picture, HP, attack, defence, place and text, or marks if not tattled. */
void winLogEnemyInfoUpdate(WinWork* wp) {
    const MonosiriData* entry = wp->logEnemies.at(wp->logEnemyCursor);
    char paramName[0x40];
    sprintf(paramName, "ENEMY_%s_BASIC_PARAM", entry->kind);
    if (wld::btl::data::g_UnitDataTable.m_Sorted == nullptr) {
        return;
    }
    snd::fnd::StringFind<wld::btl::data::UNITDATA>::SearchData** found =
        wld::btl::data::g_UnitDataTable.SearchHash(paramName, snd::fnd::CalcCrc32(paramName, 0));
    if (found == nullptr || (*found)->m_Data == nullptr) {
        return;
    }
    const wld::btl::data::UNITDATA* unitData = (*found)->m_Data;

    char gswf[0x80];
    sprintf(gswf, "GSWF_BTL_MONOSIRI_UNITKIND_ENEMY_%s", entry->kind);
    Layer* layer = &g_WinModel.m_LogListEnemy;
    if (!pouch::g_Switch->getGswf(gswf)) {
        setLayerText(layer, std::string("Lct_Status/Txt_EnemyName"), std::string("MainMenuLog_List_Enemy06"));
        setLayerText(layer, std::string("Lct_Status/Txt_EnemyName_Sdw"), std::string("MainMenuLog_List_Enemy06"));
        setLayerText(layer, std::string("Lct_Status/Txt_EnemyPlace_Num"), std::string("MainMenuLog_List_Enemy02"));
        setLayerText(layer, std::string("Txt_Enemy_Info"), std::string("MainMenuLog_List_Enemy02"));
        setLayerText(layer, std::string("Lct_Status/Txt_HP_Num"), std::string("MainMenuLog_List_Enemy04"));
        setLayerText(layer, std::string("Lct_Status/Txt_Attack_Num"), std::string("MainMenuLog_List_Enemy04"));
        setLayerText(layer, std::string("Lct_Status/Txt_Defense_Num"), std::string("MainMenuLog_List_Enemy04"));
        layer->playPartAnim("Lct_Thumb", "List_Enemy_Thumb_Unknown", 0, false, false, false);
        return;
    }

    char unitName[0x40];
    sprintf(unitName, "btl_un_%s", unitData->m_UnitName);
    // FAKE: CompareNo never reads its object, and the original passes none.
    const pouch::GswEvent* gswEvent;
    bool isRampell = std::strcmp(entry->kind, "RAMPELL") == 0 &&
                     static_cast<u32>(gswEvent->CompareNo(as::string("STG4_14").c_str())) < 2;
    setLayerText(layer, std::string("Lct_Status/Txt_EnemyName"), std::string("MainMenuLog_List_Enemy07"),
                 std::string(isRampell ? "btl_un_rampell" : unitName));
    setLayerText(layer, std::string("Lct_Status/Txt_EnemyName_Sdw"), std::string("MainMenuLog_List_Enemy07"),
                 std::string(isRampell ? "btl_un_rampell" : unitName));

    std::string key = "UNITKIND_ENEMY_" + std::string(entry->kind);
    const MonosiriData* etc = GetMonosiriData(key.c_str());
    const char* placeFmt;
    if (etc != nullptr && etc->placeEtc) {
        placeFmt = "MainMenuLog_List_Enemy09_etc";
    } else {
        placeFmt = "MainMenuLog_List_Enemy09";
    }
    const char* keyStr = key.c_str();
    const MonosiriData* mono = GetMonosiriData(keyStr);
    const char* placeName;
    if (mono != nullptr &&
        (mono->placeFixed || (mono->place != nullptr && std::strcmp(mono->place, "menu_monosiri_nara") == 0))) {
        placeName = mono->place;
    } else {
        s32 placeIdx = GetMonosiriPlaceIndex(keyStr);
        if (placeIdx != 0) {
            placeName = g_MonosiriPlaces[placeIdx].label;
        } else {
            // FAKE: an empty asm hides `mono`, so that it is tested again after the place's index.
            FAKE_VALUE(mono);
            if (mono != nullptr && mono->place != nullptr) {
                placeName = mono->place;
            } else {
                placeName = "menu_monosiri_nara";
            }
        }
    }
    setLayerText(layer, std::string("Lct_Status/Txt_EnemyPlace_Num"), std::string(placeFmt),
                 std::string(placeName));
    setLayerText(layer, std::string("Txt_Enemy_Info"), std::string(entry->logText),
                 UndestroyedEmptyText().text());

    if (unitData->m_MaxHp == MONOSIRI_VALUE_UNKNOWN) {
        setLayerText(layer, std::string("Lct_Status/Txt_HP_Num"), std::string("MainMenuLog_List_Enemy16"));
    } else if (unitData->m_MaxHp == MONOSIRI_VALUE_NONE) {
        setLayerText(layer, std::string("Lct_Status/Txt_HP_Num"), std::string("MainMenuLog_List_Enemy17"));
    } else {
        setLayerText(layer, std::string("Lct_Status/Txt_HP_Num"), std::string("MainMenuLog_List_Enemy05"),
                     unitData->m_MaxHp);
    }

    if (entry->attack == MONOSIRI_VALUE_UNKNOWN) {
        setLayerText(layer, std::string("Lct_Status/Txt_Attack_Num"), std::string("MainMenuLog_List_Enemy16"));
    } else if (entry->attack == MONOSIRI_VALUE_NONE) {
        setLayerText(layer, std::string("Lct_Status/Txt_Attack_Num"), std::string("MainMenuLog_List_Enemy17"));
    } else {
        setLayerText(layer, std::string("Lct_Status/Txt_Attack_Num"), std::string("MainMenuLog_List_Enemy05"),
                     entry->attack);
    }

    if (entry->defense == MONOSIRI_VALUE_UNKNOWN) {
        setLayerText(layer, std::string("Lct_Status/Txt_Defense_Num"), std::string("MainMenuLog_List_Enemy16"));
    } else if (entry->defense == MONOSIRI_VALUE_NONE) {
        setLayerText(layer, std::string("Lct_Status/Txt_Defense_Num"), std::string("MainMenuLog_List_Enemy17"));
    } else {
        setLayerText(layer, std::string("Lct_Status/Txt_Defense_Num"), std::string("MainMenuLog_List_Enemy05"),
                     entry->defense);
    }

    winLogEnemyThumbSet(wp, entry->picture);
}

/** Fills the tattle log's open page: 16 enemies with their numbers, and the names of those tattled. */
// FAKE: noinline: the original calls it as a function.
__attribute__((noinline)) void winLogEnemyListUpdate(WinWork* wp) {
    s32 top = wp->logEnemyTop;
    Layer& layer = g_WinModel.m_LogListEnemy;
    layer.playAnim("MainMenu_Log_List_Enemy_Page", 0, false, false, false);
    layer.setAnimFrame(0, static_cast<f32>(top));
    layer.setAnimSpeed(0, 0.0f);
    for (s32 i = 0; i < 16; i++) {
        char buf[0x40];
        sprintf(buf, "Lct_EnemyNum%02d", i + 1);
        if (i + wp->logEnemyTop * 16 >= wp->logEnemyCount) {
            std::string name(buf);
            if (gfx::lct::Locator* locator = layer.findLocator(name.c_str())) {
                if (locator->m_IsVisible) {
                    if (!locator->m_IsEnabled) {
                        locator->m_IsEnabled = true;
                    }
                    locator->m_IsVisible = false;
                }
            }
            continue;
        }
        {
            std::string name(buf);
            if (gfx::lct::Locator* locator = layer.findLocator(name.c_str())) {
                if (!locator->m_IsVisible) {
                    if (!locator->m_IsEnabled) {
                        locator->m_IsEnabled = true;
                    }
                    locator->m_IsVisible = true;
                }
            }
        }
        const MonosiriData* entry = wp->logEnemies.at(i + wp->logEnemyTop * 16);
        std::string txtName(buf);
        txtName += "/Txt_Name";
        std::string txtNumber(buf);
        txtNumber += "/Txt_Number";
        setLayerText(&layer, txtNumber, "MainMenuLog_List_Enemy01", entry->picture);
        char paramName[0x40];
        sprintf(paramName, "ENEMY_%s_BASIC_PARAM", entry->kind);
        if (wld::btl::data::g_UnitDataTable.m_Sorted != nullptr) {
            snd::fnd::StringFind<wld::btl::data::UNITDATA>::SearchData** found =
                wld::btl::data::g_UnitDataTable.SearchHash(paramName, snd::fnd::CalcCrc32(paramName, 0));
            if (found != nullptr && (*found)->m_Data != nullptr) {
                const wld::btl::data::UNITDATA* unitData = (*found)->m_Data;
                char gswf[0x80];
                sprintf(gswf, "GSWF_BTL_MONOSIRI_UNITKIND_ENEMY_%s", entry->kind);
                // FAKE: CompareNo never reads its object, and the original passes none.
                const pouch::GswEvent* gswEvent;
                bool isRampell = std::strcmp(entry->kind, "RAMPELL") == 0 &&
                                 static_cast<u32>(gswEvent->CompareNo(as::string("STG4_14").c_str())) < 2;
                bool known = pouch::g_Switch->getGswf(gswf);
                char unitName[0x40];
                sprintf(unitName, "btl_un_%s", unitData->m_UnitName);
                const char* label = known ? (isRampell ? "btl_un_rampell" : unitName) : "MainMenuLog_List_Enemy02";
                setLayerText(&layer, txtName, std::string(label));
            }
        }
    }
}

/** One frame of the tattle log's list: moves the cursor, turns the pages and closes the list. */
s32 winLogEnemyListMain(WinWork* wp) {
    s32 prevTop = wp->logEnemyTop;
    s32 prevCursor = wp->logEnemyCursor;
    u32 trigger = wp->trigger;
    if ((trigger & WIN_KEY_B) != 0) {
        g_WinWork.flags |= WIN_CURSOR_HIDDEN;
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        snd::se::Play("", "SE_SYS_Menu_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
        wp->logState = WIN_LOG_STATE_CLOSING;
        if (!g_WinModel.m_LogListEnemy.m_Parts.empty()) {
            g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
            PlaySe("SE_SYS_Menu_Record_Window_Out");
        }
        Explain* explain = g_Manager->m_Explain;
        explain->m_InRequested = true;
        explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
        explain->m_HeldByMenu = true;
        explain->m_Shown = true;
    } else if ((trigger & WIN_KEY_CLOSE) != 0) {
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        if (!g_WinModel.m_LogListEnemy.m_Parts.empty()) {
            g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
            PlaySe("SE_SYS_Menu_Record_Window_Out");
        }
        // FAKE: an empty asm keeps this branch's return apart from the others.
        FAKE_BARRIER();
        return -2;
    } else if ((wp->stickRepeat & WIN_KEY_STICK_RIGHT) != 0) {
        if (prevCursor / 16 != wp->logEnemyCount / 16) {
            PlaySe("SE_SYS_Menu_Pencil_Cursor");
            wp->logEnemyCursor += 8;
            if (wp->logEnemyCursor >= wp->logEnemyCount) {
                wp->logEnemyCursor = wp->logEnemyCount - 1;
            }
            wp->logEnemyTop = wp->logEnemyCursor / 16;
        } else if ((wp->repeat & WIN_KEY_STICK_RIGHT) != 0) {
            PlaySe("SE_SYS_Menu_Pencil_Cursor");
            wp->logEnemyTop = 0;
            wp->logEnemyCursor %= 8;
        }
    } else if ((wp->stickRepeat & WIN_KEY_STICK_LEFT) != 0) {
        if (prevCursor / 8 != 0) {
            PlaySe("SE_SYS_Menu_Pencil_Cursor");
            wp->logEnemyCursor -= 8;
            if (wp->logEnemyCursor < 0) {
                wp->logEnemyCursor = 0;
            }
            wp->logEnemyTop = static_cast<u32>(wp->logEnemyCursor) >> 4;
        } else if ((wp->repeat & WIN_KEY_STICK_LEFT) != 0) {
            winLogEnemyCursorSe(true);
            s32 next = (wp->logEnemyCount / 8) * 8 + (wp->logEnemyCursor % 8);
            if (next >= wp->logEnemyCount) {
                next = wp->logEnemyCount - 1;
            }
            wp->logEnemyCursor = next;
            wp->logEnemyTop = wp->logEnemyCursor / 16;
        }
    } else if ((wp->stickRepeat & WIN_KEY_STICK_UP) != 0) {
        if ((prevCursor & 7) == 0) {
            if ((wp->repeat & WIN_KEY_STICK_UP) != 0) {
                wp->logEnemyCursor = (prevCursor / 8) * 8 + 7;
                if (wp->logEnemyCursor >= wp->logEnemyCount) {
                    wp->logEnemyCursor = wp->logEnemyCount - 1;
                }
                winLogEnemyCursorSe(wp->logEnemyCursor != prevCursor);
            }
        } else {
            winLogEnemyCursorSe(true);
            wp->logEnemyCursor = wp->logEnemyCursor > 0 ? wp->logEnemyCursor - 1 : 0;
        }
    } else if ((wp->stickRepeat & WIN_KEY_STICK_DOWN) != 0) {
        if (prevCursor % 8 == 7 || prevCursor == wp->logEnemyCount - 1) {
            if ((wp->repeat & WIN_KEY_STICK_DOWN) != 0) {
                s32 next = (prevCursor / 8) * 8;
                wp->logEnemyCursor = next;
                winLogEnemyCursorSe(next != prevCursor);
            }
        } else {
            winLogEnemyCursorSe(true);
            wp->logEnemyCursor++;
            if (wp->logEnemyCursor >= wp->logEnemyCount) {
                wp->logEnemyCursor = wp->logEnemyCount - 1;
            }
        }
    } else if ((trigger & WIN_KEY_X) != 0) {
        Explain* explain = g_Manager->m_Explain;
        explain->m_InRequested = true;
        explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
        explain->m_HeldByMenu = true;
        explain->m_Shown = true;
        winSortEntry(wp, WIN_SORT_KIND_LOG_ENEMY, -310.0f, 150.0f);
        wp->logMenu = wp->logState;
        wp->logState = WIN_LOG_STATE_ENEMY_SORT;
        winLogEnemyCursorAnim(wp, wp->logEnemyCursor % 16, -1);
    }

    char locator[0x40];
    std::sprintf(locator, "Lct_EnemyNum%02d", (wp->logEnemyCursor % 16) + 1);
    nn::util::Vector3f pos;
    {
        std::string lctName(locator);
        gfx::lct::Locator* lct = g_WinModel.m_LogListEnemy.findLocator(lctName.c_str());
        pos = lct != nullptr ? static_cast<const nn::util::Vector3f&>(lct->m_WorldPos)
                             : nn::util::Vector3f::ConstantZero;
    }
    winCursorPosSet(wp, pos);

    if (prevCursor != wp->logEnemyCursor) {
        winLogEnemyInfoUpdate(wp);
        winLogEnemyCursorAnim(wp, prevCursor % 16, wp->logEnemyCursor % 16);
    }
    if (prevTop != wp->logEnemyTop) {
        snd::se::Play("", "SE_SYS_Menu_Page_Next", snd::Fade(0.0f), 0.0f, 1.0f);
        winLogEnemyListUpdate(wp);
        winLogEnemyCursorAnim(wp, -1, wp->logEnemyCursor % 16);
    }
    return 0;
}

/** The cursor one place to the right in a list of seven to a row, with its sound; it wraps around if `wrap`. */
static s32 LogListCursorRight(s32 cursor, s32 count, bool wrap) {
    s32 column = cursor + 1 < count ? (cursor + 1) % 7 : 0;
    s32 next = column + (cursor / 7) * 7;
    s32 result = wrap ? next : cursor;
    if (cursor <= next) {
        result = next;
    }
    if (result != cursor) {
        PlaySe("SE_SYS_Menu_Cursor_S");
    }
    return result;
}

/** The cursor one place to the left in a list of seven to a row, with its sound; it wraps around if `wrap`. */
static s32 LogListCursorLeft(s32 cursor, s32 count, bool wrap) {
    // The column is worked out every time and then replaced by 6 at the first cell.
    s32 column = static_cast<s32>(static_cast<u32>(cursor - 1) % 7);
    if (cursor < 1) {
        column = 6;
    }
    s32 next = std::min(column + (cursor / 7) * 7, count - 1);
    s32 result = wrap ? next : cursor;
    if (next <= cursor) {
        result = next;
    }
    if (result != cursor) {
        PlaySe("SE_SYS_Menu_Cursor_S");
    }
    return result;
}

/** The cursor one row up in a list of seven to a row, with its sound; it wraps around if `wrap`. */
static s32 LogListCursorUp(s32 cursor, s32 count, bool wrap) {
    s32 next;
    if (cursor < 7) {
        next = ((count - 1) / 7) * 7 + cursor;
        if (count <= next) {
            next = count - 1;
        }
    } else {
        next = cursor - 7;
    }
    s32 result = wrap ? next : cursor;
    if (next <= cursor) {
        result = next;
    }
    if (result != cursor) {
        PlaySe("SE_SYS_Menu_Cursor_S");
    }
    return result;
}

/** Closes the window of the badge or recipe list, with its sound. */
static void LogWindowOut() {
    if (!g_WinModel.m_LogList.m_Parts.empty()) {
        g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
        snd::se::Play("", "SE_SYS_Menu_Record_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

/**
 * One frame of the badge (`list` 0) or recipe (1) log list: its keys, its scroll, its scroll bar and the cursor
 * finger. Returns -2 to close the menu.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
inline __attribute__((always_inline)) s32 LogListMain(WinWork* wp, const s32& count, WinListView& view, const s16* ids,
                                                        s32 list) {
    s32 prev = view.cursor;
    u32 trigger = wp->trigger;
    if ((trigger & WIN_KEY_B) != 0) {
        g_WinWork.flags |= WIN_CURSOR_HIDDEN;
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        snd::se::Play("", "SE_SYS_Menu_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
        wp->logState = WIN_LOG_STATE_CLOSING;
        LogWindowOut();
    } else if ((trigger & WIN_KEY_CLOSE) != 0) {
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        LogWindowOut();
        return -2;
    } else {
        u32 stick = wp->stickRepeat;
        if ((stick & WIN_KEY_STICK_RIGHT) != 0) {
            view.cursor = LogListCursorRight(prev, count, (wp->repeat & WIN_KEY_STICK_RIGHT) != 0);
        } else if ((stick & WIN_KEY_STICK_LEFT) != 0) {
            view.cursor = LogListCursorLeft(prev, count, (wp->repeat & WIN_KEY_STICK_LEFT) != 0);
        } else if ((stick & WIN_KEY_STICK_UP) != 0) {
            view.cursor = LogListCursorUp(prev, count, (wp->repeat & WIN_KEY_STICK_UP) != 0);
        } else if ((stick & WIN_KEY_STICK_DOWN) != 0) {
            view.cursor = winLogListCursorDown(prev, count, (wp->repeat & WIN_KEY_STICK_DOWN) != 0);
        } else if ((trigger & WIN_KEY_X) != 0) {
            winLogListSortOpen(wp, list);
        }
    }
    if (view.cursor != prev) {
        winLogListPreviewShow(wp, ids[view.cursor]);
        s32 now = view.cursor;
        bool jump = std::abs(view.top - view.topPrev) > 1;
        u32 row = now - view.top * 7 + 7;
        if (jump) {
            row = 0xffffffffu;
        }
        LogListSelectUnit(list, row);
    }
    // The first row shown follows the cursor, three rows at a time.
    s32 cursor = view.cursor;
    s32 top = view.topPrev;
    if (top * 7 > cursor) {
        do {
            top--;
        } while (top * 7 > cursor);
    } else if (top * 7 + 21 <= cursor) {
        do {
            top++;
        } while (top * 7 + 21 <= cursor);
    }
    view.topPrev = top;
    s32 row = cursor - top * 7 + 7;
    // The finger points at the unit, placed by the list's rows.
    Layer& page = g_WinModel.m_LogList;
    gfx::lct::Locator* lct1 = page.findLocator("Lct_Unit_List1");
    f32 first = (lct1 != nullptr ? static_cast<const nn::util::Vector3f&>(lct1->m_WorldPos)
                                 : nn::util::Vector3f::ConstantZero)
                    .GetY();
    page.findLocator("Lct_Unit_List2");
    gfx::lct::Locator* lct3 = page.findLocator("Lct_Unit_List3");
    f32 rowHeight = std::round((lct3 != nullptr ? static_cast<const nn::util::Vector3f&>(lct3->m_WorldPos)
                                                : nn::util::Vector3f::ConstantZero)
                                   .GetY() -
                               first);
    f32 offsetY = rowHeight * static_cast<f32>(row / 7) - rowHeight;
    gfx::lct::Locator* lctBase = page.findLocator("Lct_Unit_List1");
    f32 baseY = (lctBase != nullptr ? static_cast<const nn::util::Vector3f&>(lctBase->m_WorldPos)
                                    : nn::util::Vector3f::ConstantZero)
                    .GetY();
    nn::util::Vector3f pos;
    if (!g_WinModel.m_LogListUnits[row].m_Parts.empty()) {
        gfx::lct::Locator* lctC = g_WinModel.m_LogListUnits[row].findLocator("Lct_C_");
        pos = lctC != nullptr ? static_cast<const nn::util::Vector3f&>(lctC->m_WorldPos)
                              : nn::util::Vector3f::ConstantZero;
    } else {
        pos = math::Vec3Static::Zero();
    }
    pos.SetY(baseY + offsetY);
    winCursorPosSet(wp, pos);
    return 0;
}

/** One frame of the log's badge list. */
s32 winLogBadgeListMain(WinWork* wp) {
    return LogListMain(wp, wp->logBadgeCount, wp->logBadgeView, wp->logBadgeIds, 0);
}

/** One frame of the log's recipe list. */
s32 winLogFoodListMain(WinWork* wp) {
    return LogListMain(wp, wp->logFoodCount, wp->logFoodView, wp->logFoodIds, 1);
}

PuniCounter::PuniCounter(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("Info_Puni");
    m_Layer.setup("Info_Puni", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

PuniCounter::~PuniCounter() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Plays the counter's closing animation. */
void PuniCounter::close() { m_Layer.playAnim("Info_Puni_Out", 0, false, false, false); }

/** One frame of the counter: in while the counts are asked for, out after that. */
void PuniCounter::update() {
    if (!prepare()) {
        return;
    }
    switch (m_State) {
        case INFO_STATE_HIDDEN:
            if (m_Count > 0) {
                m_Layer.show();
                m_Layer.playAnim("Info_Puni_In", 0, false, false, false);
                m_State = INFO_STATE_OPEN;
            }
            break;
        case INFO_STATE_OPEN:
            m_State = INFO_STATE_SHOWN;
            break;
        case INFO_STATE_SHOWN:
            if (m_Count > 0) {
                m_Count--;
            } else {
                m_State = INFO_STATE_CLOSE;
            }
            break;
        case INFO_STATE_CLOSE:
            close();
            m_State++;
            break;
        case INFO_STATE_WAIT_OUT:
            if (!IsAnimPlaying(m_Layer)) {
                m_Layer.hide();
                m_State = INFO_STATE_HIDDEN;
            }
            break;
    }
    m_Layer.update();
}

/** Builds the counter's layout once it has loaded; true when that is done. */
bool PuniCounter::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    m_Layer.hide();
    m_Layer.playAnim("Info_Puni_Off", 0, false, false, false);
    m_Prepared = true;
    return true;
}

void SetPuniText(Layer* layer, const std::string& node, const std::string& msgLabel, s32 value);

/** Shows the two counts for a frame, with the changing look when `change` (mri::DispPuniNum). */
void PuniCounter::dispNum(s32 count1, s32 count2, bool change) {
    m_Count = 1;
    m_Layer.playAnim(change ? "Info_Puni_Change" : "Info_Puni_Default", 1, false, false, false);
    SetPuniText(&m_Layer, std::string("Txt_Num1"), std::string("Info_Puni_01"), count1);
    SetPuniText(&m_Layer, std::string("Txt_Num1_Sdw"), std::string("Info_Puni_01"), count1);
    SetPuniText(&m_Layer, std::string("Txt_Num2"), std::string("Info_Puni_02"), count2);
    SetPuniText(&m_Layer, std::string("Txt_Num2_Sdw"), std::string("Info_Puni_02"), count2);
}

/**
 * Prints message `msgLabel` with the number `value` on node `node` of `layer` ("part/node" for a node of a
 * part), in the style of the message.
 */
void SetPuniText(Layer* layer, const std::string& node, const std::string& msgLabel, s32 value) {
    UI* ui;
    if (node.find("/") == std::string::npos) {
        if (layer->m_Model == nullptr || layer->m_Root == nullptr) {
            return;
        }
        ui = layer->findUI(node.c_str());
    } else {
        size_t slash = node.find("/");
        std::string part = node.substr(0, slash);
        std::string name = node.substr(slash + 1);
        ui = layer->findUI(part.c_str(), name.c_str());
    }
    if (ui == nullptr) {
        return;
    }
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
    writer->StartPrint();
    writer->resetCursor();
    msg::pm2::InsertValues values;
    char16_t text[0x20];
    values.values[0] = value;
    size_t length = msg::pm2::ExpandText(values, text, sizeof(text), msgLabel.c_str());
    msg::SetTextStyle(writer, msgLabel.c_str());
    // Printed by a copy of the writer, whose cursor the writer takes after it.
    PrintTextWriter(writer, text, length);
    writer->EndPrint();
}

Timer::Timer(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("Info_Timer");
    m_Layer.setup("Info_Timer", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

Timer::~Timer() {
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Plays the timer's closing animation and notes when it has ended. */
void Timer::close() {
    m_Layer.playAnim("Info_Timer_Out", 0, false, false, false);
    bool playing = false;
    if (!m_Layer.m_Parts.empty()) {
        gfx::ModelAnim* anim = m_Layer.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr) {
            playing = !anim->isEnd();
        }
    }
    if (!playing) {
        m_Closed = true;
    }
}

/** One frame of the timer: in while the time is set, out after that. */
void Timer::update() {
    if (!prepare()) {
        return;
    }
    switch (m_State) {
        case INFO_STATE_HIDDEN:
            if (m_Count > 0) {
                m_Layer.show();
                m_Layer.playAnim("Info_Timer_In", 0, false, false, false);
                if (m_Closed) {
                    m_Closed = false;
                    const char* pos =
                        wld::fld::g_Manager->isBattle() ? "Info_Timer_Pos_Battle" : "Info_Timer_Pos_Default";
                    if (m_EventPos) {
                        pos = "Info_Timer_Pos_Event";
                    }
                    m_Layer.playAnim(pos, 1, false, false, false);
                }
                m_State = INFO_STATE_OPEN;
            }
            break;
        case INFO_STATE_OPEN:
            m_State = INFO_STATE_SHOWN;
            break;
        case INFO_STATE_SHOWN:
            if (m_Count > 0) {
                m_Count--;
            } else {
                m_State = INFO_STATE_CLOSE;
            }
            break;
        case INFO_STATE_CLOSE:
            close();
            m_State++;
            break;
        case INFO_STATE_WAIT_OUT:
            if (!IsAnimPlaying(m_Layer)) {
                m_Closed = true;
                m_Layer.hide();
                m_State = INFO_STATE_HIDDEN;
            }
            break;
    }
    m_Layer.update();
}

/** Builds the timer's layout once it has loaded; true when that is done. */
bool Timer::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    if (m_Layer.m_Model != nullptr) {
        m_Layer.m_Model->m_Translate = vdupq_n_f32(0.0f);
    }
    m_Layer.hide();
    m_Prepared = true;
    return true;
}

/**
 * Shows digit `digit` (10: none) on the digital number on locator `lct`, of kind `type` ("Digital_Num_L_Type"
 * for the seconds, "Digital_Num_S_Type" for the hundredths), held still.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void SetTimerDigit(Layer& layer, const char* lct, const char* type, s32 digit) {
    std::string part(lct);
    const char* partName = part.c_str();
    std::string anim(type);
    layer.playPartAnim(partName, anim.c_str(), 0, false, false, false);
    layer.setPartAnimFrame(partName, 0, static_cast<f32>(digit));
    for (std::map<gfx::lct::Locator*, BindModel*>::iterator it = layer.m_PartModels.begin();
         it != layer.m_PartModels.end(); ++it) {
        if (strcmp(partName, it->first->m_Name) == 0) {
            BindModel* model = it->second;
            if (model != nullptr) {
                gfx::ModelAnim* first = model->m_Obj->m_AnimSet->m_Anims[0].get();
                if (first != nullptr) {
                    first->m_Speed = 0.0f;
                }
            }
            break;
        }
    }
}

/** The last decimal digit of a two-digit count. */
// FAKE: a function of its own: the compiler then works with 8 bits, as in setTime's division by 10.
inline s8 OnesDigit(s8 value) {
    return value % 10;
}

/**
 * Shows `seconds` and `hundredths` on the digits for a frame, opening the timer when `show` and closing it
 * otherwise (wld::CountDownMain).
 */
void Timer::setTime(s32 seconds, s32 hundredths, bool show) {
    if (!show) {
        close();
    } else {
        m_Layer.show();
        m_Layer.playAnim("Info_Timer_In", 0, false, false, false);
        if (m_Closed) {
            m_Closed = false;
            const char* pos =
                wld::fld::g_Manager->isBattle() ? "Info_Timer_Pos_Battle" : "Info_Timer_Pos_Default";
            if (m_EventPos) {
                pos = "Info_Timer_Pos_Event";
            }
            m_Layer.playAnim(pos, 1, false, false, false);
        }
        m_State = INFO_STATE_OPEN;
    }
    m_Count = 1;
    // The seconds' three digits, blank above the highest one; the hundredths' two.
    bool small = static_cast<u32>(seconds + 99) < 199;
    SetTimerDigit(m_Layer, "Lct_Digital_Num_L1", "Digital_Num_L_Type", small ? 10 : seconds / 100);
    s32 rest = seconds % 100;
    s32 tens = static_cast<s8>(rest) / 10;
    SetTimerDigit(m_Layer, "Lct_Digital_Num_L2", "Digital_Num_L_Type",
                  static_cast<u32>(rest + 9) < 19 && small ? 10 : tens);
    SetTimerDigit(m_Layer, "Lct_Digital_Num_L3", "Digital_Num_L_Type", OnesDigit(static_cast<s8>(rest)));
    SetTimerDigit(m_Layer, "Lct_Digital_Num_S1", "Digital_Num_S_Type", hundredths / 10);
    SetTimerDigit(m_Layer, "Lct_Digital_Num_S2", "Digital_Num_S_Type", hundredths % 10);
}

KpaUI::KpaUI(Manager* manager) : Item(manager), m_Node(nullptr) {
    m_Node = g_SceneNodes->addNode("KpaUI");
    m_KeyLayer.setup("Info_kpa", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_ButtonLayer.setup("Info_Status_Key", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

KpaUI::~KpaUI() {
    m_KeyLayer.finalize();
    m_ButtonLayer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Shows Bowser's displays, with his life if DispLife asked for it. */
void KpaUI::show() {
    m_KeyLayer.show();
    bool life = m_LifeShown;
    m_KeyLayer.playAnim(life ? "Info_kpa_Life_On" : "Info_kpa_Life_Off", 1, false, false, false);
    if (life) {
        m_KeyLayer.showLocator("Lct_KPA");
    } else {
        m_KeyLayer.hideLocator("Lct_KPA");
    }
    m_ButtonLayer.show();
    if (!m_KeyLayer.m_Parts.empty()) {
        gfx::ModelAnim* anim = m_KeyLayer.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr) {
            anim->m_Speed = 1.0f;
        }
    }
}

/** Sets the text and animations of the key guide on locator `lct`. */
void KpaUI::setKey(const char* lct, const char* textNode, const char* msgLabel, const char* typeAnim,
                   const char* inAnim) {
    if (textNode != nullptr && msgLabel != nullptr) {
        std::string shadowNode = textNode + std::string("_Sdw");
        m_ButtonLayer.setPartText(lct, textNode, msgLabel);
        m_ButtonLayer.setPartText(lct, shadowNode.c_str(), msgLabel);
    }
    if (typeAnim != nullptr) {
        m_ButtonLayer.playPartAnim(lct, typeAnim, 0, false, false, false);
    }
    if (inAnim != nullptr) {
        m_ButtonLayer.playPartAnim(lct, inAnim, 1, false, false, false);
    }
}

/** Hides the key guides. */
void KpaUI::keySettingHide() {
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_1", "Unit_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_3", "Unit_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.hide();
}

/** The key guides of Bowser on land: ground pound, fire breath, jump. */
void KpaUI::keySettingGround() {
    setKey("Lct_KeyAssign_1", "Txt_KeyAssign_L", "KPA_KeyAssign_Hipdrop", "Unit_Status_Key_Type_Other",
           "Unit_Status_Key_L_In");
    setKey("Lct_KeyAssign_2", "Txt_KeyAssign_M", "KPA_KeyAssign_Breath", "Unit_Status_Key_Type_B",
           "Unit_Status_Key_M_In");
    setKey("Lct_KeyAssign_3", "Txt_KeyAssign_M", "KPA_KeyAssign_Jump", "Unit_Status_Key_Type_A",
           "Unit_Status_Key_M_In");
    m_ButtonLayer.playAnim("Info_Status_Key_Pos_kpa", 0, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.show();
}

/** The key guides of Bowser under water: fire breath, swim. */
void KpaUI::keySettingSea() {
    setKey("Lct_KeyAssign_1", "Txt_KeyAssign_M", "KPA_KeyAssign_Breath", "Unit_Status_Key_Type_B",
           "Unit_Status_Key_M_In");
    setKey("Lct_KeyAssign_2", "Txt_KeyAssign_M", "KPA_KeyAssign_Swim", "Unit_Status_Key_Type_A",
           "Unit_Status_Key_M_In");
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_3", "Unit_Status_Key_Hide", 0, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Pos_kpa", 0, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.show();
}

/** The key guides of the Plane Mode game: up, down, let go. */
void KpaUI::keySettingPlane() {
    setKey("Lct_KeyAssign_3", "Txt_KeyAssign_M", "Game_Key_yuu00_Up", "Unit_Status_Key_Type_Other",
           "Unit_Status_Key_M_In");
    setKey("Lct_KeyAssign_2", "Txt_KeyAssign_M", "Game_Key_yuu00_Down", "Unit_Status_Key_Type_Other",
           "Unit_Status_Key_M_In");
    setKey("Lct_KeyAssign_1", "Txt_KeyAssign_M", "Game_Key_yuu00_Release", "Unit_Status_Key_Type_B",
           "Unit_Status_Key_M_In");
    m_ButtonLayer.playAnim("Info_Status_Key_Pos_yuu", 0, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.show();
}

/** The key guides of the Tube Mode game: jump, small jump. */
void KpaUI::keySettingRoll() {
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_3", "Unit_Status_Key_Hide", 0, false, false, false);
    setKey("Lct_KeyAssign_2", "Txt_KeyAssign_M", "Game_Key_yuu02_Jamp", "Unit_Status_Key_Type_A",
           "Unit_Status_Key_M_In");
    setKey("Lct_KeyAssign_1", "Txt_KeyAssign_M", "Game_Key_yuu02_SmallJamp", "Unit_Status_Key_Type_B",
           "Unit_Status_Key_M_In");
    m_ButtonLayer.playAnim("Info_Status_Key_Pos_yuu", 0, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.show();
}

/** The key guide of the Paper Mode game. */
void KpaUI::keySettingPaper() {
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_3", "Unit_Status_Key_Hide", 0, false, false, false);
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Hide", 0, false, false, false);
    setKey("Lct_KeyAssign_1", "Txt_KeyAssign_M", "Game_Key_yuu03_Paper", "Unit_Status_Key_Type_Other",
           "Unit_Status_Key_M_In");
    m_ButtonLayer.playAnim("Info_Status_Key_Pos_yuu", 0, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.show();
}

/** Asks the HUD manager to delete the displays. */
void KpaUI::close() { m_Destroy = true; }

/** Builds the two layouts once they have loaded; true when that is done. */
bool KpaUI::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_KeyLayer.isLoaded() || !m_ButtonLayer.isLoaded()) {
        return false;
    }
    m_KeyLayer.build();
    m_KeyLayer.playAnim("Info_kpa_Coin_Loop", 0, false, false, false);
    m_KeyLayer.hide();
    m_ButtonLayer.build();
    m_ButtonLayer.hide();
    m_KeyLayer.playPartAnim("Lct_KPA", "N_WaitA1", 0, false, false, false);
    m_KeyLayer.getPartModel("Lct_KPA")->m_Obj->m_MenuDrawMode = gfx::models::DefaultObj::MENU_DRAW_MODE;
    m_LifeShown = false;
    m_KeyLayer.playAnim("Info_kpa_Life_Off", 1, false, false, false);
    m_KeyLayer.hideLocator("Lct_KPA");
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_1", "Unit_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.playPartAnim("Lct_KeyAssign_3", "Unit_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.playAnim("Info_Status_Key_Hide", 1, false, false, false);
    m_ButtonLayer.hide();
    m_Prepared = true;
    return true;
}

/** One frame of the two layouts. */
void KpaUI::update() {
    if (prepare()) {
        m_KeyLayer.update();
        m_ButtonLayer.update();
    }
}

Status::Status(Manager* manager) : Item(manager) {
    m_Node = g_SceneNodes->addNode("Shop_Normal");
    m_Layer.setup("Shop_Normal", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
    m_KeyLayer.setup("Info_System_Key", m_Node, g_Wld->m_GfxObj->m_Scenes[0].m_SceneObj2d, false);
}

Status::~Status() {
    m_KeyLayer.finalize();
    m_Layer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Does nothing: the bar stays. */
void Status::close() {}

/** Builds the two layouts once they have loaded; true when that is done. */
bool Status::prepare() {
    if (m_Prepared) {
        return true;
    }
    if (!m_Layer.isLoaded() || !m_KeyLayer.isLoaded()) {
        return false;
    }
    m_Layer.build();
    if (m_Layer.m_Model != nullptr) {
        m_Layer.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, -210.0f, 0.0f};
    }
    m_Layer.hide();
    m_KeyLayer.build();
    m_KeyLayer.hide();
    m_Layer.playAnim("Shop_Normal_Name_Hide", 0, false, false, false);
    m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_In", 1, false, false, false);
    m_Layer.setPartText("Lct_Info_Shop_01", "Txt_Title", "Shop_Info_02");
    m_Layer.setPartText("Lct_Info_Shop_01", "Txt_Num", "Shop_Info_Num0", 34, 0, 0, 0);
    m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_Hide", 1, false, false, false);
    m_Layer.playPartAnim("Lct_Info_Shop_02", "Info_Shop_Type_Item", 0, false, false, false);
    m_Layer.playPartAnim("Lct_Info_Shop_02", "Info_Shop_In", 1, false, false, false);
    m_Layer.setPartText("Lct_Info_Shop_02", "Txt_Title", "Shop_Info_01");
    m_Layer.playPartAnim("Lct_Info_Shop_02", "Info_Shop_Hide", 1, false, false, false);
    m_Layer.playPartAnim("Lct_Info_Shop_03", "Info_Shop_Hide", 0, false, false, false);
    monteOn(false, false);
    m_Prepared = true;
    return true;
}

/** Shows or hides the counter of Pianta tokens; with `onlyLayout` nothing but the counter shows. */
void Status::monteOn(bool show, bool onlyLayout) {
    m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_Type_Monte", 0, false, false, false);
    if (!show) {
        if (m_TokenState != TOKEN_STATE_NONE) {
            m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_Out", 1, false, false, false);
            m_TokenState = TOKEN_STATE_OUT;
        }
        return;
    }
    m_TokenKind = TOKEN_KIND_MONTE;
    m_MonteChanging = pouch::g_PouchData->yuugijouWork.monte;
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num_Sdw", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
    if (m_TokenState != TOKEN_STATE_SHOWN) {
        m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_In", 1, false, false, false);
        m_TokenState = TOKEN_STATE_IN;
    }
    m_Layer.show();
    m_Layer.playAnim(onlyLayout ? "Shop_Normal_Layout_TokenOnly" : "Shop_Normal_Layout_TokenOn", 1, false, false,
                     false);
}

/** Moves the token count shown towards `count`, with the sound of its kind. */
void Status::updateTokenCount(s32 count) {
    s32 shown = m_MonteChanging;
    s32 step = 0;
    if (count < shown) {
        if (shown - count < 10) {
            step = -1;
        } else {
            step = (count - shown) / 4;
        }
    } else if (count > shown) {
        if (count - shown < 10) {
            step = 1;
        } else {
            step = (count - shown) / 4;
        }
    }
    m_MonteChanging = shown + step;
    if (m_TokenState == TOKEN_STATE_SHOWN) {
        if (step > 0) {
            if (m_TokenKind == TOKEN_KIND_MONTE) {
                snd::se::Play("", "SE_SYS_MOTMCoin_Get", snd::Fade(0.0f), 0.0f, 1.0f);
            }
        } else if (step < 0) {
            if (m_TokenKind == TOKEN_KIND_MONTE) {
                snd::se::Play("", "SE_SYS_MOTMCoin_Pay", snd::Fade(0.0f), 0.0f, 1.0f);
            } else if (m_TokenKind == TOKEN_KIND_STAR_PIECE) {
                snd::se::Play("", "SE_SYS_Star_Pay", snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }
    }
    // FAKE: a volatile read: makes the compiler read the count twice, as the original does.
    s32 shownNow = *static_cast<volatile s32*>(&m_MonteChanging);
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num", "Shop_Token_Num", shownNow, 0, 0, 0);
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num_Sdw", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
}

/** Starts the item display of the shop-style info. */
void Status::setupItem() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 have = 0;
    for (s32 i = 0; i < pouch::HAVE_ITEM_COUNT; i++) {
        if (pouch->haveItems[i] != pouch::ITEM_NULL) {
            have++;
        }
    }
    pouch = pouch::g_PouchData;
    s32 slots = pouch->checkItem("ITEM_KEY_POUCH") != 0 ? 20 : 15;
    s32 free = 0;
    for (s32 i = 0; i < slots; i++) {
        if (pouch->haveItems[i] == pouch::ITEM_NULL) {
            free++;
        }
    }
    s32 max = free + have;
    m_Layer.setPartText("Lct_Info_Shop_01", "Txt_Title", "Shop_Info_01");
    m_Layer.setPartText("Lct_Info_Shop_01", "Txt_Num_Top", "Shop_Info_Num_Top", have, 0, 0, 0);
    m_Layer.setPartText("Lct_Info_Shop_01", "Txt_Num_Top_Sdw", "Shop_Info_Num_Top", have, 0, 0, 0);
    m_Layer.setPartText("Lct_Info_Shop_01", "Txt_Num_Bottom", "Shop_Info_Num_Bottom", max, 0, 0, 0);
    m_Layer.setPartText("Lct_Info_Shop_01", "Txt_Num_Bottom_Sdw", "Shop_Info_Num_Bottom", max, 0, 0, 0);
}

/** Shows the item counts; `yuu` leaves the layout as it is (the StatusItemOn_yuu native). */
void Status::itemOn(bool yuu) {
    if (yuu) {
        m_ShopItemOn = true;
        setupItem();
        m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_Type_Item", 0, false, false, false);
        m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_In", 1, false, false, false);
        return;
    }
    m_TokenKind = TOKEN_KIND_ITEM;
    setupItem();
    m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_Type_Item", 0, false, false, false);
    m_Layer.playPartAnim("Lct_Info_Shop_01", "Info_Shop_In", 1, false, false, false);
    m_Layer.show();
    m_Layer.playAnim("Shop_Normal_Layout_TokenOff", 1, false, false, false);
}

/** Shows the counter of shine sprites. */
void Status::shineOn() {
    m_TokenKind = TOKEN_KIND_SHINE;
    m_MonteChanging = pouch::g_PouchData->superCoin;
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num_Sdw", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
    m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_Type_Shine", 0, false, false, false);
    if (m_TokenState != TOKEN_STATE_SHOWN) {
        m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_In", 1, false, false, false);
        m_TokenState = TOKEN_STATE_IN;
    }
    m_Layer.show();
    m_Layer.playAnim("Shop_Normal_Layout_TokenOn", 1, false, false, false);
}

/** Shows the counter of star pieces. */
void Status::starPieceOn() {
    m_TokenKind = TOKEN_KIND_STAR_PIECE;
    m_MonteChanging = pouch::g_PouchData->starPiece;
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
    m_Layer.setPartText("Lct_Info_Token", "Txt_Num_Sdw", "Shop_Token_Num", m_MonteChanging, 0, 0, 0);
    m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_Type_Starpiece", 0, false, false, false);
    if (m_TokenState != TOKEN_STATE_SHOWN) {
        m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_In", 1, false, false, false);
        m_TokenState = TOKEN_STATE_IN;
    }
    m_Layer.show();
    m_Layer.playAnim("Shop_Normal_Layout_TokenOn", 1, false, false, false);
}

/** One frame of the bar: counts towards the pouch's numbers, unless a script holds them. */
void Status::update() {
    if (!prepare()) {
        return;
    }
    if (m_CountsHeld == 0) {
        switch (m_TokenKind) {
            case TOKEN_KIND_MONTE:
                updateTokenCount(pouch::g_PouchData->yuugijouWork.monte);
                break;
            case TOKEN_KIND_STAR_PIECE:
                updateTokenCount(pouch::g_PouchData->starPiece);
                break;
            case TOKEN_KIND_SHINE:
                updateTokenCount(pouch::g_PouchData->superCoin);
                break;
            case TOKEN_KIND_ITEM:
                setupItem();
                break;
        }
        if (m_ShopItemOn) {
            setupItem();
        }
    }
    if (m_TokenState == TOKEN_STATE_IN) {
        if (m_Layer.isPartAnimEnd("Lct_Info_Token", 1)) {
            m_TokenState = TOKEN_STATE_SHOWN;
        }
    } else if (m_TokenState == TOKEN_STATE_OUT) {
        if (m_Layer.isPartAnimEnd("Lct_Info_Token", 1)) {
            m_TokenState = TOKEN_STATE_NONE;
            m_Layer.playPartAnim("Lct_Info_Token", "Info_Token_Hide", 1, false, false, false);
        }
    }
    m_Layer.update();
    m_KeyLayer.update();
}

/** The entry of s_UISelectWindowData for the window's kind, or null. */
const UISelectWindowData* SelectWork::getWindowData() const {
    s32 index = getKindIndex();
    wld::res::ResElf* elf = g_Wld->m_UiData.getAs<wld::res::ResElf>();
    if (elf->m_File != nullptr) {
        const UISelectWindowData* data = static_cast<const UISelectWindowData*>(
            elf->getSymbol("wld::fld::data::s_UISelectWindowData"));
        if (data != nullptr) {
            return &data[index];
        }
    }
    return nullptr;
}

/** Moves the cursor towards the selected row, half the way each frame unless `immediate`. */
void SelectWork::updateCursorPos(bool immediate) {
    s32 index = getKindIndex();
    const UISelectWindowData* data = static_cast<const UISelectWindowData*>(
        g_Wld->m_UiData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_UISelectWindowData"));
    f32 x = basePos.get_x() + data[index].offsetX;
    f32 y = basePos.get_y() - rowHeight * (cursor - top);
    if (!immediate) {
        x = cursorPos.x + (x - cursorPos.x) * 0.5f;
        y = cursorPos.y + (y - cursorPos.y) * 0.5f;
    }
    cursorPos.x = x;
    cursorPos.y = y;
}

/** `name` with the animation prefix of the window's kind. */
std::string SelectWindow::getAnimName(const char* name) {
    s32 index = m_Work->getKindIndex();
    const UISelectWindowData* data = static_cast<const UISelectWindowData*>(
        g_Wld->m_UiData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_UISelectWindowData"));
    return std::string(data[index].animPrefix) + std::string(name);
}

/** Puts the select window's work back to nothing chosen. */
void ResetSelectWork(SelectWork* work) {
    work->flags = 0;
    work->kind.type = SELECT_VALUE_INT;
    work->kind.value.i = 0;
    std::memset(&work->step, 0, offsetof(SelectWork, pad_994) - offsetof(SelectWork, step));
    work->basePos = work->rowPos = math::Vec3Static::Zero();
    work->rowHeight = 0.0f;
    work->hasLayout = false;
}

SelectWindow::SelectWindow(Manager* manager)
    : Item(manager),
      m_Price(0),
      m_NeedBp(0),
      m_Work(&m_WorkData),
      m_EraseRequest(SELECT_ERASE_NONE),
      m_EraseCount(0),
      m_EraseIndex(0),
      m_ShowLine(0),
      m_Arg(-1),
      m_BuildStep(SELECT_BUILD_LOAD) {
    ResetSelectWork(&m_WorkData);
    m_WorkData.closesOnDecide = false;
    m_Node = g_SceneNodes->addNode("SelectWindow");
    build();
}

/** Loads the cursor layout, then the window of the kind the work holds. */
void SelectWindow::build() {
    m_Layer.setup("Cursor_Finger", m_Node, FindScene("fldScene2d"), false);
    m_Layer.setOnLoaded([this] { m_Layer.hideOutOfLine(); });
    buildWindow(m_Work->getKindIndex());
}

/** Loads the window layout of kind `kind`. */
void SelectWindow::buildWindow(s32 kind) {
    Layer& layer = m_WindowLayer;
    SceneNode* root = m_Node;
    gfx::SceneObj* scene = FindScene("fldScene2d");
    const UISelectWindowData* data = static_cast<const UISelectWindowData*>(
        g_Wld->m_UiData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_UISelectWindowData"));
    layer.setup(data[kind].layoutName, root, scene, false);
    m_WindowLayer.setOnLoaded([kind, this] {
        m_WindowLayer.hideOutOfLine();
        if (m_WindowLayer.m_Model != nullptr) {
            m_WindowLayer.m_Model->m_Translate = math::Vec3(0.0f, 0.0f, -2000.0f)._v;
        }
        m_WindowLayer.setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
        const char* keyLabel = "Wdw_Select_Item_Key";
        if (kind == WINMGR_SELECT_SHOP_RECEIVE) {
            keyLabel = "Wdw_Select_Item_Key_03";
        }
        if (kind == WINMGR_SELECT_MODE_PARTYDOWN || kind == WINMGR_SELECT_MODE_MARIOLEVELDOWN) {
            keyLabel = "Wdw_Select_Item_Key_02";
        }
        m_WindowLayer.setText(std::string("Txt_Key"), std::string(keyLabel));
    });
}

SelectWindow::~SelectWindow() {
    m_Layer.finalize();
    m_WindowLayer.finalize();
    g_SceneNodes->removeNode(m_Node);
}

/** Whether update has built the window. */
bool SelectWindow::prepare() { return m_Prepared; }

/** The title shown with the next window. */
void SelectWindow::setArgTitle(const char* title) {
    if (title != nullptr) {
        m_ArgTitle = std::string(title);
    } else {
        m_ArgTitle.clear();
    }
}

}  // namespace hud
}  // namespace ui

/** The requests' contents labels (src/script/gor_Irai.cpp). */
// Kept (possibly original): hidden visibility, here and below: the original reaches it as from its own file.
extern const wld::btl::unit::UnitWork s_IraiContents[] __attribute__((visibility("hidden")));
namespace gor_Irai {
/** The label of the client of request `no`. */
const char* GetIraiClient(s32 no);
}  // namespace gor_Irai

namespace ui {
namespace hud {

namespace {

/** The entry of s_UISelectWindowData for the kind `work` holds. */
inline const UISelectWindowData& KindData(const SelectWork* work) {
    s32 index = work->getKindIndex();
    const UISelectWindowData* data = static_cast<const UISelectWindowData*>(
        g_Wld->m_UiData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_UISelectWindowData"));
    return data[index];
}

/** The part locator of row `index`: "Lct_Pos_01" to "Lct_Pos_10", the rows taking turns. */
inline std::string RowLocator(s32 index) {
    s32 number = index % 10 + 1;
    // FAKE: the length is written out; without it the compiler builds the string in another way.
    std::string name("Lct_Pos_", 8);
    if (number < 10) {
        name += "0";
    }
    name += std::to_string(number);
    return name;
}

/** The part locator of a row number kept in a byte (hideRows). */
inline std::string RowLocator(u8 index) {
    u8 number = index % 10 + 1;
    std::string name = "Lct_Pos_";
    if (number < 10) {
        name += "0";
    }
    name += std::to_string(number);
    return name;
}

/**
 * The name that the event flags of window kind `kind` carry for the items seen, empty for the kinds without
 * them.
 */
// The order of the cases matters for getSeenFlag, where this is inlined.
inline std::string SeenFlagKind(s32 kind) {
    std::string name("");
    switch (kind) {
    case WINMGR_SELECT_MODE_ACMASTER:
        name = "ACTATSUJIN";
        break;
    case WINMGR_SELECT_MODE_QUEST:
        name = "QUEST";
        break;
    case WINMGR_SELECT_MODE_JOHOYAPERFECT:
        name = "JOHOYAPERFECT";
        break;
    case WINMGR_SELECT_MODE_LUIGI:
        name = "LUIGI";
        break;
    case WINMGR_SELECT_MODE_SEVENWONDERS:
        name = "SEVENWONDERS";
        break;
    case WINMGR_SELECT_MODE_MOKORIM:
        name = "MOKORIM";
        break;
    }
    return name;
}

/** Nothing calls this. */
// FAKE: a second user of SeenFlagKind's switch table keeps it a table of 8-byte pointers.
__attribute__((used)) static std::string KeepSeenFlagKindTable(s32 kind) {
    return SeenFlagKind(kind);
}

/** Whether row `index` is inside the window's view. */
inline bool IsRowShown(const SelectWork* work, s32 index) {
    f32 y = work->rowHeight * -index + 0.0f + work->scroll;
    if (work->rowHeight + work->rowHeight > y) {
        return y > -work->rowHeight * KindData(work).rowCount;
    }
    return false;
}

}  // namespace

/** Closes the window with its sound, and takes the cursor and the explanation away. */
void SelectWindow::close() {
    snd::se::Play("", "SE_SYS_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
    m_WindowLayer.playAnim(getAnimName("Out").c_str(), 0, false, false, false);
    g_Manager->m_Explain->out(1);
    m_Layer.hideOutOfLine();
    m_ArgTitle.clear();
    if (!SeenFlagKind(m_Work->getKindIndex()).empty()) {
        setSeenFlag(m_Work->cursor);
    }
    m_BuildStep = SELECT_BUILD_CLOSE;
}

/** Whether item `index` was seen before. */
inline bool IsSeenFlag(SelectWindow* self, s32 index) {
    std::string flag = self->getSeenFlag(index);
    return !flag.empty() && pouch::g_Switch->getGswf(flag.c_str());
}

/** Sets the event flag that item `index` was seen. */
void SelectWindow::setSeenFlag(s32 index) {
    std::string flag = getSeenFlag(index);
    if (!flag.empty()) {
        bool seen = IsSeenFlag(this, index);
        if (!seen) {
            pouch::g_Switch->setGswf(flag.c_str(), true);
        }
    }
}

/** The name of the event flag that item `index` was seen, "GSWF_EVT_<kind>_ADDED_<id>". */
std::string SelectWindow::getSeenFlag(s32 index) {
    s32 kind = m_Work->getKindIndex();
    std::string name = SeenFlagKind(kind);
    const auto* item = &m_Work->items[index];
    s32 id = static_cast<u16>(item->itemId);
    if (kind == WINMGR_SELECT_MODE_JOHOYAPERFECT) {
        id = johoya::g_Data.m_Entries[static_cast<s64>(index)].m_No;
    }
    return std::string("GSWF_EVT_") + name + std::string("_ADDED_") + std::to_string(id);
}

/** Gives the rows in view their look and their kind of price as the window opens. */
void SelectWindow::setupRows() {
    m_WindowLayer.playAnim(m_ShowLine != 0 ? "Wdw_Select_Item_Line_On" : "Wdw_Select_Item_Line_Off", 3,
                           false, false, false);
    SelectWork* work = g_Manager->m_SelectWindow->m_Work;
    if (work->rowHeight == 0.0f) {
        work->rowHeight = 74.0f;
    }
    if (work->itemCount > 0) {
        for (s32 i = 0; i < work->itemCount; i++) {
            if (!IsRowShown(m_Work, i)) {
                continue;
            }
            s32 kind = m_Work->getKindIndex();
            std::string lct = RowLocator(i);
            if (!m_WindowLayer.m_Parts.empty()) {
                m_WindowLayer.showLocator(lct.c_str());
                const char* price;
                switch (kind) {
                case WINMGR_SELECT_SHOP_SELL:
                case WINMGR_SELECT_MODE_BADGEBUY:
                case WINMGR_SELECT_MODE_BADGESELL:
                case WINMGR_SELECT_MODE_BOTTAKURUCHANGE:
                case WINMGR_SELECT_MODE_BOTTAKURU100:
                case WINMGR_SELECT_MODE_BOTTAKURU_WIN:
                case WINMGR_SELECT_MODE_BOTTAKURU_DOU:
                    price = "Price_Coin";
                    break;
                case WINMGR_SELECT_MODE_BADGECHANGE:
                    price = "Price_StarPiece";
                    break;
                case WINMGR_SELECT_MODE_BTERESACHANGE:
                    price = "Price_Monte";
                    break;
                default:
                    price = "Price_Off";
                    break;
                }
                playRowAnim(i, "Default", 0, -1);
                playRowAnim(i, price, 3, -1);
                playRowAnim(i, "Icon_On", 4, -1);
            }
        }
    }
    m_BuildStep++;
}

/** Draws the rows, or takes the erased item out of the list and closes the rows up over it. */
void SelectWindow::updateErase() {
    SelectWork* work = g_Manager->m_SelectWindow->m_Work;
    // Every step but the first draws the rows closing up over the erased one.
    bool erasing = true;
    switch (m_EraseRequest) {
    case SELECT_ERASE_NONE: {
        erasing = false;
        f32 rowHeight = m_Work->rowHeight;
        f32 scroll = m_Work->scroll;
        const UISelectWindowData& data = KindData(m_Work);
        if (data.cursorLct != nullptr) {
            if (gfx::lct::Locator* locator = m_WindowLayer.findLocator(data.cursorLct)) {
                f32 y = scroll + (rowHeight * 0.5f + rowHeight * -0.0f);
                locator->m_IsEnabled = true;
                locator->m_Translate->setY(y);
            }
        }
        for (s32 i = 0; i < work->itemCount; i++) {
            drawRow(1.0f, i, -1);
        }
        break;
    }
    case SELECT_ERASE_START:
        m_Layer.hideOutOfLine();
        playRowAnim(m_EraseIndex, "Deposit", 2, -1);
        m_EraseRequest++;
        break;
    case SELECT_ERASE_WAIT_ANIM: {
        // Waits for the row's animation on channel 2 to end.
        std::string lct = RowLocator(m_EraseIndex);
        BindModel* model = m_WindowLayer.findPartModel(lct.c_str());
        gfx::ModelAnim* anim = model != nullptr ? model->m_Obj->m_AnimSet->m_Anims[2].get() : nullptr;
        if (anim == nullptr || anim->isEnd()) {
            m_EraseRequest++;
        }
        break;
    }
    case SELECT_ERASE_REMOVE: {
        {
            std::string lct = RowLocator(m_EraseIndex);
            m_WindowLayer.removeAnime(lct.c_str(), 2);
        }
        playRowAnim(m_EraseIndex, "Default", 0, -1);
        // The badges' pouch indices after the one sold close up.
        if (m_Work->getKindIndex() == WINMGR_SELECT_MODE_BADGESELL) {
            u16 erased = m_Work->items[m_EraseIndex].pouchIndex;
            for (s32 i = 0; i < m_Work->itemCount; i++) {
                if (m_Work->items[i].pouchIndex > erased) {
                    m_Work->items[i].pouchIndex--;
                }
            }
        }
        for (s32 i = m_EraseIndex; i < m_Work->itemCount - 1; i++) {
            m_Work->items[i] = m_Work->items[i + 1];
        }
        m_Work->itemCount--;
        m_EraseCount = 5;
        m_EraseRequest++;
        break;
    }
    case SELECT_ERASE_CLOSE_UP:
        if (m_EraseCount-- <= 1) {
            m_EraseRequest = SELECT_ERASE_END;
            m_EraseCount = 0;
        }
        break;
    case SELECT_ERASE_END:
        if (m_Work->itemCount > 0 && m_Work->cursor >= m_Work->itemCount) {
            m_Work->cursor = m_Work->itemCount - 1;
            if (m_Work->top > 0 && m_Work->cursor - m_Work->top < 3) {
                m_Work->top--;
            }
            m_Layer.show();
            SelectWork* w = m_Work;
            s32 kind = w->getKindIndex();
            f32 offsetX = static_cast<const UISelectWindowData*>(
                              g_Wld->m_UiData.getAs<wld::res::ResElf>()->getSymbol(
                                  "wld::fld::data::s_UISelectWindowData"))[kind]
                              .offsetX;
            f32 x = w->basePos.get_x() + offsetX;
            f32 y = w->basePos.get_y() - (w->cursor - w->top) * w->rowHeight;
            w->cursorPos.x = x;
            w->cursorPos.y = y;
        }
        m_EraseRequest = SELECT_ERASE_NONE;
        break;
    }
    if (erasing) {
        // The rows close up over the erased one while m_EraseCount runs down.
        for (s32 i = 0; i < m_Work->itemCount; i++) {
            if (i >= m_EraseIndex) {
                drawRow((5 - m_EraseCount) / 5.0f, i, i + 1);
            } else {
                drawRow(1.0f, i, -1);
            }
        }
        s32 last = m_Work->itemCount;
        if (IsRowShown(m_Work, last)) {
            std::string lct = RowLocator(last);
            m_WindowLayer.hideLocator(lct.c_str());
        }
    }
    if (m_Layer.m_Model != nullptr) {
        m_Layer.m_Model->m_Translate = math::Vec3(work->cursorPos.x, work->cursorPos.y, 1.0f)._v;
    }
}

/** One frame of the window: builds it, draws its rows or waits for its closing animation. */
void SelectWindow::update() {
    switch (m_BuildStep) {
    case SELECT_BUILD_LOAD:
        if (m_WindowLayer.m_Parts.empty() || m_Layer.m_Parts.empty()) {
            break;
        }
        m_Prepared = true;
        m_BuildStep = SELECT_BUILD_IDLE;
        break;
    case SELECT_BUILD_ROWS:
        setupRows();
        break;
    case SELECT_BUILD_OPEN:
        updateErase();
        break;
    case SELECT_BUILD_CLOSE: {
        // Waits for the window's closing animation, then hides everything.
        if (!m_WindowLayer.m_Parts.empty()) {
            gfx::ModelAnim* anim = m_WindowLayer.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
            if (anim != nullptr && !anim->isEnd()) {
                break;
            }
        }
        m_WindowLayer.hideOutOfLine();
        g_Manager->m_SelectWindow->m_WindowLayer.hideOutOfLine();
        g_Manager->m_SelectWindow->m_Layer.hideOutOfLine();
        m_Arg = -1;
        m_BuildStep = SELECT_BUILD_IDLE;
        break;
    }
    default:
        break;
    }
    m_Layer.update();
    m_WindowLayer.update();
}

/** Keeps the price (and the BP of a badge) of item `index` for the shop window kinds. */
void SelectWindow::setSelectValue(s32 kind, s32 index) {
    const SelectWork::Item& item = m_Work->items[index];
    switch (kind) {
    case WINMGR_SELECT_MODE_BOTTAKURUCHANGE:
        m_Price = item.value;
        break;
    case WINMGR_SELECT_MODE_BOTTAKURU100:
        m_Price = item.value;
        break;
    case WINMGR_SELECT_MODE_BOTTAKURU_WIN:
        m_Price = item.value;
        break;
    case WINMGR_SELECT_MODE_BOTTAKURU_DOU:
        m_Price = item.value;
        break;
    case WINMGR_SELECT_MODE_BTERESACHANGE: {
        u16 itemId = item.itemId;
        m_Price = item.value;
        const wld::fld::item::ItemData* data = static_cast<const wld::fld::item::ItemData*>(
            g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
        m_NeedBp = data[itemId].needBp;
        break;
    }
    default:
        break;
    }
}

/** Sets whether item `index` can be chosen; with `sameMode` every other row of the same item too. */
void SelectWindow::setSelectable(s32 index, bool selectable, bool sameMode) {
    SelectWork* work = m_Work;
    if (!sameMode) {
        SelectWork::Item& item = work->items[index];
        item.flags = (item.flags & ~ITEM_UNSELECTABLE) | (selectable ? 0 : ITEM_UNSELECTABLE);
        playRowAnim(index, "Default", 0, -1);
        return;
    }
    // The other rows of the same item follow it.
    s16 itemId = work->items[index].itemId;
    for (s32 i = 0; i < m_Work->itemCount; i++) {
        SelectWork::Item& item = m_Work->items[i];
        if (i != index && item.itemId == itemId) {
            if (selectable) {
                item.flags &= ~ITEM_UNSELECTABLE;
            } else {
                item.flags |= ITEM_UNSELECTABLE;
            }
            playRowAnim(i, "Default", 0, -1);
        }
    }
}

/** The name of a row's animation. */
inline std::string RowAnimName(const char* prefix, const char* anim) {
    return std::string(prefix) + std::string(anim);
}

/**
 * Plays animation `anim` (Default, Select, Push, or their Disable forms) on channel `channel` of row `index`,
 * from `frame` when not negative.
 */
void SelectWindow::playRowAnim(s32 index, const char* anim, s32 channel, s32 frame) {
    if (m_Work->items[index].flags & ITEM_DISABLED) {
        if (strcmp(anim, "Default") == 0) {
            anim = "Disable";
        } else if (strcmp(anim, "Push") == 0) {
            anim = "DisablePush";
        } else if (strcmp(anim, "Select") == 0) {
            anim = "DisableSelect";
        }
    }
    std::string lct = RowLocator(index);
    std::string name = RowAnimName(KindData(m_Work).rowAnimPrefix, anim).c_str();
    const char* lctName = lct.c_str();
    // FAKE: an empty asm: the locator's text is read before the empty test.
    FAKE_VALUE(lctName);
    const char* animName = name.c_str();
    if (m_WindowLayer.m_Parts.empty()) {
        return;
    }
    BindModel* model = m_WindowLayer.findPartModel(lctName);
    if (model == nullptr || !model->m_Obj->m_AnimSet->hasAnime(animName)) {
        return;
    }
    m_WindowLayer.playPartAnim(lct.c_str(), name.c_str(), channel, true, false, false);
    if (frame >= 0) {
        m_WindowLayer.setPartAnimFrame(lct.c_str(), channel, frame);
        // The row stays on that frame.
        if (BindModel* part = m_WindowLayer.findPartModel(lct.c_str())) {
            if (gfx::ModelAnim* partAnim = part->m_Obj->m_AnimSet->m_Anims[channel].get()) {
                partAnim->m_Speed = 0.0f;
            }
        }
    }
}

/** Shows row `cursor` selected if it is in view, and row `prev` back as default. */
void SelectWindow::updateRowSelect(s32 cursor, s32 prev) {
    if (cursor >= 0 && IsRowShown(m_Work, cursor)) {
        playRowAnim(cursor, "Select", 0, -1);
    }
    if (prev >= 0) {
        playRowAnim(prev, "Default", 0, -1);
    }
}

/** Hides the ten row parts. */
void SelectWindow::hideRows() {
    for (s32 i = 0; i < 10; i++) {
        std::string lct = RowLocator(static_cast<u8>(i));
        m_WindowLayer.hideLocator(lct.c_str());
    }
}

/** Pointers to Mario's max HP/FP/BP (src/ui/hud/selector.cpp). */
extern s16* s_MarioStats[3] __attribute__((visibility("hidden")));

namespace {

/** The partners in row order (the selector keeps the same list). */
const u16 s_RowPartyIds[7] = {pouch::PARTY_CHRISTINE, pouch::PARTY_NOKOTARO, pouch::PARTY_CLOUD,  pouch::PARTY_YOSHI,
                              pouch::PARTY_VIVIAN,    pouch::PARTY_BARREL,   pouch::PARTY_CHUCHULINA};

/** What each row of Mario's level-up window adds (HP, FP, BP). */
const s32 s_LevelGains[3] = {5, 5, 3};

/** The icons of the partners, in row order. */
const char* const s_PartyIcons[7] = {"ICON_ID_BATTLE_KURIBO", "ICON_ID_BATTLE_KAME",   "ICON_ID_BATTLE_CLOUD",
                                     "ICON_ID_BATTLE_YOSHI",  "ICON_ID_BATTLE_VIVIAN", "ICON_ID_BATTLE_BOMB",
                                     "ICON_ID_BATTLE_CHUCHU"};
/** The texts of the seven rows of the WINMGR_SELECT_MODE_MOKORIM window; a row is checked once its text was read. */
// FAKE: `used`: without it the compiler shrinks the table to 4-byte offsets.
__attribute__((used)) const char* const s_AfterLabels[7] = {
    "salari_after_009", "salari_after_010", "salari_after_011", "salari_after_012",
    "salari_after_013", "salari_after_014", "salari_after_015"};

/** What the window reads of an entry of wld::fld::data::s_UIAcMasterData (UIAcMasterData in wld/fld/data/ui_data.h). */
struct AcMasterData {
    const char* name;      // the master's message label
    const char* readFlag;  // 0x8: the message that is read once the master is
    u8 pad_10[0x28 - 0x10];
    const char* icon;  // 0x28
    u8 pad_30[0x38 - 0x30];
};

/** The node of the row's locator `lct` called `node`, as long as its text pane lives. */
inline gfx::shapes::TextPane* FindRowPane(Layer& layer, const char* lct, const char* node) {
    UI* ui = layer.findUI(lct, node);
    if (ui == nullptr) {
        return nullptr;
    }
    return ui->m_TextPane.get();
}

/** The icon texture of the item called `id`, or null when it has none. */
inline const char* GetItemIconTexture(Manager* manager, const char* id) {
    const wld::fld::item::ItemData* item = wld::fld::item::GetData(id);
    if (item == nullptr || item->icon == nullptr) {
        return nullptr;
    }
    return manager->getIconTextureName(item->icon, true);
}

/** The Yoshi's icon by its colour. */
inline const char* YoshiIcon(s8 color) {
    switch (color) {
    case pouch::PARTY_COLOR_GREEN:
        return "ICON_ID_BATTLE_YOSHI";
    case pouch::PARTY_COLOR_RED:
        return "ICON_ID_BATTLE_YOSHI_RED";
    case pouch::PARTY_COLOR_BLUE:
        return "ICON_ID_BATTLE_YOSHI_BLUE";
    case pouch::PARTY_COLOR_ORANGE:
        return "ICON_ID_BATTLE_YOSHI_ORANGE";
    case pouch::PARTY_COLOR_PINK:
        return "ICON_ID_BATTLE_YOSHI_PINK";
    case pouch::PARTY_COLOR_BLACK:
        return "ICON_ID_BATTLE_YOSHI_BLACK";
    default:
        return "ICON_ID_BATTLE_YOSHI_WHITE";
    }
}

/** Nothing calls this. */
// FAKE: a second user of YoshiIcon's switch table keeps it a table of 8-byte pointers.
__attribute__((used)) static const char* KeepYoshiIconTable(s8 color) {
    return YoshiIcon(color);
}

/** The icon of the party select window's row for partner `partner`; the Yoshi's follows its colour. */
inline const char* PartyIcon(u32 partner) {
    const char* icon = s_PartyIcons[partner];
    if (strcmp(icon, "ICON_ID_BATTLE_YOSHI") == 0) {
        icon = YoshiIcon(pouch::g_PouchData->party[pouch::PARTY_YOSHI].color);
    }
    return icon;
}

/** Prints `text` in the style of message `label` through a copy of the pane's writer. */
inline void PrintRowText(gfx::shapes::TextPane* pane, const std::string& label, const char16_t* text,
                         s32 length) {
    msg::TextWriter writer(*pane->m_Writer);
    writer.StartPrint();
    writer.resetCursor();
    msg::SetTextStyle(&writer, label.c_str());
    PrintTextWriter(&writer, text, length);
    writer.EndPrint();
}

/** Whether the model on locator `lct` of `layer` has an animation on channel `channel`. */
inline bool HasPartAnim(Layer& layer, const char* lct, s32 channel) {
    BindModel* part = layer.findPartModel(lct);
    return part != nullptr && part->m_Obj->m_AnimSet->m_Anims[channel].get() != nullptr;
}

}  // namespace

/**
 * Draws row `index` at height `y`: its name, icon and price by the window's kind, with the marks for new, checked,
 * worn and unavailable items.
 */
void DrawRowParts(SelectWindow* self, s32 index, const wld::fld::item::ItemData* item, u16 rowFlags, f32 y,
                  s32 price) {
    s32 kind = self->m_Work->getKindIndex();
    f32 height = self->m_Work->rowHeight;
    const char* nameLabel = item->labelName;
    const char* texture = GetItemIconTexture(g_Manager, item->id);
    std::string lct = RowLocator(index);
    if (self->m_WindowLayer.m_Parts.empty()) {
        return;
    }
    self->m_WindowLayer.showLocator(lct.c_str());
    self->playRowAnim(index, (rowFlags & ITEM_EQUIPPED) ? "Equip_On" : "Equip_Off", 5, -1);

    std::string rowLabel = "";
    const char* priceAnim = "Price_Off";
    bool showIcon = true;
    bool isNew = false;
    u16 flags = self->m_Work->items[index].flags;
    bool checked = (flags & ITEM_CHECKED) != 0;

    switch (kind) {
    case WINMGR_SELECT_SHOP_SELL:
    case WINMGR_SELECT_MODE_BADGEBUY:
    case WINMGR_SELECT_MODE_BADGESELL:
    case WINMGR_SELECT_MODE_BOTTAKURUCHANGE:
    case WINMGR_SELECT_MODE_BOTTAKURU100:
    case WINMGR_SELECT_MODE_BOTTAKURU_WIN:
    case WINMGR_SELECT_MODE_BOTTAKURU_DOU:
        priceAnim = "Price_Coin";
        break;
    case WINMGR_SELECT_MODE_PARTYSELECT:
    case WINMGR_SELECT_MODE_PARTYUP:
    case WINMGR_SELECT_MODE_PARTYDOWN: {
        u16 partner = self->m_Work->items[index].itemId;
        // The rows stand in the order of s_RowPartyIds.
        const char* name = nullptr;
        switch (partner) {
        case 0:
            name = "name_party0";
            break;
        case 1:
            name = "name_party1";
            break;
        case 2:
            name = "name_party4";
            break;
        case 3:
            name = pouch::g_PouchData->getYoshiName();
            break;
        case 4:
            name = "name_party5";
            break;
        case 5:
            name = "name_party2";
            break;
        case 6:
            name = "name_party6";
            break;
        }
        rowLabel.assign(name);
        texture = g_Manager->getIconTextureName(PartyIcon(partner), false);
        self->playRowAnim(index, "Open", 6, pouch::g_PouchData->party[s_RowPartyIds[partner]].lv);
        self->playRowAnim(index, "Open_Rank", 7, pouch::g_Switch->getGswf("GSWF_GOR_01_POWERUPYA_USTONE"));
        break;
    }
    case WINMGR_SELECT_MODE_MARIOLEVELUP: {
        u16 stat = self->m_Work->items[index].itemId;
        s32 value = *s_MarioStats[stat];
        s32 gain = s_LevelGains[stat];
        self->m_WindowLayer.setPartText(lct.c_str(), "Txt_Num1", "Wdw_Select_Item_01", value + gain, 0, 0, 0);
        self->m_WindowLayer.setPartText(lct.c_str(), "Txt_Num2", "Wdw_Select_Item_01", value, 0, 0, 0);
        self->playRowAnim(index, "Adjust_Up", 6, -1);
        const char* icon;
        const char* label;
        u16 which = self->m_Work->items[index].itemId;
        if (which == 2) {
            icon = "ICON_ID_COMMON_BP_ITEM";
            label = "MainMenuMario_Status_03";
        } else if (which == 1) {
            icon = "ICON_ID_COMMON_FP_ITEM";
            label = "MainMenuMario_Status_02";
        } else {
            icon = "ICON_ID_COMMON_HP_ITEM";
            label = "MainMenuMario_Status_01";
        }
        rowLabel.assign(label);
        texture = g_Manager->getIconTextureName(icon, true);
        break;
    }
    case WINMGR_SELECT_MODE_MARIOLEVELDOWN: {
        u16 stat = self->m_Work->items[index].itemId;
        s32 value = *s_MarioStats[stat];
        s32 gain = s_LevelGains[stat];
        self->m_WindowLayer.setPartText(lct.c_str(), "Txt_Num1", "Wdw_Select_Item_01", value - gain, 0, 0, 0);
        self->m_WindowLayer.setPartText(lct.c_str(), "Txt_Num2", "Wdw_Select_Item_01", value, 0, 0, 0);
        self->playRowAnim(index, "Adjust_Down", 6, -1);
        const char* icon;
        const char* label;
        u16 which = self->m_Work->items[index].itemId;
        if (which == 2) {
            icon = "ICON_ID_COMMON_BP_ITEM";
            label = "MainMenuMario_Status_03";
        } else if (which == 1) {
            icon = "ICON_ID_COMMON_FP_ITEM";
            label = "MainMenuMario_Status_02";
        } else {
            icon = "ICON_ID_COMMON_HP_ITEM";
            label = "MainMenuMario_Status_01";
        }
        rowLabel.assign(label);
        texture = g_Manager->getIconTextureName(icon, true);
        break;
    }
    case WINMGR_SELECT_MODE_BADGECHANGE:
        // FAKE: a jump: the branch's code stands after the switch's last case.
        goto starPiece;
    case WINMGR_SELECT_MODE_BTERESACHANGE:
        priceAnim = "Price_Monte";
        break;
    case WINMGR_SELECT_MODE_JOHOYAPERFECT: {
        s16 no = johoya::g_Data.m_Entries[static_cast<u16>(self->m_Work->items[index].itemId)].m_No;
        rowLabel.append(johoya::g_PerfectNews[no].list);
        bool seen = IsSeenFlag(self, index);
        std::string code(johoya::g_PerfectNews[no].code);
        isNew = !seen;
        bool read = msg::GetReadFlag(code.c_str());
        if (read) {
            checked = true;
        } else {
            priceAnim = "Price_Coin";
            price = 5;
        }
        showIcon = false;
        break;
    }
    case WINMGR_SELECT_MODE_LUIGI: {
        rowLabel = "gor_luigi_title_000" + std::to_string(index);
        bool seen = IsSeenFlag(self, index);
        std::string flag = "gor_luigi_talk_000" + std::to_string(index);
        isNew = !seen;
        bool read = msg::GetReadFlag(flag.c_str());
        if (read) {
            checked = true;
        }
        showIcon = false;
        break;
    }
    case WINMGR_SELECT_MODE_SEVENWONDERS: {
        rowLabel = "stg3_tou_hushigi_list_" + std::to_string(index + 1);
        bool seen = IsSeenFlag(self, index);
        std::string flag = "stg3_tou_hushigi_1" + std::to_string(index + 1);
        isNew = !seen;
        bool read = msg::GetReadFlag(flag.c_str());
        if (read) {
            checked = true;
        }
        showIcon = false;
        break;
    }
    case WINMGR_SELECT_MODE_MOKORIM: {
        rowLabel = "salari_after_008_0" + std::to_string(index + 1);
        const char* node = KindData(self->m_Work).extraNode;
        if (node != nullptr) {
            self->m_WindowLayer.setPartText(lct.c_str(), node, "salari_after_008_00", index + 1, 0, 0, 0);
        }
        bool seen = IsSeenFlag(self, index);
        isNew = !seen;
        bool read = msg::GetReadFlag(s_AfterLabels[index]);
        priceAnim = "Txt2_On";
        if (read) {
            checked = true;
        }
        showIcon = false;
        break;
    }
    case WINMGR_SELECT_MODE_JOHOYAKETI:
        rowLabel.assign(johoya::g_KetiNews[static_cast<u16>(self->m_Work->items[index].itemId)].list);
        showIcon = false;
        break;
    case WINMGR_SELECT_MODE_QUEST: {
        const wld::btl::unit::UnitWork& title = s_IraiContents[static_cast<u16>(self->m_Work->items[index].itemId) - 1];
        rowLabel.assign(reinterpret_cast<const char*>(title.getEventFunc()));
        bool seen = IsSeenFlag(self, index);
        isNew = !seen;
        const char* node = KindData(self->m_Work).extraNode;
        if (node != nullptr) {
            const char* client = gor_Irai::GetIraiClient(static_cast<u16>(self->m_Work->items[index].itemId));
            self->m_WindowLayer.setPartText(lct.c_str(), node, client);
        }
        showIcon = false;
        break;
    }
    case WINMGR_SELECT_MODE_ACMASTER: {
        u32 no = static_cast<u16>(self->m_Work->items[index].itemId);
        bool seen = IsSeenFlag(self, index);
        isNew = !seen;
        const AcMasterData* masters = nullptr;
        wld::res::ResElf* elf = g_Wld->m_UiData.getAs<wld::res::ResElf>();
        if (elf->m_File != nullptr) {
            masters = static_cast<const AcMasterData*>(elf->getSymbol("wld::fld::data::s_UIAcMasterData"));
        }
        if (masters != nullptr && masters[no].name != nullptr) {
            rowLabel.assign(masters[no].name);
            if (masters[no].readFlag != nullptr && msg::GetReadFlag(masters[no].readFlag)) {
                checked = true;
            }
            if (masters[no].icon != nullptr) {
                texture = g_Manager->getIconTextureName(masters[no].icon, true);
            }
        }
        break;
    }
    default:
        break;
    starPiece:
        priceAnim = "Price_StarPiece";
        break;
    }

    self->playRowAnim(index, self->m_Work->cursor == index ? "Select" : "Default", 0, -1);
    {
        std::string part = RowLocator(index);
        if (HasPartAnim(self->m_WindowLayer, part.c_str(), 1) && self->m_WindowLayer.isPartAnimEnd(part.c_str(), 1)) {
            self->m_WindowLayer.removeAnime(part.c_str(), 1);
        }
    }
    self->playRowAnim(index, priceAnim, 3, -1);
    self->playRowAnim(index, showIcon ? "Icon_On" : "Icon_Off", 4, -1);
    const char* checkAnim = checked ? ((flags & ITEM_CHECKED_MANY) ? "Check2_On" : "Check_On") : "Check_Off";
    if (flags & ITEM_ORDERED) {
        checkAnim = "Order_On";
    }
    self->playRowAnim(index, checkAnim, 8, -1);
    self->playRowAnim(index, isNew ? "New_On" : "New_Off", 9, -1);

    if (showIcon) {
        g_Manager->setIconTexture(self->m_WindowLayer.findPartModel(lct.c_str())->m_Obj->getG3dModel(), "Cmn_Dummy_AM",
                                  texture);
        BindModel* part = self->m_WindowLayer.findPartModel(lct.c_str());
        if (gfx::UiGrayScaleComponent* gray = gfx::FindComponent<gfx::UiGrayScaleComponent>(part->m_Obj)) {
            gray->setMaterialRate("Mt_Icon", (flags & ITEM_GRAY) ? 1.0f : 0.0f);
        }
    }

    // The row's name: in the message of its kind, or the kind's own label.
    if (gfx::shapes::TextPane* pane = FindRowPane(self->m_WindowLayer, lct.c_str(), KindData(self->m_Work).nameNode)) {
        const char* format = KindData(self->m_Work).nameLabel;
        if (format == nullptr) {
            msg::TextWriter writer(*pane->m_Writer);
            writer.StartPrint();
            writer.resetCursor();
            msg::PrintLabel(&writer, rowLabel.c_str());
            writer.EndPrint();
        } else {
            std::string label(format);
            const char* name = rowLabel.empty() ? nameLabel : rowLabel.c_str();
            msg::pm2::InsertValues values;
            if (name != nullptr) {
                values.values[0] = msg::Message::Value(name);
            }
            char16_t text[0x40];
            s32 length = msg::pm2::ExpandText(values, text, 0x80, label.c_str());
            PrintRowText(pane, label, text, length);
        }
    }
    // The price (the message turns a negative one into nothing).
    if (gfx::shapes::TextPane* pane = FindRowPane(self->m_WindowLayer, lct.c_str(), "Txt_Price")) {
        std::string label("Wdw_Select_Item_01");
        msg::pm2::InsertValues values;
        values.values[0] = msg::Message::Value(price);
        char16_t text[0x40];
        s32 length = msg::pm2::ExpandText(values, text, 0x80, label.c_str());
        PrintRowText(pane, label, text, length);
    }
    float32x4_t place = {0.0f, y + height * (index % 10), 0.0f, 0.0f};
    // FAKE: an empty asm: the place is computed before the row's model is looked up.
    FAKE_VALUE_FP(place);
    if (BindModel* part = self->m_WindowLayer.findPartModel(lct.c_str())) {
        part->m_Translate = place;
    }
}

/** Draws row `index`, moving it from row `from`'s place by `rate` when `from` is not negative. */
void SelectWindow::drawRow(f32 rate, s32 index, s32 from) {
    f32 rowHeight = m_Work->rowHeight;
    u16 itemId = m_Work->items[index].itemId;
    const wld::fld::item::ItemData* items = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    const wld::fld::item::ItemData* item = items != nullptr ? &items[itemId] : nullptr;
    u16 rowFlags = m_Work->items[index].flags;
    // The price the row shows, by the window's kind; none for the others.
    bool priceShown = false;
    s32 price = 0;
    switch (m_Work->getKindIndex()) {
    case WINMGR_SELECT_SHOP_SELL:
    case WINMGR_SELECT_SHOP_RECEIVE:
    case WINMGR_SELECT_MODE_BADGESELL:
        price = item->tradePrice;
        priceShown = true;
        break;
    case WINMGR_SELECT_MODE_BADGEBUY:
        price = item->price;
        priceShown = true;
        break;
    case WINMGR_SELECT_MODE_BADGECHANGE:
        price = item->starPiecePrice;
        priceShown = true;
        break;
    case WINMGR_SELECT_MODE_BOTTAKURUCHANGE:
    case WINMGR_SELECT_MODE_BOTTAKURU100:
    case WINMGR_SELECT_MODE_BOTTAKURU_WIN:
    case WINMGR_SELECT_MODE_BOTTAKURU_DOU:
    case WINMGR_SELECT_MODE_BTERESACHANGE:
        price = m_Work->items[index].value;
        priceShown = true;
        break;
    default:
        break;
    }
    // Where the row is: its own place, or on its way there from row `from`'s.
    f32 y = rowHeight * -index + 0.0f + m_Work->scroll;
    if (from >= 0) {
        f32 fromY = rowHeight * -from + 0.0f + m_Work->scroll;
        y += (1.0f - rate) * (fromY - y);
    }
    if (rowHeight + rowHeight > y && y > -rowHeight * KindData(m_Work).rowCount) {
        DrawRowParts(this, index, item, rowFlags, y, priceShown ? price : -1);
    }
}

/** Shows the scroll bar when the list has more items than rows. */
void SelectWindow::updateScrollAnim() {
    Layer& layer = m_WindowLayer;
    s32 count = m_Work->itemCount;
    if (count < KindData(m_Work).rowCount) {
        layer.playAnim(getAnimName("Scroll_Hide").c_str(), 4, false, false, false);
    } else {
        layer.playAnim(getAnimName("Scroll_In").c_str(), 4, false, false, false);
    }
}

/** Updates the scroll bar. */
void SelectWindow::updateScrollBar() {
    if (m_WindowLayer.m_Parts.empty()) {
        return;
    }
    const char* scrollName = KindData(m_Work).scrollName;
    BindModel* model = m_WindowLayer.findPartModel("Lct_Scroll");
    winScrollBar(model, m_Work->top, m_Work->itemCount, KindData(m_Work).rowCount - 1, std::string(scrollName));
    if (m_Work->getKindIndex() != WINMGR_SELECT_MODE_QUEST) {
        return;
    }
    winPlayTypeAnim(m_WindowLayer.findPartModel("Lct_Scroll"), std::string(scrollName), std::string("QuestCenter"));
}

/** Prints message `label` on the window's title. */
void SelectWindow::printTitle(const char* label) {
    if (m_WindowLayer.m_Model == nullptr || m_WindowLayer.m_Root == nullptr) {
        return;
    }
    UI* ui = m_WindowLayer.findUI("Txt_Title");
    if (ui == nullptr) {
        return;
    }
    gfx::shapes::TextPane* pane = ui->m_TextPane.get();
    if (pane == nullptr) {
        return;
    }
    // Printed through a copy of the pane's writer.
    msg::TextWriter writer(*pane->m_Writer);
    writer.StartPrint();
    writer.resetCursor();
    msg::PrintLabel(&writer, label);
    writer.EndPrint();
}

/** The title of the window's kind, with its addition for a list of one item or none. */
static inline std::string GetDefaultSelectTitle(SelectWindow* window) {
    const UISelectWindowData& data = KindData(window->m_Work);
    std::string title(data.title);
    if (window->m_Work->itemCount < 2 && data.titleSingle != nullptr) {
        title.append(data.titleSingle);
    }
    return title;
}

/** The title a script set, or the kind's. */
std::string SelectWindow::getTitle() {
    if (!m_ArgTitle.empty()) {
        return std::string(m_ArgTitle);
    }
    return GetDefaultSelectTitle(this);
}

/** Puts together the tattle log's list: the enemies of the tattle data, in the list's order. */
// Defined last, so that the lambda of its sort is numbered after SelectWindow's.
void winLogEnemyListMake(WinWork* wp) {
    wp->sortTypes[WIN_SORT_KIND_LOG_ENEMY] = 0;
    wp->logEnemyKnown = 0;
    wp->logEnemies.clear();
    for (s32 i = 0; i < GetMonosiriEntryCount(); i++) {
        const MonosiriData* entry = &GetMonosiriEntries()[i];
        if (entry->logText == nullptr) {
            continue;
        }
        wp->logEnemies.emplace_back(entry);
        if (IsMonosiriKnown(entry->kind)) {
            wp->logEnemyKnown++;
        }
    }
    if (!wp->logEnemies.empty()) {
        std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                  [](const MonosiriData* a, const MonosiriData* b) { return a->picture < b->picture; });
    }
    wp->logEnemyCursor = 0;
    wp->logEnemyTop = 0;
    wp->logEnemyCount = static_cast<s32>(wp->logEnemies.size());
}

/** The scene called `name` of the renderer, or null. */
// Defined last, so that its lambda is numbered after the others of the file.
gfx::SceneObj* FindScene(const char* name) {
    std::vector<gfx::Renderer::Entry>& scenes = gfx::g_Manager->m_Renderer->m_Entries;
    std::vector<gfx::Renderer::Entry>::iterator it = std::find_if(
        scenes.begin(), scenes.end(),
        [name](const gfx::Renderer::Entry& s) { return strcmp(s.m_Name, name) == 0; });
    if (it != scenes.end() && it->m_Obj != nullptr) {
        return dynamic_cast<gfx::SceneObj*>(it->m_Obj.get());
    }
    return nullptr;
}

}  // namespace hud
}  // namespace ui
