#pragma once

// dbg::DrawManager: what the dbg natives Line, Line2D and ArrowHead set their colours and styles in. The start-up
// makes one (g_DrawManager). The released game draws nothing with it. The names are invented.

#include <memory>

#include "math/vector.h"
#include "mem/manager.h"
#include "types.h"

namespace dbg {

class DrawManager;
// The manager in use, made at the start-up.
extern DrawManager* g_DrawManager;

/** Sets g_DrawManager before the members of the manager are made. */
// FAKE: an invented empty base class, only for that order.
struct DrawManagerInstance {
    explicit DrawManagerInstance(DrawManager* manager) { g_DrawManager = manager; }
};

class DrawManager : private DrawManagerInstance {
public:
    // An empty object. Unknown: what it is for; only the constructor touches it.
    struct Context {};
    // Eight zeroed bytes of the debug heap. Unknown: what they are for; only the constructor touches them.
    struct Buffer {
        static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 5); }

        u64 m_Data = 0;
    };
    // How the lines are drawn, one for the lines in space and one for those on the screen. Unknown: what m_Mode,
    // m_Segments and m_Scale mean; the natives set them, and nothing reads them in the released game.
    struct Style {
        s32 m_Mode = 2;                   // 0x00
        s32 m_Segments = 3;               // 0x04
        math::Vec4 m_Color{1.0f, 1.0f, 1.0f, 1.0f};  // 0x10
        bool m_Enabled = true;            // 0x20
        f32 m_Width = 0.5f;               // 0x24
        f32 m_Scale = 1.5f;               // 0x28
        u32 m_Reserved[2] = {};           // 0x2c
    };

    /** Makes the context, the buffer and the two styles that the debug drawing starts with. */
    DrawManager();

    Context* m_Context;                  // 0x00
    Buffer* m_Buffer;                    // 0x08
    std::unique_ptr<Style> m_Style;      // 0x10
    std::unique_ptr<Style> m_Style2D;    // 0x18
};
static_assert(sizeof(DrawManager) == 0x20, "DrawManager layout");
static_assert(offsetof(DrawManager, m_Style2D) == 0x18, "DrawManager layout");
static_assert(sizeof(DrawManager::Style) == 0x40, "DrawManager::Style layout");
static_assert(offsetof(DrawManager::Style, m_Scale) == 0x28, "DrawManager::Style layout");

}  // namespace dbg
