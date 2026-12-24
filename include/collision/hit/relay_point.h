#pragma once

// The player's contacts of the frame, as the field's checks read them (the names RelayPoint, from the
// std::function<void(collision::hit::RelayPoint*)> of wld::fld::cases::ObjCheck, and RelayTable are
// invented). Each frame the table copies the player's hit records (and those of the partners that ride with
// Mario) into points, filed by HitPlace.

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

/** Bits of RelayPoint::m_Flags. */
enum RelayFlag {
    RELAY_FLAG_STAY = 0x1,
    RELAY_FLAG_ENTER = 0x1 | 0x2 | 0x8,
    RELAY_FLAG_LEAVE = 0x4,
    RELAY_FLAG_FIRST_STAY = 0x10,   // on the first point of a place only
    RELAY_FLAG_FIRST_LEAVE = 0x40,
    RELAY_FLAG_FIRST_ENTER = 0xb0,
};

struct RelayPoint {
    RelayPoint() : m_Info(nullptr), m_Prev(nullptr), m_Next(nullptr), m_Chr(nullptr), m_Name(), m_Flags(0), m_ShapeGroup(0) {}

    /** "<name>/<mesh name>", or the name alone when the hit has no mesh. */
    std::string getPath() const;
    /** Whether the point is the one `path` names: a name, or "<name>/<mesh name>". */
    bool isHit(const char* path) const;
    bool isHit(const std::string& path) const;
    /** The kind of the other side (HitObjType). */
    s32 getObjType() const;

    const HitInfo* m_Info;  // 0x00
    RelayPoint* m_Prev;     // 0x08
    RelayPoint* m_Next;     // 0x10: in the list of the place
    wld::chr::Chr* m_Chr;   // 0x18: the character of the other side
    std::string m_Name;     // 0x20
    u32 m_Flags;            // 0x38: RelayFlag
    u32 m_ShapeGroup;       // 0x3c: ShapeGroup of the shape of the other side
};
static_assert(sizeof(RelayPoint) == 0x40, "RelayPoint layout");

class RelayTable {
public:
    static const u32 POINT_MAX = 0x80;
    static const u32 PLACE_MAX = 0x20;

    RelayTable() : m_Count(0) {}
    /** The used points are destroyed here and again as the array's members. */
    // FAKE: noinline: the original calls it.
    __attribute__((noinline)) ~RelayTable() {
        for (size_t i = 0; m_Count > i; i++) {
            m_Points[i].~RelayPoint();
        }
        m_Count = 0;
    }

    /** Rebuilds the points from the player's hit records. */
    void update();
    /** The last point of place `place` that `path` names, or the first lasting one (RELAY_FLAG_STAY) of them. */
    RelayPoint* find(u32 place, const wld::chr::Chr* chr, const char* path);
    /** The same among the points after `prev`, or among all when `prev` is null. */
    RelayPoint* findNext(const RelayPoint* prev, u32 place, const wld::chr::Chr* chr, const char* path);
    /** The last point of place `place` whose other side is of the kind `objType`, or the first lasting one of them. */
    RelayPoint* findObjType(u32 place, s32 objType);

    RelayPoint m_Points[POINT_MAX];     // 0x0000
    size_t m_Count;                     // 0x2000
    RelayPoint* m_Lists[PLACE_MAX];     // 0x2008: by HitPlace
};
static_assert(sizeof(RelayTable) == 0x2108, "RelayTable layout");

/** The table of the frame. */
// Kept (possibly original): hidden visibility: other files reach the table directly.
__attribute__((visibility("hidden"))) inline RelayTable& GetRelayTable() {
    static RelayTable s_Table;
    return s_Table;
}

/** The attribute of the mesh the point of place `place` hit, or 0. */
u32 GetRelayMeshAttribute(u32 place);
/** Calls `func` with every point of the places in `placeMask` (a bit per HitPlace); false when there was none. */
bool ForEachRelayPoint(u32 placeMask, const wld::chr::Chr* chr, std::function<void(RelayPoint*)> func);
/** Whether the mesh node `node` of `chr`'s map model is `branch` or below it. */
bool CheckBranch(wld::chr::Chr* chr, const char* branch, const char* node);

}  // namespace hit
}  // namespace collision
