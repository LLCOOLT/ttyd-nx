// The sounds of the map's graphics objects (unit snd/gobj): grass, wheat and flowers sound when
// Mario or his partner walk through them, when the hammer crushes them and when they grow back.

#include "snd/gobj.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "gfx/models/batch_obj.h"
#include "nn/util/util_Vector.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/fnd/vec3.h"
#include "snd/snd.h"
#include "sys/time/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"

namespace snd {

// Nothing else is going on in the field: no battle, no talk, no battle starting and no game over.
static inline bool IsFieldQuiet() {
    return !wld::fld::g_Manager->isBattle();
}

// The distance from `a` to `b` on the XZ plane.
static inline f32 DistanceXZ(const math::Vec3& a, const math::Vec3& b) {
    f32 distance = (math::Vec3(a.get_x(), 0.0f, a.get_z()) - math::Vec3(b.get_x(), 0.0f, b.get_z())).Length();
    return isnan(distance) ? 0.0f : distance;
}

// The batched model of a group entry.
// FIXME: gfx::GobjManager::ModelEntry types it as a DefaultObj.
static inline gfx::models::BatchObj* GetBatch(gfx::GobjManager::ModelEntry* model) {
    return reinterpret_cast<gfx::models::BatchObj*>(model->m_Model);
}

// Where instance `index` of `batch` is in the world.
static inline math::Vec3 GetInstancePosition(gfx::models::BatchObj* batch, s32 index) {
    gfx::models::BatchObj::Instance& instance = batch->m_Instances[index];
    float32x4x4_t bone = batch->m_Source != nullptr
                             ? batch->m_Source->getShapeMatrix(batch->m_Groups[instance.m_Group].m_Shape)._m
                             : nn::util::MatrixRowMajor4x3f::ConstantIdentity._m;
    return math::Vec3(nn::util::neon::VectorTransform(instance.m_Matrix._m.val[3], bone));
}

// Clears an entry's crush state: m_Crushed, the padding after it and m_Time.
// FAKE: one 8-byte clear in place of `m_Crushed = false; m_Time = 0.0f;`. Main stores the three as
// one zero doubleword (`stp xzr, name` into the vector's new element), which needs the padding
// bytes written too; two field stores leave them out.
static inline void ClearCrushState(Gobj::Entry& entry) {
    memset(&entry.m_Crushed, 0, 8);
}

// Plays the sound `format` names for `entry` ("SE_<name>_Touch") at `pos`, in the sound group of
// its kind.
static inline void PlayEntrySound(const Gobj::Entry& entry, const char* format, const math::Vec3& pos) {
    char name[0x100];
    const char* group;
    if (entry.m_Kind == Gobj::KIND_WHEAT) {
        group = "wheat";
    } else if (entry.m_Kind == Gobj::KIND_GRASS) {
        group = "grass";
    } else {
        group = "flower";
    }
    sprintf(name, format, entry.m_Name);
    se::PlayPos(group, name, fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()), Fade(0.0f), 0.0f, 1.0f);
}

// PlayEntrySound with the group known, expanded at each of its three sites: main keeps three
// copies of the body in Gobj::Touch, which one inline function merges into one.
#define PLAY_ENTRY_SOUND(group, entry, format, pos)                                                           {                                                                                                             char name[0x100];                                                                                         sprintf(name, format, (entry).m_Name);                                                                    se::PlayPos(group, name, fnd::Vec3((pos).get_x(), (pos).get_y(), (pos).get_z()), Fade(0.0f), 0.0f,                     1.0f);                                                                                    }

// The cell at (`x`, `z`), or null outside the grid.
inline Gobj::Cell* Gobj::getCell(f32 x, f32 z) {
    s32 column = static_cast<s32>(z / 20.0f) + m_Columns / 2;
    if (column < 0 || column >= m_Columns) {
        return nullptr;
    }
    s32 row = static_cast<s32>(x / 20.0f) + m_Rows / 2;
    if (row < 0 || row >= m_Rows) {
        return nullptr;
    }
    s32 index = column + row * m_Columns;
    if (index < 0 || index >= m_CellCount) {
        return nullptr;
    }
    if (static_cast<u32>(index) >= m_Cells.size() || m_Cells.data() == nullptr) {
        return nullptr;
    }
    return &m_Cells[index];
}

Gobj::Gobj() : m_Unknown09(false), m_Rows(0), m_Columns(0), m_CellCount(0) {
    m_Mario.m_Reset = false;
    m_Mario.m_Time = 0.0f;
    m_Party.m_Reset = false;
    m_Party.m_Time = 0.0f;
    m_Enabled = true;
}

// 0x7100838e3c
Gobj::~Gobj() {
    if (m_Enabled) {
        m_Enabled = false;
    }
}

