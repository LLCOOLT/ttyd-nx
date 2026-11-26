#pragma once

// The battle's user interface (RTTI wld::btl::ui::*): UIBase and the objects derived from it, and
// the Manager that keeps them (BattleWork::m_UIManager). The classes are defined in units not
// decompiled yet; only the members the btl::ui natives use are mapped.

#include <list>
#include <memory>
#include <vector>

#include "gfx/anim/anim_set.h"
#include "gfx/handle.h"
#include "gfx/lct/locator.h"
#include "math/vector.h"
#include "wld/base/model.h"
#include "wld/handle.h"
#include "wld/res/res.h"

namespace wld {
namespace btl {
namespace unit {
class BTLUNIT;
}  // namespace unit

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

class Manager;

class UIBase : public HandlePtr {
public:
    // Takes a slot in the UI's handle table (0x71006a91ac, not decompiled yet).
    explicit UIBase(Manager* manager);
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

    // Enters `child` and adds it to the children. Not inline: main inlined every call at link
    // time, after the constructors of the new objects.
    void addChild(UIBase* child);
    // Takes `child` out of the list of children (0x71006a98f8).
    void removeChild(UIBase* child);

    // The manager that keeps the UI.
    Manager* m_Manager;  // 0x10
    bool m_Entried;
    bool m_Ready;
    bool m_Visible;
    bool m_DeleteRequested;
    u8 pad_1c[0x20 - 0x1c];
    // The objects drawn relative to this one; owned (release() deletes them).
    std::list<UIBase*> m_Children;  // 0x20
    u8 pad_38[0x40 - 0x38];
    math::Vec3 m_Position;  // 0x40
    // The move update() plays: from m_MoveFrom to m_MoveTo along curve m_MoveType, giving
    // m_MoveOffset, over m_MoveFrames frames.
    math::Vec3 m_MoveFrom;    // 0x50
    math::Vec3 m_MoveTo;      // 0x60
    math::Vec3 m_MoveOffset;  // 0x70
    math::Vec3 m_Rotate;      // 0x80
    u8 pad_90[0xa0 - 0x90];
    math::Vec3 m_Scale;  // 0xa0
    u8 pad_b0[0x110 - 0xb0];
    // UIModel's draw turns the model's Y angle m_AngleY a quarter of the way towards
    // m_TargetAngleY each frame, unless m_FixAngle is set.
    bool m_FixAngle;      // 0x110
    f32 m_TargetAngleY;   // 0x114
    f32 m_AngleY;         // 0x118
    u8 pad_11c[0x120 - 0x11c];
    // The parent's place, which draw() hands each child.
    math::Vec3 m_ParentPosition;  // 0x120
    math::Vec3 m_ParentRotate;    // 0x130
    math::Vec3 m_ParentScale;     // 0x140
    u8 pad_150[0x190 - 0x150];
    // Added to the place of the locator the object follows (UILayer::setFollow).
    math::Vec3 m_FollowOffset;  // 0x190
    s32 m_MoveType;    // 0x1a0: a math::MOVE_TYPE_*
    f32 m_MoveFrame;   // 0x1a4
    f32 m_MoveFrames;  // 0x1a8
    s32 m_MoveState;   // 0x1ac: MOVE_STATE_*
    u8 pad_1b0[0x1f0 - 0x1b0];
};

// UIBase::m_MoveState: no move, showing (shown on its first frame), shown, hiding (hidden at
// its end), moving.
const s32 MOVE_STATE_NONE = 0;
const s32 MOVE_STATE_SHOW = 1;
const s32 MOVE_STATE_SHOWN = 2;
const s32 MOVE_STATE_HIDE = 3;
const s32 MOVE_STATE_MOVE = 4;

// How many animation slots a UIModel names.
const s32 ANIME_SLOT_COUNT = 16;

// A UI object drawn with a model (vtable 0x7100edc650).
class UIModel : public UIBase {
public:
    explicit UIModel(Manager* manager)
        : UIBase(manager),
          m_Scene(nullptr),
          m_SceneIndex(5),
          m_ModelCreated(false),
          m_Loading(false),
          m_AnimeNames(),
          m_Clipped(false),
          m_Hidden(false),
          m_ClipDepth(0.0f),
          m_ClipEnabled(false),
          m_Is2D(false),
          m_FollowCamera(false),
          m_BlendFrame(0.0f),
          m_BlendFrames(0.0f),
          m_DefaultAnimeIndex(0),
          m_LoadState(0) {}
    ~UIModel() override;  // 0x71006a9bbc

