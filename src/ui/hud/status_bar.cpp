// The status bar of the HUD ("Info_Status"): HP, FP, star power, star points, coins and the key assignments.

#include <algorithm>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/shapes/text_pane.h"
#include "msg/pm2.h"
#include "msg/text_writer.h"
#include "ui/hud/hud.h"
#include "ui/hud/items.h"
#include "ui/layer.h"
#include "ui/manager.h"
#include "ui/ui.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "sys/system.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "gfx/filters/silhouette_resolver.h"

namespace ui {
/**
 * The name of the animation on channel `channel` of `model`, "" for none (src/ui/ui.cpp).
 */
// FAKE: `pure`: it only reads, so the names loaded before the call are still good after it, as in the original.
__attribute__((pure)) const char* GetPartAnimNameOf(BindModel* model, s32 channel);

namespace hud {

namespace {

/** Plays `name` on the status bar's whole layout on channel `channel`, from its start. */
inline void PlayStatusAnim(Layer* status, const char* name, s32 channel) {
    status->playAnim(name, channel, true, false, false);
}

/** Partner `id`'s entry in the pouch. */
inline const pouch::PouchParty& GetPouchParty(const pouch::PouchData* pouch, s32 id) {
    return pouch->party[id];
}

/** Whether the layout's own animation on channel `channel` has ended (or there is none). */
inline bool IsAnimEnd(Layer* layer, s32 channel) {
    if (layer->m_Parts.empty()) {
        return true;
    }
    gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
    if (anim == nullptr) {
        return true;
    }
    return anim->isEnd();
}

/** The name of the layout's own animation on channel `channel` ("" for none). */
inline const char* GetAnimName(Layer* layer, s32 channel) {
    if (layer->m_Parts.empty()) {
        return "";
    }
    gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
    return anim != nullptr ? anim->m_Name : "";
}

/** The name of the layout's own animation on channel `channel` ("" for none), for IsAnimEndAs. */
inline const char* GetAnimNameOf(Layer* layer, s32 channel) {
    if (layer->m_Parts.empty()) {
        return "";
    }
    // FAKE: asks ui.cpp's GetPartAnimNameOf instead of GetAnimName: its "" is another one than the "" above.
    return GetPartAnimNameOf(layer->m_Model, channel);
}

/** Whether the layout's animation on channel `channel` has ended and is `name`. */
inline bool IsAnimEndAs(Layer* layer, s32 channel, const char* name) {
    return IsAnimEnd(layer, channel) && strcmp(GetAnimNameOf(layer, channel), name) == 0;
}

/** Whether the layout's animation on channel `channel` is running. */
inline bool IsAnimPlaying(Layer* layer, s32 channel) {
    if (layer->m_Parts.empty()) {
        return false;
    }
    gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
    return anim != nullptr && anim->m_Speed != 0.0f;
}

/** Sets the speed of the layout's animation on channel `channel`. */
inline void SetAnimSpeed(Layer* layer, s32 channel, f32 speed) {
    if (!layer->m_Parts.empty()) {
        if (gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[channel].get()) {
            anim->m_Speed = speed;
        }
    }
}

/** The scene called `name` of the renderer, or null. */
inline gfx::SceneObj* FindScene(const char* name) {
    std::vector<gfx::Renderer::Entry>& scenes = gfx::g_Manager->m_Renderer->m_Entries;
    std::vector<gfx::Renderer::Entry>::iterator it = std::find_if(
        scenes.begin(), scenes.end(),
        [name](const gfx::Renderer::Entry& s) { return strcmp(s.m_Name, name) == 0; });
    if (it != scenes.end() && it->m_Obj != nullptr) {
        return dynamic_cast<gfx::SceneObj*>(it->m_Obj.get());
    }
    return nullptr;
}

/** Stops every blink of the status bar (as btl::ui::StatusBlinkClear). */
inline void StatusBlinkClear() {
    Layer* status = g_Manager->findBind("Info_Status");
    g_StatusWork.blink.flags = 0;
    status->setPartAnimEnd("Lct_Hp_MAR", 1);
    status->setPartAnimEnd("Lct_Hp_Party", 1);
    status->setPartAnimEnd("Lct_Fp", 1);
    status->removeAnime(5);
}

}  // namespace

// Before the texts below: the file's start-up code sets it up first.
StatusWork g_StatusWork;

// The texts the status bar last set, by node, with the number shown.
std::unordered_map<std::string, s32> s_StatusTexts;

// Counts the frames the bar is on, modulo 1200.
s32 s_StatusBlinkFrame;

/**
 * Reads the numbers the status bar is to show: in a battle Mario's and the partner's from their units, else
 * from the pouch.
 */
void GetStatusValues(StatusValues* values) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    if (pouch->inBattle) {
        wld::btl::unit::BTLUNIT* mario = wld::btl::g_BattleWork->getMario();
        wld::btl::unit::BTLUNIT* party = wld::btl::g_BattleWork->getParty();
        if (mario != nullptr) {
            values->hp = mario->m_Hp;
            values->maxHp = mario->m_MaxHp;
            values->fp = mario->m_Fp;
            values->maxFp = mario->m_MaxFp;
        } else {
            values->hp = pouch::g_PouchData->hp;
            values->maxHp = pouch::g_PouchData->maxHp;
            values->fp = pouch::g_PouchData->fp;
            values->maxFp = pouch::g_PouchData->maxFp;
        }
        values->ap = pouch::g_PouchData->ap;
        values->maxAp = pouch::g_PouchData->maxAp;
        values->starPoint = pouch::g_PouchData->starPoint;
        values->coin = pouch::g_PouchData->coin;
        if (party != nullptr) {
            values->partyId = wld::btl::g_BattleWork->getPartyId(party->m_Kind);
            values->partyHp = party->m_Hp;
            values->partyMaxHp = party->m_MaxHp;
        } else {
            values->partyId = 0;
            values->partyHp = 0;
            values->partyMaxHp = 0;
        }
    } else {
        values->hp = pouch->hp;
        values->maxHp = pouch::g_PouchData->maxHp;
        values->fp = pouch::g_PouchData->fp;
        values->maxFp = pouch::g_PouchData->maxFp;
        pouch = pouch::g_PouchData;
        values->ap = pouch->ap;
        values->maxAp = pouch->maxAp;
        values->starPoint = pouch->starPoint;
        values->coin = pouch->coin;
        values->partyId = pouch->followingParty;
        const pouch::PouchParty& party = GetPouchParty(pouch, values->partyId);
        values->partyHp = party.hp;
        values->partyMaxHp = party.maxHp;
    }
}

/** Whether the status bar has finished what it was doing. */
bool StatusIsIdle() {
    StatusValues now;
    GetStatusValues(&now);
    bool hasParty;
    if (wld::fld::g_Manager->isBattle()) {
        hasParty = wld::btl::g_BattleWork->getParty() != nullptr;
    } else {
        hasParty = wld::fld::g_Manager->m_PartyManager->m_Following != nullptr;
    }
    bool partyHpChanged = hasParty && g_StatusWork.shown.partyHp != now.partyHp;
    if (g_StatusWork.shown.coin != now.coin) {
        return false;
    }
    if (g_StatusWork.shown.hp != now.hp) {
        return false;
    }
    if (g_StatusWork.shown.fp != now.fp || partyHpChanged) {
        return false;
    }
    if (g_StatusWork.shown.ap != now.ap) {
        return false;
    }
    return g_StatusWork.shown.starPoint == now.starPoint;
}

/** Prints `length` units of `text` and moves the writer's cursor to their end. */
// FAKE: a function of its own: written in place, its writer takes another place on the stack.
static inline void PrintStatusText(msg::TextWriter* writer, const char16_t* text, s32 length) {
    nn::font::TextWriterBase<u16> printer(*writer);
    printer.PrintImpl(msg::AsU16(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
}

/**
 * Writes text `label` with `value` inserted to the status bar's text node `node` ("locator/name" or a name of
 * the layout's own model), unless it already shows `value`.
 */
void StatusSetText(const std::string& node, const std::string& label, s32 value) {
    std::unordered_map<std::string, s32>::iterator it = s_StatusTexts.find(node);
    if (it != s_StatusTexts.end() && it->second == value) {
        return;
    }
    s_StatusTexts[node] = value;
    Layer* status = g_Manager->findBind("Info_Status");
    UI* ui;
    if (node.find("/") != std::string::npos) {
        size_t slash = node.find("/");
        std::string part = node.substr(0, slash);
        std::string name = node.substr(slash + 1);
        ui = status->findUI(part.c_str(), name.c_str());
    } else {
        ui = status->findUI(node.c_str());
    }
    if (ui == nullptr) {
        return;
    }
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
    writer->StartPrint();
    writer->resetCursor();
    msg::pm2::InsertValues values;
    char16_t text[0x20];
    values.values[0] = msg::Message::Value(value);
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), label.c_str());
    msg::SetTextStyle(writer, label.c_str());
    PrintStatusText(writer, text, length);
    writer->EndPrint();
}

/** Sets the frame of the partner's HP icon on the status bar. */
void StatusPartyHpIconSet(s32 frame) {
    if (Layer* status = g_Manager->findBind("Info_Status")) {
        status->setPartAnimFrame("Lct_Hp_Party", 2, frame);
    }
}

/** Puts Mario's HP big on the status bar. */
void StatusHpMario() {
    Layer* status = g_Manager->findBind("Info_Status");
    const char* color;
    const char* anim;
    if (g_StatusWork.hpMode == STATUS_HP_DEFAULT) {
        color = "Unit_Status_Color_Default";
        anim = "Info_Status_HP_DefaultToMAR";
    } else if (g_StatusWork.hpMode == STATUS_HP_PARTY) {
        color = "Unit_Status_Color_ToDefault";
        anim = "Info_Status_HP_PartyToMAR";
    } else {
        return;
    }
    status->playPartAnim("Lct_Hp_MAR", color, 3, false, false, false);
    status->playPartAnim("Lct_Hp_Party", "Unit_Status_Color_ToDark", 3, false, false, false);
    status->playAnim(anim, 9, false, false, false);
    g_StatusWork.hpMode = STATUS_HP_MARIO;
}

/** Puts the partner's HP big on the status bar. */
void StatusHpParty() {
    Layer* status = g_Manager->findBind("Info_Status");
    const char* color;
    const char* anim;
    if (g_StatusWork.hpMode == STATUS_HP_DEFAULT) {
        color = "Unit_Status_Color_Default";
        anim = "Info_Status_HP_DefaultToParty";
    } else if (g_StatusWork.hpMode == STATUS_HP_MARIO) {
        color = "Unit_Status_Color_ToDefault";
        anim = "Info_Status_HP_MARToParty";
    } else {
        return;
    }
    status->playPartAnim("Lct_Hp_MAR", "Unit_Status_Color_ToDark", 3, false, false, false);
    status->playPartAnim("Lct_Hp_Party", color, 3, false, false, false);
    status->playAnim(anim, 9, false, false, false);
    g_StatusWork.hpMode = STATUS_HP_PARTY;
}

/** Shows both HPs the same size again. */
void StatusHpDefault() {
    Layer* status = g_Manager->findBind("Info_Status");
    const char* marioColor;
    const char* partyColor;
    const char* anim;
    if (g_StatusWork.hpMode == STATUS_HP_MARIO) {
        marioColor = "Unit_Status_Color_Default";
        partyColor = "Unit_Status_Color_ToDefault";
        anim = "Info_Status_HP_MARToDefault";
    } else if (g_StatusWork.hpMode == STATUS_HP_PARTY) {
        marioColor = "Unit_Status_Color_ToDefault";
        partyColor = "Unit_Status_Color_Default";
        anim = "Info_Status_HP_PartyToDefault";
    } else {
        return;
    }
    status->playPartAnim("Lct_Hp_MAR", marioColor, 3, false, false, false);
    status->playPartAnim("Lct_Hp_Party", partyColor, 3, false, false, false);
    status->playAnim(anim, 9, false, false, false);
    g_StatusWork.hpMode = STATUS_HP_DEFAULT;
}

/** Moves the coin counter behind the pause menu (z -210). */
void StatusCoinReset() {
    if (Layer* status = g_Manager->findBind("Info_Status")) {
        gfx::lct::Manager* locators = status->m_Model->m_Obj->m_Locators;
        s32 bone = locators->findBoneIndex("IO_Coin");
        gfx::lct::LocatorList::iterator it = locators->m_Locators.begin();
        if (it != locators->m_Locators.end()) {
            while (it->m_BoneIndex != bone) {
                ++it;
            }
        }
        it->m_Translate->setZ(-210.0f);
    }
}

/** Lets the chosen parts of the status bar flash: Mario's HP, the partner's HP, FP and star power. */
// FAKE: noinline: the original calls it as a function from UIElementAP::update.
__attribute__((noinline)) void StatusFlash(bool mario, bool party, bool fp, bool sp) {
    Layer* status = g_Manager->findBind("Info_Status");
    if (status == nullptr) {
        return;
    }
    if (mario) {
        status->playPartAnim("Lct_Hp_MAR", "Unit_Status_Change", 1, true, false, false);
    }
    if (party) {
        status->playPartAnim("Lct_Hp_Party", "Unit_Status_Change", 1, true, false, false);
    }
    if (fp) {
        status->playPartAnim("Lct_Fp", "Unit_Status_Change", 1, true, false, false);
    }
    if (sp) {
        PlayStatusAnim(status, "Info_Status_Change_SpSkill", 6);
    }
}

/** How far a shown number steps towards its target this frame. */
static inline s32 StatusStepDelta(s32 cur, s32 target) {
    s32 diff = target - cur;
    s32 delta = 0;
    if (diff != 0) {
        delta = diff / 10;
        if (delta == 0) {
            delta = (cur < target) ? 1 : -1;
        }
    }
    return delta;
}

/** Moves the number shown a step towards `target`. */
static inline void StepStatusVal(s16& cur, s32 target) {
    cur += StatusStepDelta(cur, target);
}

/** Steps the numbers the bar shows towards the real ones, with the coin counter's sound. */
static void StatusStepValues() {
    if (g_StatusWork.winStopCheck) {
        return;
    }
    StatusValues now;
    GetStatusValues(&now);
    s_StatusBlinkFrame = (s_StatusBlinkFrame + 1) % 1200;
    if ((g_StatusWork.flags & (STATUS_OPENING | STATUS_OPENED | STATUS_COINS_ALONE | STATUS_COIN_HOLD)) != 0) {
        Layer* st = g_Manager->findBind("Info_Status");
        g_StatusWork.shown.partyId = now.partyId;
        bool inAnim = IsAnimEndAs(st, 0, "Info_Status_In");
        bool coinInAnim = IsAnimEndAs(st, 1, "Info_Status_Coin_In");
        s32 coinDiff = now.coin - g_StatusWork.shown.coin;
        if (coinDiff == 0) {
            if (st->m_Parts.empty() || st->m_Model->m_Obj->m_AnimSet == nullptr ||
                st->m_Model->m_Obj->m_AnimSet->m_Anims[4] == nullptr ||
                st->m_Model->m_Obj->m_AnimSet->m_Anims[4]->m_IsLooped) {
                st->setAnimEnd(4);
                SetAnimSpeed(st, 4, 0.0f);
            }
        } else if (coinInAnim) {
            if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
                if (mario->m_StopWait->isStop() || mario->m_StopWait->request) {
                    if (coinDiff > 0) {
                        st->playAnim("Info_Status_Change_Coin_Get", 4, false, false, false);
                        SetAnimSpeed(st, 4, 1.0f);
                        snd::se::Play("", "SE_SYS_Coin_Get", snd::Fade(0.0f), 0.0f, 1.0f);
                    } else {
                        st->playAnim("Info_Status_Change_Coin_Lost", 4, false, false, false);
                        SetAnimSpeed(st, 4, 1.0f);
                        snd::se::Play("", "SE_SYS_Coin_Pay", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
            }
        }

        // Kept (possibly original): the loop is unrolled as in the original.
        #pragma unroll
        for (s32 i = 0; i < 2; i++) {
            if (inAnim) {
                StepStatusVal(g_StatusWork.shown.hp, now.hp);
                StepStatusVal(g_StatusWork.shown.maxHp, now.maxHp);
                StepStatusVal(g_StatusWork.shown.fp, now.fp);
                StepStatusVal(g_StatusWork.shown.maxFp, now.maxFp);
                StepStatusVal(g_StatusWork.shown.ap, now.ap);
                StepStatusVal(g_StatusWork.shown.maxAp, now.maxAp);
                s32 spDelta = StatusStepDelta(g_StatusWork.shown.starPoint, now.starPoint);
                if (spDelta > 0) {
                    g_StatusWork.shown.starPoint += spDelta;
                } else {
                    g_StatusWork.shown.starPoint = now.starPoint;
                }
                if (g_StatusWork.shown.partyId != 0) {
                    StepStatusVal(g_StatusWork.shown.partyHp, now.partyHp);
                    StepStatusVal(g_StatusWork.shown.partyMaxHp, now.partyMaxHp);
                }
            }
            if (coinInAnim) {
                StepStatusVal(g_StatusWork.shown.coin, now.coin);
            }
        }
        if (g_StatusWork.shown.starPoint > 99) {
            g_StatusWork.shown.starPoint = 99;
        }
        if (g_StatusWork.shown.coin > 9999) {
            g_StatusWork.shown.coin = 9999;
        }
    }
}

/** Shows the bar's numbers, the partner's icon and the star power gauge. */
static void StatusDrawValues() {
    StatusSetText("Lct_Fp/Txt_1", "Info_Status_00", g_StatusWork.shown.maxFp);
    StatusSetText("Lct_Fp/Txt_1_Sdw", "Info_Status_00", g_StatusWork.shown.maxFp);
    StatusSetText("Lct_Fp/Txt_2", "Info_Status_01", g_StatusWork.shown.fp);
    StatusSetText("Lct_Fp/Txt_2_Sdw", "Info_Status_01", g_StatusWork.shown.fp);
    StatusSetText("Lct_Hp_MAR/Txt_1", "Info_Status_00", g_StatusWork.shown.maxHp);
    StatusSetText("Lct_Hp_MAR/Txt_1_Sdw", "Info_Status_00", g_StatusWork.shown.maxHp);
    StatusSetText("Lct_Hp_MAR/Txt_2", "Info_Status_01", g_StatusWork.shown.hp);
    StatusSetText("Lct_Hp_MAR/Txt_2_Sdw", "Info_Status_01", g_StatusWork.shown.hp);
    StatusSetText("Lct_Hp_Party/Txt_1", "Info_Status_00", g_StatusWork.shown.partyMaxHp);
    StatusSetText("Lct_Hp_Party/Txt_1_Sdw", "Info_Status_00", g_StatusWork.shown.partyMaxHp);
    StatusSetText("Lct_Hp_Party/Txt_2", "Info_Status_01", g_StatusWork.shown.partyHp);
    StatusSetText("Lct_Hp_Party/Txt_2_Sdw", "Info_Status_01", g_StatusWork.shown.partyHp);
    StatusSetText("Txt_Sp", "Info_Status_01", g_StatusWork.shown.starPoint);
    StatusSetText("Txt_Sp_Sdw", "Info_Status_01", g_StatusWork.shown.starPoint);
    StatusSetText("Txt_Coin", "Info_Status_01", g_StatusWork.shown.coin);
    StatusSetText("Txt_Coin_Sdw", "Info_Status_01", g_StatusWork.shown.coin);

    // The partner's icon on its HP; Yoshi's in his color.
    switch (g_StatusWork.shown.partyId) {
        case pouch::PARTY_CHRISTINE:
            StatusPartyHpIconSet(1);
            break;
        case pouch::PARTY_NOKOTARO:
            StatusPartyHpIconSet(2);
            break;
        case pouch::PARTY_BARREL:
            StatusPartyHpIconSet(3);
            break;
        case pouch::PARTY_YOSHI:
            switch (pouch::g_PouchData->party[pouch::PARTY_YOSHI].color) {
                case pouch::PARTY_COLOR_GREEN:
                    StatusPartyHpIconSet(4);
                    break;
                case pouch::PARTY_COLOR_RED:
                    StatusPartyHpIconSet(8);
                    break;
                case pouch::PARTY_COLOR_BLUE:
                    StatusPartyHpIconSet(9);
                    break;
                case pouch::PARTY_COLOR_ORANGE:
                    StatusPartyHpIconSet(10);
                    break;
                case pouch::PARTY_COLOR_PINK:
                    StatusPartyHpIconSet(11);
                    break;
                case pouch::PARTY_COLOR_BLACK:
                    StatusPartyHpIconSet(12);
                    break;
                case pouch::PARTY_COLOR_WHITE:
                    StatusPartyHpIconSet(13);
                    break;
            }
            break;
        case pouch::PARTY_CLOUD:
            StatusPartyHpIconSet(5);
            break;
        case pouch::PARTY_VIVIAN:
            StatusPartyHpIconSet(6);
            break;
        case pouch::PARTY_CHUCHULINA:
            StatusPartyHpIconSet(7);
            break;
    }

    s16 maxAp = pouch::g_PouchData->maxAp;
    s32 maxLevel = maxAp / 100;
    Layer* st = g_Manager->findBind("Info_Status");
    st->setAnimFrame(2, static_cast<f32>(maxLevel));

    s16 apShown = g_StatusWork.shown.apShown;
    s16 apNow = g_StatusWork.shown.ap;
    s32 prevLevel = apShown / 100;
    s32 starLevel = apNow / 100;
    s16 starFrac = apNow % 100;
    std::string spAnimName = st->getPartAnimName("Lct_Sp", 0);
    bool spAnimEnded = st->isPartAnimEnd("Lct_Sp", 0);
    if (g_StatusWork.shown.ap == g_StatusWork.shown.apShown) {
        if (starFrac == 0) {
            if (spAnimName == "Info_Status_Gauge_SpSkill_Out" && !spAnimEnded) {
                goto set_sp_frame;
            }
            if (spAnimName != "Info_Status_Gauge_SpSkill_Hide") {
                st->playPartAnim("Lct_Sp", "Info_Status_Gauge_SpSkill_Hide", 0, false, false, false);
            }
        }
    } else {
        if (starLevel < prevLevel) {
            if (starFrac > 0 && spAnimName != "Info_Status_Gauge_SpSkill_In") {
                st->playPartAnim("Lct_Sp", "Info_Status_Gauge_SpSkill_In", 0, false, false, false);
            }
            std::string se = "SE_BTL_SYS_Special_Gauge_Lamp_Off_Lv" + std::to_string(prevLevel);
            snd::se::Play("", se.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        } else if (prevLevel < starLevel) {
            st->playPartAnim("Lct_Sp", "Info_Status_Gauge_SpSkill_Out", 0, false, false, false);
            std::string se = "SE_BTL_SYS_Special_Gauge_Lamp_On_Lv" + std::to_string(starLevel);
            snd::se::Play("", se.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
            return;
        } else if (starFrac > 0 && spAnimName != "Info_Status_Gauge_SpSkill_In") {
            st->playPartAnim("Lct_Sp", "Info_Status_Gauge_SpSkill_In", 0, false, false, false);
        }
    }

set_sp_frame:
    st->setAnimFrame(3, static_cast<f32>(starLevel));
    st->setPartAnimFrame("Lct_Sp", 1, static_cast<f32>(starFrac));
}

/** Whether a battle is on, asked of the field manager. */
static inline bool FieldIsBattle() {
    bool battle = wld::fld::g_Manager->isBattle();
    // FAKE: the original loads g_Manager again after isBattle.
    FAKE_CLOBBER();
    return battle;
}

/**
 * The status bar's frame (GameCube TTYD's statusWinMain): hidden while another side than Mario's is played or
 * STATUS_WIN_HIDDEN is set. Otherwise it slides in when a number changes or Mario stands still for long, and out
 * when he moves; the numbers shown step towards the real ones. In the masks of the flags below, 0xfff0 clears the
 * four bits of a slide, and 0xfcf0 also STATUS_SHOWN_WAITING and STATUS_COINS_ALONE.
 */
void StatusWindowMain() {
    Layer* status = g_Manager->findBind("Info_Status");
    if (status == nullptr || status->m_Parts.empty()) {
        return;
    }
    if (pouch::g_PouchData->side != pouch::SIDE_MARIO || (g_StatusWork.flags & STATUS_WIN_HIDDEN)) {
        status->playAnim("Info_Status_Hide", 0, false, false, false);
        status->playAnim("Info_Status_Coin_Hide", 1, false, false, false);
        status->playPartAnim("Lct_Key", "Info_Status_Key_Hide", 0, false, false, false);
        status->playPartAnim("Lct_KeyAssign_1", "Unit_Status_Key_Hide", 0, false, false, false);
        status->playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Hide", 0, false, false, false);
        return;
    }

    f32& slideTime = g_StatusWork.slideTime;
    f32& slideStep = g_StatusWork.slideStep;
    f32& slideStart = g_StatusWork.slidePos;
    f32& slidePrev = g_StatusWork.slideFrom;
    f32& slideTarget = g_StatusWork.slideTo;
    f32& idleFrames = g_StatusWork.idleFrames;
    s32& idleStop = g_StatusWork.idleStop;
    bool& coinMaxed = g_StatusWork.coinMaxed;

    s32 forceClose = 0;
    s32 marioHurt = 0;
    s32 marioBlinking = 0;
    bool close = false;
    bool hurt = false;
    bool blinking = false;
    if (wld::fld::g_Manager != nullptr) {
        if (!wld::fld::g_Manager->isBattle()) {
            if ((sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) != 0) {
                StatusCoinReset();
                close = true;
                goto after_io_coin;
            }
            if (wld::fld::g_Manager->m_PlayerManager != nullptr) {
                if (wld::fld::player::Player* mario =
                        wld::fld::g_Manager->m_PlayerManager->find("mario")) {
                    if ((mario->m_StatusFlags & wld::chr::STATUS_MUTEKI) != 0) {
                        marioHurt = 1;
                        marioBlinking = !status->isPartAnimEnd("Lct_Hp_MAR", 1);
                    }
                    if ((sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO) != 0 ||
                        mario->isLowPriorityStop() ||
                        mario->m_StateManager->m_Current->m_Id == wld::fld::player::STATE_PARTY_ABILITY) {
                        forceClose = 1;
                    }
                }
                if (pouch::g_PouchData->hp <= 0) {
                    forceClose = 0;
                }
            }
        }
        if (Layer* statusBind = g_Manager->findBind("Info_Status")) {
            gfx::lct::Manager* locators = statusBind->m_Model->m_Obj->m_Locators;
            s32 bone = locators->findBoneIndex("IO_Coin");
            gfx::lct::LocatorList::iterator it = locators->m_Locators.begin();
            if (it != locators->m_Locators.end()) {
                while (it->m_BoneIndex != bone) {
                    ++it;
                }
            }
            it->m_Translate->setZ(0.0f);
        }
        blinking = marioBlinking != 0;
        hurt = marioHurt != 0;
        close = forceClose != 0;
    }

after_io_coin:
    // FAKE: keeps the jump from the menu branch from being threaded past isBattle.
    FAKE_BARRIER();
    if (!wld::fld::g_Manager->isBattle()) {
        if (close) {
            if ((g_StatusWork.flags & (STATUS_OPENING | STATUS_OPENED)) != 0) {
                g_Manager->m_Caption->close();
                if (!(hurt && blinking) && pouch::g_PouchData->side == pouch::SIDE_MARIO) {
                    g_StatusWork.flags = (g_StatusWork.flags & 0xfff0) | (STATUS_CLOSING | STATUS_CLOSE_PENDING);
                }
            }
            if (StatusWindowCheck() || coinMaxed) {
                if (coinMaxed) {
                    coinMaxed = false;
                    g_StatusWork.flags |= STATUS_COIN_MAX;
                }
                g_StatusWork.stayFrames =
                    static_cast<f32>(pouch::g_PouchData->statusBlinkTime) * 2.0f;
            }
            idleFrames = 0.0f;
        } else {
            bool playerBusy = false;
            if (wld::fld::g_Manager->m_PlayerManager != nullptr) {
                wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
                if (mario != nullptr && mario->m_StateManager->m_Current != nullptr) {
                    s32 sid = mario->m_StateManager->m_Current->m_Id;
                    playerBusy = (sid == wld::fld::player::STATE_HAMMER ||
                                  sid == wld::fld::player::STATE_KAITEN_HAMMER_START);
                }
            }
            // FAKE: the original tests the managers again here also when they were just found null.
            FAKE_BARRIER();
            bool idleMoved;
            if (wld::fld::g_Manager != nullptr && wld::fld::g_Manager->m_PlayerManager != nullptr &&
                wld::fld::g_Manager->m_PlayerManager->find("mario") != nullptr) {
                wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
                math::Vec3 pos = mario->m_Position;
                f32 dist = math::Vec3Static::Distance(g_StatusWork.marioPos, pos);
                idleMoved = !(dist < 0.1f) || playerBusy;
            } else {
                idleMoved = true;
            }
            if (!idleMoved) {
                idleFrames += pouch::g_PouchData->fieldTimeStep;
                if (g_StatusWork.stayFrames <= 0.0f &&
                    pouch::g_PouchData->side == pouch::SIDE_MARIO) {
                    g_StatusWork.flags = (g_StatusWork.flags & 0xfff0) | (STATUS_CLOSING | STATUS_CLOSE_PENDING);
                }
                f32 maxIdle = static_cast<f32>(pouch::g_PouchData->statusBlinkTime) * 10.0f;
                bool doClose = true;
                if (idleFrames > maxIdle) {
                    idleFrames = maxIdle;
                    if (idleStop == 0 && g_StatusWork.stayFrames <= 0.0f &&
                        (g_StatusWork.flags & (STATUS_OPENING | STATUS_OPENED | STATUS_CLOSED)) == 0) {
                        g_Manager->m_Caption->open(false, true, false);
                        u16 f = g_StatusWork.flags;
                        if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
                            f = (f & 0xfcf0) | STATUS_OPENING | STATUS_OPEN_PENDING;
                        }
                        g_StatusWork.flags = f | STATUS_SHOWN_WAITING;
                        doClose = false;
                    }
                }
                if (doClose && g_StatusWork.stayFrames <= 0.0f) {
                    g_Manager->m_Caption->close();
                }
            } else {
                if (g_StatusWork.stayFrames <= 0.0f &&
                    (g_StatusWork.flags & (STATUS_OPENING | STATUS_OPENED | STATUS_COINS_ALONE)) != 0) {
                    if (!g_Manager->m_Caption->m_Holding) {
                        g_Manager->m_Caption->close();
                        g_Manager->m_Caption->m_Holding = true;
                    }
                    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
                        g_StatusWork.flags = (g_StatusWork.flags & 0xfff0) | (STATUS_CLOSING | STATUS_CLOSE_PENDING);
                    }
                }
                idleFrames = 0.0f;
                idleStop = 0;
            }

            if (g_StatusWork.checkClosed) {
                if (IsAnimEnd(status, 0) && IsAnimEnd(status, 1)) {
                    if ((g_StatusWork.flags & (STATUS_OPENING | STATUS_OPENED)) != 0) {
                        g_Manager->m_Caption->close();
                        if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
                            g_StatusWork.flags = (g_StatusWork.flags & 0xfff0) | (STATUS_CLOSING | STATUS_CLOSE_PENDING);
                        }
                        g_StatusWork.stayFrames =
                            static_cast<f32>(pouch::g_PouchData->statusBlinkTime) * 10.0f;
                        idleStop = 1;
                    } else {
                        g_Manager->m_Caption->open(false, true, false);
                        bool marioSide = pouch::g_PouchData->side == pouch::SIDE_MARIO;
                        u16 f = g_StatusWork.flags;
                        if (marioSide) {
                            f = (f & 0xfcf0) | STATUS_OPENING | STATUS_OPEN_PENDING;
                        }
                        g_StatusWork.stayFrames =
                            static_cast<f32>(pouch::g_PouchData->statusBlinkTime) * 10.0f;
                        g_StatusWork.flags = f | STATUS_SHOWN_WAITING;
                    }
                }
            }

            if (StatusWindowCheck() || (g_StatusWork.flags & STATUS_STATUS_ONLY) != 0 || coinMaxed) {
                s32 flags = g_StatusWork.flags & ~STATUS_STATUS_ONLY;
                g_StatusWork.flags = flags;
                if (coinMaxed) {
                    coinMaxed = false;
                    flags |= STATUS_COIN_MAX;
                    g_StatusWork.flags = flags;
                }
                g_StatusWork.stayFrames =
                    static_cast<f32>(pouch::g_PouchData->statusBlinkTime) * 2.0f;
                if ((flags & (STATUS_OPENING | STATUS_OPENED)) == 0) {
                    if (!g_StatusWork.coinOnly && !(flags & STATUS_COIN_MAX)) {
                        if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
                            g_StatusWork.flags = (flags & 0xfdf0) | STATUS_OPENING | STATUS_OPEN_PENDING;
                        }
                    } else if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
                        g_StatusWork.flags = (flags & 0xfff1) | STATUS_COINS_ALONE | STATUS_OPEN_PENDING;
                    }
                }
            }
        }
        if (g_StatusWork.stayFrames > 0.0f) {
            g_StatusWork.stayFrames -= pouch::g_PouchData->fieldTimeStep;
        }
        if (wld::fld::g_Manager != nullptr && wld::fld::g_Manager->m_PlayerManager != nullptr &&
            wld::fld::g_Manager->m_PlayerManager->find("mario") != nullptr) {
            wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
            math::Vec3 pos = mario->m_Position;
            g_StatusWork.marioPos = pos;
        }
        if ((g_StatusWork.flags & STATUS_OPENED) != 0) {
            g_StatusWork.flags &= ~(STATUS_CLOSING | STATUS_CLOSE_PENDING);
        }
        if ((g_StatusWork.flags & STATUS_CLOSED) != 0) {
            g_StatusWork.flags &= ~(STATUS_OPENING | STATUS_OPEN_PENDING);
        }
    } else {
        if (g_Manager->m_Caption->m_State < CAPTION_STATE_CLOSE) {
            g_Manager->m_Caption->m_State = CAPTION_STATE_CLOSE;
        }
    }

