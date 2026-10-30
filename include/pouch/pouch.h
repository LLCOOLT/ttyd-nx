#pragma once

// The pouch: Mario's run-time save state (story event, HP/FP, coins, party, item lists, ...).
// One 0x5858-byte object is allocated at start-up (0x71002a6fa8 constructs it) and reached
// through g_PouchData. Field names follow the `pouch` script natives that read them
// (GetHP, GetCoin, GetPartyLv, ...). The pad_ ranges are not mapped yet.

#include <string>

#include "types.h"

namespace pouch {

// One party member's entry (index = party id).
struct PouchParty {
    u8 joined;     // JoinParty / RemoveParty / IsPartyAdded
    u8 away;       // SetPartyAway / UnsetPartyAway
    u8 color;      // SetPartyColor / GetPartyColor
    u8 pad_3;
    s16 maxHp;     // GetPartyMaxHP
    u8 pad_6[2];
    s16 hp;        // GetPartyHP / SetPartyHP
    s16 lv;        // GetPartyLv / SetPartyLv
};

const s32 PARTY_COUNT = 8;
const size_t GSW_EVENT_LENGTH = 0x18;

struct PouchData {
    // The current story event (sw::GswEvent), as its name.
    char gswEvent[GSW_EVENT_LENGTH];
    s16 hp;
    s16 maxHp;
    s16 fp;
    s16 maxFp;
    s16 coin;
    s16 ap;
    s16 maxAp;
    u8 pad_26[0x30 - 0x26];
    s16 batStageSet;
    u8 pad_32[0x36 - 0x32];
    s16 maxHpBase;
    s16 maxFpBase;
    u8 pad_3a[2];
    s16 maxBp;
    u8 pad_3e[0x42 - 0x3e];
    s16 starPiece;
    s16 superCoin;
    u8 pad_46[0x4788 - 0x46];
    PouchParty party[PARTY_COUNT];
    u8 pad_47e8[0x4800 - 0x47e8];
    std::string stageName;
    std::string courseName;
    std::string mapName;
    std::string beroName;
    u8 pad_4860[0x5858 - 0x4860];
};

// The pouch in use (0x7102525040).
extern PouchData* g_PouchData;

}  // namespace pouch
