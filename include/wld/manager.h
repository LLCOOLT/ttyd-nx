#pragma once

// wld::Manager, the world: the field, the battle and the graphics objects of a game (RTTI names the
// class through the start-up's std::bind of its member functions; 0x398 bytes, 0x710251c820 holds
// it too). Only the members the decompiled code reads are mapped.

#include "types.h"
#include "wld/res/res.h"

namespace wld {

class GfxObj;

class Manager {
public:
    u8 pad_0[0x8];
    GfxObj* m_GfxObj;  // 0x08: the world's render objects
    u8 pad_10[0xe8 - 0x10];
    // The data modules the world loads at start-up (0x71002f1ac4), each by a resource handle.
    res::ResHandle m_ItemData;  // 0xe8: contents:/data/character/data_character_item.elf
    u8 pad_108[0x1e8 - 0x108];
    res::ResHandle m_UiData;    // 0x1e8: contents:/data/data_ui.elf
};

}  // namespace wld

// The world, created at start-up (0x7102525038; the start-up names its process "g_Wld->main").
extern wld::Manager* g_Wld;