    bool inShop = (sys::proc::g_Manager->find("ShopMain") != nullptr);
    g_StatusWork.checkClosed = false;
    if ((g_StatusWork.flags & (STATUS_OPEN_PENDING | STATUS_FORCE_OPEN)) != 0) {
        slideTarget = 1.0f;
        slideTime = 0.0f;
        slidePrev = slideStart;
        slideStep = 16.0f / g_StatusWork.slideSpeed;
        if (!(g_StatusWork.flags & STATUS_COINS_ALONE)) {
            if (g_StatusWork.flags & STATUS_COIN_HOLD) {
                status->playAnim("Info_Status_Coin_In", 1, false, false, false);
            }
            const char* open;
            switch ((g_StatusWork.shown.partyId != 0 ? 2 : 0) | (pouch::g_PouchData->maxAp > 0 ? 1 : 0)) {
                case 1:
                    open = "Info_Status_Open3";
                    break;
                case 2:
                    open = "Info_Status_Open2";
                    break;
                case 3:
                    open = "Info_Status_OpenAll";
                    break;
                default:
                    open = "Info_Status_Open1";
                    break;
            }
            status->playAnim(open, 8, false, false, false);
            // FAKE: not set: CompareNo works on the global pouch and never reads its object.
            const pouch::GswEvent* gsw;
            bool hasParty = static_cast<u32>(gsw->CompareNo(as::string("STG0_07").c_str())) < 2 ||
                            pouch::g_PouchData->party[1].joined;
            s32 hasBadge = static_cast<u32>(gsw->CompareNo(as::string("STG0_17").c_str())) < 2
                               ? 1
                               : pouch::g_PouchData->getHaveBadgeCount() > 0;
            bool noParty = !hasParty;
            bool noKey = noParty && !hasBadge;
            f32 keyFrame = noKey ? 0.0f : 2.0f;
            if (hasParty) {
                keyFrame = hasBadge ? 2.0f : 1.0f;
            }
            status->setPartAnimFrame("Lct_Key", 1, keyFrame);
            if (hasParty) {
                status->playPartAnim("Lct_Key",
                                     pouch::g_PouchData->getPartyCount() > 0
                                         ? "Info_Status_Key_L_Enable"
                                         : "Info_Status_Key_L_Disable",
                                     2, false, false, false);
            }
            if ((g_StatusWork.flags & (STATUS_OPENING | STATUS_OPENED)) != 0) {
                status->playAnim("Info_Status_In", 0, false, false, false);
                status->playAnim("Info_Status_Coin_In", 1, false, false, false);
            }
            if (inShop || FieldIsBattle() ||
                pouch::g_PouchData->battleEntryFlag) {
                status->playPartAnim("Lct_Key", "Info_Status_Key_Hide", 0, false, false, false);
                status->playPartAnim("Lct_KeyAssign_1", "Unit_Status_Key_Hide", 0, false, false, false);
                status->playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Hide", 0, false, false, false);
            } else {
                u16 flags = g_StatusWork.flags;
                wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
                bool showKey = true;
                if (mario != nullptr && ((flags & (STATUS_CLOSING | STATUS_CLOSED)) != 0 ||
                                         mario->m_StopWait->isStop() ||
                                         mario->m_StopWait->request)) {
                    showKey = false;
                }
                if (showKey) {
                    status->playPartAnim("Lct_Key", "Info_Status_Key_In", 0, false, false, false);
                } else {
                    status->playPartAnim("Lct_Key", "Info_Status_Key_Hide", 0, false, false, false);
                }
                status->playPartAnim("Lct_KeyAssign_1",
                                     showKey && pouch::g_PouchData->getPartyCount() >= 2
                                         ? "Unit_Status_Key_M_In"
                                         : "Unit_Status_Key_Hide",
                                     0, false, false, false);
                wld::fld::player::Player* m2 = wld::fld::g_Manager->m_PlayerManager->find("mario");
                if (showKey && m2->m_Direction.m_PeraType != wld::chr::PeraType_DotMode &&
                    pouch::g_PouchData->getPartyCount() > 0) {
                    status->playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_M_In", 0, false, false, false);
                } else {
                    status->playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Hide", 0, false, false, false);
                }
            }
        } else {
            status->playAnim("Info_Status_Coin_In", 1, false, false, false);
        }
        // The four requests are done.
        g_StatusWork.flags &= 0xff33;
    } else if ((g_StatusWork.flags & (STATUS_CLOSE_PENDING | STATUS_FORCE_CLOSE)) != 0) {
        slideTarget = 0.0f;
        slideTime = 0.0f;
        slidePrev = slideStart;
        slideStep = 28.0f / g_StatusWork.slideSpeed;
        if ((g_StatusWork.flags & (STATUS_COIN_HOLD | STATUS_COINS_ALONE)) == STATUS_COINS_ALONE) {
            status->playAnim("Info_Status_Coin_Out", 1, false, false, false);
        } else {
            if ((g_StatusWork.flags & (STATUS_CLOSING | STATUS_CLOSED)) != 0) {
                status->playAnim("Info_Status_Out", 0, false, false, false);
            }
            if (!(g_StatusWork.flags & STATUS_COIN_HOLD)) {
                status->playAnim("Info_Status_Coin_Out", 1, false, false, false);
            }
            if (inShop || wld::fld::g_Manager->isBattle()) {
                status->playPartAnim("Lct_Key", "Info_Status_Key_Hide", 0, false, false, false);
                status->playPartAnim("Lct_KeyAssign_1", "Unit_Status_Key_Hide", 0, false, false, false);
                status->playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Hide", 0, false, false, false);
            } else {
                if (std::strcmp(status->getPartAnimName("Lct_Key", 0), "Info_Status_Key_In") == 0) {
                    status->playPartAnim("Lct_Key", "Info_Status_Key_Out", 0, false, false, false);
                }
                if (std::strcmp(status->getPartAnimName("Lct_KeyAssign_1", 0), "Unit_Status_Key_M_In") == 0) {
                    status->playPartAnim("Lct_KeyAssign_1", "Unit_Status_Key_M_Out", 0, false, false, false);
                }
                if (std::strcmp(status->getPartAnimName("Lct_KeyAssign_2", 0), "Unit_Status_Key_M_In") == 0) {
                    status->playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_M_Out", 0, false, false, false);
                }
            }
        }
        // The requests are done, and the coins are not alone or at their maximum any more.
        g_StatusWork.flags &= 0xf533;
    }

