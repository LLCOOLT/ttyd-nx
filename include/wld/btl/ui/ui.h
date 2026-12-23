#pragma once

// The battle's user interface (RTTI wld::btl::ui::*): UIBase and the objects derived from it, and
// the Manager that keeps them (BattleWork::m_UIManager). The classes are defined in units not
// decompiled yet; only the members the btl::ui natives use are mapped.

#include <stddef.h>
#include <list>
#include <memory>
#include <string>
#include <vector>

#include "gfx/anim/anim_set.h"
#include "gfx/handle.h"
#include "gfx/lct/locator.h"
#include "math/vector.h"
#include "snd/handle_ptr.h"
#include "ui/ui.h"
#include "util/handle.h"
#include "wld/base/model.h"
#include "wld/btl/handle.h"
#include "wld/handle.h"
#include "wld/res/res.h"

namespace nn {
namespace gfx {
class ResTextureFile;
}  // namespace gfx
}  // namespace nn

namespace gfx {
class SceneObj;
namespace models {
class ScissorObj;
}  // namespace models
}  // namespace gfx

namespace ui {
struct SceneNode;
}  // namespace ui

namespace wld {
namespace btl {
namespace unit {
class BTLUNIT;
}  // namespace unit
// The command menu's entries (wld/btl/command.h).
struct CommandCursor;
struct CommandRingItem;
struct CommandWeapon;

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
    math::Vec3 m_Rotate;       // 0x80
    math::Vec3 m_Rotate2;      // 0x90
    math::Vec3 m_Scale;        // 0xa0
    math::Vec3 m_Scale2;       // 0xb0
    math::Vec3 m_RotatePivot;  // 0xc0
    nn::util::MatrixRowMajor4x3fType m_Matrix;  // 0xd0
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
    // The object's name (UIModel::load copies it in; UILayer names its scene node with it).
    char m_Name[0x40];  // 0x1b0
};
static_assert(sizeof(UIBase) == 0x1f0, "UIBase layout");
static_assert(offsetof(UIBase, m_Manager) == 0x10, "UIBase layout");
static_assert(offsetof(UIBase, m_Scale) == 0xa0, "UIBase layout");
static_assert(offsetof(UIBase, m_ParentRotate) == 0x130, "UIBase layout");
static_assert(offsetof(UIBase, m_Name) == 0x1b0, "UIBase layout");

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
    // Slots 46 and 47 (0x71006abd0c, 0x71006abe70): the shader parameter `param` of every
    // material.
    virtual void setShaderParam(f32 value, const char* param);
    virtual void setShaderParam(const char* param, const math::Vec3& value);
    // Slots 48 and 49 (0x71006ac4bc, 0x71006ac508): the model's bounding type (dynamic, default).
    virtual void setBoundingTypeDynamic();
    virtual void setBoundingTypeDefault();
    // Slot 50 (0x71006ac554): draws the model as opaque.
    virtual void setOpaque();
    // Slots 51 and 52 (0x71006ac5fc, 0x71006ac6ac): turns every kind of shadow off and on.
    virtual void disableShadow();
    virtual void enableShadow();
    // Slot 53 (0x71006ac760): computes the animations now, and not again in the next calc.
    virtual void calcAnimNow();
    // Slot 54 (0x71006ac7c8): draws the model in the layer pass.
    virtual void setDisplayTypeLayer();
    // Slots 55 and 56 (0x71006ac814, 0x71006ac860): the model's update optimisation, full or
    // none.
    virtual void enableUpdateOptimize();
    virtual void disableUpdateOptimize();
    // Slots 57 and 58 (0x71006ac8a8, 0x71006ac8e8): the model's sound and effect signals.
    virtual void enableSoundSignal();
    virtual void disableSoundSignal();
    // Slot 59 (0x71006ac928): the name added to the sound signal's sounds.
    virtual void setSoundSignalAddName(const char* name);
    // Slot 60 (0x71006ac9c4): builds the model once its resources are loaded.
    virtual void createModel();

    // Gives the material `material` the texture `texture` of `file` (0x71006abff0).
    void changeMaterialTexture(const char* material, nn::gfx::ResTextureFile* file, const char* texture);
    // Replaces the texture `base` of every material by `sub` of `file` (0x71006ac21c).
    void replaceTexture(const char* base, const char* sub, nn::gfx::ResTextureFile* file);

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
    // Slot 7 (0x71006aa120): places and shows the model.
    void draw() override;

    // Loads model `model` of folder `folder` as the object called `name`, or called as the
    // model when `name` is null (0x71006aaa50).
    void load(const char* name, const char* folder, const char* model);
    // The same in the 2D layout scene (8; 0x71006aa790) and in scene 3 (0x71006aa8f4), without
    // the light.
    void loadLayout(const char* name, const char* folder, const char* layout);
    void loadFront(const char* name, const char* folder, const char* model);
    // (createModel, slot 60, is declared with the other slots above.)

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
    gfx::ModelAnim* getAnime(s32 index) { return m_Model->getObj()->m_AnimSet->m_Anims[index].get(); }

    // The resources the model is made from.
    res::ResHandle m_ModelRes;    // 0x1f0
    res::ResHandle m_AnimeRes;    // 0x210
    res::ResHandle m_TextureRes;  // 0x230
    gfx::Handle<base::Model> m_Model;  // 0x250
    // The scene the model is drawn in and its index in the renderer's table.
    gfx::SceneObj* m_Scene;  // 0x270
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
static_assert(sizeof(UIModel) == 0x6a0, "UIModel layout");
static_assert(offsetof(UIModel, m_ModelRes) == 0x1f0, "UIModel layout");
static_assert(offsetof(UIModel, m_Clipped) == 0x67e, "UIModel layout");
static_assert(offsetof(UIModel, m_LoadState) == 0x694, "UIModel layout");

// A UI object drawn with a layout (vtable 0x7100edc860).
class UILayer : public UIModel {
public:
    // Out of line beside the destructor, so that the vtable stays local to its file (inlined at
    // link time).
    explicit UILayer(Manager* manager);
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
    // Slot 4 (0x71006ad430): frees the layout and what follows it.
    void release() override;
    // Slot 7 (0x71006addbc): places the followers, then draws.
    void draw() override;
    // Slot 60 (0x71006afdd8): builds the layout once its resources are loaded.
    void createModel() override;

    // Replaces the item icon with `itemId`'s on material `mtName` (0x71006afc6c).
    void changeItemIcon(const char* itemId, const char* mtName);
    // Creates the scissor that clips it (0x71006afb5c).
    void createScissor();
    // Stops following every object (0x71006ae930).
    void clearFollowAll();
    // Makes `target` follow the locator `name` of the layout (only its position if `posOnly`;
    // btl::ui::SetFollowUI, 0x71006ae6ec).
    void setFollow(const char* name, UIBase* target, bool posOnly);
    // The same in the second list of followers, placed in draw before the first (0x71006ae82c).
    void setFollowLocator(const char* name, UIBase* target);
    // Loads the layout like load, in scene 3 (0x71006ae2cc) or as a model in scene 5 with its
    // light (0x71006ae4dc).
    void loadFront(const char* name, const char* folder, const char* layout);
    void loadModel(const char* name, const char* folder, const char* layout);
    // Writes the message `label` in the text pane `pane` at `scale` (0x71006aea70; `flags`
    // choose the alignment and the colour).
    void setText(const char* label, const char* pane, u32 flags, f32 scale);
    // The same over two lines (0x71006aebf0).
    void setTextLines(const char* label, const char* pane, u32 flags, f32 scale);
    // The same with the number `value` (0x71006aed84): the message is expanded into `buffer`,
    // `size` units long, like the overloads below.
    void setText(const char* label, s32 value, char16_t* buffer, s32 size, const char* pane, u32 flags,
                 f32 scale);
    // The same with the message's insert values: two numbers (0x71006af030), a text
    // (0x71006af2f0), or a text and a number (0x71006af624). The message is expanded into
    // `buffer`, `size` units long.
    void setText(const char* label, s32 value0, s32 value1, char16_t* buffer, s32 size, const char* pane,
                 u32 flags, f32 scale);
    void setText(const char* label, const char* text, char16_t* buffer, s32 size, const char* pane, u32 flags,
                 f32 scale);
    void setText(const char* label, const char* text, s32 value, char16_t* buffer, s32 size, const char* pane,
                 u32 flags, f32 scale);
    // Writes the message `label` up to character `count` in the text pane `pane` (0x71006af9b4;
    // the message types itself out).
    void setTextUpTo(const char* label, s32 count, const char* pane, u32 flags, f32 scale);
    // (createModel, slot 60 0x71006afdd8, is declared with the overrides above: once UIModel's
    // has created the model, it makes the scene node of the layout's text locators.)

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

