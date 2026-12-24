// The display of Showstopper (layouts AC_SpSkill7).

#include "wld/btl/ui/ui_suki.h"

#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"

namespace wld {
namespace btl {
namespace ui {

UISuki::~UISuki() {}

/** Loads the two rows of buttons with their check marks. */
void UISuki::entry() {
    if (isEntried()) {
        return;
    }
    m_State = SUKI_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("AC_Layout", "ui/battle", "AC_Layout");
    m_Plates[0].m_Layer = new UILayer(m_Manager);
    addChild(m_Plates[0].m_Layer);
    m_Plates[0].m_Layer->load("plate", "ui/battle", "AC_Input_Key");
    m_Plates[1].m_Layer = new UILayer(m_Manager);
    addChild(m_Plates[1].m_Layer);
    m_Plates[1].m_Layer->load("plate", "ui/battle", "AC_Input_Key");
    for (s32 i = 0; i < SUKI_KEY_MAX; i++) {
        m_Keys[i].m_Button = new UILayer(m_Manager);
        addChild(m_Keys[i].m_Button);
        m_Keys[i].m_Button->load("button", "ui/battle", "AC_Parts_Key");
        m_Keys[i].m_Check = new UILayer(m_Manager);
        addChild(m_Keys[i].m_Check);
        m_Keys[i].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    }
    UIBase::entry();
}

/** Frees the display. */
void UISuki::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** Readies the display once it is loaded. */
void UISuki::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

/** Does nothing: the game opens the display itself. */
void UISuki::show() {}

/** Hides the display. */
void UISuki::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Plates[0].m_Layer->hide();
    m_Plates[1].m_Layer->hide();
    for (s32 i = 0; i < SUKI_KEY_MAX; i++) {
        m_Keys[i].m_Button->hide();
        m_Keys[i].m_Check->hide();
    }
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UISuki::setup() {
    if (!m_Base->isReady() || !m_Plates[0].m_Layer->isReady() || !m_Plates[1].m_Layer->isReady()) {
        return;
    }
    for (s32 i = 0; i < SUKI_KEY_MAX; i++) {
        if (!m_Keys[i].m_Button->isReady() || !m_Keys[i].m_Check->isReady()) {
            return;
        }
    }
    m_Base->createLocator("Lct_SpSkill7_In");
    m_Base->createLocator("Lct_SpSkill7_Out");
    m_Base->hide();
    // BUG: the loop's index is not used: each plate gets one of its seven locators, not all.
    // setFollow makes the others.
    for (s32 i = 0; i < SUKI_PLATE_LOCATOR_COUNT; i++) {
        m_Plates[0].m_Layer->createLocator("Lct_Key_1");
    }
    m_Plates[0].m_Layer->hide();
    for (s32 i = 0; i < SUKI_PLATE_LOCATOR_COUNT; i++) {
        m_Plates[1].m_Layer->createLocator("Lct_Key_2");
    }
    m_Plates[1].m_Layer->hide();
    for (s32 i = 0; i < SUKI_KEY_MAX; i++) {
        m_Keys[i].m_Button->createLocator("Lct_Check");
        m_Keys[i].m_Button->hide();
        m_Keys[i].m_Check->hide();
    }
    m_Ready = true;
}

namespace {

/** The locators of a plate's buttons. */
const char* const s_KeyLocators[SUKI_PLATE_LOCATOR_COUNT] = {
    "Lct_Key_1",
    "Lct_Key_2",
    "Lct_Key_3",
    "Lct_Key_4",
    "Lct_Key_5",
    "Lct_Key_6",
    "Lct_Key_7",
};

/** Stops `target` following a locator of `base` (UILayer::clearFollow). */
// FAKE: always_inline: the original has it inlined at each use.
__attribute__((always_inline)) inline void ClearFollow(UILayer* base, UIBase* target) {
    base->clearFollow(target);
}

}  // namespace

/** Brings each round's plate in and out, and shows each button of the round as the player presses it. */
void UISuki::draw() {
    if (m_State == SUKI_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        s32 step = ac->m_Suki.m_Step;
        if (static_cast<u32>(step - SAC_SUKI_STEP_START) < SAC_SUKI_STEP_ROW_DONE &&
            ac->m_Suki.m_StarStone.m_Step == SAC_STAR_STONE_AWAY) {
            UISukiPlate& plate = m_Plates[m_Plate];
            if (step == SAC_SUKI_STEP_ROW_IN) {
                if (m_DispStep != SAC_SUKI_STEP_ROW_IN) {
                    m_DispStep = SAC_SUKI_STEP_ROW_IN;
                    s32 round = ac->m_Suki.m_Result;
                    if (round == 0) {
                        // The first round's plate comes in.
                        m_Base->setFollow("Lct_SpSkill7_In", plate.m_Layer, false);
                        m_Base->changeAnime("AC_Layout_SpSkill7_In", 1, 1, 0.0f);
                        plate.m_Layer->changeAnime("AC_Input_Key_Type", 0, 0, 0.0f);
                        plate.m_Layer->setAnimeSpeed(0.0f, 0);
                        plate.m_Layer->setAnimeFrame(static_cast<f32>(ac->m_Suki.m_Result), 0);
                        plate.m_Layer->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
                        plate.m_Layer->show();
                    } else if (round < 5) {
                        // The plate of the round before goes out and the other comes in.
                        m_Base->setFollow("Lct_SpSkill7_Out", plate.m_Layer, false);
                        m_Base->changeAnime("AC_Layout_SpSkill7_Out", 2, 1, 0.0f);
                        s32 next = (m_Plate + 1) % SUKI_PLATE_MAX;
                        m_Plate = next;
                        m_Base->setFollow("Lct_SpSkill7_In", m_Plates[next].m_Layer, false);
                        m_Base->changeAnime("AC_Layout_SpSkill7_In", 1, 1, 0.0f);
                        m_Plates[next].m_Layer->changeAnime("AC_Input_Key_Type", 0, 0, 0.0f);
                        m_Plates[next].m_Layer->setAnimeSpeed(0.0f, 0);
                        m_Plates[next].m_Layer->setAnimeFrame(static_cast<f32>(ac->m_Suki.m_Result), 0);
                        m_Plates[next].m_Layer->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
                        m_Plates[next].m_Layer->show();
                    } else {
                        // All five rounds are done: the plate goes out and no other comes in.
                        m_Base->setFollow("Lct_SpSkill7_Out", plate.m_Layer, false);
                        m_Base->changeAnime("AC_Layout_SpSkill7_Out", 2, 1, 0.0f);
                        s32 next = (m_Plate + 1) % SUKI_PLATE_MAX;
                        ClearFollow(m_Base, m_Plates[next].m_Layer);
                        m_Plates[next].m_Layer->hide();
                    }
                }
            } else if (step == SAC_SUKI_STEP_ROW_OUT) {
                if (m_DispStep != SAC_SUKI_STEP_ROW_OUT) {
                    m_DispStep = SAC_SUKI_STEP_ROW_OUT;
                    ClearFollow(m_Base, m_Plates[0].m_Layer);
                    ClearFollow(m_Base, m_Plates[1].m_Layer);
                    m_Base->setFollow("Lct_SpSkill7_Out", plate.m_Layer, false);
                    m_Base->changeAnime("AC_Layout_SpSkill7_Out", 2, 1, 0.0f);
                    m_Base->deleteAnime(1);
                }
            } else if (step == SAC_SUKI_STEP_INPUT) {
                m_DispStep = SAC_SUKI_STEP_INPUT;
            }
        }
        if (static_cast<u32>(ac->m_Suki.m_Step - SAC_SUKI_STEP_START) < SAC_SUKI_STEP_ROW_DONE) {
            for (s32 i = 0; i < SAC_SUKI_KEY_MAX; i++) {
                UISukiKey& key = m_Keys[m_Plate * SUKI_PLATE_LOCATOR_COUNT + i];
                SacSukiWork::Key& input = ac->m_Suki.m_Keys[i];
                if (input.m_State == SAC_SUKI_KEY_PICK || input.m_State == SAC_SUKI_KEY_SHOWN) {
                    m_Plates[m_Plate].m_Layer->setFollow(s_KeyLocators[i], key.m_Button, false);
                    key.m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
                    switch (input.m_Key) {
                    case BTLPAD_A:
                        key.m_Button->setAnimeFrame(0.0f, 0);
                        break;
                    case BTLPAD_B:
                        key.m_Button->setAnimeFrame(1.0f, 0);
                        break;
                    case BTLPAD_X:
                        key.m_Button->setAnimeFrame(2.0f, 0);
                        break;
                    case BTLPAD_Y:
                        key.m_Button->setAnimeFrame(3.0f, 0);
                        break;
                    }
                    key.m_Button->setAnimeSpeed(0.0f, 0);
                    key.m_Button->changeAnime("AC_Parts_Key_Default", 2, 0, 0.0f);
                    key.m_Button->changeAnime("AC_Parts_Key_Light", 1, 0, 0.0f);
                    key.m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                    key.m_Button->setFollow("Lct_Check", key.m_Check, false);
                    key.m_Button->show();
                } else if (input.m_State == 3) {  // no code gives a key this state
                    key.m_Button->changeAnime("AC_Parts_Key_Pressed", 2, 0, 0.0f);
                }
                if (i > ac->m_Suki.m_Input) {
                    key.m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
                    key.m_Check->hide();
                } else if (i < ac->m_Suki.m_Input) {
                    if (m_DispStep == SAC_SUKI_STEP_INPUT && !key.m_Check->isShow()) {
                        snd::se::Play("ok", "SE_BTL_SYS_OK", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    key.m_Button->changeAnime("AC_Parts_Key_Pressed", 2, 0, 0.0f);
                    key.m_Button->changeAnime("AC_Parts_Key_Glow", 3, 0, 0.0f);
                    key.m_Check->changeAnime("AC_Parts_Check_Maru", 0, 0, 0.0f);
                    key.m_Check->show();
                } else if (static_cast<u32>(ac->m_Suki.m_Step - SAC_SUKI_STEP_FAILED) <= 1) {
                    // The button the round failed on.
                    if (!key.m_Check->isShow()) {
                        snd::se::Play("ok", "SE_BTL_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    key.m_Check->changeAnime("AC_Parts_Check_Batsu", 0, 0, 0.0f);
                    key.m_Check->show();
                } else {
                    key.m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
                    key.m_Check->hide();
                }
            }
        }
    }
    UIBase::draw();
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UISuki::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