    // The bar waits until the star power gauge's animation has ended.
    // FAKE: a branch weight: it only steers the compiler, which lays out the whole function by it.
    if (__builtin_expect_with_probability(!status->isPartAnimEnd("Lct_Sp", 0), 0, 0.958)) {
        return;
    }

    g_StatusWork.shown.apShown = g_StatusWork.shown.ap;
    StatusStepValues();

    StatusDrawValues();
}

/** Lets the coins of the status bar flash. */
// FAKE: noinline: the original calls it as a function from Bound::update and the script natives.
__attribute__((noinline)) void StatusFlashCoin() {
    if (Layer* status = g_Manager->findBind("Info_Status")) {
        PlayStatusAnim(status, "Info_Status_Change_Coin", 5);
    }
}

/** Lets the star points of the status bar flash. */
// FAKE: noinline: the original calls it as a function from the script natives.
__attribute__((noinline)) void StatusFlashStarPoint() {
    if (Layer* status = g_Manager->findBind("Info_Status")) {
        PlayStatusAnim(status, "Info_Status_Change_Sp", 7);
    }
}

/** Whether the status bar's flashing has ended. */
bool StatusFlashIsEnd() {
    Layer* status = g_Manager->findBind("Info_Status");
    if (status == nullptr) {
        return false;
    }
    bool mario = status->isPartAnimEnd("Lct_Hp_MAR", 1);
    bool party = status->isPartAnimEnd("Lct_Hp_Party", 1);
    bool fp = status->isPartAnimEnd("Lct_Fp", 1);
    bool starPoint = IsAnimEnd(status, 7);
    bool sp = IsAnimEnd(status, 6);
    bool coin = IsAnimEnd(status, 5);
    return mario && party && fp && starPoint && sp && coin;
}