    // The scene node of the layout's text locators (createModel makes it).
    struct LayoutDeleter {
        void operator()(::ui::SceneNode* node) const { ::ui::g_SceneNodes->removeNode(node); }
    };
    std::unique_ptr<::ui::SceneNode, LayoutDeleter> m_Layout;  // 0x698
    // The objects placed on the layout's locators, by kind.
    // (Their entries are owned like the followers'; what they hold is not mapped.)
    struct LocatorModel {
        gfx::Srt* m_Object;
        gfx::lct::Locator* m_Locator;
    };
    // An object placed on a locator by setFollowLocator.
    struct LocatorText {
        UIBase* m_Target;
        gfx::lct::Locator* m_Locator;
    };
    std::list<std::unique_ptr<LocatorModel> > m_LocatorModels;  // 0x6a0
    std::list<std::unique_ptr<Follow> > m_Follows;              // 0x6b8
    std::list<std::unique_ptr<LocatorText> > m_LocatorTexts;    // 0x6d0
    // The scissor objects createScissor adds to the scene: one turns the test on for the whole
    // screen, the next turns it off again.
    gfx::models::ScissorObj* m_Scissor;     // 0x6e8
    gfx::models::ScissorObj* m_ScissorOff;  // 0x6f0
};
static_assert(sizeof(UILayer) == 0x700, "UILayer layout");
static_assert(offsetof(UILayer, m_Layout) == 0x698, "UILayer layout");
static_assert(offsetof(UILayer, m_ScissorOff) == 0x6f0, "UILayer layout");

// The UI objects the Manager keeps one of.

// RTTI wld::btl::ui::UICommandList; only its type node is mapped.
// The buttons a command list shows at once.
const s32 COMMAND_LIST_BUTTON_MAX = 7;
// UICommandList::m_State: closing (end returns at once in it).
const s32 COMMAND_LIST_STATE_OUT = 6;

// The texts of a command list's button (UICommandListButton::m_Texts).
const s32 COMMAND_LIST_TEXT_SKILL = 0;
const s32 COMMAND_LIST_TEXT_SKILL_SHADOW = 1;
const s32 COMMAND_LIST_TEXT_SKILL_DISABLE = 2;
const s32 COMMAND_LIST_TEXT_POINT = 3;
const s32 COMMAND_LIST_TEXT_POINT_SHADOW = 4;
const s32 COMMAND_LIST_TEXT_POINT_SELECT = 5;
const s32 COMMAND_LIST_TEXT_POINT_DISABLE = 6;
const s32 COMMAND_LIST_TEXT_MAX = 7;

// One button of a command list.
struct UICommandListButton {
    UICommandListButton()
        : m_Layout(nullptr), m_Position(0.0f, 0.0f, 0.0f), m_Scale(1.0f, 1.0f, 1.0f), m_Name(""), m_Cost(0), m_Count(0),
          m_Icon(nullptr), m_Enable(false) {
        std::memset(m_Texts, 0, sizeof(m_Texts) + 2);
    }

    // The button's layout (Btn_Sub_*).
    UILayer* m_Layout;
    u8 pad_8[0x10 - 0x8];
    math::Vec3 m_Position;  // 0x10
    math::Vec3 m_Scale;     // 0x20
    // The entry's name, its cost and its count (the partner change's HP), its icon and
    // whether it can be chosen.
    std::string m_Name;   // 0x30
    s32 m_Cost;           // 0x48
    s32 m_Count;          // 0x4c
    const char* m_Icon;   // 0x50
    bool m_Enable;        // 0x58
    u8 pad_59[0x5a - 0x59];
    // The expanded texts (COMMAND_LIST_TEXT_*).
    char16_t m_Texts[COMMAND_LIST_TEXT_MAX][0x100];  // 0x5a
    // The name's and the numbers' texts are written (draw writes them once).
    bool m_NameSet;   // 0xe5a
    bool m_PointSet;  // 0xe5b
    u8 pad_e5c[0xe60 - 0xe5c];
};
static_assert(sizeof(UICommandListButton) == 0xe60, "UICommandListButton layout");
static_assert(offsetof(UICommandListButton, m_Cost) == 0x48, "UICommandListButton layout");
static_assert(offsetof(UICommandListButton, m_PointSet) == 0xe5b, "UICommandListButton layout");

// The entries of a command list: the cursor of the menu it shows (CommandCursor::m_Num the
// number of entries).
// FIXME: the old name of the type is kept for work.cpp's PlayCommandListOut.
typedef CommandCursor UICommandListEntries;

class UICommandList : public UIBase {
public:
    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // 0x71007d00ac, 0x71007d02ec, 0x71007d0540.
    explicit UICommandList(Manager* manager);
    ~UICommandList() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void hide() override;
    // Slot 14: once the layouts are loaded, readies the object.
    virtual void setup();

    // Closes the list (0x71007d418c; the command menu passes 0).
    void end(s32 mode);
    // Opens the list of `weapons` with the cursor `cursor` (0x71007d1d6c; not named in main).
    void open(CommandCursor* cursor, CommandWeapon* weapons, s32 mode);
    // Open the operation menu's list (Mario's or the partner's, 0x71007d2160), the partner
    // change's (0x71007d2484, which also stops the layout's animation, and 0x71007d27ac), the
    // multi-item list (0x71007d2ab0) and the tattle list (0x71007d2db4). Names invented.
    void openOperation(s32 back);
    void openChangeParty(s32 back);
    void openChangePartyKeep(s32 back);
    void openMultiItem(s32 back);
    void openMonosiri(s32 back);
    // The frames of each kind of list (COMMAND_LIST_KIND_*; 0x71007d30b8 ... 0x71007d3f00):
    // scroll, then take the entries the buttons show. Names invented.
    void updateWeapon();
    void updateOperation();
    void updateChangeParty();
    void updateMultiItem();
    void updateMonosiri();
    // Follows the cursor with the scroll (0x71007d4698) and moves the buttons (0x71007d4a0c).
    // Names invented.
    void updateScroll();
    void updateButtons();

    UILayer* m_Layout;  // 0x1f0: Command_Layout
    // The finger cursor (Cursor_Finger1).
    UILayer* m_Cursor;  // 0x1f8
    union {
        UICommandListButton m_Buttons[COMMAND_LIST_BUTTON_MAX];  // 0x200
    };
    // The scroll arrows (Scroll_Arrow).
    UILayer* m_ScrollArrow;  // 0x66a0
    // The entry chosen, which the target selection's button shows (UIEnemyName::draw): its
    // name, its icon, the kind of its cost (1: FP, 2: SP) and the cost.
    union {
        std::string m_SelectName;  // 0x66a8
    };
    union {
        std::string m_SelectIcon;  // 0x66c0
    };
    s32 m_SelectCostType;      // 0x66d8
    s32 m_SelectCost;          // 0x66dc
    // COMMAND_LIST_STATE_*
    s32 m_State;  // 0x66e0
    s32 m_Kind;  // 0x66e4: the kind draw laid out last (COMMAND_LIST_KIND_*)
    // The entries shown.
    UICommandListEntries* m_Entries;  // 0x66e8
    u8 pad_66f0[0x66f8 - 0x66f0];
    // The weapons the list offers (open).
    CommandWeapon* m_Weapons;  // 0x66f8
    // COMMAND_LIST_SCROLL_*: the scroll's step and its frames.
    s32 m_ScrollState;  // 0x6700
    s32 m_ScrollFrame;  // 0x6704
    // The cursor's entry when the list opened.
    s32 m_OpenIndex;  // 0x6708
    u8 pad_670c[0x6788 - 0x670c];
    // The first entry shown (fractional while it scrolls), and the scroll's start and end.
    f32 m_Scroll;      // 0x6788
    f32 m_ScrollFrom;  // 0x678c
    f32 m_ScrollTo;    // 0x6790
    // Each button's COMMAND_LIST_BUTTON_FLAG_*, COMMAND_LIST_BUTTON_*, frames in the state
    // (negative: a delay) and offset, and the alpha draw gives it.
    u32 m_ButtonFlags[COMMAND_LIST_BUTTON_MAX];   // 0x6794
    s32 m_ButtonState[COMMAND_LIST_BUTTON_MAX];   // 0x67b0
    f32 m_ButtonTimer[COMMAND_LIST_BUTTON_MAX];   // 0x67cc
    f32 m_ButtonOffset[COMMAND_LIST_BUTTON_MAX];  // 0x67e8
    u8 m_ButtonAlpha[COMMAND_LIST_BUTTON_MAX];    // 0x6804
    u8 pad_680b[0x680c - 0x680b];
    s32 m_Reserved;  // 0x680c: cleared by the constructor, never read
    // The help message of the entry under the cursor.
    const char* m_Help;  // 0x6810
};
static_assert(sizeof(UICommandList) == 0x6820, "UICommandList layout");
static_assert(offsetof(UICommandList, m_Layout) == 0x1f0, "UICommandList layout");
static_assert(offsetof(UICommandList, m_SelectCostType) == 0x66d8, "UICommandList layout");
static_assert(offsetof(UICommandList, m_ButtonState) == 0x67b0, "UICommandList layout");
static_assert(offsetof(UICommandList, m_Help) == 0x6810, "UICommandList layout");

// UICommandList::m_State: the kind of list open (the update and draw of each), then closing and
// closed.
const s32 COMMAND_LIST_KIND_WEAPON = 1;
const s32 COMMAND_LIST_KIND_OPERATION = 2;
const s32 COMMAND_LIST_KIND_CHANGE_PARTY = 3;
const s32 COMMAND_LIST_KIND_MULTI_ITEM = 4;
const s32 COMMAND_LIST_KIND_MONOSIRI = 5;
const s32 COMMAND_LIST_STATE_END = 7;
// UICommandList::m_ButtonFlags: drawn.
const u32 COMMAND_LIST_BUTTON_FLAG_DRAW = 1;
// UICommandList::m_ButtonState: hidden, coming in (after its delay), shown, going out, gone, and
// the scrolls (down by one, up by one, to the top, to the bottom).
const s32 COMMAND_LIST_BUTTON_HIDDEN = 0;
const s32 COMMAND_LIST_BUTTON_IN = 1;
const s32 COMMAND_LIST_BUTTON_SHOWN = 2;
const s32 COMMAND_LIST_BUTTON_OUT = 3;
const s32 COMMAND_LIST_BUTTON_GONE = 4;
const s32 COMMAND_LIST_BUTTON_SCROLL_DOWN = 10;
const s32 COMMAND_LIST_BUTTON_SCROLL_UP = 12;
const s32 COMMAND_LIST_BUTTON_SCROLL_TOP = 13;
const s32 COMMAND_LIST_BUTTON_SCROLL_BOTTOM = 14;
// UICommandList::m_ScrollState: still, settled, and scrolling (10 down, 11 up, 12 to the top, 13 to
// the bottom).
const s32 COMMAND_LIST_SCROLL_NONE = 0;
const s32 COMMAND_LIST_SCROLL_SETTLED = 2;

// The names of the units (RTTI wld::btl::ui::UIEnemyName, vtable 0x7100ee29c0;
// src/wld/btl/ui/ui_enemy_name.cpp).
// The names and cursors UIEnemyName shows at once.
const s32 ENEMY_NAME_MAX = 16;

class UIEnemyName : public UIBase {
public:
    // 0x71007d4eec (placed in the unit of the command list by the unit split).
    explicit UIEnemyName(Manager* manager);
    ~UIEnemyName() override;
    // Hides the names (0x71007d916c; the command menu calls it when the input ends).
    void end();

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

