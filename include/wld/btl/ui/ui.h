#pragma once

// The battle's user interface (RTTI wld::btl::ui::*): UIBase and the objects derived from it, and
// the Manager that keeps them (BattleWork::m_UIManager). The classes are defined in units not
// decompiled yet; only the members the btl::ui natives use are mapped.

#include "math/vector.h"
#include "wld/handle.h"

namespace wld {
namespace btl {
namespace ui {

// A node of the battle UI's type tree: each class's node points to its base class's. The nodes
// are function-local statics of each class's GetStaticType() (UIBase's has no parent); virtual
// slot 2 returns the object's.
class UIType {
public:
    explicit UIType(const UIType* parent) : m_Parent(parent) {}

    // Whether this is `type`'s node or the node of a class derived from it.
    bool isDerivedFrom(const UIType* type) const {
        const UIType* node = this;
        while (node != nullptr && node != type) {
            node = node->m_Parent;
        }
        return node != nullptr;
    }

    const UIType* m_Parent;
};

class UIBase : public HandlePtr {
public:
    virtual ~UIBase();
    // Slot 2 (0x71006a9b28): the node of the object's class in the type tree.
    virtual const UIType* getType();
    virtual void entry();              // slot 3 (0x71006a95f8): sets m_Entried
    virtual void release();            // slot 4 (0x71006a9610): frees the children
    virtual void requestDelete();      // slot 5 (0x71006a9b7c): sets m_DeleteRequested
    virtual void update();             // slot 6 (0x71006a96b8)
    virtual void draw();               // slot 7 (0x71006a9830)
    virtual bool isEntried();          // slot 8 (0x71006a9b88)
    virtual bool isReady();            // slot 9 (0x71006a9b90)
    virtual bool isDeleteRequested();  // slot 10 (0x71006a9b98)
    virtual void show();               // slot 11 (0x71006a9ba0)
    virtual void hide();               // slot 12 (0x71006a9bac)
    virtual bool isShow();             // slot 13 (0x71006a9bb4)

    static const UIType* GetStaticType() {
        static UIType s_Type(nullptr);
        return &s_Type;
    }

    // Takes `child` out of the list of children (0x71006a98f8).
    void removeChild(UIBase* child);

    u8 pad_10[0x18 - 0x10];
    bool m_Entried;
    bool m_Ready;
    bool m_Visible;
    bool m_DeleteRequested;
    u8 pad_1c[0x40 - 0x1c];
    math::Vec3 m_Position;
    u8 pad_50[0x80 - 0x50];
    math::Vec3 m_Rotate;
    u8 pad_90[0xa0 - 0x90];
    math::Vec3 m_Scale;
};

// A UI object drawn with a model (vtable 0x7100edc650).
class UIModel : public UIBase {
public:
    // Slot 14 (0x71006aac10): plays animation `anime` on channel `ch`.
    virtual void changeAnime(const char* anime, s32 ch, s32 mode, f32 frame);
    virtual void deleteAnime(s32 ch);         // slot 15 (0x71006aad3c)
    virtual bool isAnimeLooped(s32 ch);       // slot 16 (0x71006aad8c)
    virtual bool isAnimeLoopTiming(s32 ch);   // slot 17 (0x71006aae38)
    virtual void setAnimeSpeed(f32 speed, s32 ch);  // slot 18 (0x71006aaeac)
    virtual void setAnimeFrame(f32 frame, s32 ch);  // slot 19 (0x71006aaf10)
    virtual f32 getAnimeFrame(s32 ch);              // slot 20 (0x71006aaf54)
    virtual f32 getAnimeEndFrame(s32 ch);           // slot 21 (0x71006aafc4)

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }
};

// A UI object drawn with a layout (vtable 0x7100edc860).
class UILayer : public UIModel {
public:
    static const UIType* GetStaticType() {
        static UIType s_Type(UIModel::GetStaticType());
        return &s_Type;
    }