    // Slot 14 (0x71006aac10): plays animation `anime` on channel `ch`.
    virtual void changeAnime(const char* anime, s32 ch, s32 mode, f32 frame);
    virtual void deleteAnime(s32 ch);         // slot 15 (0x71006aad3c)
    virtual bool isAnimeLooped(s32 ch);       // slot 16 (0x71006aad8c)
    virtual bool isAnimeLoopTiming(s32 ch);   // slot 17 (0x71006aae38)
    virtual void setAnimeSpeed(f32 speed, s32 ch);  // slot 18 (0x71006aaeac)
    virtual void setAnimeFrame(f32 frame, s32 ch);  // slot 19 (0x71006aaf10)
    virtual f32 getAnimeFrame(s32 ch);              // slot 20 (0x71006aaf54)
    virtual f32 getAnimeEndFrame(s32 ch);           // slot 21 (0x71006aafc4)

    // Slot 22 (0x71006ab034): the blend weight of the animation on channel `ch`.
    virtual void setAnimeAlpha(f32 alpha, s32 ch);
    // Slot 23 (0x71006ab0a0): the name of the animation on channel `ch`, "" without a model.
    virtual const char* getAnimeName(s32 ch);
    // Slot 24 (0x71006ad048): the model, or null.
    virtual base::Model* getModel();
    // Slot 25 (0x71006ab0d0, not decompiled yet): puts the model's first rotation in axis
    // order 3.
    virtual void setDefaultRotateOrder();
    // Slot 26 (0x71006ab128): the locator on the bone called `name`, created if needed; null
    // without a model.
    virtual gfx::lct::Locator* createLocator(const char* name);
    // Slot 27 (0x71006ab178): the locator on the bone called `name`, or null.
    virtual gfx::lct::Locator* findLocator(const char* name);
    // Slots 28 and 29 (0x71006ab270, 0x71006ab2b8): shows or hides the locator `name`.
    virtual void showLocator(const char* name);
    virtual void hideLocator(const char* name);
    // Slots 30-33 (0x71006ab2ec, 0x71006ab360, 0x71006ab420, 0x71006ab4e0; not decompiled yet):
    // whether the locator `name` and its bone are shown; shows and hides the bone; whether the
    // bone is shown.
    virtual bool isLocatorVisible(const char* name);
    virtual void showBone(const char* name);
    virtual void hideBone(const char* name);
    virtual bool isBoneVisible(const char* name);
    // Slots 34 and 35 (0x71006ab57c, 0x71006ab614; not decompiled yet): the world position of
    // the locator `name` and the vector kept after it; zero without the locator.
    virtual math::Vec3 getLocatorWorldPos(const char* name);
    virtual math::Vec3 getLocatorWorldRotate(const char* name);
    // Slots 36-44 (0x71006ab6ac ... 0x71006abc3c; not decompiled yet): the scale, translation
    // and rotation the locator `name` gives its bone.
    virtual void setLocatorScale(const char* name, const math::Vec3& scale);
    virtual void setLocatorScale(const char* name, f32 x, f32 y, f32 z);
    virtual math::Vec3 getLocatorScale(const char* name);
    virtual void setLocatorTranslate(const char* name, const math::Vec3& translate);
    virtual void setLocatorTranslate(const char* name, f32 x, f32 y, f32 z);
    virtual math::Vec3 getLocatorTranslate(const char* name);
    virtual void setLocatorRotate(const char* name, const math::Vec3& rotate);
    virtual void setLocatorRotate(const char* name, f32 x, f32 y, f32 z);
    virtual math::Vec3 getLocatorRotate(const char* name);
    // Slot 45 (0x71006abce4; not decompiled yet): lets the locator `name` drive its bone.
    virtual void enableLocator(const char* name);

