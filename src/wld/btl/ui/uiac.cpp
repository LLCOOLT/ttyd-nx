// The texts that judge action commands and guards: "Nice" to "Excellent", "Guard", "Stylish", "Lucky".

#include <algorithm>
#include <cstring>

#include "gfx/camera.h"
#include "snd/snd.h"
#include "sys/time/manager.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/ui.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

/** The order the texts are taken in (Text::m_Serial; entry restarts it). */
static u32 g_ACTextSerial;

/** The value of the battle parameter `name`, which is taken to exist. */
static inline f32 FindParamValue(const char* name) {
    data::ParamData* param = static_cast<data::ParamData*>(
        data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    data::g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum");
    while (param->m_Name == nullptr || strcmp(param->m_Name, name) != 0) {
        param++;
    }
    return param->m_Value;
}

/** Where (x, y, z) lies on the 1920x1080 screen from its centre, zero behind the camera. */
static inline math::Vec3 GetScreenPos(const math::Vec3& world) {
    math::Vec3 screen(0.0f, 0.0f, 0.0f);
    math::Vec3 result(0.0f, 0.0f, 0.0f);
    if (::g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        result = math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
    }
    return result;
}

/** The first free text of `count` from `first`, null when all are in use. */
static inline UIAC::Text* FindFreeText(UIAC* ui, s32 first, s32 count) {
    for (s32 i = first; i < first + count; i++) {
        if (ui->m_Texts[i].m_Kind == UIAC::AC_TEXT_NONE) {
            ui->m_Texts[i].m_Serial = g_ACTextSerial++;
            return &ui->m_Texts[i];
        }
    }
    return nullptr;
}

/** The index of the first free text of `count` from `first`, -1 when all are in use. */
static inline s32 FindFreeTextIndex(UIAC* ui, s32 first, s32 count) {
    for (s32 i = first; i < first + count; i++) {
        if (ui->m_Texts[i].m_Kind == UIAC::AC_TEXT_NONE) {
            return i;
        }
    }
    return -1;
}

/** The attack grades: the frame of Txt_AttackJudge_Type, the pane drawn, the message and the sound. */
static const f32 s_AttackTypeFrames[7] = {6.0f, 5.0f, 0.0f, 1.0f, 2.0f, 3.0f, 4.0f};
static const char* const s_AttackPanes[7] = {
    "Txt_AttackJudge_7", "Txt_AttackJudge_6", "Txt_AttackJudge_1", "Txt_AttackJudge_2",
    "Txt_AttackJudge_3", "Txt_AttackJudge_4", "Txt_AttackJudge_5",
};
static const char* const s_AttackMessages[7] = {
    "Battle_AttackJudge_01", "Battle_AttackJudge_01", "Battle_AttackJudge_01", "Battle_AttackJudge_02",
    "Battle_AttackJudge_03", "Battle_AttackJudge_04", "Battle_AttackJudge_05",
};
static const char* const s_AttackSounds[7] = {
    "SE_BTL_SYS_Nice_25Percent", "SE_BTL_SYS_Nice_50Percent", "SE_BTL_SYS_Nice", "SE_BTL_SYS_Good",
    "SE_BTL_SYS_Great", "SE_BTL_SYS_Wonderful", "SE_BTL_SYS_Excellent",
};

UIAC::UIAC(Manager* manager) : UIBase(manager) {}

UIAC::~UIAC() {}

/**
 * Loads the texts: judgements of attacks and guards, "Stylish" and "Lucky", and the mark for a Stylish move.
 */
void UIAC::entry() {
    m_State = AC_STATE_NONE;
    for (s32 i = 0; i < AC_TEXT_MAX; i++) {
        Text& text = m_Texts[i];
        text.m_Layer = nullptr;
        text.m_Step = AC_TEXT_STEP_NONE;
        text.m_Timer = 0.0f;
        text.m_Message = nullptr;
        text.m_Kind = AC_TEXT_NONE;
        text.m_Serial = 0;
        text.m_Layer = new UILayer(m_Manager);
        addChild(text.m_Layer);
        if (i >= AC_LUCKY_TEXT_FIRST) {
            text.m_Layer->load("prize", "ui/battle", "Txt_Lucky");
        } else if (i == AC_ACROBAT_TEXT) {
            text.m_Layer->load("prize", "ui/battle", "Txt_Acrobat");
        } else if (static_cast<u32>(i - AC_GUARD_TEXT_FIRST) < 4u) {
            text.m_Layer->load("prize", "ui/battle", "Txt_GuardJudge");
        } else {
            text.m_Layer->load("prize", "ui/battle", "Txt_AttackJudge");
        }
    }
    m_AcrobatHint = new UILayer(m_Manager);
    addChild(m_AcrobatHint);
    m_AcrobatHint->load("acrobatHint", "ui/battle", "Acrobat_Icon");
    g_ACTextSerial = 0;
    UIBase::entry();
}

/** Frees the texts. */
void UIAC::release() {
    UIBase::release();
    for (s32 i = 0; i < AC_TEXT_MAX; i++) {
        m_Texts[i].m_Layer = nullptr;
    }
    m_AcrobatHint = nullptr;
}

/** Slides each text in, holds it for its time and slides it out, always inside the screen. */
void UIAC::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State != AC_STATE_READY) {
        return;
    }
    // The texts are kept inside the screen less the "nice" limits.
    f32 limitY = FindParamValue("NICE_LIMIT_SCREEN_UPPER_LOWER");
    f32 limitX = FindParamValue("NICE_LIMIT_SCREEN_LEFT_RIGHT");
    f32 minX = limitX - 960.0f;
    f32 maxX = 960.0f - limitX;
    f32 minY = limitY - 540.0f;
    f32 maxY = 540.0f - limitY;
