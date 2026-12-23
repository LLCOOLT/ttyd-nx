#pragma once

// The player's contacts of the frame, as the field's checks read them (the names RelayPoint, from
// the std::function<void(collision::hit::RelayPoint*)> of wld::fld::cases::ObjCheck, and
// RelayTable are invented; NAME_PROVENANCE.md). Each frame the table copies the player's hit
// records (and those of the partners that ride with Mario) into points, filed by collision group.

#include <functional>
#include <string>

#include "collision/hit/hit_info.h"
#include "types.h"

namespace wld {
namespace chr {
class Chr;
}  // namespace chr
}  // namespace wld

namespace collision {
namespace hit {

struct ShapeObj;

// Bits of RelayPoint::m_Flags.
enum RelayFlag {
    RELAY_FLAG_STAY = 0x1,
    RELAY_FLAG_ENTER = 0x2 | 0x1 | 0x8,  // 0xb
    RELAY_FLAG_LEAVE = 0x4,
    RELAY_FLAG_FIRST_STAY = 0x10,   // on the first point of a group only
    RELAY_FLAG_FIRST_LEAVE = 0x40,
    RELAY_FLAG_FIRST_ENTER = 0xb0,
};

// What getPlace tells the field's checks.
enum RelayPlace {
    RELAY_PLACE_NONE = -1,
    RELAY_PLACE_SHAPE = 0,
    RELAY_PLACE_OTHER = 1,
    RELAY_PLACE_MESH = 5,
    RELAY_PLACE_MESH_SIDE = 6,
};

struct RelayPoint {
    RelayPoint() : m_Info(nullptr), m_Prev(nullptr), m_Next(nullptr), m_Shape(nullptr), m_Name(), m_Flags(0), m_ShapeGroup(0) {}

    // "<name>/<mesh name>", or the name alone when the hit has no mesh (0x710022270c).
    std::string getPath() const;
    // Whether the point is the one `path` names: a name, or "<name>/<mesh name>"
    // (0x7100222a98, 0x7100222ba0).
    bool isHit(const char* path) const;
    bool isHit(const std::string& path) const;
    // RELAY_PLACE_* for the kind of the hit (0x7100222f34).
    s32 getPlace() const;

    const HitInfo* m_Info;  // 0x00
    RelayPoint* m_Prev;     // 0x08
    RelayPoint* m_Next;     // 0x10: in the list of the group
    ShapeObj* m_Shape;      // 0x18: the shape of the other side
    std::string m_Name;     // 0x20
    u32 m_Flags;            // 0x38: RelayFlag
    u32 m_ShapeGroup;       // 0x3c: m_Shape's group
};
static_assert(sizeof(RelayPoint) == 0x40, "RelayPoint layout");

class RelayTable {
public:
    static const u32 POINT_MAX = 0x80;
    static const u32 GROUP_MAX = 0x20;

    RelayTable() : m_Count(0) {}
    // main destroys the used points here and again as the array's members (0x7100223048).
    // FAKE: noinline, so that it stays a call, as in main.
    __attribute__((noinline)) ~RelayTable() {
        for (size_t i = 0; m_Count > i; i++) {
            m_Points[i].~RelayPoint();
        }
        m_Count = 0;
    }

    // Rebuilds the points from the player's hit records (0x7100223114).
    void update();
    // The first point of group `group` that `path` names (0x7100223940).
    RelayPoint* find(u32 group, const wld::chr::Chr* chr, const char* path);
    // The next such point after `prev`, or the first when `prev` is null (0x7100223a94).
    RelayPoint* findNext(const RelayPoint* prev, u32 group, const wld::chr::Chr* chr, const char* path);
    // The first point of group `group` whose place is `place` (0x7100223bfc).
    RelayPoint* findKind(u32 group, s32 place);

    RelayPoint m_Points[POINT_MAX];     // 0x0000
    size_t m_Count;                     // 0x2000
    RelayPoint* m_Lists[GROUP_MAX];     // 0x2008
};
static_assert(sizeof(RelayTable) == 0x2108, "RelayTable layout");

// The table of the frame (a function-local static at 0x7102502b20, guard 0x7102504c28; main
// reaches it inline from many files).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) inline RelayTable& GetRelayTable() {
    static RelayTable s_Table;
    return s_Table;
}

// The attribute of the mesh the point of group `group` with place RELAY_PLACE_MESH hit, or 0
// (0x71002277d0).
u32 GetRelayMeshAttribute(u32 group);
// Calls `func` with every point of the groups in `groupMask`; false when there was none
// (0x71002279d0).
bool ForEachRelayPoint(u32 groupMask, const wld::chr::Chr* chr, std::function<void(RelayPoint*)> func);
// Whether the mesh node `node` of `chr`'s map model is `branch` or below it (0x71002278a0).
bool CheckBranch(wld::chr::Chr* chr, const char* branch, const char* node);

}  // namespace hit
}  // namespace collision