    // Slot 2 (0x71006acfb0) and slot 9 (0x71006aa788, the same code as UIBase's).
    const UIType* getType() override;
    bool isReady() override;
    // Slot 3 (0x71006a9c44): forgets the animations and faces the model forward.
    void entry() override;
    // Slot 4 (0x71006a9cac, not decompiled yet): frees the model and the children.
    void release() override;
    // Slot 6 (0x71006a9fe4, not decompiled yet): moves, then blends the animations of slots 0
    // and 1.
    void update() override;

    // Loads model `model` of folder `folder` as the object called `name`, or called as the
    // model when `name` is null (0x71006aaa50).
    void load(const char* name, const char* folder, const char* model);

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // The model slot of channel `ch`: channel 0 plays in the default slot.
    s32 getAnimeIndex(s32 ch) const {
        s32 index = m_DefaultAnimeIndex;
        if (ch != 0) {
            index = ch + 1;
        }
        return index;
    }

    // The animation in slot `index` of the model's current object.
    gfx::ModelAnim* getAnime(s32 index) { return m_Model->getObj()->m_AnimSet->m_Anims[index]; }

    // The resources the model is made from.
    res::ResHandle m_ModelRes;    // 0x1f0
    res::ResHandle m_AnimeRes;    // 0x210
    res::ResHandle m_TextureRes;  // 0x230
    gfx::Handle<base::Model> m_Model;  // 0x250
    // The scene the model is drawn in and its index in the renderer's table.
    void* m_Scene;     // 0x270
    s32 m_SceneIndex;  // 0x278
    bool m_ModelCreated;  // 0x27c: the model exists
    bool m_Loading;       // 0x27d
    // The name of the animation in each model slot.
    char m_AnimeNames[ANIME_SLOT_COUNT][0x40];  // 0x27e
    // Hidden because it is nearer to the camera than m_ClipDepth (tested while m_ClipEnabled is
    // set on a model that is not 2D), or hidden by request.
    bool m_Clipped;       // 0x67e
    bool m_Hidden;        // 0x67f
    f32 m_ClipDepth;      // 0x680
    bool m_ClipEnabled;   // 0x684
    bool m_Is2D;          // 0x685
    bool m_FollowCamera;  // 0x686
    // The blend from the animation of slot 0 to that of slot 1.
    f32 m_BlendFrame;         // 0x688
    f32 m_BlendFrames;        // 0x68c
    s32 m_DefaultAnimeIndex;  // 0x690
    // 1 while the resources load.
    s32 m_LoadState;  // 0x694
};

// A UI object drawn with a layout (vtable 0x7100edc860).
class UILayer : public UIModel {
public:
    explicit UILayer(Manager* manager)
        : UIModel(manager), m_Layout(nullptr), m_Scissor(nullptr), m_ItemIcon(nullptr) {}
    ~UILayer() override;  // 0x71006ad090, not decompiled yet

    // Loads layout `layout` of folder `folder` as the layer called `name` (0x71006ae0bc).
    void load(const char* name, const char* folder, const char* layout);
    static const UIType* GetStaticType() {
        static UIType s_Type(UIModel::GetStaticType());
        return &s_Type;
    }

    // Slot 2 (0x71006b0020).
    const UIType* getType() override;
    // Slots 3 and 6 (0x71006ad3c8, 0x71006addb8): UIModel's.
    void entry() override;
    void update() override;

    // Replaces the item icon with `itemId`'s on material `mtName` (0x71006afc6c).
    void changeItemIcon(const char* itemId, const char* mtName);
    // Creates the scissor that clips it (0x71006afb5c).
    void createScissor();
    // Stops following every object (0x71006ae930).
    void clearFollowAll();
    // Makes `target` follow the locator `name` of the layout (only its position if `posOnly`;
    // btl::ui::SetFollowUI, 0x71006ae6ec).
    void setFollow(const char* name, UIBase* target, bool posOnly);
    // Writes the message `label` in the text pane `pane` at `scale` (0x71006aea70; `flags`
    // choose the alignment and the colour).
    void setText(const char* label, const char* pane, u32 flags, f32 scale);

    // An object that follows one of the layout's locators.
    struct Follow {
        UIBase* m_Target;
        gfx::lct::Locator* m_Locator;
        bool m_PosOnly;
    };

