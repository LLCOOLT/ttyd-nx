#include "snd/group_ctrl.h"

#include <stddef.h>
#include <string.h>

#include "snd/env.h"
#include "snd/evt/evt.h"
#include "snd/fnd/fast_alloc.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/snd.h"
#include "snd/target/base.h"

namespace snd {

GroupCtrl* GroupCtrl::s_Instance;

namespace {

// The alignment the data files are made with.
const s32 DATA_FILE_ALIGNMENT = 0x40;

// Unloads the control `name`: pops its heap levels, waits until the groups have let go and
// forgets the user groups loaded under it.
// FAKE: always_inline forces UnloadCtrl to inline into UnloadCommon, UnloadBoot, and Pop.
__attribute__((always_inline)) inline void UnloadCtrl(GroupCtrl& ctrl, const char* name) {
    Manager::GetInstance()->m_Group->Pop(name);
    Manager::GetInstance()->m_VibrationGroup->Unload(name);
    while (!Manager::GetInstance()->m_Group->IsDone()) {
        g_Target->Sleep(1);
    }
    for (s32 i = 0; i < GroupCtrl::ENTRY_COUNT; i++) {
        GroupCtrl::Entry& entry = ctrl.m_Entries[i];
        if (entry.ctrl[0] != '\0' && strcmp(entry.ctrl, name) == 0) {
            entry.ctrl[0] = '\0';
            entry.group[0] = '\0';
        }
    }
}

// Queues the load of every group the group data `name` lists.
void LoadGroups(const char* name) {
    const data::GroupData* groups = data::GetGroupData(name);
    if (groups == nullptr) {
        return;
    }
    for (s32 i = 0; i < groups->count; i++) {
        const char* group = groups->groups[i];
        if (group != nullptr) {
            Manager::GetInstance()->m_Group->LoadItem(group);
        }
    }
}

}  // namespace

inline GroupCtrl::GroupCtrl() {
    for (s32 i = 0; i < ENTRY_COUNT; i++) {
        m_Entries[i] = Entry();
    }
    memset(m_Ctrls, 0, sizeof(m_Ctrls));
    m_Top = -1;
    m_BootLoaded = false;
    m_CommonLoaded = false;
}

// 0x7100088eac
GroupCtrl::~GroupCtrl() {
    UnloadCommon();
    UnloadBoot();
}

// 0x7100088ee0
void GroupCtrl::UnloadCommon() {
    if (!m_CommonLoaded) {
        return;
    }
    UnloadCtrl(*this, "Common");
    m_Ctrls[CTRL_COMMON][0] = '\0';
    m_Top = CTRL_BOOT;
    m_CommonLoaded = false;
}

// 0x7100088fd8
void GroupCtrl::UnloadBoot() {
    if (!m_BootLoaded) {
        return;
    }
    UnloadCtrl(*this, "Boot");
    m_Ctrls[CTRL_BOOT][0] = '\0';
    m_BootLoaded = false;
    m_Top = -1;
}

// 0x7100089110
GroupCtrl* GroupCtrl::Create() {
    GroupCtrl* ctrl = new GroupCtrl();
    s_Instance = ctrl;
    return ctrl;
}

// 0x7100089180
void GroupCtrl::Destroy() {
    if (s_Instance != nullptr) {
        delete s_Instance;
    }
    s_Instance = nullptr;
}

// 0x71000891b4
void GroupCtrl::Initialize() {}

// 0x71000891b8
void GroupCtrl::LoadBoot() {
    if (m_BootLoaded) {
        return;
    }
    m_Top = CTRL_BOOT;
    strcpy(m_Ctrls[CTRL_BOOT], "Boot");
    Manager::GetInstance()->m_Group->Push("Boot");
    Manager::GetInstance()->m_VibrationGroup->AddGroup("Boot");
    if (const data::DisposData* dispos = data::GetDisposData("Boot")) {
        if (dispos->userGroup != nullptr) {
            LoadUserGroup(dispos->userGroup);
        }
        if (dispos->group != nullptr) {
            // Unlike the other controls, the names are not checked for null.
            if (const data::GroupData* groups = data::GetGroupData(dispos->group)) {
                for (s32 i = 0; i < groups->count; i++) {
                    const char* group = groups->groups[i];
                    Manager::GetInstance()->m_Group->LoadItem(group);
                }
            }
        }
    }
    m_BootLoaded = true;
}

// 0x71000892b0
void GroupCtrl::LoadUserGroup(const char* name) {
    const data::GroupData* groups = data::GetUserGroupData(name);
    if (groups == nullptr) {
        return;
    }
    for (s32 i = 0; i < ENTRY_COUNT; i++) {
        if (m_Entries[i].ctrl[0] != '\0' && strcmp(m_Entries[i].group, name) == 0) {
            return;
        }
    }
    for (s32 i = 0; i < ENTRY_COUNT; i++) {
        if (m_Entries[i].ctrl[0] == '\0') {
            strcpy(m_Entries[i].ctrl, m_Ctrls[m_Top]);
            strcpy(m_Entries[i].group, name);
            break;
        }
    }
    for (s32 i = 0; i < groups->count; i++) {
        const char* group = groups->groups[i];
        if (group != nullptr) {
            Manager::GetInstance()->m_Group->LoadGroup(group);
        }
    }
}

// 0x71000893cc
void GroupCtrl::LoadCommon() {
    if (m_CommonLoaded) {
        return;
    }
    // The control is written in lower case here but popped as "Common", so UnloadCtrl does not
    // forget the user groups loaded under it.
    m_Top = CTRL_COMMON;
    strcpy(m_Ctrls[CTRL_COMMON], "common");
    Manager::GetInstance()->m_Group->Push("Common");
    Manager::GetInstance()->m_VibrationGroup->AddGroup("Common");
    if (const data::DisposData* dispos = data::GetDisposData("Common")) {
        if (dispos->userGroup != nullptr) {
            LoadUserGroup(dispos->userGroup);
        }
        if (dispos->group != nullptr) {
            LoadGroups(dispos->group);
        }
        if (dispos->vibrationGroup != nullptr) {
            Manager::GetInstance()->m_VibrationGroup->LoadFile(dispos->vibrationGroup);
        }
    }
    m_CommonLoaded = true;
}

// Loads the user groups and sound groups that the entry `group_name` of the disposition data asks for, under the top
// control.
// FAKE: always_inline, so that it is inlined at every use, as in main.
static inline __attribute__((always_inline)) void PushCurrentBody(GroupCtrl& ctrl, const char* group_name) {
    const data::DisposData* dispos = data::GetDisposData(group_name);
    if (dispos == nullptr) {
        return;
    }
    if (dispos->userGroup != nullptr) {
        ctrl.LoadUserGroup(dispos->userGroup);
    }
    if (dispos->group != nullptr) {
        LoadGroups(dispos->group);
    }
}

// 0x71000894fc
void GroupCtrl::Push(const char* ctrl_name, const char* group_name) {
    if (m_Top < CTRL_COMMON) {
        m_Top = CTRL_COMMON + 1;
    } else {
        m_Top++;
    }
    if (m_Top >= CTRL_COUNT) {
        return;
    }
    Manager::GetInstance()->m_Group->Push(ctrl_name);
    Manager::GetInstance()->m_VibrationGroup->AddGroup(ctrl_name);
    strcpy(m_Ctrls[m_Top], ctrl_name);
    PushCurrentBody(*this, group_name);
}

// 0x71000895f4
void GroupCtrl::PushCurrent(const char* group_name) { PushCurrentBody(*this, group_name); }

// 0x7100089690
void GroupCtrl::Pop(const char* ctrl_name) {
    if (m_Top <= CTRL_COMMON || strcmp(m_Ctrls[m_Top], ctrl_name) != 0) {
        return;
    }
    UnloadCtrl(*this, ctrl_name);
    m_Ctrls[m_Top][0] = '\0';
    m_Top--;
}

// 0x71000897ac
bool GroupCtrl::IsLoaded() {
    if (!g_Proxy->IsLoadThreadEnabled()) {
        Manager::GetInstance()->m_Group->Update();
    }
    if (!Manager::GetInstance()->m_Group->IsDone()) {
        return false;
    }
    return Manager::GetInstance()->m_VibrationGroup->IsLoaded();
}

// 0x7100089810
bool IsGroupLoaded() {
    if (!g_Proxy->IsLoadThreadEnabled()) {
        Manager::GetInstance()->m_Group->Update();
    }
    if (!Manager::GetInstance()->m_Group->IsDone()) {
        return false;
    }
    return Manager::GetInstance()->m_VibrationGroup->IsLoaded();
}

// 0x7100089870
void GroupCtrlPush(const char* ctrl_name, const char* group_name) {
    GroupCtrl::s_Instance->Push(ctrl_name, group_name);
}

// 0x7100089890
void GroupCtrlPushCurrent(const char* group_name) { GroupCtrl::s_Instance->PushCurrent(group_name); }

// 0x71000898a0
void GroupCtrlPop(const char* ctrl_name) { GroupCtrl::s_Instance->Pop(ctrl_name); }

namespace data {

// The data files of the tables (0x7100e982e8, 0x7100e982f8, 0x7100e98308, 0x7100e98318).
Handle s_CtrlBgmDataFile;
Handle s_DisposDataFile;
Handle s_EnvDataFile;
Handle s_GroupDataFile;

namespace {

// Makes the data file `name` in `file` and reads it at once.
void LoadDataFile(Handle& file, const char* name) {
    file = Manager::GetInstance()->m_FileManager->OpenElfFile(name, DATA_FILE_ALIGNMENT);
    file.Get<target::File>()->LoadNow();
}

// The table `symbol` of `file`, or null.
template <typename T>
const DataList<T>* GetDataList(Handle& file, const char* symbol) {
    return static_cast<const DataList<T>*>(file.DynamicCast<data::DataFile>()->FindFunction(symbol));
}

// The same for the group tables, which are searched until a match without a bound.
template <typename T>
const T* FindDataUnbounded(Handle& file, const char* symbol, const char* name) {
    const DataList<T>* list = GetDataList<T>(file, symbol);
    if (list == nullptr || list->num == 0) {
        return nullptr;
    }
    const T* entry = list->data;
    while (strcmp(entry->name, name) != 0) {
        entry++;
    }
    return entry;
}

}  // namespace

// 0x71000898b0
void LoadCtrlBgmData(const char* name) { LoadDataFile(s_CtrlBgmDataFile, name); }

// 0x7100089920
const CtrlBgmData* GetCtrlBgmData(const char* name) {
    const DataList<CtrlBgmData>* list = GetDataList<CtrlBgmData>(s_CtrlBgmDataFile, "snd::data::s_ctrlBgmDataList");
    if (list == nullptr) {
        return nullptr;
    }
    for (s32 i = 0; i < list->num; i++) {
        if (strcmp(list->data[i].name, name) == 0) {
            return &list->data[i];
        }
    }
    return nullptr;
}

// 0x71000899c0
void LoadDisposData(const char* name) { LoadDataFile(s_DisposDataFile, name); }

// 0x7100089a30
// FAKE: noinline, so that it stays a call, as in main.
__attribute__((noinline)) const DisposData* GetDisposData(const char* name) {
    const DataList<DisposData>* list = GetDataList<DisposData>(s_DisposDataFile, "snd::data::s_disposDataList");
    if (list == nullptr) {
        return nullptr;
    }
    for (s32 i = 0; i < list->num; i++) {
        if (strcmp(list->data[i].name, name) == 0) {
            return &list->data[i];
        }
    }
    return nullptr;
}

// 0x7100089ad0
void LoadEnvData(const char* name) { LoadDataFile(s_EnvDataFile, name); }

// The environment sounds called `name`, null when there are none.
// 0x7100089b40
const EnvData* GetEnvData(const char* name) {
    const DataList<EnvData>* list = GetDataList<EnvData>(s_EnvDataFile, "snd::data::s_envDataList");
    if (list == nullptr) {
        return nullptr;
    }
    for (s32 i = 0; i < list->num; i++) {
        if (strcmp(list->data[i].name, name) == 0) {
            return &list->data[i];
        }
    }
    return nullptr;
}

// The environment music called `name`, null when there is none.
// 0x7100089be0
const EnvBGMData* GetEnvBGMData(const char* name) {
    const DataList<EnvBGMData>* list = GetDataList<EnvBGMData>(s_EnvDataFile, "snd::data::s_envBgmDataList");
    if (list == nullptr) {
        return nullptr;
    }
    for (s32 i = 0; i < list->num; i++) {
        if (strcmp(list->data[i].name, name) == 0) {
            return &list->data[i];
        }
    }
    return nullptr;
}

// The wind sounds called `name`, null when there are none.
// 0x7100089c80
const WindData* GetWindData(const char* name) {
    const DataList<WindData>* list = GetDataList<WindData>(s_EnvDataFile, "snd::data::s_windDataList");
    if (list == nullptr) {
        return nullptr;
    }
    for (s32 i = 0; i < list->num; i++) {
        if (strcmp(list->data[i].name, name) == 0) {
            return &list->data[i];
        }
    }
    return nullptr;
}

// 0x7100089d20
void LoadGroupData(const char* name) { LoadDataFile(s_GroupDataFile, name); }

// 0x7100089d90
// FAKE: noinline, so that it stays a call, as in main.
__attribute__((noinline)) const GroupData* GetGroupData(const char* name) {
    return FindDataUnbounded<GroupData>(s_GroupDataFile, "snd::data::s_groupDataList", name);
}

// 0x7100089e10
__attribute__((noinline)) const GroupData* GetUserGroupData(const char* name) {
    return FindDataUnbounded<GroupData>(s_GroupDataFile, "snd::data::s_userGroupDataList", name);
}

}  // namespace data

namespace evt {

namespace {

// Gives `pool` storage for `count` objects, every slot free (as in snd::evt::Manager's
// constructor).
template <typename T>
void InitPool(fnd::FastAlloc<T, 0>& pool, u16 count) {
    pool.m_List.Destroy();
    pool.m_List.m_Buffer = static_cast<T*>(Alloc(sizeof(T) * count, ALLOC_ALIGNMENT));
    pool.m_List.m_Indices = static_cast<u16*>(Alloc(sizeof(u16) * count, ALLOC_ALIGNMENT));
    pool.m_List.m_Used = 0;
    pool.m_List.m_Capacity = count;
    for (u32 i = 0; i < count; i++) {
        pool.m_List.m_Indices[i] = i;
    }
    pool.m_Initialized = true;
}

}  // namespace

// 0x7100089e88
// TODO: the pool sizes come from two IProxyMem methods (vtable offsets 0xa0 and 0xa8) that
// include/snd/proxy.h does not declare yet; the names below are placeholders for them, like the
// ones of snd::evt::Manager's constructor.
ActionManager::ActionManager(snd::Manager* owner)
    : m_Owner(owner), m_Actions(offsetof(Action, m_Link)), m_ActionSets(offsetof(ActionSet, m_Link)) {
    InitPool(m_ActionPool, g_ProxyMem->GetActionCount());
    InitPool(m_ActionSetPool, g_ProxyMem->GetActionSetCount());
}

}  // namespace evt

}  // namespace snd