    // Starts showing the names of the targets as the target selection starts (0x71007d8ec0;
    // not named in main).
    void startSelect();
    // Creates and loads the layouts (0x71007d53ec; entry's body, out of line in main).
    void createLayouts();

    // One target's name plate (TargetName) and the name it shows.
    struct Name {
        Name() = default;
        UILayer* m_Layer = nullptr;
        math::Vec3 m_Position = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x10
        math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x20
        // The name, how many targets have it, and whether they are enemies.
        const char* m_Name = nullptr;  // 0x30
        s32 m_Count = 0;               // 0x38
        bool m_IsEnemy = true;         // 0x3c
        char16_t m_Text[0x100] = {};  // 0x3e
    };
    // One finger cursor (Cursor_Finger1) pointing at a target.
    struct Cursor {
        UILayer* m_Layer = nullptr;
        u8 pad_8[0x10 - 0x8];
        math::Vec3 m_Position = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x10
        math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x20
    };

    UILayer* m_Layout = nullptr;  // 0x1f0: Command_Layout
    UILayer* m_Button = nullptr;  // 0x1f8: Btn_Sub, the skill used
    // The texts of the button: the skill's name, its shadow and disabled copies, and the
    // point cost's (normal, shadow, select, disable).
    char16_t m_SkillText[3][0x100] = {};  // 0x200
    char16_t m_PointText[4][0x100] = {};  // 0x800
    Name m_Names[ENEMY_NAME_MAX];         // 0x1000
    Cursor m_Cursors[ENEMY_NAME_MAX];     // 0x3400
    // Set by startSelect: the cursor starts on the first target that is not a corpse.
    bool m_FirstSelect = false;  // 0x3700
    // ENEMY_NAME_STATE_*
    s32 m_State = 0;  // 0x3704
};
static_assert(sizeof(UIEnemyName) == 0x3710, "UIEnemyName layout");
static_assert(offsetof(UIEnemyName, m_Layout) == 0x1f0, "UIEnemyName layout");
static_assert(offsetof(UIEnemyName, m_State) == 0x3704, "UIEnemyName layout");
static_assert(sizeof(UIEnemyName::Name) == 0x240, "UIEnemyName::Name layout");
static_assert(offsetof(UIEnemyName::Name, m_Text) == 0x3e, "UIEnemyName::Name layout");
static_assert(sizeof(UIEnemyName::Cursor) == 0x30, "UIEnemyName::Cursor layout");
static_assert(offsetof(UIEnemyName::Cursor, m_Scale) == 0x20, "UIEnemyName::Cursor layout");

// UIEnemyName::m_State: off, shown, closing.
const s32 ENEMY_NAME_STATE_NONE = 0;
const s32 ENEMY_NAME_STATE_SHOWN = 1;
const s32 ENEMY_NAME_STATE_END = 2;

// The explanation windows UIMessage keeps.
const s32 MESSAGE_EXPLAIN_MAX = 9;

// The battle's message windows (RTTI wld::btl::ui::UIMessage, vtable 0x7100ee01e0;
// src/wld/btl/ui/ui_message.cpp).
class UIMessage : public UIBase {
public:
    using UIBase::UIBase;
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
        UILayer* m_Layer = nullptr;
        // EXPLAIN_STATE_*
        s32 m_State = 0;
        // A or B was pressed: the window closes once it has been up SYS_MSG_MIN_DISP_FRAME.
        bool m_SkipRequested = false;
    };
    // Explain::m_State: closed, open, closing.
    static const s32 EXPLAIN_STATE_CLOSED = 0;
    static const s32 EXPLAIN_STATE_OPEN = 1;
    static const s32 EXPLAIN_STATE_CLOSING = 2;

    s32 m_State = 0;  // 0x1f0
    UILayer* m_Layout = nullptr;  // 0x1f8: Command_Layout
    Explain m_Explains[MESSAGE_EXPLAIN_MAX];  // 0x200

    // Whether a message window is still up (0x710078ac20; not named in main; the battle's act
    // waits for it).
    bool isOpen();
    // Opens the windows of the manager's announcements that have frames and are not open yet
    // (0x710078aa38; not named in main).
    void announce();
    // Closes explanation window `index` (inlined into update in main).
    void closeExplain(s32 index);
};
static_assert(sizeof(UIMessage) == 0x290, "UIMessage layout");
static_assert(offsetof(UIMessage, m_State) == 0x1f0, "UIMessage layout");
static_assert(offsetof(UIMessage, m_Explains) == 0x200, "UIMessage layout");

// The balloons UIStatusIcon keeps.
const s32 STATUS_ICON_BALLOON_MAX = 195;
// The icons a unit's StatusIconWork keeps of each kind (the status table has 28 and its end).
const s32 STATUS_ICON_DISP_MAX = 33;
// StatusIconDisp::m_Index of the shown statuses (getDispStatus) starts here.
const s32 STATUS_ICON_DISP_INDEX = 100;

struct StatusIconDef;
struct StatusIconDisp;

// Whether the unit shows the icon of `def`; if so, fills in `disp`.
typedef bool (*StatusIconCheck)(unit::BTLUNIT* unit, const StatusIconDef* def, StatusIconDisp* disp);

// One entry of the status icon table (0x7100ee0320, ended by type -1).
struct StatusIconDef {
    // STATUS_*
    s32 m_Type;
    StatusIconCheck m_Check;  // 0x8
    // The frame of Balloon_Condition_IconChange that shows the status's icon.
    f32 m_Frame;  // 0x10
    // Copied to StatusIconDisp::m_Flags.
    u32 m_Flags;  // 0x14
};
static_assert(sizeof(StatusIconDef) == 0x18, "StatusIconDef layout");
static_assert(offsetof(StatusIconDef, m_Flags) == 0x14, "StatusIconDef layout");

// One icon of a unit (0xc0 bytes).
struct StatusIconDisp {
    StatusIconDisp();  // 0x710078cfdc

    // STATUS_*
    s32 m_Type;
    // The turns and the power shown.
    s32 m_Turn;
    // The turns of the last update: the number grows for a moment when they change.
    s32 m_PrevTurn;
    s32 m_Power;
    // The frame of Balloon_Condition_IconChange.
    f32 m_Frame;  // 0x10
    u8 pad_14[0x20 - 0x14];
    // How the icon is placed (set by the checks; the balloon is placed by draw).
    math::Vec3 m_Scale;         // 0x20
    math::Vec3 m_Translate;     // 0x30
    math::Vec3 m_Rotate;        // 0x40
    math::Vec3 m_RotateOffset;  // 0x50
    // RGBA, 0xffffffff for white (the regeneration icons pulse).
    u32 m_Color;  // 0x60
    // StatusIconDef::m_Flags; bit 1 hides the balloon.
    u32 m_Flags;  // 0x64
    u8 pad_68[0x70 - 0x68];
    // Only the constructor sets these two.
    math::Vec3 m_BalloonOffset;  // 0x70
    math::Vec3 m_BalloonScale;   // 0x80
    unit::BTLUNIT* m_Unit;  // 0x90
    // The table index of this frame (STATUS_ICON_DISP_INDEX on for the shown statuses), -1 when
    // not shown, and the one of the last frame.
    s32 m_Index;      // 0x98
    s32 m_PrevIndex;  // 0x9c
    // The tilt of the balloon in degrees (random, -10 to 10, never 0).
    f32 m_Tilt;  // 0xa0
    // The balloon in UIStatusIcon::m_Balloons, -1 for none.
    s32 m_Balloon;  // 0xa4
    // The order the balloon was taken in (UIStatusIcon::m_Serial).
    u64 m_Serial;  // 0xa8
    // Counts from 180 to 0 (degrees of a half sine) when the turns change.
    f32 m_TurnBounce;  // 0xb0
    u8 pad_b4[0xc0 - 0xb4];
};
static_assert(sizeof(StatusIconDisp) == 0xc0, "StatusIconDisp layout");
static_assert(offsetof(StatusIconDisp, m_BalloonScale) == 0x80, "StatusIconDisp layout");
static_assert(offsetof(StatusIconDisp, m_TurnBounce) == 0xb0, "StatusIconDisp layout");

// What a unit keeps of its status icons (BTLUNIT::m_StatusIconWork).
struct StatusIconWork {
    StatusIconWork();  // 0x710078c004

    // Over the unit: its position and its status icon offset.
    math::Vec3 m_Position;  // 0x0
    math::Vec3 m_Offset;    // 0x10
    // Cleared with m_Offset; not read in this unit.
    u32 m_Flags;  // 0x20
    u8 pad_24[0x30 - 0x24];
    // The icons of the statuses (by the checks) and of the shown statuses (getDispStatus).
    StatusIconDisp m_Status[STATUS_ICON_DISP_MAX];      // 0x30
    StatusIconDisp m_DispStatus[STATUS_ICON_DISP_MAX];  // 0x18f0
    // The dizzy icon's spin in degrees, 4 more each frame.
    f32 m_GuruguruAngle;  // 0x31b0
    u8 pad_31b4[0x31b8 - 0x31b4];
    // The frames the HP and the FP regeneration icons have pulsed for.
    s32 m_RegenerationHpFrame;  // 0x31b8
    s32 m_RegenerationFpFrame;  // 0x31bc
    u8 pad_31c0[0x31c8 - 0x31c0];
    // No icon was shown in the last update (and resetIcons): the tilts are drawn again.
    bool m_NoIcons;  // 0x31c8
};
static_assert(sizeof(StatusIconWork) == 0x31d0, "StatusIconWork layout");
static_assert(offsetof(StatusIconWork, m_NoIcons) == 0x31c8, "StatusIconWork layout");