    // Stops `target` following a locator (btl::ui::ClearFollowUI).
    void clearFollow(UIBase* target) {
        for (std::list<std::unique_ptr<Follow> >::iterator it = m_Follows.begin(); it != m_Follows.end(); ++it) {
            if ((*it)->m_Target == target) {
                target->m_FixAngle = false;
                it->reset();
                m_Follows.remove(*it);
                break;
            }
        }
    }

    // Stops every object following a locator (part of clearFollowAll; inlined into
    // UISignalTiming::update).
    void clearFollows() {
        while (!m_Follows.empty()) {
            std::unique_ptr<Follow>& follow = m_Follows.front();
            follow->m_Target->m_FixAngle = false;
            follow.reset();
            m_Follows.remove(follow);
        }
    }

    void* m_Layout;  // 0x698
    // The objects placed on the layout's locators, by kind.
    std::list<void*> m_LocatorModels;             // 0x6a0
    std::list<std::unique_ptr<Follow> > m_Follows;  // 0x6b8
    std::list<void*> m_LocatorTexts;              // 0x6d0
    void* m_Scissor;   // 0x6e8
    void* m_ItemIcon;  // 0x6f0
};

// The UI objects the Manager keeps one of.

// RTTI wld::btl::ui::UICommandList; only its type node is mapped.
// The buttons a command list shows at once.
const s32 COMMAND_LIST_BUTTON_MAX = 7;
// UICommandList::m_State: closing (end returns at once in it).
const s32 COMMAND_LIST_STATE_OUT = 6;

// One button of a command list.
struct UICommandListButton {
    // The button's layout (Btn_Sub_*).
    UIModel* m_Layout;
    u8 pad_8[0xe60 - 0x8];
};

// The entries of a command list.
struct UICommandListEntries {
    u8 pad_0[0x8 - 0x0];
    s32 m_Num;
};

class UICommandList : public UIBase {
public:
    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // Closes the list (0x71007d418c; the command menu passes 0).
    void end(s32 mode);

    u8 pad_1f0[0x1f8 - 0x1f0];
    // The finger cursor (Cursor_Finger1).
    UIBase* m_Cursor;  // 0x1f8
    UICommandListButton m_Buttons[COMMAND_LIST_BUTTON_MAX];  // 0x200
    // The scroll arrows (Scroll_Arrow).
    UIBase* m_ScrollArrow;  // 0x66a0
    u8 pad_66a8[0x66e0 - 0x66a8];
    // COMMAND_LIST_STATE_*
    s32 m_State;  // 0x66e0
    u8 pad_66e4[0x66e8 - 0x66e4];
    // The entries shown.
    UICommandListEntries* m_Entries;  // 0x66e8
};

// The names of the units (RTTI wld::btl::ui::UIEnemyName, vtable 0x7100ee29c0;
// src/wld/btl/ui/ui_enemy_name.cpp).
class UIEnemyName : public UIBase {
public:
    ~UIEnemyName() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, readies the object.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }
};

// The explanation windows UIMessage keeps.
const s32 MESSAGE_EXPLAIN_MAX = 9;

// The battle's message windows (RTTI wld::btl::ui::UIMessage, vtable 0x7100ee01e0;
// src/wld/btl/ui/ui_message.cpp).
class UIMessage : public UIBase {
public:
    ~UIMessage() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, readies the object.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // One explanation window (Command_Explain) and its state, which hide() clears.
    struct Explain {
        UILayer* m_Layer;
        s32 m_State;
    };

    s32 m_State;  // 0x1f0
    UILayer* m_Layout;  // 0x1f8: Command_Layout
    Explain m_Explains[MESSAGE_EXPLAIN_MAX];  // 0x200
};

// The balloons UIStatusIcon keeps.
const s32 STATUS_ICON_BALLOON_MAX = 195;

// The balloons of the units' statuses (RTTI wld::btl::ui::UIStatusIcon, vtable 0x7100ee0280;
// src/wld/btl/ui/ui_status_icon.cpp).
class UIStatusIcon : public UIBase {
public:
    ~UIStatusIcon() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, readies the object.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // The balloon of one status (Balloon_Condition).
    struct Balloon {
        UILayer* m_Layer;
        u8 pad_8[0x420 - 0x8];
    };

