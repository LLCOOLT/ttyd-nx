#pragma once

// The game's save flags and words, kept by name. The script types sw::gsw / sw::gswf (global
// word / flag) and sw::lsw / sw::lswf (local word / flag, grouped by area) read and write them
// through the one pouch::Switch object. The class name and its member types Switch::ST and
// Switch::FT come from the RTTI of the maps that hold them.

#include "pouch/detail/container.h"
#include "types.h"

class CScriptArray;

namespace pouch {

class Switch {
public:
    typedef detail::unordered_map<detail::string, s32> WordMap;
    typedef detail::unordered_map<detail::string, bool> FlagMap;

    // The local words of one group.
    struct ST {
        // Hands every field to a save archive (include "pouch/serialize.h" to use it).
        template <class Archive>
        void serialize(Archive& archive);

        WordMap words;  // "step"
    };
    // The local flags of one group.
    struct FT {
        // Hands every field to a save archive (include "pouch/serialize.h" to use it).
        template <class Archive>
        void serialize(Archive& archive);

        FlagMap flags;  // "flag"
    };

    // Hands every field to a save archive (include "pouch/serialize.h" to use it).
    template <class Archive>
    void serialize(Archive& archive);

    s32 getGsw(const char* name);                                    // 0x71002b08fc
    void setGsw(const char* name, s32 value);                        // 0x71002b0a30
    bool getGswf(const char* name);                                  // 0x71002b0c48
    void setGswf(const char* name, bool value);                      // 0x71002b0d84
    s32 getLsw(const char* group, const char* name);                 // 0x71002b0fa0
    void setLsw(const char* group, const char* name, s32 value);     // 0x71002b11d0
    bool getLswf(const char* group, const char* name);               // 0x71002b20fc
    void setLswf(const char* group, const char* name, bool value);   // 0x71002b2334
    void clearGroup(const char* group);                              // 0x71002b0430
    bool hasGsw(const char* name);                                   // 0x71002b33b4
    // Keeps the hash of the "GF_MSG_..." flag `name`, once. Main has it only inlined into
    // msg::SetReadFlag (0x710029a994); the vector's push_back it calls stays here (0x71002b3474).
    void addMessageFlag(const char* name);
    // Empties the global words and flags and the read-message hashes.
    void clearGlobal();                                              // 0x71002b025c
    // Copies the global words named in `words` and the flags named in `flags` into m_SavedGsw
    // and m_SavedGswf (0x71002b34e0); restoreGlobal sets them back and empties the copies
    // (0x71002b3b20). SaveByGameover keeps them over the game-over save.
    void keepGlobal(const CScriptArray& words, const CScriptArray& flags);
    void restoreGlobal();

    WordMap m_Gsw;
    FlagMap m_Gswf;
    detail::unordered_map<detail::string, ST> m_Lsw;
    detail::unordered_map<detail::string, FT> m_Lswf;
    // Copies of selected words and flags, taken and put back by name lists from the script.
    WordMap m_SavedGsw;
    FlagMap m_SavedGswf;
    // Hashes of the "GF_MSG_..." flags that have been set (0x710029a994 sets the flag, then
    // appends the hash of its name once).
    detail::vector<u32> m_MessageFlagHashes;
    u8 pad_140[8];
};

// The game's one Switch, created at start-up (0x7102525090).
extern Switch* g_Switch;

}  // namespace pouch