// The balloons of the units' statuses (RTTI wld::btl::ui::UIStatusIcon, vtable 0x7100ee0280;
// src/wld/btl/ui/ui_status_icon.cpp).
class UIStatusIcon : public UIBase {
public:
    using UIBase::UIBase;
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
        UILayer* m_Layer = nullptr;
        // The unit the balloon is taken by, null when free.
        unit::BTLUNIT* m_Unit = nullptr;  // 0x8
        // The texts of Txt_Num_Turn (and Txt_Num_Status) and Txt_Num_Turn_Shadow.
        char16_t m_Text[0x100] = {};        // 0x10
        char16_t m_ShadowText[0x100] = {};  // 0x210
        // How a shown status's balloon goes away: BALLOON_STATE_*, the frames left of the step,
        // its spin (degrees) and its scale.
        s32 m_State = 0;  // 0x410
        f32 m_Timer = 0.0f;  // 0x414
        f32 m_Spin = 0.0f;   // 0x418
        f32 m_Scale = 1.0f;  // 0x41c
    };
    // Balloon::m_State of a shown status: coming in, held, spinning away, gone.
    static const s32 BALLOON_STATE_IN = 0;
    static const s32 BALLOON_STATE_HOLD = 1;
    static const s32 BALLOON_STATE_OUT = 2;

    // Drops the status icons shown for `unit`, so that they are built again from its statuses
    // (0x710078cbcc; btl::unit::CopyStatus).
    void resetIcons(unit::BTLUNIT* unit);
    // Builds the icons of `unit` from its statuses and takes or frees their balloons
    // (0x710078c3b0).
    void updateIcons(unit::BTLUNIT* unit);

    Balloon m_Balloons[STATUS_ICON_BALLOON_MAX] = {};  // 0x1f0
    // Counts the balloons taken (StatusIconDisp::m_Serial).
    u64 m_Serial = 0;  // 0x32650
    // 1 once setup has run; draw places the balloons only then.
    s32 m_State = 0;  // 0x32658
};
static_assert(sizeof(UIStatusIcon) == 0x32660, "UIStatusIcon layout");
static_assert(offsetof(UIStatusIcon, m_Balloons) == 0x1f0, "UIStatusIcon layout");
static_assert(offsetof(UIStatusIcon, m_State) == 0x32658, "UIStatusIcon layout");
static_assert(sizeof(UIStatusIcon::Balloon) == 0x420, "UIStatusIcon::Balloon layout");
static_assert(offsetof(UIStatusIcon::Balloon, m_Scale) == 0x41c, "UIStatusIcon::Balloon layout");

// One star of UIStarPoint (layout Sp).
struct UIStarPointStar {
    UILayer* m_Layer = nullptr;
    u8 pad_8[0x10 - 0x8];
    // Zero and one by default; draw places the layer directly.
    math::Vec3 m_Position = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x10
    math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x20
};
static_assert(sizeof(UIStarPointStar) == 0x30, "UIStarPointStar layout");
static_assert(offsetof(UIStarPointStar, m_Scale) == 0x20, "UIStarPointStar layout");

const s32 STAR_POINT_STAR_MAX = 20;

// The star points gained in the battle, in the command layout (RTTI wld::btl::ui::UIStarPoint,
// vtable 0x7100ee2ba0; src/wld/btl/ui/ui_star_point.cpp).
class UIStarPoint : public UIBase {
public:
    explicit UIStarPoint(Manager* manager);  // 0x71007dc608
    ~UIStarPoint() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    // Slot 7 (0x71007dcc08): one small star per point and one large star per ten.
    void draw() override;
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
static_assert(sizeof(UIStarPoint) == 0x5d0, "UIStarPoint layout");
static_assert(offsetof(UIStarPoint, m_Base) == 0x1f0, "UIStarPoint layout");
static_assert(offsetof(UIStarPoint, m_State) == 0x5c0, "UIStarPoint layout");

// UIStarPoint::m_State: not loaded yet, ready.
const s32 STAR_POINT_STATE_NONE = 0;
const s32 STAR_POINT_STATE_READY = 1;

// The stars UIResultStarPoint shows.
const s32 RESULT_STAR_POINT_STAR_MAX = 19;

// The star points shown at the battle's end (RTTI wld::btl::ui::UIResultStarPoint, vtable
// 0x7100ee2c40; src/wld/btl/ui/ui_result_star_point.cpp).
class UIResultStarPoint : public UIBase {
public:
    explicit UIResultStarPoint(Manager* manager);  // 0x71007dd8a8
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

    // Shows the star points gained (0x71007de77c), then the boss bonus (0x71007def30), and
    // plays the result's and the bonus's closing (0x71007df00c, 0x71007df068). The battle's
    // end sequence calls them.
    void startResult();
    void startBonus();
    void endResult();
    void endBonus();
    // The frame of m_State (0x71007de28c): the stars of the result (0x71007df0d0) and the wait
    // for the closing (0x71007dfe4c).
    void updateState();
    void updateStars();
    void updateEnd();

    UILayer* m_Layout = nullptr;  // 0x1f0: Result_Layout
    // The texts of the star points gained and of the bonus.
    char16_t m_StarPointText[0x100] = {};  // 0x1f8
    char16_t m_BonusText[0x100] = {};      // 0x3f8
    s32 m_StarPoints = 0;  // 0x5f8
    s32 m_Bonus = 0;       // 0x5fc
    // Set while a star flies or counts.
    bool m_Moving = false;  // 0x600
    u8 pad_601[0x610 - 0x601];
    // The stars (layout Sp): the first ten count ten points each, the others one.
    struct Star {
        UILayer* m_Layer = nullptr;
        u8 pad_8[0x10 - 0x8];
        math::Vec3 m_Offset = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x10
        math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);   // 0x20
        // Grows by 0x40 each frame the star shows, to 0xff.
        s32 m_Alpha = 0;  // 0x30
        f32 m_Time = 0.0f;   // 0x34
        u8 pad_38[0x40 - 0x38];
        math::Vec3 m_Position = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x40
    };
    Star m_Stars[RESULT_STAR_POINT_STAR_MAX];  // 0x610 (0x50 bytes each)
    // A star flying from its place to the star point counter, with its effect.
    // Declared default constructor and no pad members: the constructor initializes m_FlyStars
    // with {} (aggregate initialization, each star's members set in the constructor itself, no
    // memset of the array since the constructor is user-declared), which gives main's store order.
    struct FlyStar {
        FlyStar() = default;
        math::Vec3 m_From = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x0
        f32 m_Time = 0.0f;         // 0x10
        util::Unowned<effect::EffectHandle> m_Effect;  // 0x18
        // The curves of the move in x and y (IntplValue).
        s32 m_MoveTypeX = 0;  // 0x38
        s32 m_MoveTypeY = 0;  // 0x3c
        bool m_Arrived = false;   // 0x40
        bool m_Active = false;    // 0x41
        f32 m_CountTime = 0.0f;  // 0x44
    };
    FlyStar m_FlyStars[RESULT_STAR_POINT_STAR_MAX];  // 0xc00
    // RESULT_STAR_POINT_STATE_*
    s32 m_State;  // 0x11f0
};
static_assert(sizeof(UIResultStarPoint) == 0x1200, "UIResultStarPoint layout");
static_assert(offsetof(UIResultStarPoint, m_Layout) == 0x1f0, "UIResultStarPoint layout");
static_assert(offsetof(UIResultStarPoint, m_State) == 0x11f0, "UIResultStarPoint layout");
static_assert(sizeof(UIResultStarPoint::Star) == 0x50, "UIResultStarPoint::Star layout");
static_assert(offsetof(UIResultStarPoint::Star, m_Position) == 0x40, "UIResultStarPoint::Star layout");
static_assert(sizeof(UIResultStarPoint::FlyStar) == 0x50, "UIResultStarPoint::FlyStar layout");
static_assert(offsetof(UIResultStarPoint::FlyStar, m_CountTime) == 0x44, "UIResultStarPoint::FlyStar layout");

// UIResultStarPoint::m_State: the star points shown (hide() sets it too), the bonus shown,
// closing, closed.
const s32 RESULT_STAR_POINT_STATE_RESULT = 1;
const s32 RESULT_STAR_POINT_STATE_BONUS = 2;
const s32 RESULT_STAR_POINT_STATE_OUT = 3;
const s32 RESULT_STAR_POINT_STATE_END = 4;

// The stat objects of the level-up screen, the order of UILevelUp::m_SelectObjects and its
// m_SelectIndex (3 for none).
const s32 LEVEL_UP_SELECT_HP = 0;
const s32 LEVEL_UP_SELECT_FP = 1;
const s32 LEVEL_UP_SELECT_BP = 2;
const s32 LEVEL_UP_SELECT_NONE = 3;
const s32 LEVEL_UP_SELECT_MAX = 3;

// UILevelUp::SelectObject::m_State: shown, moving to the selection, waiting, bouncing, landed,
// passed over.
const s32 LEVEL_UP_OBJECT_STATE_NONE = 0;
const s32 LEVEL_UP_OBJECT_STATE_MOVE = 3;
const s32 LEVEL_UP_OBJECT_STATE_WAIT = 4;
const s32 LEVEL_UP_OBJECT_STATE_BOUND = 5;
const s32 LEVEL_UP_OBJECT_STATE_DECIDED = 6;
const s32 LEVEL_UP_OBJECT_STATE_OFF = 9;

// The level-up screen after a battle (RTTI wld::btl::ui::UILevelUp; src/wld/btl/ui/ui_level_up.cpp).
class UILevelUp : public UIBase {
public:
    explicit UILevelUp(Manager* manager);  // 0x71007e03c0
    ~UILevelUp() override;                 // 0x71007e0570

    const UIType* getType() override;  // 0x71007e3a80
    void entry() override;    // 0x71007e05b8
    void release() override;  // 0x71007e0c14
    void update() override;   // 0x71007e0cbc
    void draw() override;     // 0x71007e15f8
    void show() override;     // 0x71007e1b5c
    void hide() override;     // 0x71007e1b60
    // Slot 14 (0x71007e358c): once the layouts are loaded, finds the stage's panels and hides
    // everything.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // Moves the cursor to the HP, FP or BP object (0x71007e27c8, 0x71007e2a24, 0x71007e2d3c).
    void selectHP();
    void selectFP();
    void selectBP();

