#include "snd/vibration_group.h"

#include <cstdio>
#include <cstring>
#include <new>

#include "script/game.h"
#include "snd/actor.h"
#include "snd/data/data.h"
#include "snd/file_manager.h"
#include "snd/game.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/slot.h"
#include "snd/target/file.h"
#include "snd/vib_voice.h"
#include "snd/voice.h"

namespace snd {

VibrationGroup* g_VibrationGroup;

namespace {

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

// FAKE: the original releases the last group's files, whichever group has the name.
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
            if (!group.files[j].Get<target::File>()->IsLoaded()) {
                return false;
            }
            if (group.states[j] != FILE_STATE_LOADING) {
                continue;
            }
            const u8* data = static_cast<const u8*>(group.files[j].Get<target::File>()->GetData());
            const GroupFileHeader* header =
                static_cast<const GroupFileHeader*>(group.files[j].Get<target::File>()->GetData());
            s32 count = header->count;
            const GroupFileEntry* entry = header->entries;
            for (s32 k = 0; k < count; k++) {
                const u8* name = &data[entry->offset];
                s32 size = entry->size;
                entry++;
                for (s32 v = 0; v < VIBRATION_COUNT; v++) {
                    Vibration& vibration = m_Vibrations[v];
                    if (!vibration.file.isValid()) {
                        vibration.file = group.files[j];
                        vibration.name = reinterpret_cast<const char*>(name);
                        vibration.data = name + VIBRATION_NAME_SIZE;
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
    for (s32 i = 0; i < m_GroupCount; i++) {
        if (std::strcmp(m_Groups[i].name, name) == 0) {
            return;
        }
    }
    Group& group = m_Groups[m_GroupCount];
    std::strcpy(group.name, name);
    group.fileCount = 0;
    m_GroupCount++;
}

// 0x71000565ac
void VibrationGroup::LoadFile(const char* name) {
    Group& group = m_Groups[m_GroupCount - 1];
    s32 index = group.fileCount;
    char path[0x80];
    Sprintf(path, sizeof(path), "%s%s.bnvib.group.bin", g_Proxy->GetVibrationDirectory(), name);
    group.files[index] = m_Owner->m_FileManager->OpenFile(path, ALLOC_ALIGNMENT);
    group.files[index].Get<target::File>()->Load();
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
    SetRandomVolume(m_Data->m_RandomVolume[0], m_Data->m_RandomVolume[1]);
    SetRandomPan(m_Data->m_RandomPan[0], m_Data->m_RandomPan[1]);
    SetRandomSpan(m_Data->m_RandomSpan[0], m_Data->m_RandomSpan[1]);
    SetRandomPitch(m_Data->m_RandomPitch[0], m_Data->m_RandomPitch[1]);
    SetRandomDelay(m_Data->m_RandomDelay[0], m_Data->m_RandomDelay[1]);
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
    SetEnvelope(m_Data->m_Envelope.m_Attack, m_Data->m_Envelope.m_Hold, m_Data->m_Envelope.m_Decay,
                m_Data->m_Envelope.m_Sustain, m_Data->m_Envelope.m_ReleaseTime);
    SetFlags(g_Proxy->GetOutputChannelCount());
    if (!m_Slot.isValid() && m_Data->m_SlotName[0] != '\0') {
        m_Slot = Handle(m_Owner->FindSlot(m_Data->m_SlotName));
    }
    if (!m_Slot.isValid()) {
        Handle system = m_Owner->m_SystemSlot;
        m_Slot = system;
    }
    m_Slot.Get<Slot>()->AddVoice(this);
    if (m_Data->m_SubSlotName[0] != '\0') {
        m_SubSlot = Handle(m_Owner->FindSlot(m_Data->m_SubSlotName));
    }
    if (m_Data->m_ThirdSlotName[0] != '\0') {
        m_SubSlot2 = Handle(m_Owner->FindSlot(m_Data->m_ThirdSlotName));
    }
    if (Actor* actor = m_Actor.Get<Actor>()) {
        SetFlags(actor->GetFlags());
        actor->m_ScaleXZ = m_Data->m_ActorParamA;
        actor->m_ScaleY = m_Data->m_ActorParamB;
        if (m_OwnsActor) {
            actor->Update();
            actor->UpdateActor(g_Proxy->GetFrameMilliSeconds());
        }
    }
    g_VoicePlayCount++;
    m_PlayCount = g_VoicePlayCount;
    m_State = 1;
}

// 0x7100056ba8
VibVoice::VibVoice(Manager* owner, Slot* slot, const char* name, const data::VibrationData* vibration,
                   data::VibrationInfo* info, const data::VoiceData* data, const char* subName, Actor* actor,
                   const PlayParam& param, VoiceBase* parent)
    : Voice(owner, name, param, parent),
      m_SlotSubNode(),
      m_Buffer(nullptr),
      m_VibInfo(info),
      m_File(),
      m_FileData(nullptr),
      m_FileSize(0),
      m_Player(nullptr),
      m_StartDelay(0),
      m_StopDelay(0) {
    data::VibrationBuffer* buf = m_Buffer = m_Owner->m_VibrationBuffers.Create();
    if (vibration->name != nullptr) {
        strcpy(buf->m_Name, vibration->name);
    } else {
        buf->m_Name[0] = '\0';
    }
    buf->m_Value = vibration->value;
    if (vibration->fileName != nullptr) {
        strcpy(buf->m_FileName, vibration->fileName);
    } else {
        buf->m_FileName[0] = '\0';
    }
    if (data != nullptr) {
        m_Data->SetLabels(data);
    }
    if (subName != nullptr) {
        m_Data->Merge(reinterpret_cast<const data::VoiceBuffer*>(subName));
    }
    {
        Handle slotHandle;
        if (slot != nullptr) {
            slotHandle.Set(slot);
        }
        m_Slot = slotHandle;
    }
    SetName(name);
    m_DataName = m_Buffer->m_Name;
    m_SubLabel = data != nullptr ? m_Data->m_LabelName : m_Buffer->m_Name;
    {
        union U {
            Handle actorHandle;
            struct {
                u64 serial;
                u32 index;
            } raw;
            U() : actorHandle(Handle::FakeTag{}) { raw.serial = 0; }
        } u;
        if (actor != nullptr) {
            u.actorHandle.Set(actor);
        }
        m_Actor = u.actorHandle;
    }
    f32 distance = 0.0f;
    if (!m_Invalid) {
        f32 ratio = g_Proxy->GetOutputMode() == 1 ? m_Data->m_DecayRatio[0] : m_Data->m_DecayRatio[1];
        if (ratio == 1.0f) {
            distance = 999999.0f;
        } else {
            data::SurroundData surround = m_Owner->GetDummySurround();
            f32 dec = 1.0f - ratio;
            f32 level = 1.0f;
            f32 maxDist = surround.maxVolumeDistance;
            f32 unitDist = surround.unitDistance;
            do {
                level -= dec;
                distance = unitDist + distance;
            } while (!(level < 0.01f));
            // FAKE: an empty asm reads `distance` here, so that it stays live up to this point.
            FAKE_USE_FP_VOLATILE(distance);
            FAKE_USE_FP_VOLATILE(distance);
            distance = maxDist + distance;
        }
    }
    m_Length = distance;
    m_Player = reinterpret_cast<VibrationPlayer*>(g_Proxy->CreateVibration(m_Owner, param.m_Flags));
    Setup(param.m_Volume, param.m_Delay, param.m_Fade);
    // FAKE: an empty asm reads `this` here, so that it stays live up to this point.
    FAKE_USE_VOLATILE(this);
}

// 0x7100056ed8
VibVoice::VibVoice(Manager* owner, Slot* slot, const char* name, const data::VibrationData* vibration,
                   data::VibrationInfo* info, const data::VoiceData* data, const char* subName,
                   f32 x, f32 y, f32 z, const PlayParam& param, VoiceBase* parent)
    : Voice(owner, name, param, parent),
      m_SlotSubNode(),
      m_Buffer(nullptr),
      m_VibInfo(info),
      m_File(),
      m_FileData(nullptr),
      m_FileSize(0),
      m_Player(nullptr),
      m_StartDelay(0),
      m_StopDelay(0) {
    data::VibrationBuffer* buf = m_Buffer = m_Owner->m_VibrationBuffers.Create();
    if (vibration->name != nullptr) {
        strcpy(buf->m_Name, vibration->name);
    } else {
        buf->m_Name[0] = '\0';
    }
    buf->m_Value = vibration->value;
    if (vibration->fileName != nullptr) {
        strcpy(buf->m_FileName, vibration->fileName);
    } else {
        buf->m_FileName[0] = '\0';
    }
    if (data != nullptr) {
        m_Data->SetLabels(data);
    }
    if (subName != nullptr) {
        m_Data->Merge(reinterpret_cast<const data::VoiceBuffer*>(subName));
    }
    {
        Handle slotHandle;
        if (slot != nullptr) {
            slotHandle.Set(slot);
        }
        m_Slot = slotHandle;
    }
    SetName(name);
    m_DataName = m_Buffer->m_Name;
    m_SubLabel = m_Buffer->m_Name;
    f32 distance = 0.0f;
    if (!m_Invalid) {
        f32 ratio = g_Proxy->GetOutputMode() == 1 ? m_Data->m_DecayRatio[0] : m_Data->m_DecayRatio[1];
        if (ratio == 1.0f) {
            distance = 999999.0f;
        } else {
            data::SurroundData surround = m_Owner->GetDummySurround();
            f32 dec = 1.0f - ratio;
            f32 level = 1.0f;
            f32 maxDist = surround.maxVolumeDistance;
            f32 unitDist = surround.unitDistance;
            do {
                level -= dec;
                distance = unitDist + distance;
            } while (!(level < 0.01f));
            // FAKE: as in the other constructor, keeps distance live out of the loop.
            FAKE_USE_FP_VOLATILE(distance);
            distance = maxDist + distance;
        }
    }
    m_Length = distance;
    m_Player = reinterpret_cast<VibrationPlayer*>(g_Proxy->CreateVibration(m_Owner, param.m_Flags));
    SetPos(x, y, z);
    m_Actor = m_Owner->GetActorHandle(nullptr, 0, -1);
    if (Actor* actor = m_Actor.Get<Actor>()) {
        actor->SetPos(x, y, z);
        m_OwnsActor = true;
    }
    // FAKE: the fade passes through an asm, so param's range ends one instruction before this's and
    // greedy queues this first: this in x19 and param in x20, as in main.
    const auto* fade = &param.m_Fade;
    FAKE_VALUE(fade);
    Setup(param.m_Volume, param.m_Delay, *fade);
}

}  // namespace snd
