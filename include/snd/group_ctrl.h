#pragma once

// snd::GroupCtrl: the sound library's stack of group controls (RTTI class name). A control is a
// named level of the sound heap ("Boot", "Common", then up to six more such as "field") that the
// sound groups (snd::Group, the .bfgrp files) and the vibration groups (snd::VibrationGroup, the
// .bnvib.group files) are loaded into; popping a control unloads everything loaded under it. The
// dispositions (snd::data::DisposData) name the groups a control loads. The game keeps the one
// instance in snd::Game (m_GroupCtrl) and pushes controls through snd::GroupCtrlPush.
//
// Also declared here: the sound data lookups of the unit (the data files and the
// "snd::data::s_*DataList" tables they hold).

#include <stddef.h>

#include "snd/data/data.h"
#include "snd/file_manager.h"
#include "snd/group.h"
#include "snd/target/file.h"
#include "snd/vibration_group.h"
#include "snd/fnd/runtime_type_info.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

// target::File/ElfFile (snd/target/file.h), Group (snd/group.h), VibrationGroup
// (snd/vibration_group.h) and FileManager (snd/file_manager.h) are in their own headers.

namespace data {

// DataList is in snd/data/data.h.

// An entry of "snd::data::s_ctrlBgmDataList": a "ctrl" music, whose parts are the six channels of
// one entry. Only one part is heard at a time; ChangeCtrlBGM moves to another on a beat, through
// an optional bridge voice ("BGM_Bridge"). FIXME: was defined twice (here with only `name`, and in
// snd/bgm.h); merged here, `name` kept as a union with m_Id.
struct CtrlBgmData {
    union {
        const char* m_Id;
        const char* name;
    };
    s32 m_Bpm;
    // Beats in a measure.
    s32 m_Beats;
    // The flag names of the parts.
    const char* m_Names[6];
    // The bridge voice played when leaving each part (null for none).
    const char* m_BridgeNames[6];
    // Beats after the bridge starts until the next part starts, and until the part fades out.
    s32 m_ChangeBeats[6];
    s32 m_FadeOutBeats[6];
    // The fade-out time of each part, in milliseconds.
    s32 m_FadeTimes[6];
    // When a part may be left: 0 on a measure, 1 on any beat, 2 on every other beat.
    s32 m_ChangeTimings[6];
};
static_assert(sizeof(CtrlBgmData) == 0xd0, "CtrlBgmData size");

// An entry of "snd::data::s_disposDataList": the sound set-up of a map or of a group control.
struct DisposData {
    // The number of music tracks, events, sound triggers and action sets it names.
    static const s32 BGM_COUNT = 4;
    static const s32 EVENT_COUNT = 4;

    const char* name;
    // The music: up to four tracks played together (null ends the list) and their volumes.
    const char* bgm[BGM_COUNT];
    f32 bgmVolume[BGM_COUNT];
    // The entry of "s_effectDataList" (also the name of its "s_auxBusDataList" entry).
    const char* effect;
    u8 pad_40[0x60 - 0x40];
    // The environment sounds, the environment music and the wind.
    const char* env;
    const char* envBgm;
    const char* wind;
    // The entry of "s_groupDataList" whose sound groups it loads.
    const char* group;
    // The entry of "s_userGroupDataList" whose user group files it loads.
    const char* userGroup;
    // The vibration group it loads.
    const char* vibrationGroup;
    // The entries of "s_surroundDataList" for the listener and for the vibration.
    const char* surround;
    const char* vibrationSurround;
    // The sound trigger and the action set Mario takes on the map (GogoS::PrepareField).
    const char* playerTrigger;    // 0xa0
    const char* playerActionSet;  // 0xa8
    // The events, sound triggers and action sets it starts.
    const char* events[EVENT_COUNT];
    const char* triggers[EVENT_COUNT];
    const char* actionSets[EVENT_COUNT];
    u8 pad_110[0x120 - 0x110];
};
static_assert(sizeof(DisposData) == 0x120, "DisposData layout");
static_assert(offsetof(DisposData, playerActionSet) == 0xa8, "DisposData layout");

// An entry of "snd::data::s_groupDataList" or "snd::data::s_userGroupDataList": a name and the
// names of the groups (or user group files) it stands for.
struct GroupData {
    const char* name;
    const char* const* groups;
    s32 count;
};

// The data files of the tables, read at start-up (0x71000898b0, 0x71000899c0, 0x7100089ad0,
// 0x7100089d20): the controlled music, the dispositions, the environment sounds (with the
// environment music and the wind) and the groups.
void LoadCtrlBgmData(const char* name);
void LoadDisposData(const char* name);
void LoadEnvData(const char* name);
void LoadGroupData(const char* name);

// The entries called `name`, or null (0x7100089920, 0x7100089a30, 0x7100089d90, 0x7100089e10).
// The group lookups stop only at a match.
const CtrlBgmData* GetCtrlBgmData(const char* name);
const DisposData* GetDisposData(const char* name);
const GroupData* GetGroupData(const char* name);
const GroupData* GetUserGroupData(const char* name);

}  // namespace data

class GroupCtrl {
public:
    // A loaded user group: the control it was loaded under and its name.
    struct Entry {
        char ctrl[0x40];
        char group[0x40];
    };

    static const s32 ENTRY_COUNT = 64;
    // The controls: "Boot", "Common" and up to six pushed ones.
    static const s32 CTRL_COUNT = 8;
    static const s32 CTRL_BOOT = 0;
    static const s32 CTRL_COMMON = 1;
    static const s32 NAME_SIZE = 0x40;

    GroupCtrl();
    // Unloads "Common" and "Boot" (0x7100088eac).
    virtual ~GroupCtrl();

    // Makes the instance (0x7100089110), destroys it (0x7100089180); Initialize does nothing
    // (0x71000891b4).
    static GroupCtrl* Create();
    static void Destroy();
    void Initialize();

    // Load and unload the "Boot" and "Common" controls (0x71000891b8, 0x71000893cc, 0x7100088fd8,
    // 0x7100088ee0).
    void LoadBoot();
    void LoadCommon();
    void UnloadBoot();
    void UnloadCommon();
    // Pushes the control `ctrl_name` and loads the disposition `group_name` under it
    // (0x71000894fc); loads `group_name` under the top control (0x71000895f4); pops `ctrl_name`
    // if it is the top control (0x7100089690).
    void Push(const char* ctrl_name, const char* group_name);
    void PushCurrent(const char* group_name);
    void Pop(const char* ctrl_name);
    // Whether every group and vibration group is loaded; runs the group loads itself when the
    // back end has no load thread (0x71000897ac).
    bool IsLoaded();
    // Loads the user group files of `name` under the top control, once (0x71000892b0).
    void LoadUserGroup(const char* name);

    // The instance (0x71024f4d10).
    // Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
    static __attribute__((visibility("hidden"))) GroupCtrl* s_Instance;

    Entry m_Entries[ENTRY_COUNT];
    char m_Ctrls[CTRL_COUNT][NAME_SIZE];
    // The index of the top control in m_Ctrls (-1: none).
    s32 m_Top;
    bool m_BootLoaded;
    bool m_CommonLoaded;
};

// Whether the groups pushed last are loaded (0x7100089810).
bool IsGroupLoaded();

}  // namespace snd