    // Drops the status icons shown for `unit`, so that they are built again from its statuses
    // (0x710078cbcc; btl::unit::CopyStatus).
    void resetIcons(unit::BTLUNIT* unit);

    Balloon m_Balloons[STATUS_ICON_BALLOON_MAX];  // 0x1f0
};

// One star of UIStarPoint (layout Sp).
struct UIStarPointStar {
    UILayer* m_Layer;
    u8 pad_8[0x30 - 0x8];
};

const s32 STAR_POINT_STAR_MAX = 20;

// The star points gained in the battle, in the command layout (RTTI wld::btl::ui::UIStarPoint,
// vtable 0x7100ee2ba0; src/wld/btl/ui/ui_star_point.cpp).
class UIStarPoint : public UIBase {
public:
    ~UIStarPoint() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and shows the layout.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Base;  // 0x1f0: Command_Layout
    u8 pad_1f8[0x200 - 0x1f8];
    UIStarPointStar m_Stars[STAR_POINT_STAR_MAX];  // 0x200
    // STAR_POINT_STATE_*
    s32 m_State;  // 0x5c0
};

// UIStarPoint::m_State: not loaded yet, ready.
const s32 STAR_POINT_STATE_NONE = 0;
const s32 STAR_POINT_STATE_READY = 1;

// The stars UIResultStarPoint shows.
const s32 RESULT_STAR_POINT_STAR_MAX = 19;

// The star points shown at the battle's end (RTTI wld::btl::ui::UIResultStarPoint, vtable
// 0x7100ee2c40; src/wld/btl/ui/ui_result_star_point.cpp).
class UIResultStarPoint : public UIBase {
public:
    ~UIResultStarPoint() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, readies the object.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Layout;  // 0x1f0: Result_Layout
    u8 pad_1f8[0x610 - 0x1f8];
    // The stars (layout Sp).
    struct Star {
        UILayer* m_Layer;
        u8 pad_8[0x50 - 0x8];
    };
    Star m_Stars[RESULT_STAR_POINT_STAR_MAX];  // 0x610
    u8 pad_bf0[0x11f0 - 0xbf0];
    // 1 once hide() has run.
    s32 m_Hidden;  // 0x11f0
};

// RTTI wld::btl::ui::UILevelUp; only its type node is mapped.
class UILevelUp : public UIBase {
public:
    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }
};

// Defined in wld/btl/ui/ui_monosiri_view.h.
class UIMonosiriView;

// RTTI wld::btl::ui::UIElementAP (vtable 0x7100ee32f8; src/wld/btl/ui/ui_element_ap.cpp).
class UIElementAP : public UIBase {
public:
    ~UIElementAP() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, readies the object.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }
};

// The explanation window of the action commands (RTTI wld::btl::ui::UIHelpAC, vtable
// 0x7100ee31b8; src/wld/btl/ui/ui_help_ac.cpp).
class UIHelpAC : public UIBase {
public:
    ~UIHelpAC() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, creates their locators and hides them.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Layout;   // 0x1f0: Command_Layout
    UILayer* m_Explain;  // 0x1f8: Command_Explain
    // Counts down while the window is open; it closes once this has run out.
    f32 m_Timer;  // 0x200
    // HELP_AC_STATE_*
    s32 m_State;  // 0x204
};

// UIHelpAC::m_State: off, shown, shown until m_Timer runs out, closing.
const s32 HELP_AC_STATE_NONE = 0;
const s32 HELP_AC_STATE_SHOWN = 1;
const s32 HELP_AC_STATE_TIMED = 2;
const s32 HELP_AC_STATE_END = 3;

// The action command texts (RTTI wld::btl::ui::UIAC, vtable 0x7100ee3438; src/wld/btl/ui/uiac.cpp).
class UIAC : public UIBase {
public:
    ~UIAC() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, readies the object.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }
};

// The effects UIACEffect keeps.
const s32 AC_EFFECT_MAX = 5;

