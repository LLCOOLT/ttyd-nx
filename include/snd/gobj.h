#pragma once

// snd::Gobj: the sounds of the map's graphics objects (grass, wheat and flowers) that the
// characters walk through and the hammer crushes. Member names are invented.

#include <vector>

#include "gfx/manager.h"
#include "math/vector.h"
#include "types.h"

namespace snd {

// The game's object sounds (RTTI snd::Gobj; 0xb0 bytes, built inline by GogoS::Initialize);
// the instances are kept in a grid of cells.
class Gobj {
public:
    // The key function (0x7100838e3c): the vtable is defined in gobj.cpp, which reaches it
    // directly, and GogoS::Initialize, which builds the object inline, through the GOT.
    virtual ~Gobj();
    // Updated each frame while on (0x710083904c), and cleared when the map is released
    // (0x7100839c54).
    void Update();
    void Clear();
    // Called when a map is entered (0x7100839328).
    void Prepare();

    // The kinds of a graphics object, by its group's name ("Grass", "Wheat", anything else).
    static const s32 KIND_GRASS = 0;
    static const s32 KIND_WHEAT = 1;
    static const s32 KIND_FLOWER = 2;
    // The map is cut into CELL_SIZE squares from -CELL_RANGE to CELL_RANGE on x and z.
    static const s32 CELL_SIZE = 20;
    static const s32 CELL_RANGE = 200;

    // One instance of a graphics object of the map (0x40 bytes).
    struct Entry {
        math::Vec3 m_Position;  // 0x00
        // How near a character must come to touch it.
        f32 m_Radius;           // 0x10
        // Its model entry in the graphics objects' manager, and the instance in it.
        gfx::GobjManager::ModelEntry* m_Model;  // 0x18
        s32 m_Instance;         // 0x20
        s32 m_Kind;             // 0x24: KIND_*
        // Crushed (by the hammer) and not grown back yet.
        bool m_Crushed;         // 0x28
        // The frames since it was crushed.
        f32 m_Time;             // 0x2c
        // The group's name, which names its sounds ("SE_<name>_Touch").
        const char* m_Name;     // 0x30 (0x38-0x40: tail padding, which main does not copy)
    };

    // One square of the map and the instances in it (0x40 bytes).
    struct Cell {
        math::Vec3 m_Min;  // 0x00
        math::Vec3 m_Max;  // 0x10
        std::vector<Entry> m_Entries;  // 0x20
        // 0x38: the 16-byte alignment of the vectors pads the cell to 0x40 bytes (not copied).
    };

    // A character walking through the objects (0x30 bytes): Mario, then his partner.
    struct Walker {
        // Set when the map is entered or the character jumped: the next position starts over.
        bool m_Reset;  // 0x00
        u8 pad_01[0x10 - 0x01];
        math::Vec3 m_Position;  // 0x10
        // The frames it has been moving.
        f32 m_Time;  // 0x20
        u8 pad_24[0x30 - 0x24];
    };

    // Plays the crush sound of the instance `instance` of `model` and starts its regrowth (the
    // hammer, 0x7100839e98).
    void Crush(gfx::GobjManager::ModelEntry* model, s32 instance);
    // Plays the touch sound of the object `walker` walks into at `pos` (0x710083a354).
    void Touch(Walker& walker, const math::Vec3& pos);
    // The cell at `pos`, or null outside the grid.
    Cell* getCell(f32 x, f32 z);

    // Built inline by GogoS::Initialize.
    // Out of line (gobj.cpp) and inlined by the link into GogoS::Initialize: inline here, every
    // constructing unit would get an available_externally vtable and the destructors would reach
    // it through the GOT.
    Gobj();

    bool m_Enabled;  // 0x08
    // Cleared by the constructor; nothing else reads it.
    bool m_Unknown09;  // 0x09
    u8 pad_0a[0x10 - 0x0a];
    // The crushed instances, until they have grown back.
    std::vector<Entry*> m_Crushed;  // 0x10
    std::vector<Cell> m_Cells;      // 0x28
    // The cells along x, along z, and in all.
    s32 m_Rows;       // 0x40
    s32 m_Columns;    // 0x44
    s32 m_CellCount;  // 0x48
    u8 pad_4c[0x50 - 0x4c];
    Walker m_Mario;   // 0x50
    Walker m_Party;   // 0x80
};
static_assert(sizeof(Gobj) == 0xb0, "Gobj layout");
static_assert(offsetof(Gobj, m_Party) == 0x80, "Gobj layout");
static_assert(sizeof(Gobj::Entry) == 0x40, "Gobj::Entry layout");
static_assert(offsetof(Gobj::Entry, m_Name) == 0x30, "Gobj::Entry layout");
static_assert(sizeof(Gobj::Cell) == 0x40, "Gobj::Cell layout");
static_assert(offsetof(Gobj::Cell, m_Entries) == 0x20, "Gobj::Cell layout");
static_assert(sizeof(Gobj::Walker) == 0x30, "Gobj::Walker layout");
static_assert(offsetof(Gobj::Walker, m_Time) == 0x20, "Gobj::Walker layout");

}  // namespace snd
