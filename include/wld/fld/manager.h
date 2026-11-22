#pragma once

// The field (RTTI wld::fld::Manager): a 0x238-byte object that wld::Manager creates
// (0x71002f179c). Only the members the natives use are mapped.

#include "types.h"

namespace wld {
namespace cam {
class RoadData;
}  // namespace cam

namespace fld {

// The field's sub-managers (RTTI names; their classes are not written yet unless included).
namespace player { class Manager; }
namespace npc { class Manager; }
namespace party { class Manager; }
namespace mobj { class Manager; }
namespace item { class Manager; }
namespace gmap { class Manager; }
namespace maplink { class Manager; }
namespace cases { class Manager; }
namespace col { class Manager; }
namespace sentai { namespace puni { class Manager; } }

class Manager {
public:
    virtual ~Manager();

    // Whether a battle is running or about to start (0x71003f1ca4; the test of the script's
    // btl::IsBattleNow and of the effect emitters' choice of timer).
    bool isBattle() const;
    // Releases what the field holds before wld::Manager deletes it (0x71003e27e4).
    void finalize();

    u8 pad_8[0x18 - 0x8];
    player::Manager* m_PlayerManager;
    npc::Manager* m_NpcManager;
    party::Manager* m_PartyManager;
    mobj::Manager* m_MobjManager;
    item::Manager* m_ItemManager;
    gmap::Manager* m_GmapManager;
    col::Manager* m_ColManager;
    cases::Manager* m_CasesManager;
    maplink::Manager* m_MaplinkManager;
    sentai::puni::Manager* m_PuniManager;
    u8 pad_68[0x79 - 0x68];
    // A battle is running (isBattle).
    bool m_InBattle;  // 0x79
    // Requests read by the field's update.
    bool m_ReturnTitle;
    bool m_ReturnStaffCredit;
    u8 pad_7c[0x1ca - 0x7c];
    // The script's skip of the previous scene (skip::SetPrevSkip, ClearPrevSkip, IsPrevSkip).
    bool m_PrevSkip;
    bool m_RequestGameOver;
    // A battle is being started (isBattle).
    bool m_BattleStarting;  // 0x1cc
    u8 pad_1cd[0x1f0 - 0x1cd];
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
    u8 pad_209[0x20b - 0x209];
    // gmap::Exit, ExitEvent: the next map change does not start a cut scene by itself.
    bool m_DisableNoAutoCinema;  // 0x20b
    // gmap::DisablePushDeathGroupLog: the next map change keeps no log of the death groups.
    bool m_DisablePushDeathGroupLog;  // 0x20c
    u8 pad_20d[0x230 - 0x20d];
    // The road of the field camera (the gmap RoadCurve* natives).
    cam::RoadData* m_RoadData;  // 0x230
};

// The field (0x7102525098; 0x7102546900 holds it too).
extern Manager* g_Manager;

}  // namespace fld
}  // namespace wld
