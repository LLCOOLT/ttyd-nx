#pragma once

// scene::StartupData (the name is in data/functions.csv): the property sets the start-up data
// provides by kind and name (gfx::TileBasedObj reads "dark_flame" of kind 7). Only declared;
// the argument meanings past the name are not traced.

#include <string>

#include "fs/archive_property_file.h"
#include "types.h"

namespace scene {

class StartupData;
extern StartupData* g_StartupData;

class StartupData {
public:
    /** A property set and the name it was found by. */
    struct PropertyRef {
        fs::ArchiveProperties::Property* m_Property = nullptr;
        std::string m_Name;
    };

    // The kinds: one file each (contents:/graphics/settings/<file>.data).
    static const s32 KIND_COUNT = 8;
    static const s32 KIND_RENDER_PARAMS = 0;      // render_params.data: the room's own settings
    static const s32 KIND_SUB_RENDER_PARAMS = 1;  // sub_render_params.data: "<name>_Sub"
    static const s32 KIND_CHARA = 2;              // chara.data: "P_<name>", else "Default"
    static const s32 KIND_CAPT = 3;               // capt.data
    static const s32 KIND_EFFECT = 4;             // effect.data
    static const s32 KIND_ITEM = 5;               // item.data, else "O_Global"
    static const s32 KIND_WAVE = 6;               // wave.data
    static const s32 KIND_OTHER = 7;              // other.data ("optimization", "dark_flame")

    /** How the names of a kind are looked up (0x28 bytes each). */
    struct Kind {
        const char* m_File;    // 0x00
        const char* m_Format;  // 0x08: "contents:/graphics/settings/render_params/%s.set", ...
        const char* m_Prefix;  // 0x10: put before the name (kind 2)
        const char* m_Suffix;  // 0x18: put after the name (kind 1)
        const char* m_Default; // 0x20: the set used when the name is not found (kinds 2 and 5)
    };
    static const Kind s_Kinds[KIND_COUNT];

    StartupData() {
        g_StartupData = this;
        for (s32 i = 0; i < KIND_COUNT; i++) {
            m_Files[i] = nullptr;
        }
    }
    ~StartupData();

    /** Opens the eight files that exist. */
    void load();
    /** Whether every open file is ready. */
    static bool IsLoaded();
    /** Releases the files. */
    void release();

    /**
     * The property set of `kind` called `name` (`length` characters, with the kind's affix), or with
     * `withDefault` the kind's default set when there is none (the third argument is a length:
     * callers pass strlen of the name).
     */
    PropertyRef getProperty(s32 kind, const char* name, size_t length, bool withDefault) const;
    /** Whether `kind` has a set called `name`. */
    bool hasProperty(s32 kind, const char* name, size_t length) const;

    fs::ArchivePropertyFile* m_Files[KIND_COUNT];  // 0x00
};
static_assert(sizeof(StartupData) == 0x40, "StartupData layout");
static_assert(sizeof(StartupData::Kind) == 0x28, "StartupData::Kind layout");
static_assert(offsetof(StartupData::Kind, m_Default) == 0x20, "StartupData::Kind layout");

// The start-up data.
extern StartupData g_StartupDataInstance;

}  // namespace scene
