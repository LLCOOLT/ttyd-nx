// The numbers that rise from a unit (unit wld/btl/ui/ui_damage).

#include "wld/btl/ui/ui.h"

#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/effect.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

/** The battle flag of the action command master's lessons: the numbers show without their text. */
static const u32 BATTLEFLAG_AC_MASTER = 0x200000;

/**
 * Where the battle position `world` is on the screen, in the UI's units from the centre; the centre when it
 * is not in view.
 */
static inline math::Vec3 GetScreenPosition(const math::Vec3& world) {
    math::Vec3 screen;
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        pos = math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
    }
    return pos;
}

// The effects of a damage number `num` from `pos`: one per point up to 9 (fanned over 60
// degrees), up to 32 for two digits and 32 in a tight fan for three, each burst while the effect
// manager has room (fewer than its capacity, read once, less 100).
// FAKE: a macro, not an inline function: main keeps a separate slot for each burst's discarded
// EffectHandle (frame 0x120), which an inlined function's lifetime markers would let clang merge.
#define BURST_DAMAGE_EFFECTS(label, pos, num, isPlayer)                                            \
    if (num >= 1) {                                                                                \
        s32 max = g_BattleWork->m_EffectManager->m_EffectMax;                                      \
        if (num < 10) {                                                                            \
            s32 count = num;                                                                       \
            f32 angle;                                                                             \
            f32 step;                                                                              \
            if (isPlayer) {                                                                        \
                if (num == 1) {                                                                    \
                    angle = 45.0f;                                                                 \
                    step = 0.0f;                                                                   \
                } else {                                                                           \
                    step = 60.0f / num;                                                            \
                    angle = 15.0f;                                                                 \
                }                                                                                  \
            } else {                                                                               \
                if (num == 1) {                                                                    \
                    angle = -45.0f;                                                                \
                    step = 0.0f;                                                                   \
                } else {                                                                           \
                    step = -60.0f / num;                                                           \
                    angle = -15.0f;                                                                \
                }                                                                                  \
            }                                                                                      \
        {                                                                                          \
            s32 limit = max - 100;                                                                 \
            for (s32 i = 0; i < count; i++) {                                                      \
            effect::EffectManager* manager = g_BattleWork->m_EffectManager;                        \
            if (manager->m_EffectCount < limit) {                                                  \
            effect::Entry(manager, "damage_star", label, math::Vec3(pos), 1.0f,                    \
            math::Vec3(0.0f, 0.0f, angle));                                                        \
            }                                                                                      \
            angle += step;                                                                         \
            }                                                                                      \
        }                                                                                          \
        } else if (num < 100) {                                                                    \
            s32 count = num > 0x1f ? 0x20 : num;                                                   \
            f32 fcount = static_cast<f32>(count);                                                  \
            f32 step = (isPlayer ? 60.0f : -60.0f) / fcount;                                       \
            f32 angle = isPlayer ? 15.0f : -15.0f;                                                 \
        {                                                                                          \
            s32 limit = max - 100;                                                                 \
            for (s32 i = 0; i < count; i++) {                                                      \
            effect::EffectManager* manager = g_BattleWork->m_EffectManager;                        \
            if (manager->m_EffectCount < limit) {                                                  \
            effect::Entry(manager, "damage_star", label, math::Vec3(pos), 1.0f,                    \
            math::Vec3(0.0f, 0.0f, angle));                                                        \
            }                                                                                      \
            angle += step;                                                                         \
            }                                                                                      \
        }                                                                                          \
        } else if (num <= 999) {                                                                   \
            s32 count = 32;                                                                        \
            f32 angle = isPlayer ? -15.0f : 15.0f;                                                 \
            f32 step = isPlayer ? 3.75f : -3.75f;                                                  \
        {                                                                                          \
            s32 limit = max - 100;                                                                 \
            for (s32 i = 0; i < count; i++) {                                                      \
            effect::EffectManager* manager = g_BattleWork->m_EffectManager;                        \
            if (manager->m_EffectCount < limit) {                                                  \
            effect::Entry(manager, "damage_star", label, math::Vec3(pos), 1.0f,                    \
            math::Vec3(0.0f, 0.0f, angle));                                                        \
            }                                                                                      \
            angle += step;                                                                         \
            }                                                                                      \
        }                                                                                          \
        }                                                                                          \
    }