/** Blinks the status bar's star power gauge for `frames` frames. */
void StatusAPBlink(s32 frames) {
    Layer* status = g_Manager->findBind("Info_Status");
    Layer* blink = g_Manager->findBind("Info_Status");
    g_StatusWork.blink.flags = 0;
    blink->setPartAnimEnd("Lct_Hp_MAR", 1);
    blink->setPartAnimEnd("Lct_Hp_Party", 1);
    blink->setPartAnimEnd("Lct_Fp", 1);
    blink->removeAnime(5);
    g_StatusWork.blink.frames = frames;
    g_StatusWork.blink.flags |= STATUS_BLINK_AP;
    status->setAnimFrame(6, 0.0f);
}

/**
 * Compares the numbers with those the status bar shows and starts the blinking of the changed ones; true when
 * one changed this frame.
 */
bool StatusWindowCheck() {
    if (g_StatusWork.winStopCheck) {
        return false;
    }
    StatusValues now;
    GetStatusValues(&now);
    StatusValues& shown = g_StatusWork.shown;
    g_StatusWork.coinOnly = false;
    bool changed = false;
    // Kept (possibly original): the hint gives the original's order of instructions.
    if (__builtin_expect(shown.hp != now.hp, 1)) {
        g_StatusWork.blink.changed |= STATUS_BLINK_MARIO_HP;
        changed = true;
    }
    if (shown.maxHp != now.maxHp) {
        changed = true;
    }
    if (shown.fp != now.fp) {
        g_StatusWork.blink.changed |= STATUS_BLINK_FP;
        changed = true;
    }
    if (shown.maxFp != now.maxFp) {
        changed = true;
    }
    if (shown.ap != now.ap) {
        g_StatusWork.blink.changed |= STATUS_BLINK_AP;
        changed = true;
    }
    if (shown.maxAp != now.maxAp) {
        changed = true;
    }
    if (shown.partyId != now.partyId) {
        shown.partyId = now.partyId;
        shown.partyHp = now.partyHp;
        shown.partyMaxHp = now.partyMaxHp;
    } else if (shown.partyId != 0) {
        if (shown.partyHp != now.partyHp) {
            g_StatusWork.blink.changed |= STATUS_BLINK_PARTY_HP;
            changed = true;
        }
        if (shown.partyMaxHp != now.partyMaxHp) {
            changed = true;
        }
    }
    if (shown.starPoint != now.starPoint) {
        changed = true;
    }
    // FAKE: hides that `changed` is only 0 or 1, so that its lowest bit is tested, as in the original.
    FAKE_VALUE(changed);
    if (shown.coin != now.coin) {
        g_StatusWork.blink.changed |= STATUS_BLINK_COIN;
        if (!changed) {
            g_StatusWork.coinOnly = true;
        }
        changed = true;
    }
    if (changed) {
        StatusBlinkClear();
        return true;
    }
    bool coinIn = false;
    if (g_StatusWork.blink.changed & STATUS_BLINK_COIN) {
        if (Layer* status = g_Manager->findBind("Info_Status")) {
            coinIn = IsAnimEndAs(status, 1, "Info_Status_Coin_In");
        }
    }
    bool coinMax = false;
    if (g_StatusWork.flags & STATUS_COIN_MAX) {
        if (Layer* status = g_Manager->findBind("Info_Status")) {
            coinMax = IsAnimEndAs(status, 1, "Info_Status_Coin_In");
        }
    }
    Layer* status = g_Manager->findBind("Info_Status");
    if (status == nullptr || !IsAnimEndAs(status, 0, "Info_Status_In")) {
        // FAKE: a barrier keeps this comparison apart from the tests of the coin's flags.
        FAKE_BARRIER();
        if (!(coinIn || coinMax)) {
            return false;
        }
    }
    if (!(g_StatusWork.blink.changed != 0 || coinMax)) {
        return false;
    }
    g_StatusWork.blink.flags = g_StatusWork.blink.changed;
    status = g_Manager->findBind("Info_Status");
    if (g_StatusWork.blink.changed & STATUS_BLINK_MARIO_HP) {
        status->setPartAnimFrame("Lct_Hp_MAR", 1, 0.0f);
        g_StatusWork.blink.changed &= ~STATUS_BLINK_MARIO_HP;
    }
    if (g_StatusWork.blink.changed & STATUS_BLINK_PARTY_HP) {
        status->setPartAnimFrame("Lct_Hp_Party", 1, 0.0f);
        g_StatusWork.blink.changed &= ~STATUS_BLINK_PARTY_HP;
    }
    if (g_StatusWork.blink.changed & STATUS_BLINK_FP) {
        status->setPartAnimFrame("Lct_Fp", 1, 0.0f);
        g_StatusWork.blink.changed &= ~STATUS_BLINK_FP;
    }
    if (g_StatusWork.blink.changed & STATUS_BLINK_AP) {
        status->setAnimFrame(6, 0.0f);
        g_StatusWork.blink.changed &= ~STATUS_BLINK_AP;
    }
    if (((g_StatusWork.blink.changed & STATUS_BLINK_COIN) || (g_StatusWork.flags & STATUS_COIN_MAX)) &&
        !IsAnimPlaying(status, 4)) {
        if (g_StatusWork.flags & STATUS_COIN_MAX) {
            g_StatusWork.flags &= ~STATUS_COIN_MAX;
            if (Layer* layer = g_Manager->findBind("Info_Status")) {
                layer->playAnim("Info_Status_Coin_Max", 10, true, false, false);
            }
        } else {
            if (Layer* layer = g_Manager->findBind("Info_Status")) {
                layer->playAnim("Info_Status_Change_Coin", 5, true, false, false);
            }
        }
        g_StatusWork.blink.changed &= ~STATUS_BLINK_COIN;
    }
    g_StatusWork.blink.frames = pouch::g_PouchData->statusBlinkTime * 2.0f;
    return false;
}

