// The field's crowd NPCs (wld::fld::nannpc): the table the map natives fill, drawn by the large
// crowd (MassWork, the GameCube release's ext driver) that SetupWithCount sets up.

#include <cstdio>
#include <cstring>
#include <random>

#include "fake.h"
#include "math/matrix.h"
#include "math/random.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "sys/qqsort.h"
#include "wld/fld/nannpc.h"

namespace wld {
namespace fld {
namespace nannpc {

Work g_Work;              // 0x710255aaf0
char g_NameBuffer[0x10];  // 0x710255ab28
// 0x710255ab40: the unit's initialiser (0x710045d5a0) constructs both and registers their
// destructor (0x710045d3e0).
MassWork g_MassWork[2];

MassWork& GetMassWorkOutOfLine() {
    return GetMassWork();
}

// The crowd NPC `id` names: the first slot whose name matches, or null.
static inline NanNpc* FindNpc(const Id& id) {
    // The kind is read before the size test, the rest after it.
    s32 kind = id.kind;
    if (g_Work.tableSize < 1) {
        return nullptr;
    }
    s64 index = id.index;
    NanNpc* table = g_Work.table;
    for (s32 i = 0; i < g_Work.tableSize; i++) {
        NanNpc* npc = &table[i];
        const char* name;
        if (kind == ID_POINTER) {
            name = id.name;
        } else if (kind == ID_NAME) {
            name = id.name;
        } else if (kind == ID_INDEX) {
            sprintf(g_NameBuffer, "%06x", (s32)index);
            name = g_NameBuffer;
            table = g_Work.table;
        } else {
            name = nullptr;
        }
        if (strcmp(npc->name, name) == 0) {
            return npc;
        }
    }
    return nullptr;
}

// The crowd NPC flags Separate reads.
const u16 NFLAG_FIXED_PUSH = 2;  // pushes the others by a fixed 0.1 rather than by its speed
const u16 NFLAG_SEPARATE = 4;    // takes part in the separation

// `v` in the ground plane, scaled to length 1; (1, 0, 0) for the zero vector.
static math::Vec3 GroundDir(const math::Vec3& v) {
    math::Vec3 dir = v;
    dir.set_y(0.0f);
    if (math::Vec3Static::Distance(math::Vec3Static::Zero(), dir) == 0.0f) {
        dir.set_x(1.0f);
    }
    dir.Normalize();
    return dir;
}

// Whether `pos` is inside the box from `min` to `max` in the ground plane.
static bool InArea(const math::Vec3& pos, const math::Vec3& min, const math::Vec3& max) {
    return pos.get_x() > min.get_x() && max.get_x() > pos.get_x() && pos.get_z() > min.get_z() &&
           max.get_z() > pos.get_z();
}

// 0x710045bb50
void Separate() {
    // The two boxes the NPCs are kept in: muj_00's, or the other map's deck (the declaration order gives main's registers).
    bool muj00 = strcmp(pouch::g_PouchData->mapName.c_str(), "muj_00") == 0;
    const math::Vec3 areaMin1 = muj00 ? math::Vec3(-27.5f, 0.0f, -54.0f) : math::Vec3(22.5f, 0.0f, -11.2f);
    const math::Vec3 areaMax0 = muj00 ? math::Vec3(-2.5f, 0.0f, -34.2f) : math::Vec3(29.1f, 0.0f, -2.7f);
    const math::Vec3 areaMax1 = muj00 ? math::Vec3(-2.5f, 0.0f, -30.0f) : math::Vec3(43.5f, 0.0f, -2.7f);
    const math::Vec3 areaMin0 = muj00 ? math::Vec3(-30.5f, 0.0f, -54.0f) : math::Vec3(22.0f, 0.0f, -14.2f);

    // Each pair closer than the first's width pushes apart; one just in front steps back.
    for (NanNpc* npc = g_Work.table; npc < g_Work.table + g_Work.tableSize; npc++) {
        if (!(npc->flags & NFLAG_SEPARATE)) {
            continue;
        }
        f32 strength = (npc->flags & NFLAG_FIXED_PUSH)
                           ? 0.1f
                           : math::Vec3Static::Distance(math::Vec3Static::Zero(), npc->velocity) * 0.44f;
        for (NanNpc* other = g_Work.table; other < g_Work.table + g_Work.tableSize; other++) {
            if ((other->flags & NFLAG_SEPARATE) && other != npc) {
                math::Vec3 diff = npc->pos - other->pos;
                f32 dist = diff.XZ().Length();
                if (dist <= npc->width) {
                    math::Vec3 dir;
                    dir = GroundDir(diff);
                    math::Vec3 push;
                    push = dir * strength;
                    npc->velocity = npc->velocity + push;
                    other->velocity = other->velocity - push;
                }
                if (dist <= 3.0f) {
                    f32 dz = other->pos.get_z() - npc->pos.get_z();
                    if (dz >= 0.0f && dz < 0.1f) {
                        npc->pos.set_z(npc->pos.get_z() - 0.01f);
                    }
                }
                // FAKE: keeps the end of this block apart from the loop's step, where SimplifyCFG merges them. GVN can
                // then load the table and its size once more here and carry them over the skipped NPCs, as main does.
                FAKE_BARRIER();
            }
        }
    }

    // The NPCs that move by themselves are drawn back toward where they were, and stepped back
    // (at most 50 times) until they stand in one of the boxes.
    for (NanNpc* npc = g_Work.table; npc < g_Work.table + g_Work.tableSize; npc++) {
        if ((npc->flags & (NFLAG_FIXED_PUSH | NFLAG_SEPARATE)) != NFLAG_SEPARATE) {
            continue;
        }
        math::Vec3 back = npc->prevPos - npc->pos;
        back.set_y(0.0f);
        if (math::Vec3Static::Distance(math::Vec3Static::Zero(), back) > npc->width * 0.8f) {
            back.Normalize();
            math::Vec3 dir;
            dir = back;
            math::Vec3 push;
            push = dir * 0.1f;
            npc->velocity = npc->velocity + push;
        }
        for (s32 i = 0; i < 50; i++) {
            if (InArea(npc->pos, areaMin0, areaMax0) || InArea(npc->pos, areaMin1, areaMax1)) {
                break;
            }
            math::Vec3 dir;
            dir = GroundDir(npc->prevPos - npc->pos);
            math::Vec3 step;
            step = dir * 0.075f;
            npc->pos = npc->pos + step;
        }
    }

    // The push moves the NPC and dies down.
    for (NanNpc* npc = g_Work.table; npc < g_Work.table + g_Work.tableSize; npc++) {
        if (!(npc->flags & NFLAG_SEPARATE)) {
            continue;
        }
        math::Vec3 velocity = npc->velocity;
        velocity.set_y(0.0f);
        f32 speed = math::Vec3Static::Distance(math::Vec3Static::Zero(), velocity) * 0.6f;
        npc->pos = npc->pos + velocity;
        velocity.Normalize();
        math::Vec3 dir;
        dir = velocity;
        npc->velocity = dir * speed;
    }
}

// 0x710045c3c0
void Update() {
    s32 num = GetMassWork().num;
    for (s32 i = num - 1; i >= 0; i--) {
        NanNpc& npc = g_Work.table[i];
        if (npc.name[0] != '\0' && npc.update != nullptr) {
            npc.update(&npc);
        }
    }
}

// 0x710045c470
void UpdateWithAnime() {
    s32 num = GetMassWork().num;
    for (s32 i = num - 1; i >= 0; i--) {
        NanNpc& npc = g_Work.table[i];
        if (npc.name[0] == '\0') {
            continue;
        }
        if (npc.update != nullptr) {
            npc.update(&npc);
        }
        s16 anime;
        if (npc.animeTable == nullptr) {
            anime = npc.anime;
        } else {
            // Each NPC steps through its table with its own phase (the square of its index).
            u32 frame = pouch::g_PouchData->vCount + i * i;
            s32 idx = frame % npc.animeNum;
            anime = npc.animeTable[idx];
            npc.anime = anime;
        }
        npc.paper->texId = anime;
        npc.paper->dir = -npc.dir;
        bool hidden = (npc.flags & 2) != 0;
        // The flags and the paper are read before the test; the later stores read npc.paper again (main's
        // load order).
        Paper* paper = npc.paper;
        if (hidden) {
            // Hidden: out of sight below the map.
            paper->pos.set_x(0.0f);
            npc.paper->pos.set_y(-1000.0f);
            npc.paper->pos.set_z(0.0f);
        } else {
            paper->pos.set_x(npc.pos.get_x());
            npc.paper->pos.set_y(npc.pos.get_y());
            npc.paper->pos.set_z(npc.pos.get_z());
        }
    }
}

// 0x710045c600
void Setup(const Entry* entries, const u16* animeIds, void (*init)(), void (*main)(), s32 count) {
    memset(&g_Work, 0, sizeof(g_Work));
    g_Work.tableSize = count;
    g_Work.table = static_cast<NanNpc*>(g_ScriptAllocator.Allocate(count * sizeof(NanNpc), 0x20));
    memset(g_Work.table, 0, g_Work.tableSize * sizeof(NanNpc));
    g_Work.sortTable = static_cast<SortEntry*>(g_ScriptAllocator.Allocate(g_Work.tableSize * sizeof(SortEntry), 0x20));
    memset(g_Work.sortTable, 0, g_Work.tableSize * sizeof(SortEntry));
    g_Work.animeIds = static_cast<u16*>(g_ScriptAllocator.Allocate(10 * sizeof(u16), 0x20));
    memset(g_Work.animeIds, 0, 10 * sizeof(u16));
    g_Work.preFunc = nullptr;
    g_Work.mainFunc = Update;
    g_Work.subFunc = nullptr;
    SetupWithCount(g_Work.tableSize, entries, init != nullptr ? init : InitPoses, main != nullptr ? main : Main,
                   Sort);
    for (s32 i = 0; i < g_Work.tableSize; i++) {
        NanNpc& npc = g_Work.table[i];
        npc.name[0] = '\0';
        npc.paper = nullptr;
        npc.flags = 0;
        *reinterpret_cast<u16*>(npc.pad_1a) = 0;
        npc.pos = math::Vec3(0.0f, -1000.0f, 0.0f);
        npc.hpos = math::Vec3(0.0f, 0.0f, 0.0f);
        npc.prevPos = math::Vec3(0.0f, -1000.0f, 0.0f);
        npc.height = 32.0f;
        npc.width = 32.0f;
        npc.startTime = 0;
        npc.animeTable = nullptr;
        npc.animeNum = 0;
        npc.anime = 0;
        npc.dir = 0.0f;
        npc.update = nullptr;
    }
    // The motion pairs, up to the first 0xffff.
    if (animeIds != nullptr) {
        for (s32 i = 0; i < 10 && animeIds[i] != 0xffff; i += 2) {
            g_Work.animeIds[i] = animeIds[i];
            g_Work.animeIds[i + 1] = animeIds[i + 1];
        }
    }
}

// 0x710045c830
void Sort() {
    if (!(g_Work.flags & 1)) {
        return;
    }
    for (s32 i = GetMassWork().num - 1; i >= 0; i--) {
        NanNpc& npc = g_Work.table[i];
        SortEntry& entry = g_Work.sortTable[i];
        entry.index = i;
        entry.depth = npc.pos.get_z();
    }
    qqsort(g_Work.sortTable, static_cast<u32>(g_Work.tableSize), sizeof(SortEntry), CompareSort);
}

// 0x710045ca00
void InitPoses() {
    MassWork& work = GetMassWork();
    s32 num = work.num;
    MassNpc* pose = work.table.get();
    for (s32 i = num; i > 0; i--, pose++) {
        pose->flags = 3;
        pose->dir = 0.0f;
        pose->mtx = math::Mtx43::Identity();
        pose->pos = math::Vec3(0.0f, -1000.0f, 0.0f);
    }
}

// 0x710045cb60
void Main() {
    if (g_Work.preFunc != nullptr) {
        g_Work.preFunc();
    }
    if (g_Work.mainFunc != nullptr) {
        g_Work.mainFunc();
    }
    if (g_Work.subFunc != nullptr) {
        g_Work.subFunc();
    }
}

// 0x710045cbb0
void AddNpc(__attribute__((noescape)) const Id& id) {
    auto* tableRef = &GetMassWork().table;
    // FAKE: keeps the crowd-table select in the entry block as one load of the picked
    // address (InstCombine would load both tables); volatile so it is not sunk into the
    // preheader, where a plain asm splits the scheduling region (docs/FAKES.md).
    FAKE_VALUE_VOLATILE(tableRef);
    MassNpc* pose = tableRef->get();
    NanNpc* table = g_Work.table;
    for (s32 i = 0; i < g_Work.tableSize; i++, pose++) {
        NanNpc& npc = table[i];
        const char* idName = id.name;
        const char* name;
        // FAKE: branch weights give main's block order: pointer first, then the
        // name/none select, index (sprintf) last.
        if (__builtin_expect_with_probability(id.kind == ID_POINTER, 1, 0.375)) {
            name = idName;
        } else if (!__builtin_expect_with_probability(id.kind == ID_INDEX, 1, 0.375)) {
            const bool nn = id.kind != ID_NAME;
            // FAKE: a second use of the compare stops InstCombine turning select(ne, null, name)
            // into select(eq, name, null); main has `csel x2, xzr, x2, ne` (strcpy of a null name
            // is undefined anyway).
            __builtin_assume(nn || idName != nullptr);
            name = nn ? nullptr : idName;
        } else {
            sprintf(g_NameBuffer, "%06x", (s32)id.index);
            name = g_NameBuffer;
            table = g_Work.table;
        }
        if (npc.paper == nullptr) {
            strcpy(npc.name, name);
            npc.paper = reinterpret_cast<Paper*>(pose);
            npc.flags = 0;
            *reinterpret_cast<u16*>(npc.pad_1a) = 0;
            npc.pos = math::Vec3(0.0f, -1000.0f, 0.0f);
            npc.hpos = math::Vec3(0.0f, 0.0f, 0.0f);
            npc.prevPos = math::Vec3(0.0f, -1000.0f, 0.0f);
            npc.height = 32.0f;
            npc.width = 32.0f;
            npc.startTime = 0;
            npc.animeNum = 0;
            npc.dir = 0.0f;
            pose->dir = -0.0f;
            return;
        }
    }
}


// 0x710045cd20
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void SetSize(__attribute__((noescape)) const Id& id, f32 height, f32 width) {
    // The NPC is assumed to exist: the search has no end.
    s32 kind = id.kind;
    s64 index = id.index;
    NanNpc* table = g_Work.table;
    NanNpc* npc;
    for (s64 i = 0;; i++) {
        npc = &table[i];
        const char* name;
        if (kind == ID_INDEX) {
            sprintf(g_NameBuffer, "%06x", (s32)index);
            name = g_NameBuffer;
            table = g_Work.table;
        } else if (kind == ID_NAME) {
            name = id.name;
        } else if (kind == ID_POINTER) {
            name = id.name;
        } else {
            name = nullptr;
        }
        if (strcmp(npc->name, name) == 0) {
            break;
        }
    }
    npc->height = height;
    npc->width = width;
}

// The table setter's body, inlined into both overloads (main has a copy in the Id overload).
static inline void SetAnimeTableCore(NanNpc* npc, const s16* table, f32 rate) {
    s32 num = 0;
    while (table[num] != -1) {
        num++;
    }
    if (num == 0) {
        npc->animeNum = 0;
        npc->animeTable = nullptr;
        return;
    }
    npc->animeNum = 1;
    if (rate >= 0.0f && rate < 1.0f) {
        npc->animeTable = &table[(s32)(num * rate)];
        return;
    }
    if (rate == 1.0f) {
        npc->animeTable = table + num - 1;
        return;
    }
    std::uniform_real_distribution<f32> dist(0.0f, 1.0f);
    npc->animeTable = &table[(s32)(num * dist(math::g_RandomEngine))];
}

// 0x710045ce60
void SetAnimeTable(NanNpc* npc, const s16* table, f32 rate) {
    SetAnimeTableCore(npc, table, rate);
}

// 0x710045cfb0
void SetAnimeTable(const Id& id, const s16* table, f32 rate) {
    NanNpc* npc = nullptr;
    if (g_Work.tableSize > 0) {
        // The id is copied first: its kind and name are read once, before the searches.
        Id key = id;
        NanNpc* npcs = g_Work.table;
        if (key.kind == ID_POINTER) {
            for (s32 i = 0; i < g_Work.tableSize; i++) {
                if (strcmp(npcs[i].name, key.name) == 0) {
                    npc = &npcs[i];
                    break;
                }
            }
        } else if (key.kind == ID_NAME) {
            for (s32 i = 0; i < g_Work.tableSize; i++) {
                if (strcmp(npcs[i].name, key.name) == 0) {
                    npc = &npcs[i];
                    break;
                }
            }
        } else if (key.kind == ID_INDEX) {
            for (s32 i = 0; i < g_Work.tableSize; i++) {
                sprintf(g_NameBuffer, "%06x", (s32)key.index);
                if (strcmp(npcs[i].name, g_NameBuffer) == 0) {
                    npc = &npcs[i];
                    break;
                }
                // sprintf may move the table: read again for the next slot.
                npcs = g_Work.table;
            }
        } else {
            for (s32 i = 0; i < g_Work.tableSize; i++) {
                if (strcmp(npcs[i].name, nullptr) == 0) {
                    npc = &npcs[i];
                    break;
                }
            }
        }
    }
    SetAnimeTableCore(npc, table, rate);
}

// 0x710045d250
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void SetNFlag(__attribute__((noescape)) const Id& id, s32 clear, u32 flag) {
    NanNpc* npc = FindNpc(id);
    if (clear == 0) {
        npc->flags |= flag;
    } else {
        // FAKE: barrier (docs/FAKES.md): keeps each arm's load and store apart, so the store
        // through the possibly null `npc` is not merged below the test and the not-found path
        // is kept.
        FAKE_BARRIER();
        npc->flags &= ~flag;
    }
}

// 0x710045d3c0
s32 CompareSort(const void* a, const void* b) {
    f32 depthA = static_cast<const SortEntry*>(a)->depth;
    f32 depthB = static_cast<const SortEntry*>(b)->depth;
    if (depthA < depthB) {
        return 1;
    }
    return depthA > depthB ? -1 : 0;
}

}  // namespace nannpc
}  // namespace fld
}  // namespace wld