    // The fade of the level-up screen's entry closing and opening: started on the native's
    // first call (0x71007e1ca8, 0x71007e1ecc), then waited for (0x71007e33cc, 0x71007e34ac).
    // Names invented after the natives _fade_entry_close and _fade_entry_open.
    void startEntryClose();
    void startEntryOpen();
    bool isEntryCloseEnd();
    bool isEntryOpenEnd();
    // Moves the selection between the three stat objects (0x71007e2fa0; _lvup_object_select_move).
    void startSelectMove();

    // One of the three stat objects (HP, FP, BP) the level-up screen offers: its block
    // (Result_LvUp_Unit) and the stage's panel (lvup_panel_*).
    // As FlyStar above: a defaulted constructor and no pad members, so the constructor sets each
    // object's members itself (m_SelectObjects{}): the memset of the texts then moves below the next object's first stores.
    struct SelectObject {
        SelectObject() = default;
        UILayer* m_Layer = nullptr;  // 0x0
        // FAKE: storage instead of the handle (util::Unowned): main's ~UILevelUp is only a tail
        // call to ~UIBase, with no vtable store and no destruction of the handles.
        util::Unowned<mobj::MobjHandle> m_Panel;  // 0x8
        math::Vec3 m_Position = math::Vec3();  // 0x30
        math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);  // 0x40
        // FIXME: the constructor zeroes these 16 bytes; not read anywhere known.
        u64 field_50 = 0;
        u64 field_58 = 0;
        // LEVEL_UP_OBJECT_STATE_*
        s32 m_State = LEVEL_UP_OBJECT_STATE_NONE;  // 0x60
        // The value now and after the level up.
        s32 m_Value = 0;      // 0x64
        s32 m_NextValue = 0;  // 0x68
        f32 m_Time = 0.0f;    // 0x6c
        // The bounce of the decided object and the scale it grows by.
        f32 m_Bounce = 0.0f;     // 0x70
        f32 m_ScaleRate = 1.0f;  // 0x74
        bool m_Visible = true;   // 0x78
        char16_t m_ValueText[0x100] = {};      // 0x7a
        char16_t m_NextValueText[0x100] = {};  // 0x27a
    };

    UILayer* m_Layout;  // 0x1f0: Result_LvUp_Layout
    UILayer* m_Trans;   // 0x1f8: Result_LvUp_Trans, the "level up" caption
    SelectObject m_SelectObjects[LEVEL_UP_SELECT_MAX];  // 0x200
    // The object selected (LEVEL_UP_SELECT_*).
    u32 m_SelectIndex;  // 0xf80
    u8 pad_f84[0xf88 - 0xf84];
    // The stage's lights over the objects (lvup_light_select_*).
    // FAKE: storage instead of the handles, as m_Panel.
    util::Unowned<mobj::MobjHandle> m_Lights[LEVEL_UP_SELECT_MAX];  // 0xf88
    // LEVEL_UP_STATE_*
    s32 m_State;  // 0xfe8
};
static_assert(sizeof(UILevelUp) == 0xff0, "UILevelUp layout");
static_assert(offsetof(UILevelUp, m_Layout) == 0x1f0, "UILevelUp layout");
static_assert(offsetof(UILevelUp, m_State) == 0xfe8, "UILevelUp layout");
static_assert(sizeof(UILevelUp::SelectObject) == 0x480, "UILevelUp::SelectObject layout");
static_assert(offsetof(UILevelUp::SelectObject, m_State) == 0x60, "UILevelUp::SelectObject layout");
static_assert(offsetof(UILevelUp::SelectObject, m_NextValueText) == 0x27a, "UILevelUp::SelectObject layout");

// UILevelUp::m_State: hidden, the curtain closing, the objects shown.
const s32 LEVEL_UP_STATE_NONE = 0;
const s32 LEVEL_UP_STATE_CLOSE = 1;
const s32 LEVEL_UP_STATE_SELECT = 2;

// Defined in wld/btl/ui/ui_monosiri_view.h.
class UIMonosiriView;

// RTTI wld::btl::ui::UIElementAP (vtable 0x7100ee32f8; src/wld/btl/ui/ui_element_ap.cpp).
class UIElementAP : public UIBase {
public:
    using UIBase::UIBase;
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

    // One star flying from an audience member to the star power gauge.
    struct Star {
        u32 m_Active;
        s32 m_State;  // ELEMENT_AP_STAR_*
        u8 pad_8[0x10 - 0x8];
        math::Vec3 m_Position;  // 0x10
        math::Vec3 m_Speed;     // 0x20
        math::Vec3 m_From;      // 0x30
        math::Vec3 m_To;        // 0x40
        math::Vec3 m_Scale;     // 0x50
        f32 m_Time;             // 0x60
        f32 m_Duration;
        f32 m_Radius;
        f32 m_RadiusStart;
        f32 m_Angle;            // 0x70
        f32 m_AngleSpeed;
        u8 m_Alpha;             // 0x78
        u8 pad_79[0x80 - 0x79];
        util::Unowned<effect::EffectHandle> m_Effect;  // 0x80
        s32 m_Ap;               // 0xa0
        u8 pad_a4[0xb0 - 0xa4];
    };


    Star m_Stars[100];             // 0x1f0
    math::Vec3 m_Target;           // 0x46b0
    snd::VoiceHandle m_StarGetSe;  // 0x46c0
    snd::VoiceHandle m_VortexSe;   // 0x46d0
    s32 m_LastAp;                  // 0x46e0
    s32 m_State = 0;               // 0x46e4
};
static_assert(sizeof(UIElementAP) == 0x46f0, "UIElementAP layout");
static_assert(offsetof(UIElementAP, m_Stars) == 0x1f0, "UIElementAP layout");
static_assert(offsetof(UIElementAP, m_State) == 0x46e4, "UIElementAP layout");
static_assert(sizeof(UIElementAP::Star) == 0xb0, "UIElementAP::Star layout");
static_assert(offsetof(UIElementAP::Star, m_Time) == 0x60, "UIElementAP::Star layout");
static_assert(offsetof(UIElementAP::Star, m_Ap) == 0xa0, "UIElementAP::Star layout");

// The explanation window of the action commands (RTTI wld::btl::ui::UIHelpAC, vtable
// 0x7100ee31b8; src/wld/btl/ui/ui_help_ac.cpp).
class UIHelpAC : public UIBase {
public:
    using UIBase::UIBase;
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
    // Opens the window (0x71007edb38; BattleAcHelpMain).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Layout = nullptr;   // 0x1f0: Command_Layout
    UILayer* m_Explain = nullptr;  // 0x1f8: Command_Explain
    // Counts down while the window is open; it closes once this has run out.
    f32 m_Timer = 0.0f;  // 0x200
    // HELP_AC_STATE_*
    s32 m_State = 0;  // 0x204
};
static_assert(sizeof(UIHelpAC) == 0x210, "UIHelpAC layout");
static_assert(offsetof(UIHelpAC, m_Layout) == 0x1f0, "UIHelpAC layout");
static_assert(offsetof(UIHelpAC, m_State) == 0x204, "UIHelpAC layout");

// UIHelpAC::m_State: off, shown, shown until m_Timer runs out, closing.
const s32 HELP_AC_STATE_NONE = 0;
const s32 HELP_AC_STATE_SHOWN = 1;
const s32 HELP_AC_STATE_TIMED = 2;
const s32 HELP_AC_STATE_END = 3;

// The action command texts (RTTI wld::btl::ui::UIAC, vtable 0x7100ee3438; src/wld/btl/ui/uiac.cpp).
class UIAC : public UIBase {
public:
    // The kinds of text (UIAC::Text::m_Kind; showSuccess's `type` maps to them): the attack's
    // grades, the guards, the acrobatics, the lucky dodge, and none.
    enum TextKind {
        AC_TEXT_ATTACK_0 = 0,  // Txt_AttackJudge_7 .. _5: kinds 0 to 6
        AC_TEXT_GUARD = 7,
        AC_TEXT_SUPER_GUARD = 8,
        AC_TEXT_GUARD_MISS = 9,
        AC_TEXT_SUPER_GUARD_MISS = 10,
        AC_TEXT_ACROBAT = 11,
        AC_TEXT_LUCKY = 12,
        AC_TEXT_NONE = 13,
    };
    // The steps of a text: off, coming in, shown, going out.
    enum TextStep {
        AC_TEXT_STEP_NONE = 0,
        AC_TEXT_STEP_IN = 1,
        AC_TEXT_STEP_SHOWN = 2,
        AC_TEXT_STEP_OUT = 3,
    };
    // The texts: 25 attack grades, 4 guards, the acrobatics and 4 lucky dodges.
    static const s32 AC_TEXT_MAX = 34;
    static const s32 AC_ATTACK_TEXT_NUM = 25;
    static const s32 AC_GUARD_TEXT_FIRST = 25;
    static const s32 AC_ACROBAT_TEXT = 29;
    static const s32 AC_LUCKY_TEXT_FIRST = 30;

    // One text (layout "prize").
    struct Text {
        UILayer* m_Layer = nullptr;      // 0x0
        s32 m_Step = AC_TEXT_STEP_NONE;  // 0x8
        f32 m_Timer = 0.0f;              // 0xc: how long it stays shown
        const char* m_Message = nullptr;  // 0x10: the message id of its text
        s32 m_Kind = AC_TEXT_NONE;       // 0x18
        // When it was taken (g_ACTextSerial): the oldest is reused when none is free.
        u32 m_Serial = 0;  // 0x1c
    };

    // 0x71007fe49c
    explicit UIAC(Manager* manager);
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

    // Shows the success text of kind `type` (0 to 12) at (x, y, z) (0x71007ff454; the btl::ac
    // native SuccessEffect).
    void showSuccess(s32 type, f32 x, f32 y, f32 z);
    // A free attack grade text, or the oldest one, hidden again (0x7100800340); null when none.
    Text* getAttackText();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    Text m_Texts[AC_TEXT_MAX];  // 0x1f0
    // The depth of the next attack grade text (20 to 50, so the newest is in front).
    f32 m_TextDepth = 0.0f;  // 0x630
    u8 pad_634[0x638 - 0x634];
    UILayer* m_AcrobatHint = nullptr;  // 0x638: Acrobat_Icon
    // Set: the next success also adds NOZZLE_RUN_ENEMY_ADD_RATE to the audience.
    bool m_AddAudience = false;  // 0x640
    u8 pad_641[0x644 - 0x641];
    // 1 once setup() has run.
    s32 m_State = 0;  // 0x644
};
static_assert(sizeof(UIAC) == 0x650, "UIAC layout");
static_assert(offsetof(UIAC, m_Texts) == 0x1f0, "UIAC layout");
static_assert(offsetof(UIAC, m_State) == 0x644, "UIAC layout");
static_assert(sizeof(UIAC::Text) == 0x20, "UIAC::Text layout");
static_assert(offsetof(UIAC::Text, m_Serial) == 0x1c, "UIAC::Text layout");