// The effects of the action commands (RTTI wld::btl::ui::UIACEffect, vtable 0x7100ee45b8;
// src/wld/btl/ui/uiac_effect.cpp).
class UIACEffect : public UIBase {
public:
    ~UIACEffect() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, readies the object.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // One effect (Effect_AC).
    struct Effect {
        UILayer* m_Layer;
        u8 pad_8[0x18 - 0x8];
    };

    Effect m_Effects[AC_EFFECT_MAX];  // 0x1f0
    u8 pad_268[0x26c - 0x268];
    // 1 once setup() has run.
    s32 m_State;  // 0x26c
};

// RTTI wld::btl::ui::UIAcrobat; only its type node is mapped.
class UIAcrobat : public UIBase {
public:
    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }
};

// The window that shows the battle's button assignment (RTTI wld::btl::ui::UIKeyAssign, vtable
// 0x7100ee4030; src/wld/btl/ui/ui_key_assign.cpp).
class UIKeyAssign : public UIBase {
public:
    ~UIKeyAssign() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layout is loaded, creates its locator and hides it.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Layout;  // 0x1f0: Command_Layout
    // KEY_ASSIGN_STATE_*
    s32 m_State;  // 0x1f8
};

// UIKeyAssign::m_State: off, shown, closing.
const s32 KEY_ASSIGN_STATE_NONE = 0;
const s32 KEY_ASSIGN_STATE_SHOWN = 1;
const s32 KEY_ASSIGN_STATE_END = 2;

// Defined in wld/btl/ui/ui_guard.h.
class UIGuard;

// The audience window of the command menu (vtable 0x7100ee2b00; src/wld/btl/ui/ui_audience.cpp).
class UIAudience : public UIBase {
public:
    ~UIAudience() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, readies the object.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    bool m_WindowVisible;
    u8 pad_1f1[0x220 - 0x1f1];
    // The window's layout (Command_Layout), whose channel 1 plays the glow around the window
    // (Command_Layout_Audience_Glow).
    UIModel* m_Glow;  // 0x220
    u8 pad_228[0x628 - 0x228];
    // 1 once setup() has run.
    s32 m_State;  // 0x628
};

// The break slot (vtable 0x7100ee0b90).
class UIBreakSlot : public UIBase {
public:
    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    u8 pad_1f0[0x1f8 - 0x1f0];
    UIModel* m_Slot;
};

// The Glitz Pit's battle UI (getUI 0x71006a8ba8, vtable 0x7100f079d0; src/wld/btl/ui/ui_arena.cpp).
class UIArena : public UIBase {
public:
    ~UIArena() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, readies the object.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // 1 once setup() has run.
    s32 m_State;  // 0x1f0
    u8 pad_1f4[0x1f8 - 0x1f4];
    UILayer* m_Window;  // 0x1f8: Wdw_Arena
    UILayer* m_Check;   // 0x200: AC_Parts_Check
    u8 pad_208[0x214 - 0x208];
    // Shown with the status window (btl::ui::StatusWindowOn, StatusWindowOff).
    bool m_Visible;
};

// One enemy's HP gauge (UIEnemyHP::m_Gauges).
struct UIEnemyHPGauge {
    UILayer* m_Model;  // Gauge_EnemyHP
    u8 pad_8[0x230 - 0x8];
    // Set to -1 and false by UIEnemyHP::entry.
    s32 m_UnitId;  // 0x230
    bool m_Active;  // 0x234
    u8 pad_235[0x240 - 0x235];
};

const s32 ENEMY_HP_GAUGE_MAX = 16;

// The HP gauges of the enemies (vtable 0x7100ee2a60; src/wld/btl/ui/ui_enemy_hp.cpp).
class UIEnemyHP : public UIBase {
public:
    ~UIEnemyHP() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, hides them.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // Takes the gauges away (0x71007db9c8).
    void end();

    UIEnemyHPGauge m_Gauges[ENEMY_HP_GAUGE_MAX];
    // 1 once StartEnemyHP has reset the gauges.
    s32 m_State;
};

// The numbers UIDamage shows at once.
const s32 DAMAGE_NUMBER_MAX = 32;

