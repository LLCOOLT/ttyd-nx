#pragma once

// The 2D scene's node list and what hangs on it. The object at 0x7102520578 is a ui::Manager
// (RTTI name; derived from sys::proc::Proc; destructors 0x71002e8104, 0x71002e8214), not to be
// confused with ui::hud::Manager in ui/manager.h, which ui::g_Manager points to. Its nodes are
// named; HUD items add their own node when built and remove it when destroyed. A node keeps
// the ui::UI locators put on it (RTTI ui::UI, derived from gfx::lct::Locator; constructor
// 0x71002e83b8, destructors 0x71002e856c, 0x71002e8658). Member names are invented
// (NAME_PROVENANCE.md).

#include <cstring>
#include <functional>

#include "gfx/handle.h"
#include "gfx/lct/locator.h"
#include "sys/proc/proc.h"
#include "types.h"

namespace gfx {
namespace models {
class DefaultObj;
}
namespace shapes {
class TextPane;
}
}

namespace ui {

struct SceneNode;
// A record of the data table "wld::fld::data::s_uiModelData" (0x28 bytes): what a layout puts
// on its locators. Layer::build finds the layout's record by name. Names invented.
struct UIModelData {
    // One locator of the layout (0x40 bytes).
    struct Part {
        const char* m_Locator;   // the bone; for a "Txt_" bone, the text locator's settings
        const char* m_Model;     // 0x08: the layout put on the locator, or null
        const char* m_FontName;  // 0x10: looked up when m_FontSize is negative (label)
        u8 pad_18[0x18 - 0x18];
        f32 m_X;                 // 0x18
        f32 m_Y;                 // 0x1c
        f32 m_Scale;             // 0x20
        bool m_Hide;             // 0x24
        bool m_NarrowStyle;      // 0x25
        u8 pad_26[0x28 - 0x26];
        const char* m_Color;     // 0x28
        const char* m_Font;      // 0x30
        s32 m_FontSize;          // 0x38: 0: the default (0x20)
        u32 m_DrawFlag;          // 0x3c
    };

    const char* m_Name;  // the layout
    const char* m_Dir;   // 0x08
    const char* m_File;  // 0x10
    Part* m_Parts;       // 0x18
    s32 m_PartCount;     // 0x20
    u8 pad_24[0x28 - 0x24];
};
static_assert(sizeof(UIModelData) == 0x28, "UIModelData layout");
static_assert(offsetof(UIModelData, m_PartCount) == 0x20, "UIModelData layout");
static_assert(sizeof(UIModelData::Part) == 0x40, "UIModelData::Part layout");
static_assert(offsetof(UIModelData::Part, m_Hide) == 0x24, "UIModelData::Part layout");
static_assert(offsetof(UIModelData::Part, m_DrawFlag) == 0x3c, "UIModelData::Part layout");

class UI : public gfx::lct::Locator {
public:
    // A locator on bone `boneIndex` of `manager`'s model, kept by `node`; the node's list is in
    // decreasing `priority` (0x71002e83b8).
    UI(SceneNode* node, gfx::lct::Manager* manager, s32 boneIndex, u8 priority);
    ~UI() override;  // 0x71002e856c

    // Makes the text pane of a text locator, with characters of size `fontSize` (0x71002e8468).
    void createTextPane(s32 fontSize);

