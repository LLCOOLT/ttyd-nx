#pragma once

// The field (RTTI wld::fld::Manager): a 0x238-byte object that wld::Manager creates
// (0x71002f179c). Only the members the natives use are mapped.

#include "types.h"

namespace wld {
namespace fld {

class Manager {
public:
    virtual ~Manager();

    u8 pad_8[0x7a - 0x8];
    // Requests read by the field's update.
    bool m_ReturnTitle;
    bool m_ReturnStaffCredit;
    u8 pad_7c[0x1cb - 0x7c];
    bool m_RequestGameOver;
    u8 pad_1cc[0x1f0 - 0x1cc];
    u64 m_GameOverFrame;
    u8 pad_1f8[0x200 - 0x1f8];
    // The letterbox bars of cut scenes (CinemaIn, CinemaOut; Quick skips the animation).
    bool m_CinemaIn;
    bool m_CinemaOut;
    bool m_CinemaQuick;
    bool m_CinemaIsOut;
    u8 pad_204;
    // The house fade (HouseIn, HouseOut).
    bool m_HouseIn;
    bool m_HouseOut;
    bool m_HouseQuick;
    bool m_HouseIsOut;
    u8 pad_209[0x238 - 0x209];
};

// The field (0x7102525098; 0x7102546900 holds it too).
extern Manager* g_Manager;

}  // namespace fld
}  // namespace wld