// The numbers that rise from a unit (vtable 0x7100ee4658; src/wld/btl/ui/ui_damage.cpp).
class UIDamage : public UIBase {
public:
    ~UIDamage() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, readies the object.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // Shows `num` HP or FP healed, or HP lost, at a display position (0x710083e31c, 0x710083e54c
    // with a scale, 0x710083e784, 0x710083d5ec).
    void healHP(f32 x, f32 y, f32 z, s32 num, bool mode);
    void healHP(f32 x, f32 y, f32 z, f32 scale, s32 num, bool mode);
    void healFP(f32 x, f32 y, f32 z, s32 num, bool mode);
    void damageHP(f32 x, f32 y, f32 z, s32 num, bool isPlayer);

    // The layouts of one number.
    struct Number {
        u8 pad_0[0x8 - 0x0];
        UILayer* m_Damage;    // Eff_Damage
        UILayer* m_Recovery;  // Eff_Recovery
        u8 pad_18[0x240 - 0x18];
    };

    Number m_Numbers[DAMAGE_NUMBER_MAX];  // 0x1f0
    u8 pad_49f0[0x49f4 - 0x49f0];
    // 1 once setup() has run.
    s32 m_State;  // 0x49f4
};

// The button the audience attack shows (vtable 0x7100ee5038; src/wld/btl/ui/ui_audience_attack.cpp).
class UIAudienceAttack : public UIBase {
public:
    ~UIAudienceAttack() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, readies the object.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Button;  // 0x1f0: Action_XY
    // 0: off, 1: started by AudienceAttackButtonStart, 3: ended.
    s32 m_State;
};

// The ring of commands (vtable 0x7100ee2878; src/wld/btl/ui/ui_ring_command.cpp).
class UIRingCommand : public UIBase {
public:
    ~UIRingCommand() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, readies the object.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // Closes the ring (0x71007cf59c).
    void end(s32 mode, s32 wait);
    // Closes the ring at once (0x71007cf2d4; the command menu calls it when it closes the ring).
    void close();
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
const s32 UI_INDEX_NONE = 0;
const s32 UI_INDEX_RING_COMMAND = 1;
const s32 UI_INDEX_COMMAND_LIST = 2;
const s32 UI_INDEX_ENEMY_NAME = 3;
const s32 UI_INDEX_ENEMY_HP = 4;
const s32 UI_INDEX_STATUS_ICON = 5;
const s32 UI_INDEX_AUDIENCE = 6;
const s32 UI_INDEX_BREAK_SLOT = 7;
const s32 UI_INDEX_STAR_POINT = 8;
const s32 UI_INDEX_RESULT_STAR_POINT = 9;
const s32 UI_INDEX_LEVEL_UP = 10;
const s32 UI_INDEX_MONOSIRI_VIEW = 11;
const s32 UI_INDEX_MESSAGE = 12;
const s32 UI_INDEX_ELEMENT_AP = 13;
const s32 UI_INDEX_HELP_AC = 14;
const s32 UI_INDEX_AC = 15;
const s32 UI_INDEX_AC_EFFECT = 16;
const s32 UI_INDEX_ACROBAT = 17;
const s32 UI_INDEX_CAPTION = 18;
const s32 UI_INDEX_KEY_ASSIGN = 19;
const s32 UI_INDEX_DAMAGE = 20;
const s32 UI_INDEX_TIMING_A = 21;
const s32 UI_INDEX_KEEP_LEFT = 22;
const s32 UI_INDEX_MONOSIRI_TARGET = 23;
const s32 UI_INDEX_GAUGE_TIMING = 24;
const s32 UI_INDEX_REPEAT_DLY = 25;
const s32 UI_INDEX_REPEAT_DLY_LV = 26;
const s32 UI_INDEX_SHOT_TARGET = 27;
const s32 UI_INDEX_AIR_GAUGE = 28;
const s32 UI_INDEX_SIGNAL_TIMING = 29;
const s32 UI_INDEX_POWER_GAUGE = 30;
const s32 UI_INDEX_SHOT = 31;
const s32 UI_INDEX_PENDULUM_CRANE_TIMING = 32;
const s32 UI_INDEX_POWER_GAUGE_LV2 = 33;
const s32 UI_INDEX_GAUGE_TIMING2 = 34;
const s32 UI_INDEX_BUTTON_DOWN = 35;
const s32 UI_INDEX_TIMING_WIDE = 36;
const s32 UI_INDEX_GENKI = 37;
const s32 UI_INDEX_DEKA = 38;
const s32 UI_INDEX_BAKUGAME = 39;
const s32 UI_INDEX_MUKI = 40;
const s32 UI_INDEX_SCISSOR = 41;
const s32 UI_INDEX_SUKI = 42;
const s32 UI_INDEX_ZUBASTAR = 43;
const s32 UI_INDEX_ARENA = 44;
const s32 UI_INDEX_GUARD = 45;
const s32 UI_INDEX_SCRIPT = 46;
const s32 UI_INDEX_AUDIENCE_ATTACK = 47;
const s32 UI_INDEX_UP_DOWN = 48;
// The size of Manager::m_UIs (the last entry is not used).
const s32 UI_COUNT = 50;

class Manager {
public:
    virtual ~Manager();  // 0x71006a5078