// The effects UIACEffect keeps.
const s32 AC_EFFECT_MAX = 5;
// UIACEffect::Effect::m_Kind of a free effect, and its m_State: in, looping, out.
const s32 AC_EFFECT_KIND_NONE = 5;
const s32 AC_EFFECT_STATE_NONE = 0;
const s32 AC_EFFECT_STATE_IN = 1;
const s32 AC_EFFECT_STATE_LOOP = 2;
const s32 AC_EFFECT_STATE_OUT = 3;

// The effects of the action commands (RTTI wld::btl::ui::UIACEffect, vtable 0x7100ee45b8;
// src/wld/btl/ui/uiac_effect.cpp).
class UIACEffect : public UIBase {
public:
    using UIBase::UIBase;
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

    // Plays the input effect of kind `type` (0 to 6) (0x710083c584; the btl::ac native
    // InputSuccessEffect).
    void playInput(s32 type);

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // One effect (Effect_AC).
    struct Effect {
        UILayer* m_Layer = nullptr;
        // AC_EFFECT_STATE_*
        s32 m_State = 0;  // 0x08
        // The frames the loop runs before it ends.
        f32 m_Timer = 0.0f;  // 0x0c
        // The kind of input shown (0 to 4); AC_EFFECT_KIND_NONE when free.
        s32 m_Kind = AC_EFFECT_KIND_NONE;   // 0x10
        u8 pad_14[0x18 - 0x14];
    };

    Effect m_Effects[AC_EFFECT_MAX];  // 0x1f0
    // 20 less the effects showing when the last one started (not read again here).
    f32 m_Depth = 0.0f;  // 0x268
    // 1 once setup() has run.
    s32 m_State = 0;  // 0x26c
};
static_assert(sizeof(UIACEffect) == 0x270, "UIACEffect layout");
static_assert(offsetof(UIACEffect, m_Effects) == 0x1f0, "UIACEffect layout");
static_assert(offsetof(UIACEffect, m_State) == 0x26c, "UIACEffect layout");
static_assert(sizeof(UIACEffect::Effect) == 0x18, "UIACEffect::Effect layout");
static_assert(offsetof(UIACEffect::Effect, m_Kind) == 0x10, "UIACEffect::Effect layout");

// The timing tutor's mark over a unit (Acrobat_Icon; RTTI wld::btl::ui::UIAcrobat;
// src/wld/btl/ui/ui_acrobat.cpp).
class UIAcrobat : public UIBase {
public:
    using UIBase::UIBase;
    ~UIAcrobat() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layout is loaded, hides it and opens the mark.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Icon = nullptr;  // 0x1f0: Acrobat_Icon
    // ACROBAT_UI_STATE_*
    s32 m_State = 0;  // 0x1f8
    // The timing tutor's mark: shown this frame, at this battle position (BattleAcrobatMain).
    bool m_Show = false;  // 0x1fc
    u8 pad_1fd[0x200 - 0x1fd];
    math::Vec3 m_MarkPosition = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x200
};
static_assert(sizeof(UIAcrobat) == 0x210, "UIAcrobat layout");
static_assert(offsetof(UIAcrobat, m_Icon) == 0x1f0, "UIAcrobat layout");
static_assert(offsetof(UIAcrobat, m_MarkPosition) == 0x200, "UIAcrobat layout");

// UIAcrobat::m_State: loading, open.
const s32 ACROBAT_UI_STATE_NONE = 0;
const s32 ACROBAT_UI_STATE_OPEN = 1;

// The window that shows the battle's button assignment (RTTI wld::btl::ui::UIKeyAssign, vtable
// 0x7100ee4030; src/wld/btl/ui/ui_key_assign.cpp).
class UIKeyAssign : public UIBase {
public:
    using UIBase::UIBase;
    ~UIKeyAssign() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    // Writes the assignment text of m_Page while the window is up.
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: once the layout is loaded, creates its locator and hides it.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    UILayer* m_Layout = nullptr;  // 0x1f0: Command_Layout
    // KEY_ASSIGN_STATE_*
    s32 m_State = 0;  // 0x1f8
    // 0: the first assignment text (with or without Tattle), else the second.
    s32 m_Page = 1;  // 0x1fc
};
static_assert(sizeof(UIKeyAssign) == 0x200, "UIKeyAssign layout");
static_assert(offsetof(UIKeyAssign, m_Layout) == 0x1f0, "UIKeyAssign layout");
static_assert(offsetof(UIKeyAssign, m_Page) == 0x1fc, "UIKeyAssign layout");

// UIKeyAssign::m_State: off, shown, closing.
const s32 KEY_ASSIGN_STATE_NONE = 0;
const s32 KEY_ASSIGN_STATE_SHOWN = 1;
const s32 KEY_ASSIGN_STATE_END = 2;

// Defined in wld/btl/ui/ui_guard.h.
class UIGuard;

// The audience window of the command menu (vtable 0x7100ee2b00; src/wld/btl/ui/ui_audience.cpp).
class UIAudience : public UIBase {
public:
    using UIBase::UIBase;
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

    bool m_WindowVisible = false;
    u8 pad_1f1[0x1f4 - 0x1f1];
    // Cleared by entry (meaning not traced).
    s32 m_Work = 0;  // 0x1f4
    u8 pad_1f8[0x200 - 0x1f8];
    math::Vec3 m_Offset = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x200: zero from entry
    // The frames the window has slid in (0 to 15) and the audience count it shows, which
    // follows the audience's by a tenth of the difference each frame.
    f32 m_WindowTime = 0.0f;  // 0x210
    f32 m_ShownNum = 0.0f;    // 0x214
    u8 pad_218[0x220 - 0x218];
    // The window's layout (Command_Layout), whose channel 1 plays the glow around the window
    // (Command_Layout_Audience_Glow).
    UIModel* m_Glow = nullptr;  // 0x220
    // The count's text and its thickness.
    char16_t m_NumText[0x100] = {};       // 0x228
    char16_t m_NumThickText[0x100] = {};  // 0x428
    // 1 once setup() has run.
    s32 m_State = 0;  // 0x628
};
static_assert(sizeof(UIAudience) == 0x630, "UIAudience layout");
static_assert(offsetof(UIAudience, m_Work) == 0x1f4, "UIAudience layout");
static_assert(offsetof(UIAudience, m_State) == 0x628, "UIAudience layout");

// The break slot (vtable 0x7100ee0b90).
class UIBreakSlot : public UIBase {
public:
    // One layer of the slot and where it is drawn.
    struct Part {
        UILayer* m_Layer;    // 0x0
        math::Vec3 m_Pos;    // 0x10
        math::Vec3 m_Scale;  // 0x20: (1, 1, 1) from the constructor
    };
    static const s32 MINISLOT_NUM = 9;
    static const s32 ICON_NUM = 9;

    explicit UIBreakSlot(Manager* manager);  // 0x7100795600
    ~UIBreakSlot() override;                 // 0x71007956f8 (deleting 0x71007956fc)
    const UIType* getType() override;        // 0x71007996c8
    void entry() override;                   // 0x7100795740
    void release() override;                 // 0x7100797234
    void update() override;                  // 0x7100797330
    void draw() override;                    // 0x7100797fd8
    void show() override;                    // 0x710079906c
    void hide() override;                    // 0x7100799080
    // Slot 14: once the layouts are loaded, hides the locators and the parts (0x71007991dc).
    virtual void setup();

    // The BINGO of the slot: its animations and the effect script of the reels' item (the
    // poisonous mushroom's for BREAKSLOT_ITEM_KIND_DOKU_KINOKO; 0x7100794190).
    void startBingo();
    // The slot closes without a BINGO (0x7100794310).
    void startMiss();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // FIXME: m_Slot was declared a UIModel; the object is a UILayer ("base_slot", Slot_Layout).
    UILayer* m_Layout;    // 0x1f0: "Command_Layout" (the mini slots and the audience number)
    UILayer* m_Slot;      // 0x1f8: "base_slot" (Slot_Layout)
    Part m_MiniSlots[MINISLOT_NUM];  // 0x200: the mini slots of the audience counter ("minislot")
    Part m_Icons[ICON_NUM];          // 0x3b0: the icons of the big slot's reels ("slot")
    UILayer* m_Key;      // 0x560: "button" (AC_Parts_Key)
    UILayer* m_KeyBase;  // 0x568: "buttonBase" (AC_Key_Base)
    bool m_SetupDone;    // 0x570
    // 0 until set up, 1 once set up, 2 while the reels spin (BattleBreakSlot_Main).
    s32 m_State;  // 0x574
};
static_assert(sizeof(UIBreakSlot) == 0x580, "UIBreakSlot layout");
static_assert(offsetof(UIBreakSlot, m_Layout) == 0x1f0, "UIBreakSlot layout");
static_assert(offsetof(UIBreakSlot, m_State) == 0x574, "UIBreakSlot layout");
static_assert(sizeof(UIBreakSlot::Part) == 0x30, "UIBreakSlot::Part layout");
static_assert(offsetof(UIBreakSlot::Part, m_Scale) == 0x20, "UIBreakSlot::Part layout");

