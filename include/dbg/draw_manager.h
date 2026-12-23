#pragma once

// dbg::DrawManager: what the dbg natives Line, Line2D and ArrowHead draw through (no RTTI; the
// start-up creates it, 0x7102507c68 holds it). The names are invented (NAME_PROVENANCE.md); only
// the constructor is mapped.

#include <memory>

#include "math/vector.h"
#include "mem/manager.h"
#include "types.h"

namespace dbg {

class DrawManager;
extern DrawManager* g_DrawManager;

// Publishes the manager in g_DrawManager before its members are built.
// FAKE: an invented empty base; main stores the global before the unique_ptrs' null stores.
struct DrawManagerInstance {
    explicit DrawManagerInstance(DrawManager* manager) { g_DrawManager = manager; }
};

class DrawManager : private DrawManagerInstance {
public:
    // An empty object of heap 0 (not traced further).
    struct Context {};
    // Eight zeroed bytes of heap 5 (not traced further).
    struct Buffer {
        static void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 5); }

        u64 m_Data = 0;
    };
    // How one kind of primitive is drawn (two of them; the meaning of the values is not traced).
    struct Style {
        s32 m_Mode = 2;                   // 0x00
        s32 m_Segments = 3;               // 0x04
        math::Vec4 m_Color{1.0f, 1.0f, 1.0f, 1.0f};  // 0x10
        bool m_Enabled = true;            // 0x20
        f32 m_Width = 0.5f;               // 0x24
        f32 m_Scale = 1.5f;               // 0x28
        u32 m_Reserved[2] = {};           // 0x2c
    };

    DrawManager();  // 0x7100301644

    Context* m_Context;                  // 0x00
    Buffer* m_Buffer;                    // 0x08
    std::unique_ptr<Style> m_Style;      // 0x10
    std::unique_ptr<Style> m_Style2D;    // 0x18
};
static_assert(sizeof(DrawManager) == 0x20, "DrawManager layout");
static_assert(offsetof(DrawManager, m_Style2D) == 0x18, "DrawManager layout");
static_assert(sizeof(DrawManager::Style) == 0x40, "DrawManager::Style layout");
static_assert(offsetof(DrawManager::Style, m_Scale) == 0x28, "DrawManager::Style layout");

// 0x7102507c68.
extern DrawManager* g_DrawManager;

}  // namespace dbg
