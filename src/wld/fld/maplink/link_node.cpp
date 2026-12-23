// A link of the field's map (wld::fld::maplink::LinkNode).

#include <string.h>

#include <new>
#include <stdio.h>

#include "as/string.h"
#include "fs/elf_file.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/handle.h"
#include "wld/res/res.h"

namespace wld {
namespace fld {
namespace maplink {

LinkNode::LinkNode(const LinkData& data) : HandlePtr(HANDLE_TYPE_WORLD) {
    clear();
    if (data.m_Name != nullptr) {
        m_Name = data.m_Name;
    }
    if (data.m_PlayerKind != nullptr) {
        m_PlayerKind = data.m_PlayerKind;
    }
    if (data.m_Kind != nullptr) {
        m_Kind = data.m_Kind;
    }
    if (data.m_Locate != nullptr) {
        m_Locate = data.m_Locate;
    }
    m_Angle = data.m_Angle;
    if (data.m_Dir != nullptr) {
        m_Dir = data.m_Dir;
    }
    if (data.m_DokanLobj != nullptr) {
        m_DokanLobj = data.m_DokanLobj;
    }
    if (data.m_DokanAnim != nullptr) {
        m_DokanAnim = data.m_DokanAnim;
    }
    if (data.m_DokanCamera != nullptr) {
        m_DokanCamera = data.m_DokanCamera;
    }
    m_DokanAnimIndex = data.m_DokanAnimIndex;
    m_DokanReverse = data.m_DokanReverse;
    if (data.m_GoalLocate != nullptr) {
        m_GoalLocate = data.m_GoalLocate;
    }
    if (data.m_EnterLocate != nullptr) {
        m_EnterLocate = data.m_EnterLocate;
    }
    if (data.m_NextMap != nullptr) {
        m_NextMap = data.m_NextMap;
    }
    if (data.m_NextName != nullptr) {
        m_NextName = data.m_NextName;
    }
    if (data.m_ForceChange) {
        m_ForceChange = true;
    }
    if (data.m_ExitFadeOut != nullptr) {
        m_ExitFadeOut = data.m_ExitFadeOut;
    }
    if (data.m_NextFadeIn != nullptr) {
        m_NextFadeIn = data.m_NextFadeIn;
    }
    if (data.m_DirSub != nullptr) {
        m_DirSub = data.m_DirSub;
    }
    if (data.m_EnterFunc != nullptr && strncmp(data.m_EnterFunc, "none", 4) != 0) {
        m_EnterFunc = data.m_EnterFunc;
    }
    if (data.m_ExitFunc != nullptr && strncmp(data.m_ExitFunc, "none", 4) != 0) {
        m_ExitFunc = data.m_ExitFunc;
    }
    m_DoorToDoor = data.m_DoorToDoor;
    m_DoorDown = data.m_DoorDown;
    m_DoorType = data.m_DoorType;
    m_Walk[0] = data.m_Walk[0];
    m_Walk[1] = data.m_Walk[1];
    m_LinkType = -1;
    m_Option = data.m_Option;
}

/** Empties the link. */
void LinkNode::clear() {
    m_Name.clear();
    m_NextMap.clear();
    m_NextName.clear();
    m_ForceChange = false;
    m_PlayerKind.clear();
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

/** Takes over everything of the link `link`. */
void LinkNode::copy(const LinkNode& link) {
    m_Name = link.m_Name;
    m_NextMap = link.m_NextMap;
    m_NextName = link.m_NextName;
    m_ForceChange = link.m_ForceChange;
    m_PlayerKind = link.m_PlayerKind;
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

/**
 * The direction the link faces, in degrees: the table's angle for pipes in the ground and save points,
 * turned into the player's for the rest.
 */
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

// FAKE: noinline: getType itself, the copy main calls where it does not inline it.
__attribute__((noinline)) s32 LinkNode::getTypeOutOfLine() {
    return getType();
}

}  // namespace maplink
}  // namespace fld
}  // namespace wld

// Kept (possibly original): an explicit instantiation of as::basic_string::append(const char*, size_t), whose
// copy in the game belongs to this unit. Explicit, it prevails over dbg's implicit copy, so the dbg natives
// call it without knowing that it returns its string; with dbg's own copy prevailing, the optimiser knows it.
template as::basic_string& as::basic_string::append(const char* s, size_t n);
