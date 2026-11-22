#pragma once

// The game's font manager (font::Manager; RTTI names its member class font::Manager::FontFile).
// Only the font the message code reads is mapped.

#include "nn/font/font_Font.h"
#include "types.h"

namespace font {

class Manager {
public:
    u8 pad_0[0x148];
    // The message font (its exact nn::font class is not known yet).
    nn::font::Font m_Font;
};

// The manager (0x7102525080).
extern Manager* g_Manager;

}  // namespace font