    // Deletes the UI objects (0x71006a512c).
    void deleteUIs();
    // Whether the objects that load something have finished (0x71006a8da8).
    bool isReady();
    // Clears the work of the battle (0x71006a70c0, not decompiled yet).
    void clearWork();
    // Starts the objects that load something, and the sequence of entries update() runs
    // (0x71006a72b8).
    void entry();

    // The one object of class T that the manager keeps, or null (0x7100462640 for UIDamage; the
    // specializations below).
    template <class T>
    T* getUI();

    // The objects, by UI_INDEX_*.
    std::vector<std::unique_ptr<UIBase> > m_UIs;  // 0x08
    // Set once the objects are created; deleteUIs() only works then.
    bool m_Created;  // 0x20
    u8 pad_21[0x1e40 - 0x21];
    // The step of the entry sequence update() runs (-1: none) and its state (0: enter the
    // step's object, 1: wait until it is ready).
    s32 m_EntryStep;   // 0x1e40
    s32 m_EntryState;  // 0x1e44
};

// Defined in src/script/btl/ui.cpp, where main has it.
template <>
UIScript* Manager::getUI<UIScript>();

// Defined in src/wld/btl/ui/ui_layer.cpp.
// Defined in another unit (0x710046a378).
template <>
UIAC* Manager::getUI<UIAC>();

template <>
UIAudience* Manager::getUI<UIAudience>();  // 0x71006a752c
template <>
UIBreakSlot* Manager::getUI<UIBreakSlot>();  // 0x71006a762c
template <>
UIStarPoint* Manager::getUI<UIStarPoint>();  // 0x71006a772c
template <>
UIACEffect* Manager::getUI<UIACEffect>();  // 0x71006a782c
template <>
UIAcrobat* Manager::getUI<UIAcrobat>();  // 0x71006a792c
template <>
UIRingCommand* Manager::getUI<UIRingCommand>();  // 0x71006a7fa8
template <>
UICommandList* Manager::getUI<UICommandList>();  // 0x71006a80a8
template <>
UIAudienceAttack* Manager::getUI<UIAudienceAttack>();  // 0x71006a81a8
template <>
UIEnemyName* Manager::getUI<UIEnemyName>();  // 0x71006a82a8
template <>
UIEnemyHP* Manager::getUI<UIEnemyHP>();  // 0x71006a83a8
template <>
UIStatusIcon* Manager::getUI<UIStatusIcon>();  // 0x71006a84a8
template <>
UIResultStarPoint* Manager::getUI<UIResultStarPoint>();  // 0x71006a85a8
template <>
UILevelUp* Manager::getUI<UILevelUp>();  // 0x71006a86a8
template <>
UIHelpAC* Manager::getUI<UIHelpAC>();  // 0x71006a87a8
template <>
UIMonosiriView* Manager::getUI<UIMonosiriView>();  // 0x71006a88a8
template <>
UIElementAP* Manager::getUI<UIElementAP>();  // 0x71006a89a8
template <>
UIKeyAssign* Manager::getUI<UIKeyAssign>();  // 0x71006a8aa8
template <>
UIArena* Manager::getUI<UIArena>();  // 0x71006a8ba8
template <>
UIGuard* Manager::getUI<UIGuard>();  // 0x71006a8ca8

}  // namespace ui
}  // namespace btl
}  // namespace wld