// The Glitz Pit's battle UI (getUI 0x71006a8ba8, vtable 0x7100f079d0; src/wld/btl/ui/ui_arena.cpp).
class UIArena : public UIBase {
public:
    using UIBase::UIBase;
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
    // Opens the window with the match's condition that the turn's start wrote in the manager's
    // work ARENA_WORK (0x7100abcb9c; CommandWork::seqTurn calls it).
    void start();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // 1 once setup() has run.
    s32 m_State = 0;  // 0x1f0
    u8 pad_1f4[0x1f8 - 0x1f4];
    // One group in the original (main forms the group's address 0x1f8 once and stores m_Skipped
    // at +0x14 from it in start()).
    struct {
        UILayer* m_Window = nullptr;  // 0x1f8: Wdw_Arena
        UILayer* m_Check = nullptr;   // 0x200: AC_Parts_Check
        // ARENA_WINDOW_*
        s32 m_WindowState = 0;  // 0x208
        // A or B was pressed while the condition's message is up.
        bool m_Skipped = false;  // 0x20c
    };
    // How the condition stands (0: open, 1 broken, 2 loosely kept, 4 or 6 kept; bit 2 shows
    // the success).
    s32 m_RuleResult = 0;  // 0x210
    // Shown with the status window (btl::ui::StatusWindowOn, StatusWindowOff).
    bool m_Visible = true;
};
static_assert(sizeof(UIArena) == 0x220, "UIArena layout");
static_assert(offsetof(UIArena, m_State) == 0x1f0, "UIArena layout");
static_assert(offsetof(UIArena, m_RuleResult) == 0x210, "UIArena layout");

// UIArena::m_WindowState: closed, showing the condition's message, standing with the condition's
// state, closing.
const s32 ARENA_WINDOW_NONE = 0;
const s32 ARENA_WINDOW_MESSAGE = 1;
const s32 ARENA_WINDOW_STAND = 2;
const s32 ARENA_WINDOW_END = 3;

// One enemy's HP gauge (UIEnemyHP::m_Gauges).
struct UIEnemyHPGauge {
    // FAKE: passes m_Text's address to a second constructor, so that main's order comes out: the address is formed
    // before m_Position is stored.
    UIEnemyHPGauge() : UIEnemyHPGauge(m_Text) {}
    explicit UIEnemyHPGauge(char16_t* text) {
        for (s32 i = 0; i < 0x100; i++) {
            text[i] = 0;
        }
        m_UnitId = -1;
        m_Active = false;
    }

    UILayer* m_Model = nullptr;  // Gauge_EnemyHP
    math::Vec3 m_Position = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x10: zero from the constructor
    math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x20: one from the constructor
    // The HP number's text.
    char16_t m_Text[0x100];  // 0x30
    // FIXME: the HP the text was written for (draw writes it again when the unit's differs, or
    // while m_Active is clear); UIEnemyHP::entry sets -1 and false.
    s32 m_UnitId;   // 0x230
    bool m_Active;  // 0x234
};
static_assert(sizeof(UIEnemyHPGauge) == 0x240, "UIEnemyHPGauge size");

const s32 ENEMY_HP_GAUGE_MAX = 16;

// The HP gauges of the enemies (vtable 0x7100ee2a60; src/wld/btl/ui/ui_enemy_hp.cpp).
class UIEnemyHP : public UIBase {
public:
    explicit UIEnemyHP(Manager* manager);  // 0x71007d99b0
    ~UIEnemyHP() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    // Slot 7 (0x71007db2f0): places a gauge over each enemy that shows its HP.
    void draw() override;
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
// UIDamage::Number::m_Kind: HP lost (stars), FP lost (flowers), HP and FP healed.
const s32 DAMAGE_NUMBER_KIND_NONE = 0;
const s32 DAMAGE_NUMBER_KIND_DAMAGE_HP = 1;
const s32 DAMAGE_NUMBER_KIND_DAMAGE_FP = 2;
const s32 DAMAGE_NUMBER_KIND_HEAL_HP = 4;
const s32 DAMAGE_NUMBER_KIND_HEAL_FP = 5;

// The numbers that rise from a unit (vtable 0x7100ee4658; src/wld/btl/ui/ui_damage.cpp).
class UIDamage : public UIBase {
public:
    // In ui_damage.cpp: Manager::createUIs() (0x71006a605c) has it inlined at the link only, with
    // the loop over the numbers kept.
    explicit UIDamage(Manager* manager);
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
        // DAMAGE_NUMBER_KIND_*: 0 while free.
        s32 m_Kind = 0;                 // 0x00
        UILayer* m_Damage = nullptr;    // 0x08: Eff_Damage
        UILayer* m_Recovery = nullptr;  // 0x10: Eff_Recovery
        // Where the number rises from, in the battle's world.
        math::Vec3 m_Position = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x20
        s32 m_Value = 0;              // 0x30
        // The number's text, expanded by UILayer::setText (0x100 units).
        char16_t m_Text[0x100] = {};  // 0x34
    };

    // The first free number, after moving the depth of the shown ones on (0x710083da34).
    Number* getFreeNumber();
    // Shows `num` FP lost (0x710083ded4).
    void damageFP(f32 x, f32 y, f32 z, s32 num, bool isPlayer);

    // `= {}`: main sets each number's members in this class's constructor.
    Number m_Numbers[DAMAGE_NUMBER_MAX] = {};  // 0x1f0
    // The depth the next number is drawn at (50 to 80).
    f32 m_Depth = 0.0f;  // 0x49f0
    // 1 once setup() has run.
    s32 m_State = 0;  // 0x49f4
};
static_assert(sizeof(UIDamage) == 0x4a00, "UIDamage layout");
static_assert(offsetof(UIDamage, m_Numbers) == 0x1f0, "UIDamage layout");
static_assert(offsetof(UIDamage, m_State) == 0x49f4, "UIDamage layout");
static_assert(sizeof(UIDamage::Number) == 0x240, "UIDamage::Number layout");
static_assert(offsetof(UIDamage::Number, m_Text) == 0x34, "UIDamage::Number layout");

// The button the audience attack shows (vtable 0x7100ee5038; src/wld/btl/ui/ui_audience_attack.cpp).
class UIAudienceAttack : public UIBase {
public:
    using UIBase::UIBase;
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

    UILayer* m_Button = nullptr;  // 0x1f0: Action_XY
    // 0: off, 1: started by AudienceAttackButtonStart, 3: ended.
    s32 m_State = 0;
};
static_assert(sizeof(UIAudienceAttack) == 0x200, "UIAudienceAttack layout");
static_assert(offsetof(UIAudienceAttack, m_Button) == 0x1f0, "UIAudienceAttack layout");

// The buttons of the ring.
const s32 RING_COMMAND_BUTTON_MAX = 5;

// The ring of commands (vtable 0x7100ee2878; src/wld/btl/ui/ui_ring_command.cpp).
class UIRingCommand : public UIBase {
public:
    using UIBase::UIBase;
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
    // Opens the ring of `items` with the cursor `cursor` (0x71007cd380; not named in main).
    void open(CommandCursor* cursor, CommandRingItem* items, s32 mode);
    // The frames of the ring while it opens and turns (0x71007cd9c4) and while it closes
    // (0x71007cec54; names invented).
    void updateOpen();
    void updateClose();
    // Brings the buttons back in after a list of the ring closed (0x71007cf438; name invented).
    void reopen();
    // Closes the ring like end, leaving the HP balloons and their sounds (0x71007cf7c0), and
    // hides those (0x71007cf914; names invented).
    void endKeepPinch(s32 mode, s32 wait);
    void hidePinch();
    // The center of the ring on the screen, at Mario or the partner as the battle moves
    // (0x71007cfcf0; name invented).
    void getRingCenter(math::Vec3* center);

    // One button of the ring (0x240 bytes).
    struct Button {
        UILayer* m_Layer = nullptr;  // Btn_Main
        math::Vec3 m_Position = math::Vec3(0.0f, 0.0f, 0.0f);  // 0x10
        math::Vec3 m_Scale = math::Vec3(1.0f, 1.0f, 1.0f);     // 0x20
        // How far back on the ring the button is, 0 (front) to 1 (back).
        f32 m_Depth = 0.0f;  // 0x30
        char16_t m_Text[0x100] = {};  // 0x34
        // The button's texts are written (draw writes them once).
        bool m_TextSet = false;  // 0x234
    };

    UILayer* m_Layout = nullptr;  // 0x1f0: Command_Layout
    u8 pad_1f8[0x200 - 0x1f8];
    Button m_Buttons[RING_COMMAND_BUTTON_MAX] = {};  // 0x200
    UILayer* m_ChangeButton = nullptr;  // 0xd40: Action_XY
    // The HP balloons of Mario and the partner (Balloon_CautionHP).
    UILayer* m_PinchPanel = nullptr;       // 0xd48
    UILayer* m_PartyPinchPanel = nullptr;  // 0xd50
    // Their texts are written (HP1, HP5; Mario's, then the partner's).
    bool m_PinchTextSet[4] = {};  // 0xd58
    u8 pad_d5c[0xd60 - 0xd5c];
    // The loops of the pinch (HP up to 5) and the danger (HP 1).
    snd::VoiceHandle m_PinchSe;   // 0xd60
    snd::VoiceHandle m_DangerSe;  // 0xd70
    // RING_COMMAND_STATE_*
    s32 m_State = 0;  // 0xd80
    u8 pad_d84[0xd88 - 0xd84];
    // The ring's work block (0xd88-0xe28): one nested struct in main (open's slot address is formed as
    // +0xd88, then +0x78).
    struct {
        CommandCursor* m_Cursor = nullptr;      // 0xd88
        CommandRingItem* m_Items = nullptr;     // 0xd90
        u8 pad_d98[0xda0 - 0xd98] = {};
        // RING_COMMAND_OPEN_*: the step of updateOpen.
        s32 m_OpenState = 0;  // 0xda0
        u8 pad_da4[0xda8 - 0xda4] = {};
        // The cursor's entry when the ring last settled.
        s32 m_PrevIndex = 0;  // 0xda8
        // Set once a button has gone far enough for the cursor to move on.
        s32 m_Moved = 0;  // 0xdac
        // Each button's RING_BUTTON_FLAG_*, RING_BUTTON_STATE_*, frames in the state, place on the
        // ring and place before the turn.
        u32 m_ButtonFlags[RING_COMMAND_BUTTON_MAX] = {};  // 0xdb0
        s32 m_ButtonState[RING_COMMAND_BUTTON_MAX] = {};  // 0xdc4
        f32 m_ButtonTimer[RING_COMMAND_BUTTON_MAX] = {};  // 0xdd8
        u8 pad_dec[0xe00 - 0xdec] = {};
        s32 m_ButtonSlot[RING_COMMAND_BUTTON_MAX] = {};      // 0xe00
        s32 m_ButtonPrevSlot[RING_COMMAND_BUTTON_MAX] = {};  // 0xe14
    };
    u8 pad_e28[0xeab - 0xe28] = {};
    u8 pad_eab[1];
    s32 m_Unused = 0;  // 0xeac: cleared by entry
    // The shift of the ring while the battle stands in the audience area, and whether it is
    // taken.
    math::Vec3 m_CenterShift = math::Vec3(0.0f, 0.0f, 0.0f);  // 0xeb0
    bool m_CenterShiftSet = false;     // 0xec0
};
static_assert(sizeof(UIRingCommand) == 0xed0, "UIRingCommand layout");
static_assert(offsetof(UIRingCommand, m_Layout) == 0x1f0, "UIRingCommand layout");
static_assert(offsetof(UIRingCommand, m_DangerSe) == 0xd70, "UIRingCommand layout");
static_assert(offsetof(UIRingCommand, m_ButtonState) == 0xdc4, "UIRingCommand layout");
static_assert(offsetof(UIRingCommand, m_CenterShiftSet) == 0xec0, "UIRingCommand layout");
static_assert(sizeof(UIRingCommand::Button) == 0x240, "UIRingCommand::Button layout");
static_assert(offsetof(UIRingCommand::Button, m_TextSet) == 0x234, "UIRingCommand::Button layout");