// 0x710083904c
void Gobj::Update() {
    for (std::vector<Entry*>::iterator it = m_Crushed.begin(); it != m_Crushed.end();) {
        Entry* entry = *it;
        if (entry->m_Time > 0.0f) {
            entry->m_Time -= sys::time::g_TimeManager->m_Timers[1].m_Rate;
            ++it;
            continue;
        }
        gfx::GobjManager::ModelEntry* model = entry->m_Model;
        gfx::GobjGroup* data = model->m_Owner->m_Groups[model->m_GroupIndex].m_Data.get();
        s32 slot;
        if (data == nullptr || (slot = model->m_StateSlots[entry->m_Instance]) < 0 || !entry->m_Crushed ||
            data->m_InstanceStates[slot] != gfx::GobjGroup::INSTANCE_STATE_GROWN) {
            ++it;
            continue;
        }
        // Grown back.
        entry->m_Crushed = false;
        // FAKE: branch weight: it decides the order of the blocks.
        if (__builtin_expect_with_probability(IsFieldQuiet(), 1, 0.45)) {
            math::Vec3 pos = (*it)->m_Position;
            if ((*it)->m_Kind == KIND_GRASS) {
                PLAY_ENTRY_SOUND("grass", **it, "SE_%s_Return", pos);
            } else if ((*it)->m_Kind == KIND_WHEAT) {
                PLAY_ENTRY_SOUND("wheat", **it, "SE_%s_Return", pos);
            } else {
                PLAY_ENTRY_SOUND("flower", **it, "SE_%s_Return", pos);
            }
        }
        it = m_Crushed.erase(it);
    }
}

// 0x7100839328
void Gobj::Prepare() {
    Clear();
    // The loop below counts the rows.
    m_Rows = 0;
    for (s32 x = -CELL_RANGE; x < CELL_RANGE; x += CELL_SIZE) {
        m_Columns = 0;
        for (s32 z = -CELL_RANGE; z < CELL_RANGE; z += CELL_SIZE) {
            Cell cell;
            cell.m_Min = math::Vec3(static_cast<f32>(x), 0.0f, static_cast<f32>(z));
            cell.m_Max = math::Vec3(static_cast<f32>(x + CELL_SIZE), 0.0f, static_cast<f32>(z + CELL_SIZE));
            m_Cells.push_back(cell);
            m_Columns++;
            m_CellCount++;
        }
        m_Rows++;
    }

    gfx::GobjManager* gobj = gfx::g_Manager->m_GobjManager;
    for (gfx::GobjManager::ModelEntry& model : gobj->m_Models) {
        gfx::GobjManager::Group& group = model.m_Owner->m_Groups[model.m_GroupIndex];
        gfx::GobjGroup* data = group.m_Data.get();
        if (data == nullptr) {
            continue;
        }
        const char* name = group.m_Name;
        s32 kind;
        if (strstr(name, "Grass") != nullptr) {
            kind = KIND_GRASS;
        } else if (strstr(name, "Wheat") != nullptr) {
            kind = KIND_WHEAT;
        } else {
            kind = KIND_FLOWER;
        }
        // One radius for every instance: the shape's, or half the bounding box's diagonal.
        if (data->m_HasBoundingBox) {
            // The box flattened to XZ: subtracting the flattened corners keeps the lanes scalar.
            f32 radius = (math::Vec3(data->m_BoundingMax.get_x(), 0.0f, data->m_BoundingMax.get_z()) -
                          math::Vec3(data->m_BoundingMin.get_x(), 0.0f, data->m_BoundingMin.get_z())).Length();
            if (isnan(radius)) {
                radius = 0.0f;
            }
            radius *= 0.5f;
            for (s32 i = 0; i < static_cast<s32>(GetBatch(&model)->m_Instances.size()); i++) {
                math::Vec3 pos = GetInstancePosition(GetBatch(&model), i);
                Cell* cell = getCell(pos.get_x(), pos.get_z());
                if (cell == nullptr) {
                    continue;
                }
                Entry entry;
                entry.m_Position = pos;
                entry.m_Radius = radius;
                entry.m_Model = &model;
                entry.m_Instance = i;
                entry.m_Kind = kind;
                ClearCrushState(entry);
                entry.m_Name = name;
                cell->m_Entries.push_back(entry);
            }
        } else {
            f32 radius = data->m_Shape->m_Radius;
            for (s32 i = 0; i < static_cast<s32>(GetBatch(&model)->m_Instances.size()); i++) {
                math::Vec3 pos = GetInstancePosition(GetBatch(&model), i);
                Cell* cell = getCell(pos.get_x(), pos.get_z());
                if (cell == nullptr) {
                    continue;
                }
                Entry entry;
                entry.m_Position = pos;
                entry.m_Radius = radius;
                entry.m_Model = &model;
                entry.m_Instance = i;
                entry.m_Kind = kind;
                ClearCrushState(entry);
                entry.m_Name = name;
                cell->m_Entries.push_back(entry);
            }
        }
    }
    m_Mario.m_Reset = true;
    m_Party.m_Reset = true;
}