#define UPDATE_TEXT_STEP(outAnime)                                                           \
    do {                                                                                     \
        if (text.m_Step == AC_TEXT_STEP_IN) {                                                \
            if (text.m_Layer->isAnimeLooped(1)) {                                            \
                text.m_Step = AC_TEXT_STEP_SHOWN;                                            \
            }                                                                                \
        } else if (text.m_Step == AC_TEXT_STEP_SHOWN) {                                      \
            text.m_Timer -= sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate; \
            if (text.m_Timer <= 0.0f) {                                                      \
                text.m_Layer->changeAnime((outAnime), 1, 0, 0.0f);                           \
                text.m_Step = AC_TEXT_STEP_OUT;                                              \
            }                                                                                \
        } else if (text.m_Step == AC_TEXT_STEP_OUT && text.m_Layer->isAnimeLooped(1)) {      \
            text.m_Layer->hide();                                                            \
            text.m_Step = AC_TEXT_STEP_NONE;                                                 \
            text.m_Kind = AC_TEXT_NONE;                                                      \
        }                                                                                    \
    } while (0)

    for (s32 i = 0; i < AC_TEXT_MAX; i++) {
        Text& text = m_Texts[i];
        switch (text.m_Kind) {
        case BTL_PRIZELV_QUARTER_NICE:
        case BTL_PRIZELV_HALF_NICE:
        case BTL_PRIZELV_NICE:
        case BTL_PRIZELV_GOOD:
        case BTL_PRIZELV_GREAT:
        case BTL_PRIZELV_WONDERFUL:
        case BTL_PRIZELV_EXCELLENT:
            UPDATE_TEXT_STEP("Txt_AttackJudge_Out");
            break;
        case AC_TEXT_GUARD:
        case AC_TEXT_SUPER_GUARD:
            UPDATE_TEXT_STEP("Txt_GuardJudge_Out");
            break;
        case AC_TEXT_GUARD_MISS:
        case AC_TEXT_SUPER_GUARD_MISS:
            UPDATE_TEXT_STEP("Txt_GuardJudge_InvalidOut");
            break;
        case AC_TEXT_ACROBAT:
            UPDATE_TEXT_STEP("Txt_Acrobat_Out");
            break;
        case AC_TEXT_LUCKY:
            UPDATE_TEXT_STEP("Txt_Lucky_Out");
            break;
        default:
            continue;
        }
        math::Vec3& pos = text.m_Layer->m_Position;
        f32 x = pos.get_x();
        f32 y = pos.get_y();
        if (x < minX) {
            x = minX;
        }
        if (x > maxX) {
            x = maxX;
        }
        if (y < minY) {
            y = minY;
        }
        if (y > maxY) {
            y = maxY;
        }
        pos = math::Vec3(x, y, pos.get_z());
    }
#undef UPDATE_TEXT_STEP
}