// UIRingCommand::m_State: off, opening and open, closing, ended.
// BattleWork::m_BattleFlags2: the HP balloons stay hidden (meaning not traced further).
const u32 BATTLEFLAG2_HIDE_PINCH = 0x80000;

const s32 RING_COMMAND_STATE_NONE = 0;
const s32 RING_COMMAND_STATE_OPEN = 1;
const s32 RING_COMMAND_STATE_CLOSE = 2;
const s32 RING_COMMAND_STATE_END = 3;
// UIRingCommand::m_OpenState: the buttons come in, the ring stands, it turns, it comes back.
const s32 RING_COMMAND_OPEN_IN = 0;
const s32 RING_COMMAND_OPEN_STAND = 1;
const s32 RING_COMMAND_OPEN_TURN = 2;
const s32 RING_COMMAND_OPEN_BACK = 10;
// UIRingCommand::m_ButtonFlags: drawn, in front.
const u32 RING_BUTTON_FLAG_DRAW = 1;
const u32 RING_BUTTON_FLAG_FRONT = 2;
// UIRingCommand::m_ButtonState (meanings from updateOpen and updateClose).
const s32 RING_BUTTON_STATE_WAIT = 0;    // waits its delay, then comes in
const s32 RING_BUTTON_STATE_IN = 1;      // turns to its place
const s32 RING_BUTTON_STATE_LEAVE = 2;   // flies to the moved locator
const s32 RING_BUTTON_STATE_PLACED = 3;  // at its place
const s32 RING_BUTTON_STATE_LEFT = 4;    // turns one place left
const s32 RING_BUTTON_STATE_RIGHT = 5;   // turns one place right
const s32 RING_BUTTON_STATE_BACK = 10;   // back from the moved locator
const s32 RING_BUTTON_STATE_GROW = 11;   // grows back at its place

// The break slot's state bits (OnBreakSlotFlag, BATTLE_BREAKSLOT_FLAG_*; 0x7100ee0970) and the
// turn the slot breaks in (0x7100ee0980). Defined in a unit not decompiled yet and reached
// directly.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) s32 g_BreakSlotFlags;
extern __attribute__((visibility("hidden"))) s32 g_BreakSlotBreakTurn;
// Whether the bingo of the break slot is in (IsBingoIn; 0x7100ee0b80).
extern __attribute__((visibility("hidden"))) bool g_BreakSlotBingoIn;

// The scale from battle positions to the UI's display positions (0x7100ece6c8).
extern f32 g_DispScale;

// The object that runs the UI the battle scripts create (EntryUIModel2D ...).
class UIScript : public UIBase {
public:
    using UIBase::UIBase;
    ~UIScript() override;

    const UIType* getType() override;
    void entry() override;
    void release() override;
    void update() override;
    void draw() override;
    void show() override;
    void hide() override;
    // Slot 14: shows the object and readies it.
    virtual void setup();

    static const UIType* GetStaticType() {
        static UIType s_Type(UIBase::GetStaticType());
        return &s_Type;
    }

    // 0 until setup() has run, then 1.
    s32 m_State = 0;  // 0x1f0
};
static_assert(sizeof(UIScript) == 0x200, "UIScript layout");
static_assert(offsetof(UIScript, m_State) == 0x1f0, "UIScript layout");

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
    // Room for the objects, the work cleared (0x71006a4e38).
    Manager();
    virtual ~Manager();  // 0x71006a5078
    // Creates the objects (0x71006a577c).
    void createUIs();
    // Releases every object (0x71006a7a2c).
    void release();

    // Deletes the UI objects (0x71006a512c).
    void deleteUIs();
    // Whether the objects that load something have finished (0x71006a8da8).
    bool isReady();
    // The UI's frame: the entry sequence and the objects' updates (0x71006a8e90; the battle's
    // Update and BattleWork::main call it, not decompiled yet).
    void update();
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
    u8 pad_21[0x28 - 0x21];
    // A value of the battle's work with its type tag (wld::btl::unit::UNITWORK_*).
    struct WorkValue {
        s32 m_Type;
        s64 m_Value;
    };
    // The announcement of each message window (MESSAGE_EXPLAIN_MAX of them; the btl::ui
    // AnnounceMessage natives fill one and UIMessage::announce opens it): where it is shown,
    // the window, the message's arguments (UNITWORK_INT or UNITWORK_STRING), the message, the
    // frames left it stays, the frames it was given and the frames before it opens. clearWork()
    // resets it.
    struct Work {
        union {
            u64 m_Id;  // 0x000
            struct {
                s16 m_X;
                s16 m_Y;
                s32 m_Window;
            } m_Place;
        };
        WorkValue m_Values[4];         // 0x008
        // The message and its frames (cleared together, with the last value, by clearWork).
        char m_Text[0x100];            // 0x048
        f32 m_Frames;                  // 0x148
        f32 m_FramesTotal;             // 0x14c
        f32 m_Delay;                   // 0x150
        u8 m_Data2[0x200];             // 0x154: cleared by the constructor
        u8 pad_354[0x358 - 0x354];
    };
    static const s32 WORK_COUNT = 9;
    Work m_Works[WORK_COUNT];  // 0x28
    // The step of the entry sequence update() runs (-1: none) and its state (0: enter the
    // step's object, 1: wait until it is ready).
    s32 m_EntryStep;   // 0x1e40
    s32 m_EntryState;  // 0x1e44
};
static_assert(sizeof(Manager) == 0x1e48, "Manager layout");
static_assert(offsetof(Manager, m_EntryState) == 0x1e44, "Manager layout");
static_assert(sizeof(Manager::Work) == 0x358, "Manager::Work layout");
static_assert(offsetof(Manager::Work, m_Data2) == 0x154, "Manager::Work layout");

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
class UICaption;
template <>
UICaption* Manager::getUI<UICaption>();  // 0x7100445ddc (in the battle's own file)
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
// The display of UI_INDEX_UP_DOWN: the up and down marks of the status changes, over the units
// they happen to. Only what its functions read so far is mapped.
class UIUpDown : public UIBase {
public:
    // One mark (0x30 bytes).
    struct Mark {
        UILayer* m_Layer = nullptr;
        // 1 while the mark's animation plays; update() hides the layer once it has looped.
        s32 m_State = 0;
        u8 pad_c[0x10 - 0xc];
        // The label of the number the mark shows (its text is set in draw()).
        const char* m_Label = nullptr;  // 0x10
        // At most 3 while the mark is in use (0 and 2 attack, 1 and 3 defence); 4 once it is done.
        s32 m_Kind = 4;
        s32 m_Value = 0;  // 0x1c: the number shown
        // The battle position the mark is over.
        math::Vec3 m_Pos = math::Vec3(0.0f, 0.0f, 0.0f);
    };
    static const s32 MARK_NUM = 30;
    // The first MARK_UP_NUM marks are up marks, the rest down marks.
    static const s32 MARK_UP_NUM = 15;

    explicit UIUpDown(Manager* manager);  // 0x710086c094
    ~UIUpDown() override;
    // Starts a free mark of `kind` showing `value` over `pos` (0x710086cc28; the GameCube
    // game's effUpdownEntry).
    void entryMark(s32 kind, s32 value, math::Vec3 pos);
    // FAKE: LTO ArgumentPromotion passes `math::Vec3` as three scalars (s0, s1, s2) in main; the
    // scalar overload does the same.
    void entryMark(s32 kind, s32 value, f32 x, f32 y, f32 z);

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

    Mark m_Marks[MARK_NUM];  // 0x1f0
    // The text draw() builds a mark's number in.
    char16_t m_TextBuffer[0x100] = {};  // 0x790
    // 1 while the marks follow their units.
    s32 m_Mode = 0;  // 0x990
};
static_assert(offsetof(UIUpDown, m_Marks) == 0x1f0, "UIUpDown layout");
static_assert(offsetof(UIUpDown, m_Mode) == 0x990, "UIUpDown layout");
static_assert(sizeof(UIUpDown::Mark) == 0x30, "UIUpDown::Mark layout");
static_assert(offsetof(UIUpDown::Mark, m_Value) == 0x1c, "UIUpDown::Mark layout");
template <>
UIUpDown* Manager::getUI<UIUpDown>();  // 0x710046d4c8 (src/wld/btl/damage.cpp)
template <>
UIMessage* Manager::getUI<UIMessage>();  // 0x71004bf20c

// The sound of a level-up stat object landing (the script's _lvup_object_decide_bound).
void PlayLevelUpObjectBound();

}  // namespace ui
}  // namespace btl
}  // namespace wld