/** Writes `num` (or "max" from 999) in both text panes of `layer`. */
static inline void SetNumberText(UILayer* layer, s32 num, char16_t* text) {
    if (num >= 999) {
        layer->setText("Eff_Damage_Recovery_Max", "Txt_Num", 0x10004, 1.0f);
        layer->setText("Eff_Damage_Recovery_Max", "Txt_Num_Thick", 0x10004, 1.0f);
    } else {
        layer->setText("Eff_Damage_Recovery_Num", num, text, 0x100, "Txt_Num", 0x10004, 1.0f);
        layer->setText("Eff_Damage_Recovery_Num", num, text, 0x100, "Txt_Num_Thick", 0x10004, 1.0f);
    }
}

UIDamage::UIDamage(Manager* manager) : UIBase(manager) {}

UIDamage::~UIDamage() {}

/** Loads the numbers for damage and recovery. */
void UIDamage::entry() {
    m_State = 0;
    for (s32 i = 0; i < DAMAGE_NUMBER_MAX; i++) {
        m_Numbers[i].m_Kind = DAMAGE_NUMBER_KIND_NONE;
        m_Numbers[i].m_Position = math::Vec3::Zero();
        m_Numbers[i].m_Value = 0;
    }
    for (s32 i = 0; i < DAMAGE_NUMBER_MAX; i++) {
        m_Numbers[i].m_Damage = new UILayer(m_Manager);
        addChild(m_Numbers[i].m_Damage);
        m_Numbers[i].m_Damage->load("damageStar", "ui/cmn", "Eff_Damage");
        m_Numbers[i].m_Recovery = new UILayer(m_Manager);
        addChild(m_Numbers[i].m_Recovery);
        m_Numbers[i].m_Recovery->load("damageStar", "ui/cmn", "Eff_Recovery");
    }
    UIBase::entry();
}

/**
 * A position with its depth replaced: x and y copied lane by lane into a zero vector. (set_z would insert
 * into the old vector instead.)
 */
static inline void SetDepth(math::Vec3& position, f32 depth) {
    math::Vec3 moved;
    moved.SetX(position.get_x());
    moved.SetY(position.get_y());
    moved.SetZ(depth);
    position._v = moved._v;
}

/** A number whose animation is over: hidden and freed. */
static inline void FinishNumber(UIDamage::Number& number, UILayer* layer) {
    layer->hide();
    number.m_Kind = DAMAGE_NUMBER_KIND_NONE;
    number.m_Position = math::Vec3::Zero();
    number.m_Value = 0;
}

/** Keeps the numbers over the units they belong to, and frees each once its animation is over. */
void UIDamage::draw() {
    if (m_State == 1) {
        f32 upperLower = data::GetParamData("DAMAGE_UI_LIMIT_SCREEN_UPPER_LOWER", 0)->m_Value;
        f32 leftRight = data::GetParamData("DAMAGE_UI_LIMIT_SCREEN_LEFT_RIGHT", 0)->m_Value;
        f32 left = leftRight - 960.0f;
        f32 right = 960.0f - leftRight;
        f32 bottom = upperLower - 540.0f;
        f32 top = 540.0f - upperLower;
        // A 64-bit count beside the walking pointer, as in main's loop.
        Number* it = m_Numbers;
        for (s64 i = 0; i < DAMAGE_NUMBER_MAX; i++, it++) {
            Number& number = *it;
            switch (number.m_Kind) {
            case DAMAGE_NUMBER_KIND_DAMAGE_HP:
                if (number.m_Damage->isAnimeLooped(0)) {
                    FinishNumber(number, number.m_Damage);
                } else {
                    math::Vec3 screen = GetScreenPosition(number.m_Position);
                    f32 x = screen.get_x();
                    f32 y = screen.get_y() - 60.0f;
                    x = x < left ? left : x;
                    x = x > right ? right : x;
                    y = y < bottom ? bottom : y;
                    y = y > top ? top : y;
                    number.m_Damage->m_Position._v = math::Vec3(x, y, m_Depth)._v;
                }
                break;
            case DAMAGE_NUMBER_KIND_DAMAGE_FP:
                if (number.m_Damage->isAnimeLooped(0)) {
                    FinishNumber(number, number.m_Damage);
                } else {
                    math::Vec3 screen = GetScreenPosition(number.m_Position);
                    number.m_Damage->m_Position._v = math::Vec3(screen.get_x(), screen.get_y() - 60.0f, m_Depth)._v;
                }
                break;
            // The two heal kinds as separate cases: main switches through a jump table over kinds 1-5
            // (four cases), and its branch folding merges the two copies.
            case DAMAGE_NUMBER_KIND_HEAL_HP:
                if (number.m_Recovery->isAnimeLooped(0)) {
                    FinishNumber(number, number.m_Recovery);
                } else {
                    math::Vec3 screen = GetScreenPosition(number.m_Position);
                    SetDepth(screen, m_Depth);
                    number.m_Recovery->m_Position._v = screen._v;
                }
                break;
            case DAMAGE_NUMBER_KIND_HEAL_FP:
                if (number.m_Recovery->isAnimeLooped(0)) {
                    FinishNumber(number, number.m_Recovery);
                } else {
                    math::Vec3 screen = GetScreenPosition(number.m_Position);
                    SetDepth(screen, m_Depth);
                    number.m_Recovery->m_Position._v = screen._v;
                }
                break;
            }
        }
    }
    UIBase::draw();
}