/** Gives `layer` back. */
// FAKE: the pointer goes through a number, so that the lambda below reads it again as often as the original.
static Layer* LayerBits(Layer* const& layer) {
    return reinterpret_cast<Layer*>(reinterpret_cast<const uintptr_t&>(layer));
}

/** Builds the status bar ("Info_Status") the first time. */
void Initialize() {
    {
        StatusValues now;
        GetStatusValues(&now);
        StatusValues& shown = g_StatusWork.shown;
        shown.hp = now.hp;
        shown.maxHp = now.maxHp;
        shown.fp = now.fp;
        shown.maxFp = now.maxFp;
        shown.apShown = shown.ap = now.ap;
        shown.maxAp = now.maxAp;
        shown.starPoint = now.starPoint;
        shown.coin = now.coin;
        shown.partyId = now.partyId;
        if (now.partyId != 0) {
            shown.partyHp = now.partyHp;
            shown.partyMaxHp = now.partyMaxHp;
        }
    }
    if (g_Manager->findBind("Info_Status") != nullptr) {
        return;
    }
    g_StatusWork.hpMode = STATUS_HP_DEFAULT;
    Layer* status = g_Manager->addBind("Info_Status");
    SceneNode* root = g_SceneNodes->m_First;
    while (root != nullptr && strcmp(root->m_Name, "root") != 0) {
        root = root->m_Next;
    }
    gfx::SceneObj* scene = FindScene("fldScene2d");
    status->setup("Info_Status", root, scene);
    status->setOnLoaded([status] {
        status->playAnim("Info_Status_Out", 0, false, true, false);
        status->playAnim("Info_Status_Coin_Out", 1, false, true, false);
        status->playAnim("Info_Status_SpSkill_Open", 2, false, false, false);
        SetAnimSpeed(status, 2, 0.0f);
        status->playAnim("Info_Status_SpSkill_Use", 3, false, false, false);
        SetAnimSpeed(status, 3, 0.0f);
        status->playAnim("Info_Status_Change_SpSkill", 6, false, false, false);
        status->setAnimEnd(6);
        status->playPartAnim("Lct_Hp_MAR", "Unit_Status_Hp", 0, false, false, false);
        status->playPartAnim("Lct_Hp_MAR", "Unit_Status_Hp_Icon", 2, false, false, false);
        status->setPartAnimSpeed("Lct_Hp_MAR", 2, 0.0f);
        status->setPartAnimFrame("Lct_Hp_MAR", 2, 0.0f);
        LayerBits(status)->playPartAnim("Lct_Hp_MAR", "Unit_Status_Change", 1, false, false, false);
        LayerBits(status)->setPartAnimEnd("Lct_Hp_MAR", 1);
        LayerBits(status)->playPartAnim("Lct_Hp_Party", "Unit_Status_Hp", 0, false, false, false);
        LayerBits(status)->playPartAnim("Lct_Hp_Party", "Unit_Status_Hp_Icon", 2, false, false, false);
        LayerBits(status)->setPartAnimSpeed("Lct_Hp_Party", 2, 0.0f);
        LayerBits(status)->playPartAnim("Lct_Hp_Party", "Unit_Status_Change", 1, false, false, false);
        LayerBits(status)->setPartAnimEnd("Lct_Hp_Party", 1);
        LayerBits(status)->playPartAnim("Lct_Fp", "Unit_Status_FP", 0, false, false, false);
        LayerBits(status)->playPartAnim("Lct_Fp", "Unit_Status_Change", 1, false, false, false);
        LayerBits(status)->setPartAnimEnd("Lct_Fp", 1);
        LayerBits(status)->playPartAnim("Lct_Sp", "Info_Status_Gauge_SpSkill_Gain", 1, false, false, false);
        LayerBits(status)->setPartAnimSpeed("Lct_Sp", 1, 0.0f);
        LayerBits(status)->playPartAnim("Lct_Key", "Info_Status_Key_Hide", 0, false, false, false);
        LayerBits(status)->playPartAnim("Lct_Key", "Info_Status_Key_Open", 1, false, false, false);
        LayerBits(status)->setPartAnimSpeed("Lct_Key", 1, 0.0f);
        LayerBits(status)->playPartAnim("Lct_Key", "Info_Status_Key_L_Enable", 2, false, false, false);
        LayerBits(status)->playPartAnim("Lct_KeyAssign_1", "Unit_Status_Key_Hide", 0, false, false, false);
        LayerBits(status)->playPartAnim("Lct_KeyAssign_1", "Unit_Status_Key_Type_Other", 1, false, false, false);
        LayerBits(status)->setPartText("Lct_KeyAssign_2", "Txt_KeyAssign_M", "Info_KeyAssign02");
        LayerBits(status)->setPartText("Lct_KeyAssign_2", "Txt_KeyAssign_M_Sdw", "Info_KeyAssign02");
        LayerBits(status)->playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Hide", 0, false, false, false);
        LayerBits(status)->playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Type_Other", 1, false, false, false);
        LayerBits(status)->m_Model->m_Obj->m_Locators->find("IO_Coin")->m_IsEnabled = true;
        if (BindModel* model = LayerBits(status)->m_Model) {
            model->m_Translate = float32x4_t{0.0f, 0.0f, 1.0f, 0.0f};
        }
    });
    s_StatusTexts.clear();
}