// 0x7100839c54
void Gobj::Clear() {
    m_Cells.clear();
    m_Cells.shrink_to_fit();
    m_Crushed.clear();
    m_Crushed.shrink_to_fit();
    m_CellCount = 0;
    m_Rows = 0;
    m_Columns = 0;
}

// 0x7100839e98
void Gobj::Crush(gfx::GobjManager::ModelEntry* model, s32 instance) {
    if (model->m_Owner->m_Groups[model->m_GroupIndex].m_Data == nullptr || !IsFieldQuiet()) {
        return;
    }
    math::Vec3 pos = GetInstancePosition(GetBatch(model), instance);
    Cell* cell = getCell(pos.get_x(), pos.get_z());
    if (cell == nullptr) {
        return;
    }
    if (cell->m_Entries.empty()) {
        return;
    }
    Entry* first = cell->m_Entries.data();
    size_t offset = 0;
    u8* next;
    do {
        Entry& entry = *reinterpret_cast<Entry*>(reinterpret_cast<u8*>(first) + offset);
        offset += sizeof(Entry);
        // FAKE: FAKE_VALUE: keep main's byte-offset IV (add x21, begin, off) instead of LSR's pointer IV.
        FAKE_VALUE(offset);
        if (DistanceXZ(pos, entry.m_Position) < entry.m_Radius && entry.m_Model == model) {
            if (entry.m_Kind == KIND_GRASS) {
                PLAY_ENTRY_SOUND("grass", entry, "SE_%s_Crush", pos);
            } else if (entry.m_Kind == KIND_WHEAT) {
                PLAY_ENTRY_SOUND("wheat", entry, "SE_%s_Crush", pos);
            } else {
                PLAY_ENTRY_SOUND("flower", entry, "SE_%s_Crush", pos);
            }
            if (entry.m_Crushed) {
                return;
            }
            entry.m_Time = 0.0f;
            entry.m_Crushed = true;
            m_Crushed.push_back(&entry);
            return;
        }
        next = reinterpret_cast<u8*>(&entry + 1);
    } while (next != reinterpret_cast<u8*>(&*cell->m_Entries.end()));
}

// 0x710083a354
void Gobj::Touch(Walker& walker, const math::Vec3& pos) {
    if (walker.m_Reset) {
        walker.m_Position = pos;
        walker.m_Reset = false;
        walker.m_Time = 0.0f;
        return;
    }
    math::Vec3 last = walker.m_Position;
    walker.m_Position = pos;
    f32 moved = DistanceXZ(last, pos);
    if (moved < 0.2f) {
        // Standing still.
        walker.m_Time = 0.0f;
        return;
    }
    if (moved >= 1.0f) {
        // Too far for a step: start over from the next position.
        walker.m_Reset = true;
        return;
    }
    wld::fld::Manager* field = wld::fld::g_Manager;
    walker.m_Time += field->m_Timer->m_Rate;
    if (walker.m_Time < 6.0f || !IsFieldQuiet()) {
        return;
    }
    Cell* cell = getCell(pos.get_x(), pos.get_z());
    if (cell == nullptr) {
        return;
    }
    for (Entry& entry : cell->m_Entries) {
        if (DistanceXZ(pos, entry.m_Position) < entry.m_Radius) {
            math::Vec3 entryPos = entry.m_Position;
            char name[0x100];
            if (entry.m_Kind == KIND_GRASS) {
                sprintf(name, "SE_%s_Touch", entry.m_Name);
                se::PlayPos("grass", name, fnd::Vec3(entryPos.get_x(), entryPos.get_y(), entryPos.get_z()),
                            Fade(0.0f), 0.0f, 1.0f);
            } else if (entry.m_Kind == KIND_WHEAT) {
                sprintf(name, "SE_%s_Touch", entry.m_Name);
                se::PlayPos("wheat", name, fnd::Vec3(entryPos.get_x(), entryPos.get_y(), entryPos.get_z()),
                            Fade(0.0f), 0.0f, 1.0f);
            } else {
                sprintf(name, "SE_%s_Touch", entry.m_Name);
                se::PlayPos("flower", name, fnd::Vec3(entryPos.get_x(), entryPos.get_y(), entryPos.get_z()),
                            Fade(0.0f), 0.0f, 1.0f);
            }
            return;
        }
    }
}

}  // namespace snd
