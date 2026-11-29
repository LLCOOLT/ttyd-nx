#include "snd/vibration_group.h"

#include <cstdio>
#include <cstring>
#include <new>

#include "script/game.h"
#include "snd/data/data.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/slot.h"
#include "snd/voice.h"
#include "snd/file_manager.h"
#include "snd/vib_voice.h"

namespace snd {

VibrationGroup* g_VibrationGroup;

namespace {

// TODO: the loaded file is a snd::target::File (slots 5, 7 and 8 of its vtable start the load,
// tell whether it has loaded and give its data); declare it and call those.
inline void RequestFileLoad(HandlePtr* file) { (void)file; }
inline bool IsFileLoaded(HandlePtr* file) { return file != nullptr; }
inline const u8* GetFileData(HandlePtr* file) {
    (void)file;
    return nullptr;
}

// The table at the start of a group file: the count, then each vibration's offset and size (its
// name included).
struct GroupFileEntry {
    s32 offset;
    s32 size;
};
struct GroupFileHeader {
    s32 count;
    GroupFileEntry entries[1];
};

}  // namespace

// 0x7100055ed0
VibrationGroup::VibrationGroup(Manager* owner) {
    for (s32 i = 0; i < GROUP_COUNT; i++) {
        Group& group = m_Groups[i];
        std::memset(group.name, 0, sizeof(group.name));
        for (s32 j = 0; j < GROUP_FILE_COUNT; j++) {
            group.states[j] = FILE_STATE_NONE;
        }
        group.fileCount = 0;
    }
    for (s32 i = 0; i < VIBRATION_COUNT; i++) {
        m_Vibrations[i].data = nullptr;
        m_Vibrations[i].size = 0;
        m_Vibrations[i].name = nullptr;
    }
    m_Owner = owner;
    m_GroupCount = 0;
    m_Initialized = false;
}

// 0x71000560ac
VibrationGroup::~VibrationGroup() {
    if (m_Initialized) {
        for (s32 i = m_GroupCount; i > 0; i--) {
            Unload(m_Groups[i - 1].name);
        }
        m_Initialized = false;
    }
}

// 0x71000561fc
VibrationGroup* VibrationGroup::Create(Manager* owner) {
    VibrationGroup* group = new (snd::Alloc(sizeof(VibrationGroup), ALLOC_ALIGNMENT)) VibrationGroup(owner);
    g_VibrationGroup = group;
    return group;
}

// 0x7100056250
void VibrationGroup::Initialize() {
    if (m_Initialized) {
        return;
    }
    m_GroupCount = 0;
    m_Initialized = true;
}

// FAKE?: the original releases the last group's files, whichever group has the name.
// 0x7100056278
void VibrationGroup::Unload(const char* name) {
    for (s32 i = 0; i < m_GroupCount; i++) {
        if (std::strcmp(m_Groups[i].name, name) == 0) {
            m_GroupCount--;
            Group& group = m_Groups[m_GroupCount];
            for (s32 j = 0; j < GROUP_FILE_COUNT; j++) {
                if (group.files[j].isValid()) {
                    m_Owner->m_FileManager->CloseFile(group.files[j]);
                    group.files[j].Invalidate();
                }
            }
            return;
        }
    }
}

// 0x710005633c
bool VibrationGroup::Update() { return IsLoaded(); }

// 0x7100056340
bool VibrationGroup::IsLoaded() {
    for (s32 i = 0; i < m_GroupCount; i++) {
        Group& group = m_Groups[i];
        for (s32 j = 0; j < group.fileCount; j++) {
            if (!IsFileLoaded(group.files[j].GetPtr())) {
                return false;
            }
            if (group.states[j] != FILE_STATE_LOADING) {
                continue;
            }
            const u8* data = GetFileData(group.files[j].GetPtr());
            const GroupFileHeader* header = reinterpret_cast<const GroupFileHeader*>(GetFileData(group.files[j].GetPtr()));
            for (s32 k = 0; k < header->count; k++) {
                s32 offset = header->entries[k].offset;
                s32 size = header->entries[k].size;
                for (s32 v = 0; v < VIBRATION_COUNT; v++) {
                    Vibration& vibration = m_Vibrations[v];
                    if (!vibration.file.isValid()) {
                        vibration.file = group.files[j];
                        vibration.name = reinterpret_cast<const char*>(&data[offset]);
                        vibration.data = &data[offset + VIBRATION_NAME_SIZE];
                        vibration.size = size - VIBRATION_NAME_SIZE;
                        break;
                    }
                }
            }
            group.states[j] = FILE_STATE_READY;
        }
    }
    return true;
}

// 0x7100056520
void VibrationGroup::AddGroup(const char* name) {
    s32 count = m_GroupCount;
    for (s32 i = 0; i < count; i++) {
        if (std::strcmp(m_Groups[i].name, name) == 0) {
            return;
        }
    }
    Group& group = m_Groups[count];
    std::strcpy(group.name, name);
    group.fileCount = 0;
    m_GroupCount = count + 1;
}

// 0x71000565ac
void VibrationGroup::LoadFile(const char* name) {
    Group& group = m_Groups[m_GroupCount - 1];
    s32 index = group.fileCount;
    char path[0x80];
    std::snprintf(path, sizeof(path), "%s%s.bnvib.group.bin", g_Proxy->GetVibrationDirectory(), name);
    group.files[index] = m_Owner->m_FileManager->OpenFile(path, ALLOC_ALIGNMENT);
    RequestFileLoad(group.files[index].GetPtr());
    group.states[index] = FILE_STATE_LOADING;
    group.fileCount = index + 1;
}

// 0x7100056680
bool VibrationGroup::FindVibration(const char* name, const u8** data, s32* size) {
    *data = nullptr;
    *size = 0;
    for (s32 i = 0; i < VIBRATION_COUNT; i++) {
        Vibration& vibration = m_Vibrations[i];
        if (vibration.file.isValid() && std::strcmp(vibration.name, name) == 0) {
            *data = vibration.data;
            *size = vibration.size;
            return true;
        }
    }
    return false;
}

// 0x7100056718
void VibVoice::Setup(f32 volume, f32 delay, const Fade& fade) {
    const data::VoiceBuffer* data = m_Data;
    SetRandomVolume(data->m_RandomVolume[0], data->m_RandomVolume[1]);
    SetRandomPan(data->m_RandomPan[0], data->m_RandomPan[1]);
    SetRandomSpan(data->m_RandomSpan[0], data->m_RandomSpan[1]);
    SetRandomPitch(data->m_RandomPitch[0], data->m_RandomPitch[1]);
    SetRandomDelay(data->m_RandomDelay[0], data->m_RandomDelay[1]);
    SetVolumeSwing(m_Data->m_VolumeSwing[0], m_Data->m_VolumeSwing[1], m_Data->m_VolumeSwing[2],
                   m_Data->m_VolumeSwing[3]);
    SetPitchSwing(m_Data->m_PitchSwing[0], m_Data->m_PitchSwing[1], m_Data->m_PitchSwing[2],
                  m_Data->m_PitchSwing[3]);
    SetSpanSwing(m_Data->m_SpanSwing[0], m_Data->m_SpanSwing[1], m_Data->m_SpanSwing[2],
                 m_Data->m_SpanSwing[3]);
    m_SetUp = true;
    SetFadeVolume(0.0f, Fade(0.0f));
    SetBaseVolume(m_RandomVolume + volume);
    SetFadeVolume(1.0f, Fade(fade));
    SetPan(m_RandomPan, 0.0f);
    SetSpan(m_RandomSpan + 0.0f, 0.0f);
    SetPitch(m_RandomPitch, Fade(0.0f));
    SetDelay(m_Data->m_Delay + delay + m_RandomDelay + m_Owner->m_DelayOffset);
    SetPriority(m_Data->m_Priority);
    SetEnvelope(m_Data->m_Attack, m_Data->m_Hold, m_Data->m_Decay, m_Data->m_Sustain, m_Data->m_Release);
    // TODO: IProxy slot 50 (0x190) gives the flags; declare it.
    SetFlags(g_Proxy->GetOutputChannelCount());
    if (!m_Slot.isValid() && m_Data->m_SlotName[0] != '\0') {
        m_Slot = Handle(m_Owner->FindSlot(m_Data->m_SlotName));
    }
    if (!m_Slot.isValid()) {
        m_Slot = m_Owner->m_SystemSlot;
    }
    m_Slot.Get<Slot>()->AddVoice(this);
    if (m_Data->m_SubSlotName[0] != '\0') {
        m_SubSlot = Handle(m_Owner->FindSlot(m_Data->m_SubSlotName));
    }
    if (m_Data->m_ThirdSlotName[0] != '\0') {
        m_SubSlot2 = Handle(m_Owner->FindSlot(m_Data->m_ThirdSlotName));
    }
    if (Actor* actor = m_Actor.Get<Actor>()) {
        // TODO: the actor's primary-vtable slot 15 (0x78) gives flags for SetFlags; it takes the
        // data's two values at +0x78 and, for a positional voice, is updated (slot 5) and moved by
        // the proxy's frame time (0x7100027af4).
        (void)actor;
    }
    m_PlayId = ++g_PlayId;
    m_State = 1;
}

// 0x7100056ba8
VibVoice::VibVoice(Manager* owner, Slot* slot, const char* name, const data::VibrationData* vibration,
                   data::VibrationInfo* info, const data::VoiceData* data, const char* subName, Actor* actor,
                   const PlayParam& param, const Handle& listener)
    : Voice(owner, name, param, listener) {
    m_VibInfo = info;
    // TODO: (816 bytes) takes a vibration buffer from the manager's pool (+0xcc8, 0xc4 bytes each;
    // aborts when none is free), copies the vibration's two names and its value into it, applies
    // `data` (0x71000340e8) and `subName` (0x710004a690) to the voice's data, points m_Slot at
    // `slot`, names the voice, sets the labels (m_Label, m_DataName), points m_Actor at `actor`,
    // works out the release time from the data's release rate for the output mode (+0x328 or
    // +0x32c; 999999 if it is 1), asks the proxy for the target vibration (slot 90, 0x2d0) and
    // runs Setup(param.m_Volume, param.m_Delay, param.m_Fade).
    (void)slot;
    (void)vibration;
    (void)data;
    (void)subName;
    (void)actor;
    Setup(param.m_Volume, param.m_Delay, param.m_Fade);
}

// 0x7100056ed8
VibVoice::VibVoice(Manager* owner, Slot* slot, const char* name, const data::VibrationData* vibration,
                   data::VibrationInfo* info, const data::VoiceData* data, const char* subName,
                   const PlayParam& param, const Handle& listener, f32 x, f32 y, f32 z)
    : Voice(owner, name, param, listener) {
    m_VibInfo = info;
    // TODO: (900 bytes) as the constructor above, with its own actor placed at (x, y, z) (the
    // actor's primary-vtable slot 8) and m_Positional set.
    (void)slot;
    (void)vibration;
    (void)data;
    (void)subName;
    (void)x;
    (void)y;
    (void)z;
    m_Positional = true;
    Setup(param.m_Volume, param.m_Delay, param.m_Fade);
}

}  // namespace snd