/** Keeps the flags in `keep` and sets `set`, for BattleWork::updateStatusWindow. */
// FAKE: an invented function: the original has its code inlined there.
void StatusChangeFlags(u16 keep, u16 set) { g_StatusWork.flags = (g_StatusWork.flags & keep) | set; }

/** Clears the status bar's state; on Mario's side the bar starts on its way in. */
void StatusReset() {
    memset(&g_StatusWork, 0, sizeof(g_StatusWork));
    g_StatusWork.slideSpeed = 1.0f;
    g_StatusWork.shownPos[0] = -304.0f;
    g_StatusWork.shownPos[1] = 208.0f;
    g_StatusWork.hiddenPos[0] = -304.0f;
    g_StatusWork.hiddenPos[1] = 334.0f;
    g_StatusWork.idleFrames = 0.0f;
    g_StatusWork.stayFrames = 0.0f;
    g_StatusWork.winStopCheck = false;
    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        g_StatusWork.flags = STATUS_OPENING | STATUS_OPEN_PENDING;
    }
    s_StatusTexts.clear();
}

/** Sends the status bar out for a change of map and closes the caption. */
void StatusMapChange() {
    g_StatusWork.idleFrames = 0.0f;
    g_StatusWork.stayFrames = 0.0f;
    g_StatusWork.winStopCheck = false;
    if (Caption* caption = g_Manager->m_Caption) {
        if (caption->m_State < CAPTION_STATE_CLOSE) {
            caption->m_State = CAPTION_STATE_CLOSE;
        }
    }
    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        // The masks clear the bits of the slides and of what the scripts hold; then the flags left ask for one.
        u32 old = g_StatusWork.flags;
        g_StatusWork.flags = (old & ~(STATUS_OPEN_PENDING | STATUS_COIN_HOLD)) | STATUS_CLOSE_PENDING;
        u16 mask;
        if (g_StatusWork.flags & STATUS_OPENED) {
            mask = 0xf9e0;
        } else if (g_StatusWork.flags & STATUS_OPENING) {
            mask = 0xf9f0;
        } else {
            goto opened;
        }
        g_StatusWork.flags = (old & mask) | (STATUS_OPENING | STATUS_OPEN_PENDING);
    opened:
        if (g_StatusWork.flags & STATUS_CLOSED) {
            mask = 0xffd0;
        } else if (g_StatusWork.flags & STATUS_CLOSING) {
            mask = 0xfff0;
        } else {
            goto closed;
        }
        g_StatusWork.flags = (g_StatusWork.flags & mask) | (STATUS_CLOSING | STATUS_CLOSE_PENDING);
    closed:;
    }
    g_StatusWork.flags &= ~STATUS_WIN_HIDDEN;
    s_StatusTexts.clear();
}

}  // namespace hud
}  // namespace ui
