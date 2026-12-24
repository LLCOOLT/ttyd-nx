// The 2D scene's node list (RTTI ui::Manager; its process code is in
// src/ui/manager.cpp) and the ui::UI text locators its nodes keep. addNode and removeNode exist
// only inlined into their callers.

#include "ui/ui.h"

#include "ui/layer.h"

#include "gfx/anim/anim_set.h"
#include "gfx/models/default_obj.h"
#include "gfx/shapes/text_pane.h"
#include "mem/manager.h"
#include "msg/manager.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"

namespace ui {

namespace {

/**
 * A callback of this file nothing sets or calls: the file's static initialiser only clears it and registers
 * its destructor.
 */
std::function<void()> s_Callback;

const s32 DEFAULT_FONT_SIZE = 0x80;
const s32 DATA_DEFAULT_FONT_SIZE = 0x20;

/** The name of bone `index` of `model`'s skeleton, or null. */
inline const char* GetBoneName(gfx::models::DefaultObj* model, s32 index) {
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
    const nn::g3d::ResDic* dic = g3d->GetSkeleton()->GetResource()->GetBoneDic();
    return dic != nullptr ? dic->GetKeyString(index) : nullptr;
}

/** The number of bones of a model. */
inline s32 GetBoneCount(gfx::models::DefaultObj* model) {
    return static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetSkeleton()->GetBoneCount();
}

/** Whether `name` starts with the four letters of `prefix`. */
inline bool HasPrefix(const char* name, const char* prefix) {
    return name[0] == prefix[0] && name[1] == prefix[1] && name[2] == prefix[2] && name[3] == prefix[3];
}

/** Releases one hold on `locator`, deleting it at the last. */
inline void ReleaseLocator(gfx::lct::Locator* locator) {
    gfx::lct::Manager* manager = locator->m_Manager;
    if (--locator->m_RefCount <= 0) {
        gfx::lct::LocatorList& list = manager->m_Locators;
        if (locator->nn::util::IntrusiveListNode::IsLinked()) {
            list.erase(list.iterator_to(*locator));
        }
        delete locator;
    }
}

/** The text size `data` gives the locator called `name`. */
s32 FontSizeOf(const UIModelData* data, const char* name) {
    for (s32 i = 0; i < data->m_PartCount; i++) {
        const UIModelData::Part& part = data->m_Parts[i];
        if (part.m_Locator != nullptr && strcmp(part.m_Locator, name) == 0) {
            if (part.m_FontSize > 0) {
                return part.m_FontSize;
            }
            if (part.m_FontSize < 0 && part.m_FontName != nullptr) {
                return msg::g_Manager->getCharNum(part.m_FontName);
            }
            break;
        }
    }
    return DATA_DEFAULT_FONT_SIZE;
}

}  // namespace

/** A locator of the bone `boneIndex` for the interface node `node`. */
// FAKE: noinline: main keeps it out of line in SceneNode::addUIs.
__attribute__((noinline)) UI::UI(SceneNode* node, gfx::lct::Manager* manager, s32 boneIndex, u8 priority)
    : gfx::lct::Locator(manager, boneIndex),
      m_Callbacks(),
      reserved_208(),
      m_Owner(static_cast<gfx::models::DefaultObj*>(m_Manager->m_Model)),
      m_TextPane(),
      reserved_248(0),
      m_HasCursor(0),
      m_Cursor(nullptr),
      m_BoneEntry(&m_Skeleton->GetWorldMtxArray()[m_BoneIndex]),
      m_Priority(priority),
      m_Node(node),
      reserved_290(0) {}

/**
 * The callbacks and the locator base are released by the compiler. (complete-object destructor) (deleting
 * destructor)
 */
UI::~UI() {}

/** Makes the text of the shape on this bone, with the font size `fontSize`. */
// FAKE: noinline: main keeps it out of line in SceneNode::addUIs.
__attribute__((noinline)) void UI::createTextPane(s32 fontSize) {
    gfx::Shape* shape = nullptr;
    if (m_ShapeIndex >= 0) {
        // The index converted first: the arm then starts with it, not the m_Owner read, and
        // m_Owner stays read in both arms (SimplifyCFG hoists a shared first instruction).
        size_t index = m_ShapeIndex;
        shape = m_Owner->m_Shapes[index];
    }
    gfx::models::DefaultObj* owner = m_Owner;
    // FAKE: placement new in the memory manager's storage: main reloads the pane's handle fields after the
    // stores into m_TextPane.
    gfx::shapes::TextPane* pane = new (mem::g_Manager->Alloc(sizeof(gfx::shapes::TextPane), 0x10, 0))
        gfx::shapes::TextPane(shape, owner, this, fontSize);
    shape->m_Drawers.push_back(*pane);
    // FAKE: empty barrier: keeps the shape in x22 and the font size in x21 as main allocates them.
    FAKE_VALUE_VOLATILE(shape);
    m_TextPane.assign(pane);
}

/**
 * The three addUIs differ only in the text size of a "Txt_" bone: walks the bones, makes a text locator for
 * each "Txt_" one and hands each "Csr_" locator to the text locator before it.
 */
template <class FontSize>
static void AddUIs(SceneNode* node, gfx::models::DefaultObj* model, FontSize fontSize) {
    const nn::g3d::SkeletonObj* skeleton = static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetSkeleton();
    s32 count = skeleton->GetBoneCount();
    UI* text = nullptr;
    for (s32 i = 0; i < count; i++) {
        const nn::g3d::ResDic* dic = skeleton->GetResource()->GetBoneDic();
        const char* name = dic != nullptr ? dic->GetKeyString(i) : nullptr;
        if (HasPrefix(name, "Txt_")) {
            gfx::lct::Manager* locators = model->m_Locators;
            gfx::lct::FindLocator(locators, i);
            text = new UI(node, locators, i, 0);
            text->m_RefCount++;
            locators->m_Locators.push_back(*text);
            UI* prev = nullptr;
            UI* cur = node->m_UIs;
            while (cur != nullptr && text->m_Priority <= cur->m_Priority) {
                prev = cur;
                cur = cur->m_Next;
            }
            if (cur == node->m_UIs) {
                node->m_UIs = text;
            } else {
                prev->m_Next = text;
            }
            text->m_Next = cur;
            text->createTextPane(fontSize(name));
        } else if (HasPrefix(name, "Csr_")) {
            gfx::lct::Locator* cursor = model->addLocator(i);
            if (cursor->m_ShapeIndex >= 0) {
                if (text != nullptr) {
                    text->m_Cursor = cursor;
                    text->m_HasCursor = 1;
                }
                if (!cursor->m_IsEnabled) {
                    cursor->m_IsEnabled = true;
                }
                cursor->m_IsVisible = false;
            }
            ReleaseLocator(cursor);
        }
    }
}

/**
 * Makes a ui::UI on the node for every "Txt_" bone of `model` (a text pane of size `fontSize`, or of the size
 * `data` gives the bone's name) and links each "Csr_" bone's locator to the text locator before it.
 */
void SceneNode::addUIs(gfx::models::DefaultObj* model) {
    AddUIs(this, model, [](const char*) { return DEFAULT_FONT_SIZE; });
}

/**
 * Makes a ui::UI on the node for every "Txt_" bone of `model` (a text pane of size `fontSize`, or of the size
 * `data` gives the bone's name) and links each "Csr_" bone's locator to the text locator before it.
 */
void SceneNode::addUIs(gfx::models::DefaultObj* model, s32 fontSize) {
    AddUIs(this, model, [fontSize](const char*) { return fontSize; });
}

/**
 * Makes a ui::UI on the node for every "Txt_" bone of `model` (a text pane of size `fontSize`, or of the size
 * `data` gives the bone's name) and links each "Csr_" bone's locator to the text locator before it.
 */
void SceneNode::addUIs(gfx::models::DefaultObj* model, const UIModelData* data) {
    AddUIs(this, model, [data](const char* name) { return FontSizeOf(data, name); });
}

/** Adds a node named `name` ahead of the nodes of the same or a lower priority. */
SceneNode* Manager::addNode(const char* name, u8 priority) {
    SceneNode* node = new SceneNode;
    node->m_Priority = priority;
    strcpy(node->m_Name, name);
    node->m_UIs = nullptr;
    SceneNode* prev = nullptr;
    SceneNode* cur = m_First;
    while (cur != nullptr && node->m_Priority < cur->m_Priority) {
        prev = cur;
        cur = cur->m_Next;
    }
    if (cur == m_First) {
        m_First = node;
    } else {
        prev->m_Next = node;
    }
    node->m_Next = cur;
    return node;
}

/** Adds the node "root" to a new list (main has it inlined in StartGame: ui::Manager's constructor there). */
void InitSceneNodes(Manager* nodes) {
    nodes->addNode("root");
}

/** Takes `node` off the list and destroys it. */
void Manager::removeNode(SceneNode* node) {
    SceneNode* cur = m_First;
    SceneNode* prev = nullptr;
    for (; cur != node && cur != nullptr; cur = cur->m_Next) {
        prev = cur;
    }
    if (prev == nullptr) {
        m_First = node->m_Next;
    } else {
        prev->m_Next = node->m_Next;
    }
    delete node;
}

/**
 * ui::Layer::playPartAnim's `sync` step (declared in src/ui/layer.cpp). No copy in main: it is inlined at
 * link time into playPartAnim, its only caller.
 */
void SetPartAnimToEnd(BindModel* model, s32 channel) {
    gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[channel].get();
    if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
        anim->setFrame(static_cast<s32>(anim->m_FrameCtrl->m_EndFrame));
    }
}

/**
 * ui::Layer::getPartAnimName's name step (declared in src/ui/layer.cpp). No copy in main: it
 * is inlined at link time. Its "" is this unit's string, so main's getPartAnimName holds two "" globals (one
 * per unit; the linker merges them): MachineCSE does not reuse the null-model arm's "" address for this
 * select.
 */
const char* GetPartAnimNameOf(BindModel* model, s32 channel) {
    gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[channel].get();
    return anim != nullptr ? anim->m_Name : "";
}

}  // namespace ui
