#pragma once

// The effect data tables: each effect's entry (eft::data::s_data in the effect data file, found by symbol
// name with s_dataCount, s_category and s_categoryCount) and the table object the manager reads them through.
// The symbol names are from the data file; the struct and member names are invented.

#include <stddef.h>
#include <string.h>

#include <string>
#include <unordered_map>
#include <utility>

#include "nn/util/util_MathTypes.h"
#include "types.h"

namespace fs {
class ElfFile;
}

namespace eft {

/** One effect's entry in eft::data::s_data, sorted by name (0x98 bytes). */
struct EffectData {
    /** The scene an effect is drawn in: the index of its draw object in eft::Category::m_DrawObjs. */
    enum DrawType : u8 {
        DRAW_TYPE_SCENE_3D,
        DRAW_TYPE_SCENE_2D,
        DRAW_TYPE_SCENE_2D_EARLY,  // the 2D scene drawn before the other
    };

    const char* m_Name;  // 0x00: the label the effect is entered by
    // The vfx emitter set the effect plays, or null for a model effect.
    const char* m_SetName;  // 0x08
    // Frames the emitter set is calculated ahead when it starts.
    s32 m_ForceCalcFrames;  // 0x10
    u8 pad_14[0x18 - 0x14];
    // The model a model effect shows.
    const char* m_ModelName;  // 0x18
    // The animations a model effect plays, one per channel of the model's animation set (the
    // first m_AnimCount entries are used).
    const char* m_AnimNames[4];  // 0x20
    u8 m_AnimCount;              // 0x40
    // Each animation starts at a random whole frame (one pick shared by the channels).
    bool m_RandomStartFrame;  // 0x41
    u8 pad_42[0x48 - 0x42];
    /** Whether the effect needs resource file `index`. */
    bool needsResource(s32 index) const { return (m_Resources[index >> 6] >> (index & 63)) & 1; }

    u64 m_Resources[4];  // 0x48: the resource files it needs, one bit per index
    u8 : 4;
    // An effect bound to a bone reads the bone's matrix once and keeps it.
    u8 m_KeepsBindMatrix : 1;  // 0x68, bit 4
    u8 m_BindFlags : 3;  // 0x68: how an effect entered on a model follows its bone
    DrawType m_DrawType;  // 0x69
    u8 pad_6a[0x6c - 0x6a];
    nn::util::Float3 m_Scale;      // 0x6c
    nn::util::Float3 m_Translate;  // 0x78
    nn::util::Float3 m_Rotate;     // 0x84
    // Frames the emitters wait before they start.
    f32 m_Delay;  // 0x90
    // When not 0, the particles nearer the camera than this are culled.
    f32 m_CullDepth;  // 0x94
};

static_assert(offsetof(EffectData, m_AnimCount) == 0x40, "");
static_assert(offsetof(EffectData, m_Resources) == 0x48, "");
static_assert(sizeof(EffectData) == 0x98, "");

/** The entry used for a label the table does not have. */
extern EffectData g_DefaultEffectData;

/** The tables of the loaded effect data file (the object at eft::Manager + 0x78). */
class DataTable {
public:
    /** Reads the tables from the data file once it is ready; true when it did. */
    bool load();
    /** Releases the data file. */
    ~DataTable();
    /**
     * The entry range called `name` through m_Cache, or g_DefaultEffectData (with `orDefault`) or null
     * (wld::chr::Chr::playMaterialEffect).
     */
    std::pair<const EffectData*, const EffectData*> findCached(const char* name, bool orDefault);

    /** The entry called `name`, or `notFound` (a binary search: the table is sorted by name). */
    const EffectData* search(const char* name, const EffectData* notFound) const;
    /** The entry called `name`, or null. */
    const EffectData* find(const char* name) const { return search(name, nullptr); }
    /** The entry called `name`, or g_DefaultEffectData. */
    const EffectData* get(const char* name) const { return search(name, &g_DefaultEffectData); }

    fs::ElfFile* m_File = nullptr;        // 0x00: the effect data file
    const EffectData* m_Data = nullptr;   // 0x08: eft::data::s_data
    u32 m_DataCount = 0;                  // 0x10: eft::data::s_dataCount
    u8 pad_14[0x18 - 0x14];
    const void* m_Categories = nullptr;   // 0x18: eft::data::s_category
    u32 m_CategoryCount = 0;              // 0x20: eft::data::s_categoryCount
    // Entries already looked up by name; emptied when the tables are read again.
    std::unordered_map<std::string, std::pair<const EffectData*, const EffectData*>> m_Cache;  // 0x28
};
static_assert(sizeof(DataTable) == 0x50, "DataTable layout");
static_assert(offsetof(DataTable, m_Cache) == 0x28, "DataTable layout");

inline const EffectData* DataTable::search(const char* name, const EffectData* notFound) const {
    if (m_Data != nullptr && name != nullptr && name[0] != '\0') {
        u32 hi = m_DataCount;
        u32 lo = 0;
        if (hi != 0) {
            for (;;) {
                u32 mid = (lo + hi) >> 1;
                s32 cmp = strcmp(m_Data[mid].m_Name, name);
                if (cmp == 0) {
                    return &m_Data[mid];
                }
                hi = cmp < 0 ? hi : mid;
                lo = cmp < 0 ? mid + 1 : lo;
                if (lo == hi) {
                    break;
                }
            }
        }
    }
    return notFound;
}

}  // namespace eft
