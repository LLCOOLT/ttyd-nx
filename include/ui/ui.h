#pragma once

// The 2D scene's node list and what hangs on it. The object at 0x7102520578 is RTTI ui::Manager
// (derived from sys::proc::Proc; destructors 0x71002e8104, 0x71002e8214); the name is still taken
// by the alias of ui::hud::Manager in ui/manager.h, so the class is SceneNodes here. Its nodes
// are named; HUD items add their own node when built and remove it when destroyed. A node keeps
// the ui::UI locators put on it (RTTI ui::UI, derived from gfx::lct::Locator; constructor
// 0x71002e83b8, destructors 0x71002e856c, 0x71002e8658). Member names are invented
// (NAME_PROVENANCE.md).

#include <cstring>

#include "gfx/handle.h"
#include "gfx/lct/locator.h"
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

class UI : public gfx::lct::Locator {
public:
    ~UI() override;  // 0x71002e856c

    u8 pad_180[0x220 - 0x180];
    gfx::models::DefaultObj* m_Owner;  // 0x220: the model the locator is on
    // The text pane of a text locator ("Txt_" in a message window).
    gfx::Handle<gfx::shapes::TextPane> m_TextPane;  // 0x228
    u8 pad_248[0x298 - 0x248];
    UI* m_Next;  // 0x298: the next locator of the node
};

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

    char m_Name[0x80];
    SceneNode* m_Next;  // 0x80
    u8 m_Priority;      // 0x88: the list is kept in decreasing priority
    UI* m_UIs;          // 0x90
};

// RTTI ui::Manager (0x7102520578). Only the node list is mapped.
struct SceneNodes {
    // Adds a node named `name` ahead of the nodes of the same or a lower priority, and takes
    // `node` off the list and destroys it. Their code exists only inlined (link-time optimisation
    // inlined them into the HUD items after the items' destructors were optimised).
    SceneNode* addNode(const char* name, u8 priority = 0);
    void removeNode(SceneNode* node);

    u8 pad_0[0x58];
    SceneNode* m_First;  // 0x58
};

extern SceneNodes* g_SceneNodes;

}  // namespace ui