    // Two callbacks the destructor releases; nothing found so far sets them.
    std::function<void()> m_Callbacks[2];  // 0x180
    u8 pad_1e0[0x208 - 0x1e0];
    u64 m_Unknown208[3];               // 0x208: zeroed by the constructor
    gfx::models::DefaultObj* m_Owner;  // 0x220: the model the locator is on
    // The text pane of a text locator ("Txt_" in a message window).
    gfx::Handle<gfx::shapes::TextPane> m_TextPane;  // 0x228
    u16 m_Unknown248;                  // 0x248: zeroed by the constructor
    // Set with m_Cursor: a "Csr_" bone follows this text locator.
    s32 m_HasCursor;                   // 0x24c
    u8 pad_250[0x270 - 0x250];
    gfx::lct::Locator* m_Cursor;       // 0x270: the "Csr_" locator after it, or null
    const void* m_BoneEntry;           // 0x278: the bone's 0x40-byte entry (see the constructor)
    u8 m_Priority;                     // 0x280
    u8 pad_281[0x288 - 0x281];
    SceneNode* m_Node;                 // 0x288
    u32 m_Unknown290;                  // 0x290: zeroed by the constructor
    u8 pad_294[0x298 - 0x294];
    UI* m_Next;  // 0x298: the next locator of the node
};
static_assert(sizeof(UI) == 0x2a0, "UI layout");
static_assert(offsetof(UI, m_Callbacks) == 0x180, "UI layout");
static_assert(offsetof(UI, m_Next) == 0x298, "UI layout");

// A named node of the 2D scene; the layers hang under "root".
struct SceneNode {
    // Releases the node's locators.
    ~SceneNode() {
        while (UI* ui = m_UIs) {
            UI* next = ui->m_Next;
            gfx::lct::LocatorList& locators = ui->m_Manager->m_Locators;
            if (--ui->m_RefCount <= 0) {
                if (ui->nn::util::IntrusiveListNode::IsLinked()) {
                    locators.erase(gfx::lct::LocatorList::iterator(
                        static_cast<nn::util::IntrusiveListNode*>(ui)));
                }
                delete ui;
            }
            m_UIs = next;
        }
    }

    // Makes a ui::UI on the node for every "Txt_" bone of `model` (a text pane of size
    // `fontSize`, or of the size `data` gives the bone's name) and links each "Csr_" bone's
    // locator to the text locator before it (0x71002e772c, 0x71002e7a40, 0x71002e7d60).
    void addUIs(gfx::models::DefaultObj* model);
    void addUIs(gfx::models::DefaultObj* model, s32 fontSize);
    void addUIs(gfx::models::DefaultObj* model, const UIModelData* data);

    // Removes `target` from the node's list and releases it.
    void removeUI(UI* target) {
        if (target == nullptr) {
            return;
        }
        UI* prev = nullptr;
        for (UI* cur = m_UIs; cur != target && cur != nullptr; cur = cur->m_Next) {
            prev = cur;
        }
        if (prev == nullptr) {
            m_UIs = target->m_Next;
        } else {
            prev->m_Next = target->m_Next;
        }
        gfx::lct::Manager* manager = target->m_Manager;
        if (--target->m_RefCount <= 0) {
            if (target->nn::util::IntrusiveListNode::IsLinked()) {
                manager->m_Locators.erase(gfx::lct::LocatorList::iterator(
                    static_cast<nn::util::IntrusiveListNode*>(target)));
            }
            delete target;
        }
    }

    char m_Name[0x80];
    SceneNode* m_Next;  // 0x80
    u8 m_Priority;      // 0x88: the list is kept in decreasing priority
    UI* m_UIs;          // 0x90
};
static_assert(sizeof(SceneNode) == 0x98, "SceneNode layout");
static_assert(offsetof(SceneNode, m_UIs) == 0x90, "SceneNode layout");

// The process that keeps the 2D scene's nodes (RTTI name; the object is at 0x7102520578). Only the
// node list is mapped.
struct Manager : public sys::proc::Proc {
    // Deletes every node (0x71002e8214; the complete-object one is 0x71002e8104).
    ~Manager() override;
    // Inline: a translation unit that only constructs the class then cannot emit an
    // available_externally copy of the vtable, which would make the vtable preemptible (reached
    // through the GOT) in the destructors' unit.
    bool exec() override { return true; }  // 0x71002e8380
    // The node called "root" (0x71002e833c).
    SceneNode* findRoot();

    // Adds a node named `name` ahead of the nodes of the same or a lower priority, and takes
    // `node` off the list and destroys it. Their code exists only inlined (link-time optimisation
    // inlined them into the HUD items after the items' destructors were optimised).
    SceneNode* addNode(const char* name, u8 priority = 0);
    void removeNode(SceneNode* node);

    SceneNode* m_First;  // 0x58
};
static_assert(offsetof(Manager, m_First) == 0x58, "Manager layout");

extern Manager* g_SceneNodes;

// Adds the node "root" to a new list (main has it inlined in StartGame: ui::Manager's
// constructor there).
void InitSceneNodes(Manager* nodes);

}  // namespace ui
