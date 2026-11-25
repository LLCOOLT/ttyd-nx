// The field's map links (wld::fld::maplink::LinkNode, wld::fld::maplink::Manager).

#include <string.h>

#include "as/string.h"
#include "script/game.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/handle.h"

namespace wld {
namespace fld {
namespace maplink {

LinkNode::~LinkNode() { clear(); }

void LinkNode::clear() {
    m_Name.clear();
    m_NextMap.clear();
    m_NextName.clear();
    m_ForceChange = false;
    m_NextGroup.clear();
    m_Kind.clear();
    m_Locate.clear();
    m_Angle = 0.0f;
    m_GoalLocate.clear();
    m_EnterLocate.clear();
    m_Dir.clear();
    m_DirSub.clear();
    m_DokanLobj.clear();
    m_DokanAnim.clear();
    m_DokanCamera.clear();
    m_DokanAnimIndex = 0;
    m_DokanReverse = false;
    m_EnterFunc.clear();
    m_ExitFunc.clear();
    m_DoorToDoor = false;
    m_DoorDown = false;
    m_DoorType = 0;
    m_LinkType = -1;
    m_Walk[0] = false;
    m_Walk[1] = false;
    m_ExitFadeOut.clear();
    m_NextFadeIn.clear();
    m_Option = false;
}

void LinkNode::copy(const LinkNode& link) {
    m_Name = link.m_Name;
    m_NextMap = link.m_NextMap;
    m_NextName = link.m_NextName;
    m_ForceChange = link.m_ForceChange;
    m_NextGroup = link.m_NextGroup;
    m_Kind = link.m_Kind;
    m_Locate = link.m_Locate;
    m_Angle = link.m_Angle;
    m_GoalLocate = link.m_GoalLocate;
    m_EnterLocate = link.m_EnterLocate;
    m_Dir = link.m_Dir;
    m_DirSub = link.m_DirSub;
    m_DokanLobj = link.m_DokanLobj;
    m_DokanAnim = link.m_DokanAnim;
    m_DokanCamera = link.m_DokanCamera;
    m_DokanAnimIndex = link.m_DokanAnimIndex;
    m_DokanReverse = link.m_DokanReverse;
    m_EnterFunc = link.m_EnterFunc;
    m_ExitFunc = link.m_ExitFunc;
    m_DoorToDoor = link.m_DoorToDoor;
    m_DoorDown = link.m_DoorDown;
    m_DoorType = link.m_DoorType;
    m_LinkType = link.m_LinkType;
    m_Walk[0] = link.m_Walk[0];
    m_Walk[1] = link.m_Walk[1];
    m_ExitFadeOut = link.m_ExitFadeOut;
    m_NextFadeIn = link.m_NextFadeIn;
    m_Option = link.m_Option;
}

f32 LinkNode::getDirection() {
    const char* kind = m_Kind.c_str();
    if (strcmp(kind, "土管：上") == 0) {
        return m_Angle;
    }
    if (strcmp(kind, "セーブ") == 0) {
        return m_Angle;
    }
    f32 angle = m_Angle;
    // The angle measured the other way round, from the side: brought into [0, 360), turned by -90
    // into [-180, 180), then mirrored about 90.
    f32 wrapped = angle - static_cast<f32>(static_cast<s32>(angle / 360.0f)) * 360.0f;
    if (wrapped < 0.0f) {
        wrapped += 360.0f;
    }
    f32 side = wrapped - 90.0f;
    if (side >= 180.0f) {
        side -= 360.0f;
    }
    f32 direction = 90.0f - side;
    if (direction < 0.0f) {
        direction += 360.0f;
    }
    if (strcmp(kind, "土管：下") == 0 || strcmp(kind, "背景土管：下") == 0) {
        if (angle < 0.0f) {
            return angle;
        }
    }
    return direction;
}

s32 Manager::getLinkType(const char* kind) {
    if (strncmp(kind, "ベロ", strlen("ベロ")) == 0) {
        return LINK_TYPE_BERO;
    }
    if (strncmp(kind, "背景ベロ", strlen("背景ベロ")) == 0) {
        return LINK_TYPE_BERO_BG;
    }
    if (strncmp(kind, "背景ドアベロ", strlen("背景ドアベロ")) == 0) {
        return LINK_TYPE_BERO_DOOR_BG;
    }
    if (strncmp(kind, "土管", strlen("土管")) == 0) {
        return LINK_TYPE_DOKAN;
    }
    if (strncmp(kind, "背景土管", strlen("背景土管")) == 0) {
        return LINK_TYPE_DOKAN_BG;
    }
    if (strncmp(kind, "ドア", strlen("ドア")) == 0) {
        return LINK_TYPE_DOOR;
    }
    if (strncmp(kind, "ゴール", strlen("ゴール")) == 0) {
        return LINK_TYPE_GOAL;
    }
    if (strncmp(kind, "セーブ", strlen("セーブ")) == 0) {
        return LINK_TYPE_SAVE;
    }
    if (strncmp(kind, "イベント", strlen("イベント")) == 0) {
        return LINK_TYPE_EVENT;
    }
    if (strncmp(kind, "落とし穴", strlen("落とし穴")) == 0) {
        return LINK_TYPE_PITFALL;
    }
    if (strncmp(kind, "背景落とし穴", strlen("背景落とし穴")) == 0) {
        return LINK_TYPE_PITFALL_BG;
    }
    if (strncmp(kind, "階段：上り", strlen("階段：上り")) == 0) {
        return LINK_TYPE_STAIR_UP;
    }
    if (strncmp(kind, "階段：下り", strlen("階段：下り")) == 0) {
        return LINK_TYPE_STAIR_DOWN;
    }
    return -1;
}

bool Manager::getGoalPos(s32 index, f32& x, f32& y, f32& z, bool checkGround) {
    LinkNode* link = get(index);
    if (link == nullptr) {
        x = 0.0f;
        y = 0.0f;
        z = 0.0f;
        return false;
    }
    wld::Handle<LinkNode> handle(link);
    const char* goal = link->m_GoalLocate.c_str();
    if (*goal == 0) {
        return false;
    }
    if (strcmp(goal, "none") == 0) {
        return false;
    }
    math::Vec3 pos = g_Manager->m_ColManager->getBoundingShapePos(goal);
    math::Vec3 size = g_Manager->m_ColManager->getBoundingShapeSize(handle.get()->goalLocateOrNull());
    if (!checkGround) {
        x = pos.get_x();
        y = pos.get_y() - size.get_y();
        z = pos.get_z();
        return true;
    }
    CollisionSegment segment(pos, math::Vec3(pos.get_x(), pos.get_y() + -100.0f, pos.get_z()));
    CollisionResult result;
    bool hit = g_CollisionScene->checkFloor(segment, &result);
    if (hit) {
        x = pos.get_x();
        y = result.m_Pos.get_y();
        z = pos.get_z();
    } else {
        z = 0.0f;
        y = 0.0f;
        x = 0.0f;
    }
    return hit;
}

// The side of the map a link of type `type` is on.
static s32 GetLinkSide(s32 type) {
    switch (type) {
    case LINK_TYPE_BERO_BG:
    case LINK_TYPE_BERO_DOOR_BG:
    case LINK_TYPE_DOKAN_BG:
    case LINK_TYPE_PITFALL_BG:
        return Manager::SIDE_BACK;
    default:
        return Manager::SIDE_FRONT;
    }
}

// Whether `gmap` is the map called `name`.
static bool IsMapName(const gmap::Gmap* gmap, const char* name) { return strcmp(name, gmap->m_Name) == 0; }

// Whether the player walks out through a link of type `type`.
static bool IsWalkLink(s32 type) {
    switch (type) {
    case LINK_TYPE_BERO:
    case LINK_TYPE_BERO_BG:
    case LINK_TYPE_BERO_DOOR_BG:
    case LINK_TYPE_DOKAN:
    case LINK_TYPE_DOKAN_BG:
    case LINK_TYPE_PITFALL:
    case LINK_TYPE_PITFALL_BG:
        return true;
    default:
        return false;
    }
}

void Manager::exit(const char* name, bool start) {
    LinkNode* link = find(name);
    m_Flags &= ~FLAG_EXIT_EVENT;
    const char* nextMap = link->nextMapOrNull();
    gmap::Gmap* gmap = g_Manager->m_GmapManager->getGmap();
    // A link to the loaded map that the player walks through keeps what the player entered by.
    bool keepEnter = false;
    if (!link->m_ForceChange && IsMapName(gmap, nextMap)) {
        s32 type = link->getType();
        if (start && IsWalkLink(type)) {
            m_Flags |= FLAG_EXIT_CANCEL;
            keepEnter = true;
        } else if (type == LINK_TYPE_GOAL) {
            m_Flags |= FLAG_EXIT_CANCEL;
        } else {
            m_Flags &= ~FLAG_EXIT_CANCEL;
        }
    } else {
        m_Flags &= ~FLAG_EXIT_CANCEL;
    }
    if (!keepEnter) {
        m_EnterName = static_cast<const char*>(nullptr);
        m_EnterLink.clear();
    }
    switch (link->getType()) {
    case LINK_TYPE_BERO:
    case LINK_TYPE_BERO_BG:
    case LINK_TYPE_BERO_DOOR_BG:
    case LINK_TYPE_DOKAN:
    case LINK_TYPE_DOKAN_BG:
    case LINK_TYPE_DOOR:
    case LINK_TYPE_PITFALL:
    case LINK_TYPE_PITFALL_BG:
    case LINK_TYPE_STAIR_UP:
    case LINK_TYPE_STAIR_DOWN: {
        m_ExitLink.copy(*link);
        m_Flags |= FLAG_EXIT;
        m_ArriveId = m_ExitLink.nameOrNull();
        LinkNode* next = find(m_ExitLink.nextNameOrNull());
        if (next != nullptr) {
            m_ArriveSide = GetLinkSide(getLinkType(next->m_Kind.c_str()));
        } else {
            m_ArriveSide = SIDE_FRONT;
        }
        break;
    }
    case LINK_TYPE_GOAL:
    case LINK_TYPE_EVENT:
        m_ExitLink.copy(*link);
        m_Flags |= FLAG_EXIT;
        m_ArriveId = m_ExitLink.nameOrNull();
        m_ArriveSide = SIDE_FRONT;
        break;
    default:
        break;
    }
}

// FAKE: noinline (see FAKES.md): the gmap natives call these two.
__attribute__((noinline)) const char* Manager::getExitFadeOut(const char* name) {
    LinkNode* link = find(name);
    if (link == nullptr) {
        return nullptr;
    }
    const char* fade = link->m_ExitFadeOut.c_str();
    return *fade != 0 ? fade : nullptr;
}

__attribute__((noinline)) const char* Manager::getNextFadeIn(const char* name) {
    LinkNode* link = find(name);
    if (link == nullptr) {
        return nullptr;
    }
    const char* fade = link->m_NextFadeIn.c_str();
    return *fade != 0 ? fade : nullptr;
}

void Manager::selectSameLocateLink(const char* name) {
    if (name == nullptr) {
        return;
    }
    LinkNode* link = find(name);
    if (link == nullptr) {
        return;
    }
    wld::Handle<LinkNode> handle(link);
    const char* locate = link->locateOrNull();
    if (locate == nullptr) {
        return;
    }
    // Cancels the exit cases of every link at the same locator, then takes back the link's own.
    for (size_t i = 0; i < m_Count; i++) {
        LinkNode* other = m_Links[i];
        const char* otherLocate = other->locateOrNull();
        if (otherLocate != nullptr && strcmp(otherLocate, locate) == 0) {
            const char* otherName = other->nameOrNull();
            const char* func = other->getExitFunc();
            g_Manager->m_CasesManager->cancel(otherName, nullptr, func);
        }
    }
    LinkNode* self = handle.get();
    const char* selfName = self->nameOrNull();
    const char* func = self->getExitFunc();
    g_Manager->m_CasesManager->uncancel(selfName, nullptr, func);
}

}  // namespace maplink
}  // namespace fld
}  // namespace wld

// FAKE: an explicit instantiation of as::basic_string::append(const char*, size_t) (0x710055a538),
// whose copy in the game belongs to this unit. Explicit, it prevails over dbg's implicit copy, so
// the dbg natives call it without knowing that it returns its string; with dbg's own copy
// prevailing, the optimiser knows it.
template as::basic_string& as::basic_string::append(const char* s, size_t n);
