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

    /** The local words of one group. */
    struct ST {
        /** Hands every field to a save archive (include "pouch/serialize.h" to use it). */
        template <class Archive>
        void serialize(Archive& archive);

        WordMap words;  // "step"
    };
    /** The local flags of one group. */
    struct FT {
        /** Hands every field to a save archive (include "pouch/serialize.h" to use it). */
        template <class Archive>
        void serialize(Archive& archive);

        FlagMap flags;  // "flag"
    };

    /** Hands every field to a save archive (include "pouch/serialize.h" to use it). */
    template <class Archive>
    void serialize(Archive& archive);

    // The words and flags, 0 or false while they have never been set: getGsw to setGswf the global ones, getLsw to
    // setLswf those of the group `group`.
    s32 getGsw(const char* name);
    void setGsw(const char* name, s32 value);
    bool getGswf(const char* name);
    void setGswf(const char* name, bool value);
    s32 getLsw(const char* group, const char* name);
    void setLsw(const char* group, const char* name, s32 value);
    bool getLswf(const char* group, const char* name);
    void setLswf(const char* group, const char* name, bool value);
    /** Forgets all words and flags of `group`. */
    void clearGroup(const char* group);
    /** Whether the global word `name` has been set. */
    bool hasGsw(const char* name);
    /** Keeps the hash of the "GF_MSG_..." flag `name`, once. */
    void addMessageFlag(const char* name);
    /** Empties the global words and flags and the read-message hashes. */
    void clearGlobal();
    /**
     * Copies the global words named in `words` and the flags named in `flags` into m_SavedGsw and
     * m_SavedGswf; restoreGlobal sets them back and empties the copies. SaveByGameover keeps them
     * over the game-over save.
     */
    void keepGlobal(const CScriptArray& words, const CScriptArray& flags);
    void restoreGlobal();

    WordMap m_Gsw;
    FlagMap m_Gswf;
    detail::unordered_map<detail::string, ST> m_Lsw;
    detail::unordered_map<detail::string, FT> m_Lswf;
    // Copies of selected words and flags, taken and put back by name lists from the script.
    WordMap m_SavedGsw;
    FlagMap m_SavedGswf;
    // Hashes of the "GF_MSG_..." flags that have been set (setting such a flag
    // appends the hash of its name once).
    detail::vector<u32> m_MessageFlagHashes;
    u8 pad_140[8];
};

// The game's one Switch, created at start-up.
extern Switch* g_Switch;

}  // namespace pouch
