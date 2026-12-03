// The 2D scene's node list (RTTI ui::Manager, 0x7102520578; its process code is in
// src/ui/manager.cpp) and the ui::UI text locators its nodes keep. addNode and removeNode exist
// only inlined into their callers.

#include "ui/ui.h"

#include "gfx/models/default_obj.h"
#include "gfx/shapes/text_pane.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"

#define HIDDEN __attribute__((visibility("hidden")))

// FAKE: 0x710028a658 called on the object behind GOT slot 0x7100f0c3b0 (not mapped): the size
// of the font called `name`.
HIDDEN s32 FindFontSize(const char* name);

namespace ui {

namespace {

const s32 DEFAULT_FONT_SIZE = 0x80;
const s32 DATA_DEFAULT_FONT_SIZE = 0x20;

// The name of bone `index` of `model`'s skeleton, or null.
inline const char* GetBoneName(gfx::models::DefaultObj* model, s32 index) {
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
    const nn::g3d::ResDic* dic = g3d->GetSkeleton()->GetResource()->GetBoneDic();
    return dic != nullptr ? dic->GetKeyString(index) : nullptr;
}

inline s32 GetBoneCount(gfx::models::DefaultObj* model) {
    return static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetSkeleton()->GetBoneCount();
}

inline bool HasPrefix(const char* name, const char* prefix) {
    return name[0] == prefix[0] && name[1] == prefix[1] && name[2] == prefix[2] && name[3] == prefix[3];
}

// Releases one hold on `locator`, deleting it at the last.
inline void ReleaseLocator(gfx::lct::Locator* locator) {
    if (--locator->m_RefCount <= 0) {
        gfx::lct::LocatorList& list = locator->m_Manager->m_Locators;
        if (locator->nn::util::IntrusiveListNode::IsLinked()) {
            list.erase(list.iterator_to(*locator));
        }
        delete locator;
    }
}

// The text size `data` gives the locator called `name`.
s32 FontSizeOf(const UIModelData* data, const char* name) {
    for (s32 i = 0; i < data->m_PartCount; i++) {
        const UIModelData::Part& part = data->m_Parts[i];
        if (part.m_Locator != nullptr && strcmp(part.m_Locator, name) == 0) {
            if (part.m_FontSize > 0) {
                return part.m_FontSize;
            }
            if (part.m_FontSize < 0 && part.m_FontName != nullptr) {
                return FindFontSize(part.m_FontName);
            }
            break;
        }
    }
    return DATA_DEFAULT_FONT_SIZE;
}

}  // namespace

// 0x71002e83b8
// FAKE: noinline (docs/FAKES.md): main keeps it out of line in SceneNode::addUIs.
__attribute__((noinline)) UI::UI(SceneNode* node, gfx::lct::Manager* manager, s32 boneIndex, u8 priority)
    : gfx::lct::Locator(manager, boneIndex),
      m_Callbacks(),
      m_Unknown208(),
      m_Owner(static_cast<gfx::models::DefaultObj*>(m_Manager->m_Model)),
      m_TextPane(),
      m_Unknown248(0),
      m_HasCursor(0),
      m_Cursor(nullptr),
      m_BoneEntry(&m_Skeleton->GetWorldMtxArray()[m_BoneIndex]),
      m_Priority(priority),
      m_Node(node),
      m_Unknown290(0) {}

// The callbacks and the locator base are released by the compiler.
// 0x71002e856c (complete-object destructor)
// 0x71002e8658 (deleting destructor)
UI::~UI() {}

// 0x71002e8468
// FAKE: noinline (docs/FAKES.md): main keeps it out of line in SceneNode::addUIs.
__attribute__((noinline)) void UI::createTextPane(s32 fontSize) {
    gfx::Shape* shape = m_ShapeIndex >= 0 ? m_Owner->m_Shapes[m_ShapeIndex] : nullptr;
    gfx::shapes::TextPane* pane = new gfx::shapes::TextPane(shape, m_Owner, this, fontSize);
    shape->m_Drawers.push_back(*pane);
    m_TextPane.set(pane);
}

// The three addUIs differ only in the text size of a "Txt_" bone: walks the bones, makes a text
// locator for each "Txt_" one and hands each "Csr_" locator to the text locator before it.
template <class FontSize>
static void AddUIs(SceneNode* node, gfx::models::DefaultObj* model, FontSize fontSize) {
    s32 count = GetBoneCount(model);
    UI* text = nullptr;
    for (s32 i = 0; i < count; i++) {
        const char* name = GetBoneName(model, i);
        gfx::lct::Manager* locators = model->m_Locators;
        if (HasPrefix(name, "Csr_")) {
            gfx::lct::Locator* cursor = locators->add(i);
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
        } else if (HasPrefix(name, "Txt_")) {
            locators->findLocator(i);
            text = new UI(node, locators, i, 0);
            text->m_RefCount++;
            locators->m_Locators.push_back(*text);
            UI* prev = nullptr;
            UI* cur = node->m_UIs;
            if (cur != nullptr && cur->m_Priority >= text->m_Priority) {
                do {
                    prev = cur;
                    cur = cur->m_Next;
                } while (cur != nullptr && text->m_Priority <= cur->m_Priority);
            }
            if (cur == node->m_UIs) {
                node->m_UIs = text;
            } else {
                prev->m_Next = text;
            }
            text->m_Next = cur;
            text->createTextPane(fontSize(name));
        }
    }
}

// 0x71002e772c
void SceneNode::addUIs(gfx::models::DefaultObj* model) {
    AddUIs(this, model, [](const char*) { return DEFAULT_FONT_SIZE; });
}

// 0x71002e7a40
void SceneNode::addUIs(gfx::models::DefaultObj* model, s32 fontSize) {
    AddUIs(this, model, [fontSize](const char*) { return fontSize; });
}

// 0x71002e7d60
void SceneNode::addUIs(gfx::models::DefaultObj* model, const UIModelData* data) {
    AddUIs(this, model, [data](const char* name) { return FontSizeOf(data, name); });
}

SceneNode* SceneNodes::addNode(const char* name, u8 priority) {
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

void SceneNodes::removeNode(SceneNode* node) {
    SceneNode* prev = nullptr;
    for (SceneNode* cur = m_First; cur != node && cur != nullptr; cur = cur->m_Next) {
        prev = cur;
    }
    if (prev == nullptr) {
        m_First = node->m_Next;
    } else {
        prev->m_Next = node->m_Next;
    }
    delete node;
}

}  // namespace ui