/**
 * Shows `num` HP lost at a place in the battle, with stars that burst from it; from 999 on it reads "max".
 * `isPlayer` sends the stars the other way.
 */
void UIDamage::damageHP(f32 x, f32 y, f32 z, s32 num, bool isPlayer) {
    Number* number = getFreeNumber();
    if (number == nullptr) {
        return;
    }
    number->m_Kind = DAMAGE_NUMBER_KIND_DAMAGE_HP;
    number->m_Value = num;
    UILayer* layer = number->m_Damage;
    math::Vec3 pos(x, y, z);
    number->m_Position._v = (pos + math::Vec3((isPlayer ? -20.0f : 20.0f) * g_DispScale, g_DispScale * 35.0f, 0.0f))._v;
    if (layer != nullptr) {
        layer->changeAnime("Eff_Damage_IO", 0, 1, 0.0f);
        layer->changeAnime("Eff_Damage_Star", 1, 1, 0.0f);
        SetNumberText(layer, num, number->m_Text);
        layer->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
        layer->show();
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_AC_MASTER) {
            number->m_Damage->hideLocator("Txt_Num");
        }
    }
    BURST_DAMAGE_EFFECTS("Eff_CMN_GEN_Star_Hit", pos, num, isPlayer);
}


/** A number that is not in use, or null, placed in front of those already shown. */
UIDamage::Number* UIDamage::getFreeNumber() {
    s32 shown = 0;
    for (s32 i = 0; i < DAMAGE_NUMBER_MAX; i++) {
        if (m_Numbers[i].m_Kind != DAMAGE_NUMBER_KIND_NONE) {
            shown++;
        }
    }
    if (shown == 0) {
        m_Depth = 50.0f;
    } else {
        m_Depth += 1.0f;
        if (m_Depth >= 80.0f) {
            // Out of depths: the shown numbers are put back in order from 50.
            m_Depth = 50.0f;
            for (s32 i = 0; i < DAMAGE_NUMBER_MAX; i++) {
                Number& number = m_Numbers[i];
                if (number.m_Kind == DAMAGE_NUMBER_KIND_NONE) {
                    continue;
                }
                if (number.m_Damage != nullptr) {
                    SetDepth(number.m_Damage->m_Position, m_Depth);
                }
                if (number.m_Recovery != nullptr) {
                    SetDepth(number.m_Recovery->m_Position, m_Depth);
                }
                m_Depth += 1.0f;
            }
        }
    }
    for (s32 i = 0; i < DAMAGE_NUMBER_MAX; i++) {
        if (m_Numbers[i].m_Kind == DAMAGE_NUMBER_KIND_NONE) {
            return &m_Numbers[i];
        }
    }
    return nullptr;
}

/** Shows `num` FP lost, like damageHP but with flowers. */
void UIDamage::damageFP(f32 x, f32 y, f32 z, s32 num, bool isPlayer) {
    Number* number = getFreeNumber();
    if (number == nullptr) {
        return;
    }
    number->m_Kind = DAMAGE_NUMBER_KIND_DAMAGE_FP;
    number->m_Value = num;
    UILayer* layer = number->m_Damage;
    math::Vec3 pos(x, y, z);
    number->m_Position._v = (pos + math::Vec3((isPlayer ? -20.0f : 20.0f) * g_DispScale, g_DispScale * 35.0f, 0.0f))._v;
    if (layer != nullptr) {
        layer->changeAnime("Eff_Damage_IO", 0, 1, 0.0f);
        layer->changeAnime("Eff_Damage_Flower", 1, 1, 0.0f);
        SetNumberText(layer, num, number->m_Text);
        layer->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
        layer->show();
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_AC_MASTER) {
            number->m_Damage->hideLocator("Txt_Num");
        }
    }
    BURST_DAMAGE_EFFECTS("Eff_CMN_BTL_Damage_Flower", pos, num, isPlayer);
}