/** Writes the texts that are shown. */
void UIAC::draw() {
    if (m_State == AC_STATE_READY) {
        for (s32 i = 0; i < AC_TEXT_MAX; i++) {
            Text& text = m_Texts[i];
            if (text.m_Step == AC_TEXT_STEP_NONE) {
                continue;
            }
            switch (text.m_Kind) {
            case BTL_PRIZELV_HALF_NICE:
                text.m_Layer->setText(text.m_Message, "Txt_AttackJudge_6", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                text.m_Layer->setText(text.m_Message, "Txt_AttackJudge_Thickness", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER,
                                      1.0f);
                break;
            case BTL_PRIZELV_NICE:
                text.m_Layer->setText(text.m_Message, "Txt_AttackJudge_1", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                text.m_Layer->setText(text.m_Message, "Txt_AttackJudge_Thickness", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER,
                                      1.0f);
                break;
            case BTL_PRIZELV_GOOD:
                text.m_Layer->setText(text.m_Message, "Txt_AttackJudge_2", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                text.m_Layer->setText(text.m_Message, "Txt_AttackJudge_Thickness", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER,
                                      1.0f);
                break;
            case BTL_PRIZELV_GREAT:
                text.m_Layer->setText(text.m_Message, "Txt_AttackJudge_3", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                text.m_Layer->setText(text.m_Message, "Txt_AttackJudge_Thickness", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER,
                                      1.0f);
                break;
            case BTL_PRIZELV_WONDERFUL:
                text.m_Layer->setText(text.m_Message, "Txt_AttackJudge_4", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                text.m_Layer->setText(text.m_Message, "Txt_AttackJudge_Thickness", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER,
                                      1.0f);
                break;
            case BTL_PRIZELV_EXCELLENT:
                text.m_Layer->setText(text.m_Message, "Txt_AttackJudge_5", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                text.m_Layer->setText(text.m_Message, "Txt_AttackJudge_Thickness", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER,
                                      1.0f);
                break;
            case AC_TEXT_GUARD:
            case AC_TEXT_SUPER_GUARD:
            case AC_TEXT_GUARD_MISS:
            case AC_TEXT_SUPER_GUARD_MISS:
                text.m_Layer->setText(text.m_Message, "Txt_GuardJudge", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                text.m_Layer->setText(text.m_Message, "Txt_GuardJudge_Thickness", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER,
                                      1.0f);
                break;
            case AC_TEXT_ACROBAT:
                text.m_Layer->setText(text.m_Message, "Txt_Acrobat", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                text.m_Layer->setText(text.m_Message, "Txt_Acrobat_Thickness", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER,
                                      1.0f);
                break;
            case AC_TEXT_LUCKY:
                text.m_Layer->setText(text.m_Message, "Txt_Lucky", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                text.m_Layer->setText(text.m_Message, "Txt_Lucky_Thickness", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                break;
            case BTL_PRIZELV_QUARTER_NICE:
                text.m_Layer->setText(text.m_Message, "Txt_AttackJudge_7", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
                text.m_Layer->setText(text.m_Message, "Txt_AttackJudge_Thickness", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER,
                                      1.0f);
                break;
            default:
                break;
            }
        }
    }
    UIBase::draw();
}

/** Shows the judgement `type` of an action command at a place in the battle, with its sound. */
void UIAC::showSuccess(s32 type, f32 x, f32 y, f32 z) {
    f32 scale = g_DispScale;
    x *= scale;
    y *= scale;
    z *= scale;
    Text* text = nullptr;
    s32 index;
    const char* message = nullptr;
    const char* sound = nullptr;
    f32 posX = 0.0f;
    f32 posY = 0.0f;
    f32 depth = 0.0f;
    switch (type) {
    case BTL_PRIZELV_QUARTER_NICE:
        text = getAttackText();
        if (text == nullptr) {
            return;
        }
        text->m_Kind = BTL_PRIZELV_QUARTER_NICE;
        text->m_Layer->changeAnime("Txt_AttackJudge_In", 1, 0, 0.0f);
        text->m_Layer->setAnimeFrame(0.0f, 1);
        text->m_Layer->changeAnime("Txt_AttackJudge_Type", 0, 0, 0.0f);
        text->m_Layer->setAnimeFrame(6.0f, 0);
        sound = "SE_BTL_SYS_Nice_25Percent";
        message = "Battle_AttackJudge_01";
        goto attack_common;
    case BTL_PRIZELV_HALF_NICE:
        text = getAttackText();
        if (text == nullptr) {
            return;
        }
        text->m_Kind = BTL_PRIZELV_HALF_NICE;
        text->m_Layer->changeAnime("Txt_AttackJudge_In", 1, 0, 0.0f);
        text->m_Layer->setAnimeFrame(0.0f, 1);
        text->m_Layer->changeAnime("Txt_AttackJudge_Type", 0, 0, 0.0f);
        text->m_Layer->setAnimeFrame(5.0f, 0);
        sound = "SE_BTL_SYS_Nice_50Percent";
        message = "Battle_AttackJudge_01";
        goto attack_common;
    case BTL_PRIZELV_NICE:
        text = getAttackText();
        if (text == nullptr) {
            return;
        }
        text->m_Kind = BTL_PRIZELV_NICE;
        text->m_Layer->changeAnime("Txt_AttackJudge_In", 1, 0, 0.0f);
        text->m_Layer->setAnimeFrame(0.0f, 1);
        text->m_Layer->changeAnime("Txt_AttackJudge_Type", 0, 0, 0.0f);
        text->m_Layer->setAnimeFrame(0.0f, 0);
        sound = "SE_BTL_SYS_Nice";
        message = "Battle_AttackJudge_01";
        goto attack_common;
    case BTL_PRIZELV_GOOD:
        text = getAttackText();
        if (text == nullptr) {
            return;
        }
        text->m_Kind = BTL_PRIZELV_GOOD;
        text->m_Layer->changeAnime("Txt_AttackJudge_In", 1, 0, 0.0f);
        text->m_Layer->setAnimeFrame(0.0f, 1);
        text->m_Layer->changeAnime("Txt_AttackJudge_Type", 0, 0, 0.0f);
        text->m_Layer->setAnimeFrame(1.0f, 0);
        sound = "SE_BTL_SYS_Good";
        message = "Battle_AttackJudge_02";
        goto attack_common;
    case BTL_PRIZELV_GREAT:
        text = getAttackText();
        if (text == nullptr) {
            return;
        }
        text->m_Kind = BTL_PRIZELV_GREAT;
        text->m_Layer->changeAnime("Txt_AttackJudge_In", 1, 0, 0.0f);
        text->m_Layer->setAnimeFrame(0.0f, 1);
        text->m_Layer->changeAnime("Txt_AttackJudge_Type", 0, 0, 0.0f);
        text->m_Layer->setAnimeFrame(2.0f, 0);
        sound = "SE_BTL_SYS_Great";
        message = "Battle_AttackJudge_03";
        goto attack_common;
    case BTL_PRIZELV_WONDERFUL:
        text = getAttackText();
        if (text == nullptr) {
            return;
        }
        text->m_Kind = BTL_PRIZELV_WONDERFUL;
        text->m_Layer->changeAnime("Txt_AttackJudge_In", 1, 0, 0.0f);
        text->m_Layer->setAnimeFrame(0.0f, 1);
        text->m_Layer->changeAnime("Txt_AttackJudge_Type", 0, 0, 0.0f);
        text->m_Layer->setAnimeFrame(3.0f, 0);
        sound = "SE_BTL_SYS_Wonderful";
        message = "Battle_AttackJudge_04";
        goto attack_common;
    case BTL_PRIZELV_EXCELLENT:
        text = getAttackText();
        if (text == nullptr) {
            return;
        }
        text->m_Kind = BTL_PRIZELV_EXCELLENT;
        text->m_Layer->changeAnime("Txt_AttackJudge_In", 1, 0, 0.0f);
        text->m_Layer->setAnimeFrame(0.0f, 1);
        text->m_Layer->changeAnime("Txt_AttackJudge_Type", 0, 0, 0.0f);
        text->m_Layer->setAnimeFrame(4.0f, 0);
        sound = "SE_BTL_SYS_Excellent";
        message = "Battle_AttackJudge_05";
    attack_common:
        text->m_Layer->setAnimeSpeed(0.0f, 0);
        text->m_Timer = 0.0f;
        text->m_Message = message;
        {
            math::Vec3 screen = GetScreenPos(math::Vec3(x, y, z));
            posX = screen.get_x() + 200.0f;
            posY = screen.get_y() + 250.0f;
            depth = m_TextDepth;
        }
        if (m_AddAudience) {
            m_AddAudience = false;
            g_BattleWork->m_StageWork->m_NozzleBonusRate +=
                static_cast<s32>(FindParamValue("NOZZLE_RUN_ENEMY_ADD_RATE"));
        }
        break;
    case BTL_PRIZELV_GUARD:
        index = FindFreeTextIndex(this, AC_GUARD_TEXT_FIRST, 4);
        if (index < 0) {
            return;
        }
        text = &m_Texts[index];
        text->m_Serial = g_ACTextSerial++;
        text->m_Kind = AC_TEXT_GUARD;
        text->m_Layer->changeAnime("Txt_GuardJudge_In", 1, 0, 0.0f);
        sound = "SE_BTL_SYS_Guard";
        goto guard_normal;
    case BTL_PRIZELV_COUNTER:
        index = FindFreeTextIndex(this, AC_GUARD_TEXT_FIRST, 4);
        if (index < 0) {
            return;
        }
        text = &m_Texts[index];
        text->m_Serial = g_ACTextSerial++;
        text->m_Kind = AC_TEXT_SUPER_GUARD;
        text->m_Layer->changeAnime("Txt_GuardJudge_In", 1, 0, 0.0f);
        sound = "SE_BTL_SYS_SuperGuard";
        goto guard_super;
    case AC_JUDGE_GUARD_MISS:
        index = FindFreeTextIndex(this, AC_GUARD_TEXT_FIRST, 4);
        if (index < 0) {
            return;
        }
        text = &m_Texts[index];
        text->m_Serial = g_ACTextSerial++;
        text->m_Kind = AC_TEXT_GUARD_MISS;
        text->m_Layer->changeAnime("Txt_GuardJudge_InvalidIn", 1, 0, 0.0f);
        sound = "SE_BTL_SYS_Guard_Miss";
    guard_normal:
        text->m_Layer->setAnimeFrame(0.0f, 1);
        text->m_Layer->changeAnime("Txt_GuardJudge_Type", 0, 0, 0.0f);
        text->m_Layer->setAnimeFrame(0.0f, 0);
        text->m_Layer->setAnimeSpeed(0.0f, 0);
        m_Texts[index].m_Timer = 0.0f;
        m_Texts[index].m_Message = "Battle_GuardJudge_01";
        {
            math::Vec3 screen = GetScreenPos(math::Vec3(x, y, z));
            posX = screen.get_x() - 100.0f;
            posY = screen.get_y() + 250.0f;
        }
        if (m_AddAudience) {
            m_AddAudience = false;
            g_BattleWork->m_StageWork->m_NozzleBonusRate +=
                static_cast<s32>(FindParamValue("NOZZLE_RUN_ENEMY_ADD_RATE"));
        }
        break;
    case AC_JUDGE_SUPER_GUARD_MISS:
        index = FindFreeTextIndex(this, AC_GUARD_TEXT_FIRST, 4);
        if (index < 0) {
            return;
        }
        text = &m_Texts[index];
        text->m_Serial = g_ACTextSerial++;
        text->m_Kind = AC_TEXT_SUPER_GUARD_MISS;
        text->m_Layer->changeAnime("Txt_GuardJudge_InvalidIn", 1, 0, 0.0f);
        sound = "SE_BTL_SYS_SuperGuard_Miss";
    guard_super:
        text->m_Layer->setAnimeFrame(0.0f, 1);
        text->m_Layer->changeAnime("Txt_GuardJudge_Type", 0, 0, 0.0f);
        text->m_Layer->setAnimeFrame(1.0f, 0);
        text->m_Layer->setAnimeSpeed(0.0f, 0);
        m_Texts[index].m_Timer = 0.0f;
        m_Texts[index].m_Message = "Battle_GuardJudge_02";
        {
            math::Vec3 screen = GetScreenPos(math::Vec3(x, y, z));
            posX = screen.get_x() - 100.0f;
            posY = screen.get_y() + 250.0f;
        }
        if (m_AddAudience) {
            m_AddAudience = false;
            g_BattleWork->m_StageWork->m_NozzleBonusRate +=
                static_cast<s32>(FindParamValue("NOZZLE_RUN_ENEMY_ADD_RATE"));
        }
        break;
    case BTL_PRIZELV_LUCKY:
        text = FindFreeText(this, AC_LUCKY_TEXT_FIRST, 4);
        if (text == nullptr) {
            return;
        }
        text->m_Kind = AC_TEXT_LUCKY;
        text->m_Layer->changeAnime("Txt_Lucky_In", 1, 0, 0.0f);
        text->m_Layer->setAnimeFrame(0.0f, 1);
        text->m_Timer = 0.0f;
        text->m_Message = "Battle_Lucky";
        sound = "SE_BTL_SYS_Lucky";
        {
            math::Vec3 screen = GetScreenPos(math::Vec3(x, y, z));
            posX = screen.get_x() - 100.0f;
            posY = screen.get_y() + 250.0f;
        }
        break;
    case BTL_PRIZELV_ACROBAT:
        text = &m_Texts[AC_ACROBAT_TEXT];
        text->m_Kind = AC_TEXT_ACROBAT;
        text->m_Layer->changeAnime("Txt_Acrobat_In", 1, 0, 0.0f);
        text->m_Layer->setAnimeFrame(0.0f, 1);
        text->m_Timer = 0.0f;
        text->m_Message = "Battle_Acrobat";
        sound = "SE_BTL_SYS_Acrobat";
        {
            math::Vec3 screen = GetScreenPos(math::Vec3(x, y, z));
            posX = screen.get_x() + 0.0f;
            posY = screen.get_y() + 100.0f;
        }
        break;
    default:
        return;
    }
    text->m_Layer->m_Position = math::Vec3(posX, posY, depth);
    text->m_Layer->show();
    snd::se::Play("", sound, snd::Fade(0.0f), 0.0f, 1.0f);
    text->m_Step = AC_TEXT_STEP_IN;
}

/**
 * A text for judging an attack that is not in use, or the oldest one shown. It goes in front of the others.
 */
UIAC::Text* UIAC::getAttackText() {
    s32 used = 0;
    for (s32 i = 0; i < AC_ATTACK_TEXT_NUM; i++) {
        if (m_Texts[i].m_Kind != AC_TEXT_NONE) {
            used++;
        }
    }
    if (used == 0) {
        m_TextDepth = 20.0f;
    } else {
        m_TextDepth += 1.0f;
        if (m_TextDepth >= 50.0f) {
            // Renumber the depths of the texts shown, from the back.
            m_TextDepth = 20.0f;
            for (s32 i = 0; i < AC_ATTACK_TEXT_NUM; i++) {
                if (m_Texts[i].m_Kind != AC_TEXT_NONE) {
                    math::Vec3 pos = m_Texts[i].m_Layer->m_Position;
                    m_Texts[i].m_Layer->m_Position._v =
                        nn::util::neon::VectorSetLanes(pos.get_x(), pos.get_y(), m_TextDepth);
                    m_TextDepth += 1.0f;
                }
            }
        }
    }
    for (s32 i = 0; i < AC_ATTACK_TEXT_NUM; i++) {
        if (m_Texts[i].m_Kind == AC_TEXT_NONE) {
            m_Texts[i].m_Serial = g_ACTextSerial++;
            return &m_Texts[i];
        }
    }
    // All in use: the oldest is hidden and taken again.
    Text* oldest = nullptr;
    u32 serial = 0xffffffff;
    for (s32 i = 0; i < AC_ATTACK_TEXT_NUM; i++) {
        if (m_Texts[i].m_Kind != AC_TEXT_NONE && serial > m_Texts[i].m_Serial) {
            serial = m_Texts[i].m_Serial;
            oldest = &m_Texts[i];
        }
    }
    if (oldest == nullptr) {
        return nullptr;
    }
    oldest->m_Layer->hide();
    oldest->m_Step = AC_TEXT_STEP_NONE;
    oldest->m_Kind = AC_TEXT_NONE;
    oldest->m_Serial = g_ACTextSerial++;
    return oldest;
}

/** Hides the texts once all of them are loaded. */
void UIAC::setup() {
    for (s32 i = 0; i < AC_TEXT_MAX; i++) {
        if (!m_Texts[i].m_Layer->isReady()) {
            return;
        }
    }
    if (!m_AcrobatHint->isReady()) {
        return;
    }
    for (s32 i = 0; i < AC_TEXT_MAX; i++) {
        m_Texts[i].m_Layer->hide();
    }
    m_AcrobatHint->hide();
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Ready = true;
    m_State = AC_STATE_READY;
}

/** Lets the texts be seen. */
void UIAC::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
}

/** Moves the texts out of sight. */
void UIAC::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIAC::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
