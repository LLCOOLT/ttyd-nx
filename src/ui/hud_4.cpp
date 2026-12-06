// The status bar of the HUD ("Info_Status": HP, FP, star power, coins; unit ui/hud_4, from
// 0x7100968b70). The silhouette resolver before it is gfx code in a unit of its own
// (src/gfx/filters/silhouette_resolver.cpp).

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
#include <cmath>

namespace ui {
namespace hud {

namespace {

// Plays `name` on the status bar's whole layout on channel `channel`, from its start.
inline void PlayStatusAnim(Layer* status, const char* name, s32 channel) {
    status->playAnim(name, channel, true, false, false);
}

// Partner `id`'s entry in the pouch.
inline const pouch::PouchParty& GetPouchParty(const pouch::PouchData* pouch, s32 id) {
    return pouch->party[id];
}

// Whether the layout's own animation on channel `channel` has ended (or there is none).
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

// The name of the layout's own animation on channel `channel` ("" for none).
inline const char* GetAnimName(Layer* layer, s32 channel) {
    if (layer->m_Parts.empty()) {
        return "";
    }
    gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
    return anim != nullptr ? anim->m_Name : "";
}

// Whether the layout's animation on channel `channel` has ended and is `name`.
inline bool IsAnimEndAs(Layer* layer, s32 channel, const char* name) {
    return IsAnimEnd(layer, channel) && strcmp(GetAnimName(layer, channel), name) == 0;
}

// Whether the layout's animation on channel `channel` is running.
inline bool IsAnimPlaying(Layer* layer, s32 channel) {
    if (layer->m_Parts.empty()) {
        return false;
    }
    gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
    return anim != nullptr && anim->m_Speed != 0.0f;
}

// Sets the speed of the layout's animation on channel `channel`.
inline void SetAnimSpeed(Layer* layer, s32 channel, f32 speed) {
    if (!layer->m_Parts.empty()) {
        if (gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[channel].get()) {
            anim->m_Speed = speed;
        }
    }
}

// The scene called `name` of the renderer, or null.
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

// Stops every blink of the status bar (as btl::ui::StatusBlinkClear).
inline void StatusBlinkClear() {
    Layer* status = g_Manager->findBind("Info_Status");
    g_StatusWork.blink.flags = 0;
    status->setPartAnimEnd("Lct_Hp_MAR", 1);
    status->setPartAnimEnd("Lct_Hp_Party", 1);
    status->setPartAnimEnd("Lct_Fp", 1);
    status->removeAnime(5);
}

}  // namespace

// 0x7102604760, before the texts below in the unit's initialiser.
StatusWork g_StatusWork;

// The texts the status bar last set, by node, with the number shown (0x7102604800).
std::unordered_map<std::string, s32> s_StatusTexts;

// Reads the numbers the status bar is to show: in a battle Mario's and the partner's from their
// units, else from the pouch (0x710096c9c0).
void GetStatusValues(StatusValues* values) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    if (pouch->gameoverNoCheck) {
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

// 0x710096ce60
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
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer;
    writer->StartPrint();
    writer->resetCursor();
    msg::pm2::InsertValues values;
    values.values[0] = msg::Message::Value(value);
    char16_t text[0x40];
    s32 length = msg::pm2::ExpandText(values, text, sizeof(text), label.c_str());
    msg::SetTextStyle(writer, label.c_str());
    nn::font::TextWriterBase<u16> printer(*writer);
    printer.PrintImpl(reinterpret_cast<const u16*>(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
    writer->EndPrint();
}

void StatusPartyHpIconSet(s32 frame) {
    if (Layer* status = g_Manager->findBind("Info_Status")) {
        status->setPartAnimFrame("Lct_Hp_Party", 2, frame);
    }
}

// Puts Mario's HP big on the status bar (0x7100968b70).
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

// Puts the partner's HP big on the status bar (0x7100968c50).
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

// Shows both HPs the same size again (0x7100968d40).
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

// Puts the coin counter back in its place (0x710096bd30).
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

void StatusFlash(bool mario, bool party, bool fp, bool sp) {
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

static inline u8* StatusWorkPtr(uintptr_t off) {
    return reinterpret_cast<u8*>(&g_StatusWork) + off;
}

static inline void StepStatusVal(s16& cur, s16 target) {
    s32 diff = target - cur;
    if (diff == 0) {
        return;
    }
    if (diff > -10 && diff < 10) {
        cur += (cur < target) ? 1 : -1;
    } else {
        cur += static_cast<s16>(diff / 10);
    }
}

// The numbers the bar shows step towards the real ones (inlined into StatusWindowMain).
static void StatusStepValues(wld::fld::Manager* fldMgr, s32& spBlinkCounter) {
    StatusValues now;
    GetStatusValues(&now);
    spBlinkCounter = (spBlinkCounter + 1) % 0x4b0;
    if ((g_StatusWork.flags & (STATUS_OPENING | STATUS_OPENED | 0x200 | STATUS_COIN_HOLD)) != 0) {
        Layer* st = g_Manager->findBind("Info_Status");
        g_StatusWork.shown.partyId = now.partyId;
        bool inAnim = false;
        bool coinInAnim = false;
        if (!st->m_Parts.empty()) {
            gfx::ModelAnim* a0 = st->m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
            if (a0 == nullptr || a0->m_FrameCtrl == nullptr || a0->m_IsEnded) {
                inAnim = (a0 != nullptr && std::strcmp(a0->m_Name, "Info_Status_In") == 0);
            }
            gfx::ModelAnim* a1 = st->m_Model->m_Obj->m_AnimSet->m_Anims[1].get();
            if (a1 == nullptr || a1->m_FrameCtrl == nullptr || a1->m_IsEnded) {
                coinInAnim = (a1 != nullptr && std::strcmp(a1->m_Name, "Info_Status_Coin_In") == 0);
            }
        }
        if (now.coin == g_StatusWork.shown.coin) {
            if (st->m_Parts.empty() || st->m_Model->m_Obj->m_AnimSet->m_Anims[4] == nullptr ||
                st->m_Model->m_Obj->m_AnimSet->m_Anims[4]->m_IsLooped) {
                st->setAnimEnd(4);
                if (!st->m_Parts.empty() && st->m_Model->m_Obj->m_AnimSet->m_Anims[4] != nullptr) {
                    st->m_Model->m_Obj->m_AnimSet->m_Anims[4]->m_Speed = 0.0f;
                }
            }
        } else if (coinInAnim && fldMgr != nullptr && fldMgr->m_PlayerManager != nullptr) {
            if (wld::fld::player::Player* mario = fldMgr->m_PlayerManager->find("mario")) {
                if (mario->m_StopWait->isStop() || mario->m_StopWait->request) {
                    const char* seName = nullptr;
                    if (now.coin <= g_StatusWork.shown.coin) {
                        st->playAnim("Info_Status_Change_Coin_Lost", 4, false, false, false);
                        seName = "SE_SYS_Coin_Pay";
                    } else {
                        st->playAnim("Info_Status_Change_Coin_Get", 4, false, false, false);
                        seName = "SE_SYS_Coin_Get";
                    }
                    if (!st->m_Parts.empty() &&
                        st->m_Model->m_Obj->m_AnimSet->m_Anims[4] != nullptr) {
                        st->m_Model->m_Obj->m_AnimSet->m_Anims[4]->m_Speed = 1.0f;
                    }
                    snd::se::Play("", seName, snd::Fade(0.0f), 0.0f, 1.0f);
                }
            }
        }

        if (inAnim) {
            StepStatusVal(g_StatusWork.shown.hp, now.hp);
            StepStatusVal(g_StatusWork.shown.hp, now.hp);
            StepStatusVal(g_StatusWork.shown.maxHp, now.maxHp);
            StepStatusVal(g_StatusWork.shown.maxHp, now.maxHp);
            StepStatusVal(g_StatusWork.shown.fp, now.fp);
            StepStatusVal(g_StatusWork.shown.fp, now.fp);
            StepStatusVal(g_StatusWork.shown.maxFp, now.maxFp);
            StepStatusVal(g_StatusWork.shown.maxFp, now.maxFp);
            StepStatusVal(g_StatusWork.shown.ap, now.ap);
            StepStatusVal(g_StatusWork.shown.ap, now.ap);
            StepStatusVal(g_StatusWork.shown.maxAp, now.maxAp);
            StepStatusVal(g_StatusWork.shown.maxAp, now.maxAp);
            if (g_StatusWork.shown.starPoint < now.starPoint) {
                s32 d = now.starPoint - g_StatusWork.shown.starPoint;
                if (d < 10) {
                    g_StatusWork.shown.starPoint++;
                } else {
                    g_StatusWork.shown.starPoint += static_cast<s16>(d / 10);
                }
            } else {
                g_StatusWork.shown.starPoint = now.starPoint;
            }
            if (g_StatusWork.shown.starPoint < now.starPoint) {
                s32 d = now.starPoint - g_StatusWork.shown.starPoint;
                if (d < 10) {
                    g_StatusWork.shown.starPoint++;
                } else {
                    g_StatusWork.shown.starPoint += static_cast<s16>(d / 10);
                }
            } else {
                g_StatusWork.shown.starPoint = now.starPoint;
            }
            if (g_StatusWork.shown.partyId != 0) {
                StepStatusVal(g_StatusWork.shown.partyHp, now.partyHp);
                StepStatusVal(g_StatusWork.shown.partyHp, now.partyHp);
                StepStatusVal(g_StatusWork.shown.partyMaxHp, now.partyMaxHp);
                StepStatusVal(g_StatusWork.shown.partyMaxHp, now.partyMaxHp);
            }
            if (coinInAnim) {
                StepStatusVal(g_StatusWork.shown.coin, now.coin);
                StepStatusVal(g_StatusWork.shown.coin, now.coin);
            }
        } else if (coinInAnim) {
            StepStatusVal(g_StatusWork.shown.coin, now.coin);
            StepStatusVal(g_StatusWork.shown.coin, now.coin);
        }
        if (g_StatusWork.shown.starPoint > 99) {
            g_StatusWork.shown.starPoint = 99;
        }
        if (g_StatusWork.shown.coin > 9999) {
            g_StatusWork.shown.coin = 9999;
        }
    }
}

// The bar's numbers, partner icon and star power gauge (inlined into StatusWindowMain).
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
        case 1:
            StatusPartyHpIconSet(1);
            break;
        case 2:
            StatusPartyHpIconSet(2);
            break;
        case 3:
            StatusPartyHpIconSet(3);
            break;
        case pouch::PARTY_YOSHI:
            switch (pouch::g_PouchData->party[pouch::PARTY_YOSHI].color) {
                case 0:
                    StatusPartyHpIconSet(4);
                    break;
                case 1:
                    StatusPartyHpIconSet(8);
                    break;
                case 2:
                    StatusPartyHpIconSet(9);
                    break;
                case 3:
                    StatusPartyHpIconSet(10);
                    break;
                case 4:
                    StatusPartyHpIconSet(11);
                    break;
                case 5:
                    StatusPartyHpIconSet(12);
                    break;
                case 6:
                    StatusPartyHpIconSet(13);
                    break;
            }
            break;
        case 5:
            StatusPartyHpIconSet(5);
            break;
        case 6:
            StatusPartyHpIconSet(6);
            break;
        case 7:
            StatusPartyHpIconSet(7);
            break;
    }

    s16 maxAp = pouch::g_PouchData->maxAp;
    Layer* st = g_Manager->findBind("Info_Status");
    st->setAnimFrame(2, static_cast<f32>(maxAp / 100));

    s16 apShown = g_StatusWork.shown.apShown;
    s16 apNow = g_StatusWork.shown.ap;
    std::string spAnimName = st->getPartAnimName("Lct_Sp", 0);
    bool spAnimEnded = st->isPartAnimEnd("Lct_Sp", 0);

    s32 starLevel = apNow / 100;
    s32 starFrac = apNow - starLevel * 100;
    if (apNow == apShown) {
        if (starFrac == 0) {
            if (spAnimName == "Info_Status_Gauge_SpSkill_Out" && !spAnimEnded) {
                goto set_sp_frame;
            }
            if (spAnimName != "Info_Status_Gauge_SpSkill_Hide") {
                st->playPartAnim("Lct_Sp", "Info_Status_Gauge_SpSkill_Hide", 0, false, false, false);
            }
        }
    } else {
        s32 prevLevel = apShown / 100;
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

// The status bar's frame (GameCube TTYD's statusWinMain): hidden while another side than
// Mario's is played or STATUS_WIN_HIDDEN is set; otherwise it slides in and out, follows the
// numbers and the key assignments.
// 0x7100968e30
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
    s32& idleStop = g_StatusWork.idleStop;
    bool& coinMaxed = g_StatusWork.coinMaxed;
    auto& spBlinkCounter = *reinterpret_cast<s32*>(StatusWorkPtr(0xc8));

    bool b7 = false;
    bool b8 = false;
    bool b9 = false;
    wld::fld::Manager* fldMgr = wld::fld::g_Manager;
    if (fldMgr != nullptr) {
        if (!fldMgr->m_InBattle && fldMgr->m_NpcManager->m_BattleEntries.empty() &&
            !fldMgr->m_BattleStarting && !pouch::g_PouchData->gameoverNoCheck) {
            if ((sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) != 0) {
                StatusCoinReset();
                b8 = true;
                goto after_field_check;
            }
            if (fldMgr->m_PlayerManager != nullptr) {
                wld::fld::player::Player* mario = fldMgr->m_PlayerManager->find("mario");
                if (mario != nullptr) {
                    b9 = ((mario->m_StatusFlags >> 6) & 1) != 0;
                    if (b9) {
                        b7 = !status->isPartAnimEnd("Lct_Key", 1);
                    }
                    bool stopFlag = (sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_BERO) != 0 ||
                                    mario->isLowPriorityStop() ||
                                    mario->m_StateManager->m_Current->m_Id == 0x11;
                    if (pouch::g_PouchData->hp > 0) {
                        b8 = stopFlag;
                    }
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
                if (vgetq_lane_f32(it->m_Translate->m_Vec, 2) != 0.0f) {
                    it->m_Translate->setZ(0.0f);
                }
            }
        }
    }

after_field_check:
    if (fldMgr != nullptr && !fldMgr->m_InBattle &&
        fldMgr->m_NpcManager->m_BattleEntries.empty() && !fldMgr->m_BattleStarting &&
        !pouch::g_PouchData->gameoverNoCheck) {
        if (b8) {
            if ((g_StatusWork.flags & (STATUS_OPENING | STATUS_OPENED)) != 0) {
                g_Manager->m_Caption->close();
                if (!(b9 && b7) && pouch::g_PouchData->side == pouch::SIDE_MARIO) {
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
            g_StatusWork.idleFrames = 0;
        } else {
            bool playerBusy = false;
            if (fldMgr->m_PlayerManager != nullptr) {
                wld::fld::player::Player* mario = fldMgr->m_PlayerManager->find("mario");
                if (mario != nullptr && mario->m_StateManager->m_Current != nullptr) {
                    s32 sid = mario->m_StateManager->m_Current->m_Id;
                    playerBusy = (sid == 9 || sid == 0x12);
                }
            }
            wld::fld::player::Player* mario =
                (fldMgr->m_PlayerManager != nullptr) ? fldMgr->m_PlayerManager->find("mario") : nullptr;
            if (mario == nullptr) {
                if (g_StatusWork.stayFrames <= 0.0f &&
                    (g_StatusWork.flags & (STATUS_OPENING | STATUS_OPENED | 0x200)) != 0) {
                    if (!g_Manager->m_Caption->m_Stopped) {
                        g_Manager->m_Caption->close();
                        g_Manager->m_Caption->m_Holding = true;
                    }
                    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
                        g_StatusWork.flags = (g_StatusWork.flags & 0xfff0) | (STATUS_CLOSING | STATUS_CLOSE_PENDING);
                    }
                }
                g_StatusWork.idleFrames = 0;
                idleStop = 0;
            } else {
                f32 dist = (g_StatusWork.marioPos - mario->m_Position).Length();
                if (dist >= 0.1f || playerBusy) {
                    if (g_StatusWork.stayFrames <= 0.0f &&
                        (g_StatusWork.flags & (STATUS_OPENING | STATUS_OPENED | 0x200)) != 0) {
                        if (!g_Manager->m_Caption->m_Stopped) {
                            g_Manager->m_Caption->close();
                            g_Manager->m_Caption->m_Holding = true;
                        }
                        if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
                            g_StatusWork.flags = (g_StatusWork.flags & 0xfff0) | (STATUS_CLOSING | STATUS_CLOSE_PENDING);
                        }
                    }
                    g_StatusWork.idleFrames = 0;
                    idleStop = 0;
                } else {
                    f32 nextIdle =
                        static_cast<f32>(g_StatusWork.idleFrames) + pouch::g_PouchData->fieldTimeStep;
                    if (g_StatusWork.stayFrames <= 0.0f &&
                        pouch::g_PouchData->side == pouch::SIDE_MARIO) {
                        g_StatusWork.flags = (g_StatusWork.flags & 0xfff0) | (STATUS_CLOSING | STATUS_CLOSE_PENDING);
                    }
                    f32 maxIdle = static_cast<f32>(pouch::g_PouchData->statusBlinkTime) * 10.0f;
                    g_StatusWork.idleFrames = static_cast<s32>(maxIdle);
                    if (nextIdle > maxIdle && idleStop == 0 && g_StatusWork.stayFrames <= 0.0f &&
                        (g_StatusWork.flags & (STATUS_OPENING | STATUS_OPENED | STATUS_CLOSED)) == 0) {
                        g_StatusWork.idleFrames = static_cast<s32>(nextIdle);
                        g_Manager->m_Caption->open(false, true, false);
                        u16 f = g_StatusWork.flags;
                        if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
                            f = (f & 0xfcf0) | STATUS_OPENING | STATUS_OPEN_PENDING;
                        }
                        g_StatusWork.flags = f | 0x100;
                    } else {
                        g_StatusWork.idleFrames = static_cast<s32>(nextIdle);
                        if (g_StatusWork.stayFrames <= 0.0f) {
                            g_Manager->m_Caption->close();
                        }
                    }
                }
            }

            if (g_StatusWork.coinOnly) {
                bool animBusy = false;
                if (!status->m_Parts.empty()) {
                    gfx::ModelAnim* a0 = status->m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
                    gfx::ModelAnim* a1 = status->m_Model->m_Obj->m_AnimSet->m_Anims[1].get();
                    if ((a0 != nullptr && a0->m_FrameCtrl != nullptr && !a0->m_IsEnded) ||
                        (a1 != nullptr && a1->m_FrameCtrl != nullptr && !a1->m_IsEnded)) {
                        animBusy = true;
                    }
                }
                if (!animBusy) {
                    if ((g_StatusWork.flags & (STATUS_OPENING | STATUS_OPENED)) == 0) {
                        g_Manager->m_Caption->open(false, true, false);
                        u16 f = g_StatusWork.flags;
                        if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
                            f = (f & 0xfcf0) | STATUS_OPENING | STATUS_OPEN_PENDING;
                        }
                        g_StatusWork.flags = f | 0x100;
                        g_StatusWork.stayFrames =
                            static_cast<f32>(pouch::g_PouchData->statusBlinkTime) * 10.0f;
                    } else {
                        g_Manager->m_Caption->close();
                        if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
                            g_StatusWork.flags = (g_StatusWork.flags & 0xfff0) | (STATUS_CLOSING | STATUS_CLOSE_PENDING);
                        }
                        idleStop = 1;
                        g_StatusWork.stayFrames =
                            static_cast<f32>(pouch::g_PouchData->statusBlinkTime) * 10.0f;
                    }
                }
            }

            if (StatusWindowCheck() || (g_StatusWork.flags & STATUS_STATUS_ONLY) != 0 || coinMaxed) {
                g_StatusWork.flags &= ~STATUS_STATUS_ONLY;
                if (coinMaxed) {
                    coinMaxed = false;
                    g_StatusWork.flags |= STATUS_COIN_MAX;
                }
                g_StatusWork.stayFrames =
                    static_cast<f32>(pouch::g_PouchData->statusBlinkTime) * 2.0f;
                if ((g_StatusWork.flags & (STATUS_OPENING | STATUS_OPENED)) == 0 &&
                    pouch::g_PouchData->side == pouch::SIDE_MARIO) {
                    if (!g_StatusWork.winStopCheck && !(g_StatusWork.flags & STATUS_COIN_MAX)) {
                        g_StatusWork.flags = (g_StatusWork.flags & 0xfdf0) | STATUS_OPENING | STATUS_OPEN_PENDING;
                    } else {
                        g_StatusWork.flags = (g_StatusWork.flags & 0xfff1) | 0x204;
                    }
                }
            }
        }
        if (g_StatusWork.stayFrames > 0.0f) {
            g_StatusWork.stayFrames -= pouch::g_PouchData->fieldTimeStep;
        }
        if (fldMgr->m_PlayerManager != nullptr) {
            if (wld::fld::player::Player* mario = fldMgr->m_PlayerManager->find("mario")) {
                g_StatusWork.marioPos = mario->m_Position;
            }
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
    g_StatusWork.coinOnly = false;
    if ((g_StatusWork.flags & (STATUS_OPEN_PENDING | STATUS_FORCE_OPEN)) != 0) {
        slideTarget = 1.0f;
        slideTime = 0.0f;
        slidePrev = slideStart;
        slideStep = 16.0f / g_StatusWork.slideSpeed;
        if (!(g_StatusWork.flags & 0x200)) {
            if (g_StatusWork.flags & STATUS_COIN_HOLD) {
                status->playAnim("Info_Status_Coin_In", 1, false, false, false);
            }
            u32 idx = ((pouch::g_PouchData->starPoint > 0 ? 1u : 0u) |
                       (g_StatusWork.shown.partyId != 0 ? 2u : 0u)) - 1;
            static const char* const s_OpenAnims[3] = {
                "Info_Status_Open3",
                "Info_Status_Open2",
                "Info_Status_OpenAll",
            };
            status->playAnim(idx < 3 ? s_OpenAnims[idx] : "Info_Status_Open1", 8, false, false, false);
            pouch::GswEvent gsw;
            bool hasParty = static_cast<u32>(gsw.CompareNo(as::string("STG0_07").c_str())) < 2 ||
                            pouch::g_PouchData->party[1].joined;
            bool hasBadge = static_cast<u32>(gsw.CompareNo(as::string("STG0_17").c_str())) < 2 ||
                            pouch::g_PouchData->getHaveBadgeCount() > 0;
            f32 keyFrame = hasParty ? (hasBadge ? 2.0f : 1.0f) : (hasBadge ? 2.0f : 0.0f);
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
            if (inShop || (fldMgr != nullptr && fldMgr->isBattle()) ||
                pouch::g_PouchData->battleEntryFlag) {
                status->playPartAnim("Lct_Key", "Info_Status_Key_Hide", 0, false, false, false);
                status->playPartAnim("Lct_KeyAssign_1", "Unit_Status_Key_Hide", 0, false, false, false);
                status->playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Hide", 0, false, false, false);
            } else {
                wld::fld::player::Player* mario =
                    (fldMgr != nullptr && fldMgr->m_PlayerManager != nullptr)
                        ? fldMgr->m_PlayerManager->find("mario")
                        : nullptr;
                bool showKey = true;
                if (mario != nullptr && ((g_StatusWork.flags & (STATUS_CLOSING | STATUS_CLOSED)) != 0 ||
                                         mario->m_StopWait->isStop() ||
                                         mario->m_StopWait->request)) {
                    showKey = false;
                }
                if (showKey) {
                    status->playPartAnim("Lct_Key", "Info_Status_Key_In", 0, false, false, false);
                    status->playPartAnim("Lct_KeyAssign_1",
                                         pouch::g_PouchData->getPartyCount() >= 2
                                             ? "Unit_Status_Key_M_In"
                                             : "Unit_Status_Key_Hide",
                                         0, false, false, false);
                } else {
                    status->playPartAnim("Lct_Key", "Info_Status_Key_Hide", 0, false, false, false);
                    status->playPartAnim("Lct_KeyAssign_1", "Unit_Status_Key_Hide", 0, false, false, false);
                }
                wld::fld::player::Player* m2 =
                    (fldMgr != nullptr && fldMgr->m_PlayerManager != nullptr)
                        ? fldMgr->m_PlayerManager->find("mario")
                        : nullptr;
                bool showKey2 = showKey && m2 != nullptr &&
                                (m2->m_Flags->action & 0xb) != 0xb &&
                                pouch::g_PouchData->getPartyCount() > 0;
                status->playPartAnim("Lct_KeyAssign_2",
                                     showKey2 ? "Unit_Status_Key_M_In" : "Unit_Status_Key_Hide",
                                     0, false, false, false);
            }
        } else {
            status->playAnim("Info_Status_Coin_In", 1, false, false, false);
        }
        g_StatusWork.flags &= 0xff33;
    } else if ((g_StatusWork.flags & (STATUS_CLOSE_PENDING | STATUS_FORCE_CLOSE)) != 0) {
        slideTarget = 0.0f;
        slideTime = 0.0f;
        slidePrev = slideStart;
        slideStep = 28.0f / g_StatusWork.slideSpeed;
        if ((g_StatusWork.flags & (STATUS_COIN_HOLD | 0x200)) == 0x200) {
            status->playAnim("Info_Status_Coin_Out", 1, false, false, false);
        } else {
            if ((g_StatusWork.flags & (STATUS_CLOSING | STATUS_CLOSED)) != 0) {
                status->playAnim("Info_Status_Out", 0, false, false, false);
            }
            if (!(g_StatusWork.flags & STATUS_COIN_HOLD)) {
                status->playAnim("Info_Status_Coin_Out", 1, false, false, false);
            }
            if (inShop || (fldMgr != nullptr && fldMgr->isBattle())) {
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
        g_StatusWork.flags &= 0xf533;
    }

    for (auto& [loc, model] : status->m_PartModels) {
        if (std::strcmp(loc->m_Name, "Lct_Sp") == 0) {
            if (model != nullptr) {
                gfx::ModelAnim* a0 = model->m_Obj->m_AnimSet->m_Anims[0].get();
                if (a0 != nullptr && a0->m_FrameCtrl != nullptr && !a0->m_IsEnded) {
                    return;
                }
            }
            break;
        }
    }

    g_StatusWork.shown.apShown = g_StatusWork.shown.ap;
    if (!g_StatusWork.winStopCheck) {
        StatusStepValues(fldMgr, spBlinkCounter);
    }

    StatusDrawValues();
}

void StatusFlashCoin() {
    if (Layer* status = g_Manager->findBind("Info_Status")) {
        PlayStatusAnim(status, "Info_Status_Change_Coin", 5);
    }
}

void StatusFlashStarPoint() {
    if (Layer* status = g_Manager->findBind("Info_Status")) {
        PlayStatusAnim(status, "Info_Status_Change_Sp", 7);
    }
}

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

// 0x710096bde0
bool StatusWindowCheck() {
    if (g_StatusWork.winStopCheck) {
        return false;
    }
    StatusValues now;
    GetStatusValues(&now);
    StatusValues& shown = g_StatusWork.shown;
    g_StatusWork.coinOnly = false;
    bool changed = false;
    if (shown.hp != now.hp) {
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
    // The lambda's call operator:
    // 0x710096d398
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
        status->playPartAnim("Lct_Hp_MAR", "Unit_Status_Change", 1, false, false, false);
        status->setPartAnimEnd("Lct_Hp_MAR", 1);
        status->playPartAnim("Lct_Hp_Party", "Unit_Status_Hp", 0, false, false, false);
        status->playPartAnim("Lct_Hp_Party", "Unit_Status_Hp_Icon", 2, false, false, false);
        status->setPartAnimSpeed("Lct_Hp_Party", 2, 0.0f);
        status->playPartAnim("Lct_Hp_Party", "Unit_Status_Change", 1, false, false, false);
        status->setPartAnimEnd("Lct_Hp_Party", 1);
        status->playPartAnim("Lct_Fp", "Unit_Status_FP", 0, false, false, false);
        status->playPartAnim("Lct_Fp", "Unit_Status_Change", 1, false, false, false);
        status->setPartAnimEnd("Lct_Fp", 1);
        status->playPartAnim("Lct_Sp", "Info_Status_Gauge_SpSkill_Gain", 1, false, false, false);
        status->setPartAnimSpeed("Lct_Sp", 1, 0.0f);
        status->playPartAnim("Lct_Key", "Info_Status_Key_Hide", 0, false, false, false);
        status->playPartAnim("Lct_Key", "Info_Status_Key_Open", 1, false, false, false);
        status->setPartAnimSpeed("Lct_Key", 1, 0.0f);
        status->playPartAnim("Lct_Key", "Info_Status_Key_L_Enable", 2, false, false, false);
        status->playPartAnim("Lct_KeyAssign_1", "Unit_Status_Key_Hide", 0, false, false, false);
        status->playPartAnim("Lct_KeyAssign_1", "Unit_Status_Key_Type_Other", 1, false, false, false);
        status->setPartText("Lct_KeyAssign_2", "Txt_KeyAssign_M", "Info_KeyAssign02");
        status->setPartText("Lct_KeyAssign_2", "Txt_KeyAssign_M_Sdw", "Info_KeyAssign02");
        status->playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Hide", 0, false, false, false);
        status->playPartAnim("Lct_KeyAssign_2", "Unit_Status_Key_Type_Other", 1, false, false, false);
        status->m_Model->m_Obj->m_Locators->find("IO_Coin")->m_IsEnabled = true;
        if (BindModel* model = status->m_Model) {
            model->m_Translate = float32x4_t{0.0f, 0.0f, 1.0f, 0.0f};
        }
    });
    s_StatusTexts.clear();
}

// Clears the status bar's state; on Mario's side the bar starts on its way in (0x71009687e0).
void StatusReset() {
    memset(&g_StatusWork, 0, sizeof(g_StatusWork));
    g_StatusWork.slideSpeed = 1.0f;
    g_StatusWork.shownPos[0] = -304.0f;
    g_StatusWork.shownPos[1] = 208.0f;
    g_StatusWork.hiddenPos[0] = -304.0f;
    g_StatusWork.hiddenPos[1] = 334.0f;
    g_StatusWork.idleFrames = 0;
    g_StatusWork.stayFrames = 0.0f;
    g_StatusWork.winStopCheck = false;
    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        g_StatusWork.flags = STATUS_OPENING | STATUS_OPEN_PENDING;
    }
    s_StatusTexts.clear();
}

// 0x7100968990
// Sends the status bar out for a change of map and closes the caption.
void StatusMapChange() {
    g_StatusWork.idleFrames = 0;
    g_StatusWork.stayFrames = 0.0f;
    g_StatusWork.winStopCheck = false;
    if (Caption* caption = g_Manager->m_Caption) {
        if (caption->m_State < CAPTION_STATE_CLOSE) {
            caption->m_State = CAPTION_STATE_CLOSE;
        }
    }
    if (pouch::g_PouchData->side == pouch::SIDE_MARIO) {
        g_StatusWork.flags = (g_StatusWork.flags & ~(STATUS_OPEN_PENDING | STATUS_COIN_HOLD)) | STATUS_CLOSE_PENDING;
        if (g_StatusWork.flags & STATUS_OPENED) {
            g_StatusWork.flags = (g_StatusWork.flags & 0xf9f0) | (STATUS_OPENING | STATUS_OPEN_PENDING);
        } else if (g_StatusWork.flags & STATUS_OPENING) {
            g_StatusWork.flags = (g_StatusWork.flags & 0xf9e0) | (STATUS_OPENING | STATUS_OPEN_PENDING);
        }
        if (g_StatusWork.flags & STATUS_CLOSED) {
            g_StatusWork.flags = (g_StatusWork.flags & 0xfff0) | (STATUS_CLOSING | STATUS_CLOSE_PENDING);
        } else if (g_StatusWork.flags & STATUS_CLOSING) {
            g_StatusWork.flags = (g_StatusWork.flags & 0xffd0) | (STATUS_CLOSING | STATUS_CLOSE_PENDING);
        }
    }
    g_StatusWork.flags &= ~STATUS_WIN_HIDDEN;
    s_StatusTexts.clear();
}

}  // namespace hud
}  // namespace ui