/** Shows `num` HP healed at a place on the screen. */
void UIDamage::healHP(f32 x, f32 y, f32 z, s32 num, bool mode) {
    Number* number = getFreeNumber();
    if (number == nullptr) {
        return;
    }
    UILayer* layer = number->m_Recovery;
    number->m_Position = math::Vec3(x, y + 2.5f, z);
    number->m_Kind = DAMAGE_NUMBER_KIND_HEAL_HP;
    number->m_Value = num;
    if (layer == nullptr) {
        return;
    }
    layer->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    layer->changeAnime("Eff_Recovery_IO", 0, 1, 0.0f);
    layer->changeAnime("Eff_Recovery_Heart", 1, 1, 0.0f);
    if (mode) {
        layer->changeAnime("Eff_Recovery_Minus", 2, 1, 0.0f);
    } else {
        layer->changeAnime("Eff_Recovery_Plus", 2, 1, 0.0f);
    }
    SetNumberText(layer, num, number->m_Text);
    layer->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    layer->show();
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_AC_MASTER) {
        number->m_Recovery->hideLocator("Txt_Num");
    }
}

/** The same with a scale. */
void UIDamage::healHP(f32 x, f32 y, f32 z, f32 scale, s32 num, bool mode) {
    Number* number = getFreeNumber();
    if (number == nullptr) {
        return;
    }
    UILayer* layer = number->m_Recovery;
    number->m_Position = math::Vec3(x, y + 2.5f, z);
    number->m_Kind = DAMAGE_NUMBER_KIND_HEAL_HP;
    number->m_Value = num;
    if (layer == nullptr) {
        return;
    }
    layer->m_Scale = math::Vec3(scale, scale, scale);
    layer->changeAnime("Eff_Recovery_IO", 0, 1, 0.0f);
    layer->changeAnime("Eff_Recovery_Heart", 1, 1, 0.0f);
    if (mode) {
        layer->changeAnime("Eff_Recovery_Minus", 2, 1, 0.0f);
    } else {
        layer->changeAnime("Eff_Recovery_Plus", 2, 1, 0.0f);
    }
    SetNumberText(layer, num, number->m_Text);
    layer->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    layer->show();
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_AC_MASTER) {
        number->m_Recovery->hideLocator("Txt_Num");
    }
}

/** Shows `num` FP recovered with a flower. `mode` puts a minus sign before the number in place of a plus. */
void UIDamage::healFP(f32 x, f32 y, f32 z, s32 num, bool mode) {
    Number* number = getFreeNumber();
    if (number == nullptr) {
        return;
    }
    UILayer* layer = number->m_Recovery;
    number->m_Position = math::Vec3(x, y + 2.5f, z);
    number->m_Kind = DAMAGE_NUMBER_KIND_HEAL_FP;
    number->m_Value = num;
    if (layer == nullptr) {
        return;
    }
    layer->m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);
    layer->changeAnime("Eff_Recovery_IO", 0, 1, 0.0f);
    layer->changeAnime("Eff_Recovery_Flower", 1, 1, 0.0f);
    if (mode) {
        layer->changeAnime("Eff_Recovery_Minus", 2, 1, 0.0f);
    } else {
        layer->changeAnime("Eff_Recovery_Plus", 2, 1, 0.0f);
    }
    SetNumberText(layer, num, number->m_Text);
    layer->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    layer->show();
    if (g_BattleWork->m_BattleFlags & BATTLEFLAG_AC_MASTER) {
        number->m_Recovery->hideLocator("Txt_Num");
    }
}

/** Frees the numbers. */
void UIDamage::release() {
    UIBase::release();
    for (s32 i = 0; i < DAMAGE_NUMBER_MAX; i++) {
        m_Numbers[i].m_Damage = nullptr;
        m_Numbers[i].m_Recovery = nullptr;
    }
}

/** Readies the numbers once they are loaded. */
void UIDamage::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

/** Lets the numbers be seen. */
void UIDamage::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
}

/** Hides all numbers. */
void UIDamage::hide() {
    m_Visible = false;
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    for (s32 i = 0; i < DAMAGE_NUMBER_MAX; i++) {
        m_Numbers[i].m_Damage->hide();
        m_Numbers[i].m_Recovery->hide();
    }
}

/** Once the layouts are loaded, readies the object. */
void UIDamage::setup() {
    for (s32 i = 0; i < DAMAGE_NUMBER_MAX; i++) {
        if (!m_Numbers[i].m_Damage->isReady()) {
            return;
        }
        if (!m_Numbers[i].m_Recovery->isReady()) {
            return;
        }
    }
    for (s32 i = 0; i < DAMAGE_NUMBER_MAX; i++) {
        m_Numbers[i].m_Damage->createLocator("Txt_Num");
        m_Numbers[i].m_Recovery->createLocator("Txt_Num");
        m_Numbers[i].m_Damage->hide();
        m_Numbers[i].m_Recovery->hide();
    }
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    show();
    m_Ready = true;
    m_State = 1;
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIDamage::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