    // Replaces the item icon with `itemId`'s on material `mtName` (0x71006afc6c).
    void changeItemIcon(const char* itemId, const char* mtName);
    // Creates the scissor that clips it (0x71006afb5c).
    void createScissor();
    // Stops following every object (0x71006ae930).
    void clearFollowAll();
};

// The UI objects the Manager keeps one of.
class UIArena;
class UIElementAP;

// The audience window of the command menu (vtable 0x7100ee2b00).
class UIAudience : public UIBase {
public:
    u8 pad_b0[0x1f0 - 0xb0];
    bool m_WindowVisible;
    u8 pad_1f1[0x220 - 0x1f1];
    // The glow around the window (Command_Layout_Audience_Glow).
    UIModel* m_Glow;
};

// The break slot (vtable 0x7100ee0b90).
class UIBreakSlot : public UIBase {
public:
    u8 pad_b0[0x1f8 - 0xb0];
    UIModel* m_Slot;
};

// One enemy's HP gauge (UIEnemyHP::m_Gauges).
struct UIEnemyHPGauge {
    UIModel* m_Model;
    u8 pad_8[0x240 - 0x8];
};

const s32 ENEMY_HP_GAUGE_MAX = 16;

// The HP gauges of the enemies (vtable 0x7100ee2a60).
class UIEnemyHP : public UIBase {
public:
    // Takes the gauges away (0x71007db9c8).
    void end();

    u8 pad_b0[0x1f0 - 0xb0];
    UIEnemyHPGauge m_Gauges[ENEMY_HP_GAUGE_MAX];
    // 1 once StartEnemyHP has reset the gauges.
    s32 m_State;
};

// The numbers that rise from a unit (vtable 0x7100ee4658).
class UIDamage : public UIBase {
public:
    // Shows `num` HP or FP healed, or HP lost, at a display position (0x710083e31c, 0x710083e54c
    // with a scale, 0x710083e784, 0x710083d5ec).
    void healHP(f32 x, f32 y, f32 z, s32 num, bool mode);
    void healHP(f32 x, f32 y, f32 z, f32 scale, s32 num, bool mode);
    void healFP(f32 x, f32 y, f32 z, s32 num, bool mode);
    void damageHP(f32 x, f32 y, f32 z, s32 num, bool isPlayer);
};

// The button the audience attack shows (vtable 0x7100ee5038).
class UIAudienceAttack : public UIBase {
public:
    u8 pad_b0[0x1f0 - 0xb0];
    UIModel* m_Button;
    // 0: off, 1: started by AudienceAttackButtonStart, 3: ended.
    s32 m_State;
};

// The ring of commands (vtable 0x7100ee2878).
class UIRingCommand : public UIBase {
public:
    // Closes the ring (0x71007cf59c).
    void end(s32 mode, s32 wait);
};

// The break slot's state bits (OnBreakSlotFlag, BATTLE_BREAKSLOT_FLAG_*; 0x7100ee0970) and the
// turn the slot breaks in (0x7100ee0980). Defined in a unit not decompiled yet and reached
// directly.
extern __attribute__((visibility("hidden"))) s32 g_BreakSlotFlags;
extern __attribute__((visibility("hidden"))) s32 g_BreakSlotBreakTurn;
// Whether the bingo of the break slot is in (IsBingoIn; 0x7100ee0b80).
extern __attribute__((visibility("hidden"))) bool g_BreakSlotBingoIn;

// The scale from battle positions to the UI's display positions (0x7100ece6c8).
extern f32 g_DispScale;

// The object that runs the UI the battle scripts create (EntryUIModel2D ...).
class UIScript : public UIBase {
public:
    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }
};

// FAKE: src/wld/btl/ui/types.cpp refers to the GetStaticType() functions, so that the nodes are
// reached through the GOT, as when another unit defines them.

// `ui` as a T, or null when it is null or of another class.
template <class T>
T* DynamicCast(UIBase* ui) {
    if (ui == nullptr) {
        return nullptr;
    }
    const UIType* type = ui->getType();
    if (!type->isDerivedFrom(T::GetStaticType())) {
        return nullptr;
    }
    return static_cast<T*>(ui);
}

// Where the Manager keeps each of the objects it holds one of (Manager::m_UIs).
const s32 UI_INDEX_SCRIPT = 46;

class Manager {
public:
    virtual ~Manager();

    // The one object of class T that the manager keeps, or null (0x7100462640 for UIDamage,
    // 0x71006a762c UIBreakSlot, 0x71006a8ba8 UIArena, 0x71006a81a8 UIAudienceAttack, 0x71006a7fa8
    // UIRingCommand, 0x71006a752c UIAudience, 0x71006a83a8 UIEnemyHP, 0x71006a89a8 UIElementAP,
    // 0x7100787ff0 UIScript).
    template <class T>
    T* getUI();

    UIBase** m_UIs;
};

// Defined in src/script/btl/ui.cpp, where main has it.
template <>
UIScript* Manager::getUI<UIScript>();

}  // namespace ui
}  // namespace btl
}  // namespace wld
