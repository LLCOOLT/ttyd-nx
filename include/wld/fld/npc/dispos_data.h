#pragma once

// The script value type npc::DisposData (0x1b0 bytes): where and how one NPC is placed. Scripts
// fill it and pass it to the NPC manager. The member names are the script's (m_name ->
// name, ...), apart from the two strings the script cannot reach.

#include "as/string.h"
#include "nn/util/util_MathTypes.h"
#include "types.h"

namespace wld {
namespace fld {
namespace npc {

/** The script's own placement of an NPC (EntryGenerate takes it); its members are those of DisposNpc. */
struct DisposData {
    as::string dataName;   // 0x0 (not registered)
    as::string name;       // m_name
    as::string npcId;      // m_npc_Id
    nn::util::Float3 pos;  // m_pos (registered as math::Vec3)
    f32 rot;               // m_rot
    bool invisible;        // m_invisible
    bool enemy;            // m_enemy
    u8 pad_5a[0x60 - 0x5a];
    as::string btlSetId;   // m_btlSetId
    as::string defeatFlagKind;  // 0x78 (not registered): see DisposNpc
    u32 mapCheck;          // 0x90 (DisposNpc::mapCheck)
    bool traceHitOff;      // 0x94 (DisposNpc::traceHitOff)
    u8 pad_95[0x98 - 0x95];
    f32 viewAngle;  // m_viewAngle
    f32 viewDist;   // m_viewDist
    // The rest is copied into the dispos record by npc::EntryGenerate.
    f32 viewTop;     // 0xa0
    f32 viewBottom;  // 0xa4
    bool viewLineDisabled;  // 0xa8 (DisposNpc::viewLineDisabled)
    u8 pad_a9[0xac - 0xa9];
    nn::util::Float3 prowlCenter;  // 0xac
    nn::util::Float3 prowlSize;    // 0xb8
    f32 prowlRot;                  // 0xc4
    s32 prowlType;                 // 0xc8
    u8 pad_cc[0xd0 - 0xcc];
    nn::util::Float3 traceCenter;  // 0xd0
    nn::util::Float3 traceSize;    // 0xdc
    f32 traceRot;                  // 0xe8
    s32 traceType;                 // 0xec (DisposNpc::traceType)
    const char* traceActionType;   // 0xf0 (DisposNpc::traceActionType)
    f32 distanceHideLength;        // 0xf8 (DisposNpc::distanceHideLength)
    bool reserved_fc;
    u8 pad_fd[0x100 - 0xfd];
    f32 reserved_100;
    u8 pad_104[0x108 - 0x104];
    as::string funcInit;    // m_func_INIT
    as::string funcEntry;   // m_func_ENTRY
    as::string funcMain;    // m_func_MAIN
    as::string funcTalk;    // m_func_TALK
    as::string funcAction;  // m_func_ACTION
    as::string funcExit;    // m_func_EXIT
    as::string funcEscape;  // m_func_ESCAPE
};
static_assert(sizeof(DisposData) == 0x1b0, "DisposData layout");
static_assert(offsetof(DisposData, prowlSize) == 0xb8, "DisposData layout");
static_assert(offsetof(DisposData, distanceHideLength) == 0xf8, "DisposData layout");

}  // namespace npc
}  // namespace fld
}  // namespace wld
