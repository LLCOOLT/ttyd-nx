// The sound data's tables (unit snd/coef/peaking_eq from 0x71000183e0, which holds several files):
// the lists the back end finds by symbol name, the StringFind indexes over them and the per-entry
// state of the voices.

#include "snd/data/data.h"

#include <stdlib.h>
#include <string.h>

#include <new>

#include "snd/evt/evt.h"
#include "snd/fnd/crc32_list.h"
#include "snd/fnd/string_find.h"
#include "snd/fx/final_mix_data.h"
#include "snd/manager.h"
#include "snd/name.h"
#include "snd/proxy.h"
#include "snd/target/base.h"
#include "snd/file_manager.h"

namespace snd {
namespace fnd {

// The name indexes of the sound data lists.
// Kept (possibly original): instantiated here, the file that has the code in main.
template class StringFind<data::SlotData>;
template class StringFindSearchData<data::SlotData>;
template class StringFind<data::VoiceData, data::VoiceInfo>;
template class StringFindSearchData<data::VoiceData, data::VoiceInfo>;
template class StringFind<data::SeqVoiceData, data::SeqVoiceInfo>;
template class StringFindSearchData<data::SeqVoiceData, data::SeqVoiceInfo>;
template class StringFind<data::SoundSignalData>;
template class StringFindSearchData<data::SoundSignalData>;
template class StringFind<data::EffectSignalData>;
template class StringFindSearchData<data::EffectSignalData>;
template class StringFind<data::VibrationData, data::VibrationInfo>;
template class StringFindSearchData<data::VibrationData, data::VibrationInfo>;
template class StringFind<data::ReplaceFlagData>;
template class StringFindSearchData<data::ReplaceFlagData>;

}  // namespace fnd

namespace data {

namespace {

typedef fnd::StringFind<SlotData> SlotFind;
typedef fnd::StringFind<VoiceData, VoiceInfo> VoiceFind;
typedef fnd::StringFind<SeqVoiceData, SeqVoiceInfo> SeqVoiceFind;
typedef fnd::StringFind<SoundSignalData> SoundSignalFind;
typedef fnd::StringFind<EffectSignalData> EffectSignalFind;
typedef fnd::StringFind<VibrationData, VibrationInfo> VibrationFind;
typedef fnd::StringFind<ReplaceFlagData> ReplaceFlagFind;

// The list called `name` in the loaded sound data.
template <typename T>
inline const DataList<T>* FindList(const char* name) {
    return static_cast<const DataList<T>*>(g_Target->FindDataList(name, nullptr, nullptr, nullptr));
}

// An empty index for `capacity` entries in the sound library's memory.
template <typename Find>
inline Find* CreateFind(s32 capacity) {
    return new (Alloc(sizeof(Find), ALLOC_ALIGNMENT)) Find(capacity);
}

// Deletes a name index and clears the pointer to it.
template <typename Find>
inline void DestroyFind(Find*& find) {
    Find* old = find;
    if (old != nullptr) {
        old->~Find();
        Free(old);
        find = nullptr;
    }
}

// The entry of the list `list` called `name`, or null.
template <typename T>
inline const T* FindByName(const DataList<T>* list, const char* name) {
    if (list == nullptr || list->num <= 0) {
        return nullptr;
    }
    const T* entry = list->data;
    for (s32 i = list->num; i > 0; i--, entry++) {
        if (strcmp(entry->name, name) == 0) {
            return entry;
        }
    }
    return nullptr;
}

// The id of a found entry: its position in the sorted index, or -1.
template <typename Find>
inline s32 IndexOf(const Find* find, typename Find::SearchData** found) {
    s32 position = static_cast<s32>(found - find->m_Sorted);
    return found != nullptr ? position : -1;
}

// A random integer in [0, count).
inline s32 RandomIndex(s32 count) {
    s32 last = count - 1;
    f32 r = static_cast<f32>(rand()) * (1.0f / RAND_MAX);
    f32 scaled = (static_cast<f32>(last) + 0.9f) * r;
    return static_cast<s32>(scaled);
}

// The two signal data modules (0x7100e925a8, 0x7100e925b8).
Handle s_SoundSignalFile;
Handle s_EffectSignalFile;

// The state of each voice, sequence voice and vibration entry (0x7100f20178, 0x7100fe0178,
// 0x71024d0198).
SlotFind* s_SlotFind;
SoundSignalFind* s_SoundSignalFind;
EffectSignalFind* s_EffectSignalFind;
VibrationFind* s_VibrationFind;
VoiceInfo s_VoiceInfo[VOICE_INFO_MAX];
SeqVoiceInfo s_SeqVoiceInfo[SEQ_VOICE_INFO_MAX];
VibrationInfo s_VibrationInfo[VIBRATION_INFO_MAX];
ReplaceFlagFind* s_ReplaceFlagFind[2];
bool s_IsTriggerDataReady;
s32 s_CategoryDataNum;
VoiceFind* s_VoiceFind;
SeqVoiceFind* s_SeqVoiceFind;
const char* const* s_CategoryData;

// The group of the voice or sequence voice whose flag is `flagId` into `out`; false if none has it.
inline bool FindLinkIndex(const s32& flagId, s32& out) {
    for (s32 i = 0; i < s_VoiceFind->m_Count; i++) {
        const VoiceInfo& info = s_VoiceInfo[i];
        if (info.data != nullptr && info.data->flagId != -1 && flagId == info.data->flagId) {
            out = info.linkIndex;
            return true;
        }
    }
    for (s32 i = 0; i < s_SeqVoiceFind->m_Count; i++) {
        const SeqVoiceInfo& info = s_SeqVoiceInfo[i];
        if (info.data != nullptr && info.data->flagId != -1 && flagId == info.data->flagId) {
            out = info.linkIndex;
            return true;
        }
    }
    return false;
}

}  // namespace

// 0x710001b1b0
// Resets the play order of a sequence voice: in order, or shuffled for ORDER_RANDOM.
// FAKE: noinline: main calls it out of line, and clang would inline it.
__attribute__((noinline)) static void ShuffleOrder(const SeqVoiceData* data, SeqVoiceInfo* info) {
    info->orderPos = 0;
    info->orderRate = 1.0f;
    switch (data->order) {
#define SEQUENTIAL_ORDER                                        for (s32 i = 0; i < info->elementNum; i++) {                    info->order[i] = static_cast<u8>(i);                    }                                                           break;
    case 1:
        SEQUENTIAL_ORDER
    case 2:
        for (s32 i = 0; i < info->elementNum; i++) {
            info->order[i] = static_cast<u8>(i);
        }
        for (s32 n = 0; n < 1000; n++) {
            s32 a = RandomIndex(info->elementNum);
            s32 b = RandomIndex(info->elementNum);
            u8 swap = info->order[a];
            info->order[a] = info->order[b];
            info->order[b] = swap;
        }
        break;
    case 3:
        SEQUENTIAL_ORDER
    case 4:
        SEQUENTIAL_ORDER
    case 5:
        SEQUENTIAL_ORDER
    case 6:
        SEQUENTIAL_ORDER
    case 7:
        SEQUENTIAL_ORDER
    case 8:
        SEQUENTIAL_ORDER
    case 9:
        SEQUENTIAL_ORDER
    case 10:
        SEQUENTIAL_ORDER
#undef SEQUENTIAL_ORDER
    }
}

// 0x71000183e0
void LoadSoundSignalFile(const char* path) {
    s_SoundSignalFile = Manager::GetInstance()->m_FileManager->OpenElfFile(path, 0x40);
    static_cast<DataFile*>(s_SoundSignalFile.GetPtr())->LoadNow();
}

// 0x7100018450
void LoadEffectSignalFile(const char* path) {
    s_EffectSignalFile = Manager::GetInstance()->m_FileManager->OpenElfFile(path, 0x40);
    static_cast<DataFile*>(s_EffectSignalFile.GetPtr())->LoadNow();
}

// 0x71000184c0
void LinkVoiceInfo() {
    s32 voiceCount = s_VoiceFind->m_Count;
    for (s32 i = 0; i < voiceCount; i++) {
        VoiceInfo& info = s_VoiceInfo[i];
        if (info.data != nullptr && info.data->flagId != -1) {
            if (s32 link; FindLinkIndex(info.data->flagId, link)) {
                info.linkIndex = link;
            }
        }
    }
    s32 seqCount = s_SeqVoiceFind->m_Count;
    for (s32 i = 0; i < seqCount; i++) {
        SeqVoiceInfo& info = s_SeqVoiceInfo[i];
        if (info.data == nullptr) {
            continue;
        }
        for (s32 j = 0; j < info.elementNum; j++) {
            SeqVoiceInfo::Element& element = info.elements[j];
            if (element.voice->flagId != -1) {
                if (s32 link; FindLinkIndex(element.voice->flagId, link)) {
                    element.linkIndex = link;
                }
            }
        }
        if (info.data->flagId != -1) {
            if (s32 link; FindLinkIndex(info.data->flagId, link)) {
                info.linkIndex = link;
            }
        }
    }
}

// 0x7100018750
void InitializeCategoryData() {
    if (s_CategoryData != nullptr) {
        return;
    }
    s_CategoryDataNum = 0;
    s_CategoryData = static_cast<const char* const*>(
        g_Target->FindDataList("snd::data::s_categoryData", nullptr, nullptr, nullptr));
    while (s_CategoryData[s_CategoryDataNum] != nullptr) {
        s_CategoryDataNum++;
    }
}

// 0x71000187f0
void FinalizeCategoryData() {
    if (s_CategoryData != nullptr) {
        s_CategoryData = nullptr;
        s_CategoryDataNum = 0;
    }
}

// 0x7100018810
const char* GetCategoryData(s32 index) {
    InitializeCategoryData();
    return s_CategoryData[index];
}

// 0x71000188c0
s32 GetCategoryDataNum() {
    InitializeCategoryData();
    return s_CategoryDataNum;
}

// 0x7100018970
void InitializeSlotData() {
    if (s_SlotFind != nullptr) {
        return;
    }
    const DataList<SlotData>* list = FindList<SlotData>("snd::data::s_slotDataList");
    s_SlotFind = CreateFind<SlotFind>(list != nullptr ? list->num : 0);
    list = FindList<SlotData>("snd::data::s_slotDataList");
    if (list != nullptr) {
        for (s32 i = 0; i < list->num; i++) {
            s_SlotFind->Push(list->data[i].name, &list->data[i], nullptr);
        }
    }
    if (s_SlotFind->m_Sorted != nullptr) {
        SlotFind::Sort(s_SlotFind->m_Sorted, s_SlotFind->m_Count);
    }
}

// 0x7100018c10
void FinalizeSlotData() { DestroyFind(s_SlotFind); }

// 0x7100018c70
SlotData* GetSlotData(s32 index) {
    if (s_SlotFind == nullptr) {
        InitializeSlotData();
    }
    if (s_SlotFind->m_Sorted == nullptr) {
        return nullptr;
    }
    return s_SlotFind->m_SearchData[index].m_Data;
}

// 0x7100018cd0
s32 GetSlotDataNum() {
    if (s_SlotFind == nullptr) {
        InitializeSlotData();
    }
    return s_SlotFind->m_Count;
}

// 0x7100018d10
static inline s32 RegisterFlagName(const char* name, const s32* id);

// Builds the name index of all voices: those of both sound archives, for every language that is loaded.
void InitializeVoiceData() {
    if (s_VoiceFind != nullptr) {
        return;
    }
    InitializeCategoryData();
    // Counts the voice lists of both archives: one per category for each language the archive
    // has, and the language-free ones.
    s32 count = 0;
    for (s32 archive = 0; archive < 2; archive++) {
        if (!g_Target->IsArchiveOpen(archive)) {
            continue;
        }
        const void* id = g_Target->GetArchiveName(archive);
        for (s32 lang = 0; lang < g_Proxy->GetListenerNameCount(); lang++) {
            if (!g_Target->IsAddonArchiveOpen(archive, lang)) {
                continue;
            }
            const void* langId = g_Target->GetAddonArchiveName(archive, lang);
            for (s32 i = 0; i < s_CategoryDataNum; i++) {
                const DataList<VoiceData>* list = static_cast<const DataList<VoiceData>*>(
                    g_Target->FindDataList("snd::data::s_voiceDataList", id, langId, s_CategoryData[i]));
                if (list != nullptr) {
                    count += list->num;
                }
            }
        }
        for (s32 i = 0; i < s_CategoryDataNum; i++) {
            const DataList<VoiceData>* list = static_cast<const DataList<VoiceData>*>(
                g_Target->FindDataList("snd::data::s_voiceDataList", id, nullptr, s_CategoryData[i]));
            if (list != nullptr) {
                count += list->num;
            }
        }
    }
    memset(s_VoiceInfo, 0, sizeof(VoiceInfo) * count);
    for (s32 i = 0; i < count; i++) {
        s_VoiceInfo[i].index = i;
        s_VoiceInfo[i].linkIndex = i;
    }
    s_VoiceFind = CreateFind<VoiceFind>(count);
    s32 voiceIdx = 0;
    for (s32 archive = 0; archive < 2; archive++) {
        if (!g_Target->IsArchiveOpen(archive)) {
            continue;
        }
        const void* id = g_Target->GetArchiveName(archive);
        for (s32 lang = 0; lang < g_Proxy->GetListenerNameCount(); lang++) {
            if (!g_Target->IsAddonArchiveOpen(archive, lang)) {
                continue;
            }
            const void* langId = g_Target->GetAddonArchiveName(archive, lang);
            for (s32 i = 0; i < s_CategoryDataNum; i++) {
                const DataList<VoiceData>* list = static_cast<const DataList<VoiceData>*>(
                    g_Target->FindDataList("snd::data::s_voiceDataList", id, langId, s_CategoryData[i]));
                if (list != nullptr) {
                    for (s32 j = 0; j < list->num; j++) {
                        if (s_VoiceFind->Get(list->data[j].name) != nullptr) {
                            continue;
                        }
                        const_cast<VoiceData&>(list->data[j]).flagId =
                            RegisterFlagName(list->data[j].flagName, &list->data[j].flagId);
                        const_cast<VoiceData&>(list->data[j]).m_EffectSignalId =
                            RegisterFlagName(list->data[j].m_EffectSignalName, &list->data[j].m_EffectSignalId);
                        const_cast<VoiceData&>(list->data[j]).m_EventId =
                            RegisterFlagName(list->data[j].m_EventName, &list->data[j].m_EventId);
                        s_VoiceFind->Push(list->data[j].name, const_cast<VoiceData*>(&list->data[j]),
                                          &s_VoiceInfo[voiceIdx]);
                        VoiceInfo& info = s_VoiceInfo[voiceIdx];
                        const VoiceData& voice = list->data[j];
                        s32 delayType = voice.delayType;
                        f32 delay = voice.delay;
                        info.m_PlayCount = 0;
                        info.m_PlayTarget = 0;
                        *reinterpret_cast<s32*>(info.pad_08) = i;
                        info.m_DecimationVolume = 1.0f;
                        if (delayType == SeqVoiceData::DELAY_RANDOM && !(delay <= -10000.0f)) {
                            s32 range = static_cast<s32>(delay);
                            info.m_PlayTarget = RandomIndex(range != 0 ? range : 1);
                        }
                        info.data = const_cast<VoiceData*>(&voice);
                        voiceIdx++;
                    }
                }
            }
        }
        for (s32 i = 0; i < s_CategoryDataNum; i++) {
            const DataList<VoiceData>* list = static_cast<const DataList<VoiceData>*>(
                g_Target->FindDataList("snd::data::s_voiceDataList", id, nullptr, s_CategoryData[i]));
            if (list != nullptr) {
                for (s32 j = 0; j < list->num; j++) {
                    if (s_VoiceFind->Get(list->data[j].name) != nullptr) {
                        continue;
                    }
                    const_cast<VoiceData&>(list->data[j]).flagId =
                        RegisterFlagName(list->data[j].flagName, &list->data[j].flagId);
                    const_cast<VoiceData&>(list->data[j]).m_EffectSignalId =
                        RegisterFlagName(list->data[j].m_EffectSignalName, &list->data[j].m_EffectSignalId);
                    const_cast<VoiceData&>(list->data[j]).m_EventId =
                        RegisterFlagName(list->data[j].m_EventName, &list->data[j].m_EventId);
                    s_VoiceFind->Push(list->data[j].name, const_cast<VoiceData*>(&list->data[j]),
                                      &s_VoiceInfo[voiceIdx]);
                    VoiceInfo& info = s_VoiceInfo[voiceIdx];
                    const VoiceData& voice = list->data[j];
                    s32 delayType = voice.delayType;
                    f32 delay = voice.delay;
                    info.m_PlayCount = 0;
                    info.m_PlayTarget = 0;
                    *reinterpret_cast<s32*>(info.pad_08) = i;
                    info.m_DecimationVolume = 1.0f;
                    if (delayType == SeqVoiceData::DELAY_RANDOM && !(delay <= -10000.0f)) {
                        s32 range = static_cast<s32>(delay);
                        info.m_PlayTarget = RandomIndex(range != 0 ? range : 1);
                    }
                    info.data = const_cast<VoiceData*>(&voice);
                    voiceIdx++;
                }
            }
        }
    }
    if (s_VoiceFind->m_Sorted != nullptr) {
        s_VoiceFind->Sort();
    }
}

// Frees the name index of the voices.
// 0x7100019d20
void FinalizeVoiceData() { DestroyFind(s_VoiceFind); }

// The voice called `name`, null when there is none. `info` receives its present state.
// 0x7100019d80
VoiceData* FindVoiceData(const char* name, VoiceInfo** info) {
    if (s_VoiceFind == nullptr) {
        InitializeVoiceData();
    }
    if (s_VoiceFind->m_Sorted == nullptr) {
        return nullptr;
    }
    VoiceFind::SearchData** found = s_VoiceFind->SearchHash(name, fnd::CalcCrc32(name, 0));
    if (found == nullptr) {
        return nullptr;
    }
    *info = (*found)->m_Info;
    return (*found)->m_Data;
}

// The same with the name's hash already worked out.
// 0x7100019e30
VoiceData* FindVoiceData(const char* name, u32 hash, VoiceInfo** info) {
    if (s_VoiceFind == nullptr) {
        InitializeVoiceData();
    }
    if (s_VoiceFind->m_Sorted == nullptr) {
        return nullptr;
    }
    VoiceFind::SearchData** found = s_VoiceFind->SearchHash(name, hash);
    if (found == nullptr) {
        return nullptr;
    }
    *info = (*found)->m_Info;
    return (*found)->m_Data;
}

// The position of the voice in the index, -1 when there is none.
// 0x7100019ed0
s32 GetVoiceDataIndex(const char* name, u32 hash) {
    // Kept (possibly original): branch hint.
    if (__builtin_expect(s_VoiceFind == nullptr, 0)) {
        InitializeVoiceData();
    }
    if (s_VoiceFind->m_Sorted == nullptr) {
        return -1;
    }
    return IndexOf(s_VoiceFind, s_VoiceFind->SearchHash(name, hash));
}

// The voice at the position in the low 24 bits of `id`, with its state in `info`. `unsorted` counts in the order of
// the data instead of the index.
// 0x7100019f70
VoiceData* GetVoiceData(u32 id, VoiceInfo** info, bool unsorted) {
    if (s_VoiceFind == nullptr) {
        InitializeVoiceData();
    }
    if (id == 0xffffffff) {
        return nullptr;
    }
    if (unsorted) {
        if (s_VoiceFind->m_Sorted == nullptr) {
            return nullptr;
        }
        *info = s_VoiceFind->m_SearchData[id & 0xffffff].m_Info;
        return s_VoiceFind->m_SearchData[id & 0xffffff].m_Data;
    }
    if (s_VoiceFind->m_Sorted == nullptr) {
        return nullptr;
    }
    *info = s_VoiceFind->m_Sorted[id & 0xffffff]->m_Info;
    return s_VoiceFind->m_Sorted[id & 0xffffff]->m_Data;
}

// 0x710001a040
void InitializeSeqVoiceData() {
    if (s_SeqVoiceFind != nullptr) {
        return;
    }
    InitializeCategoryData();
    s32 count = 0;
    for (s32 archive = 0; archive < 2; archive++) {
        if (!g_Target->IsArchiveOpen(archive)) {
            continue;
        }
        const void* id = g_Target->GetArchiveName(archive);
        for (s32 lang = 0; lang < g_Proxy->GetListenerNameCount(); lang++) {
            if (!g_Target->IsAddonArchiveOpen(archive, lang)) {
                continue;
            }
            const void* langId = g_Target->GetAddonArchiveName(archive, lang);
            for (s32 i = 0; i < s_CategoryDataNum; i++) {
                const DataList<SeqVoiceData>* list = static_cast<const DataList<SeqVoiceData>*>(
                    g_Target->FindDataList("snd::data::s_seqVoiceDataList", id, langId, s_CategoryData[i]));
                if (list != nullptr) {
                    count += list->num;
                }
            }
        }
        for (s32 i = 0; i < s_CategoryDataNum; i++) {
            const DataList<SeqVoiceData>* list = static_cast<const DataList<SeqVoiceData>*>(
                g_Target->FindDataList("snd::data::s_seqVoiceDataList", id, nullptr, s_CategoryData[i]));
            if (list != nullptr) {
                count += list->num;
            }
        }
    }
    memset(s_SeqVoiceInfo, 0, sizeof(SeqVoiceInfo) * count);
    for (s32 i = 0; i < count; i++) {
        s_SeqVoiceInfo[i].base = 100000 + 0x6000 + i * (SeqVoiceInfo::ELEMENT_MAX + 1);
        s_SeqVoiceInfo[i].linkIndex = 100000 + 0x6000 + i * (SeqVoiceInfo::ELEMENT_MAX + 1);
        s_SeqVoiceInfo[i].orderRate = 1.0f;
    }
    s_SeqVoiceFind = CreateFind<SeqVoiceFind>(count);
    s32 archive;
    s32 seqIdx = 0;
    for (archive = 0; archive < 2; archive++) {
        if (!g_Target->IsArchiveOpen(archive)) {
            continue;
        }
        const void* id = g_Target->GetArchiveName(archive);
        for (s32 lang = 0; lang < g_Proxy->GetListenerNameCount(); lang++) {
            if (!g_Target->IsAddonArchiveOpen(archive, lang)) {
                continue;
            }
            const void* langId = g_Target->GetAddonArchiveName(archive, lang);
            for (s32 i = 0; i < s_CategoryDataNum; i++) {
                const DataList<SeqVoiceData>* list = static_cast<const DataList<SeqVoiceData>*>(
                    g_Target->FindDataList("snd::data::s_seqVoiceDataList", id, langId, s_CategoryData[i]));
                if (list != nullptr) {
                    for (s32 j = 0; j < list->num; j++) {
                        if (s_SeqVoiceFind->Get(list->data[j].name) != nullptr) {
                            continue;
                        }
                        s_SeqVoiceFind->Push(list->data[j].name, const_cast<SeqVoiceData*>(&list->data[j]),
                                             &s_SeqVoiceInfo[seqIdx]);
                        const SeqVoiceData* data = &list->data[j];
                        SetupSeqVoiceInfo(data, &s_SeqVoiceInfo[seqIdx], i);
                        s_SeqVoiceInfo[seqIdx].data = data;
                        seqIdx++;
                    }
                }
            }
        }
        for (s32 i = 0; i < s_CategoryDataNum; i++) {
            const DataList<SeqVoiceData>* list = static_cast<const DataList<SeqVoiceData>*>(
                g_Target->FindDataList("snd::data::s_seqVoiceDataList", id, nullptr, s_CategoryData[i]));
            if (list != nullptr) {
                for (s32 j = 0; j < list->num; j++) {
                    if (s_SeqVoiceFind->Get(list->data[j].name) != nullptr) {
                        continue;
                    }
                    s_SeqVoiceFind->Push(list->data[j].name, const_cast<SeqVoiceData*>(&list->data[j]),
                                         &s_SeqVoiceInfo[seqIdx]);
                    const SeqVoiceData* data = &list->data[j];
                    SetupSeqVoiceInfo(data, &s_SeqVoiceInfo[seqIdx], i);
                    s_SeqVoiceInfo[seqIdx].data = data;
                    seqIdx++;
                }
            }
        }
    }
    if (s_SeqVoiceFind->m_Sorted != nullptr) {
        // FAKE: Sort written out; main's comparator is a local of this function (the lowest stack slot).
        SeqVoiceFind::Less less;
        u32 count32 = s_SeqVoiceFind->m_Count;
        std::__1::__sort<SeqVoiceFind::Less&>(s_SeqVoiceFind->m_Sorted, s_SeqVoiceFind->m_Sorted + count32, less);
    }
}

// Gives a name a number in the table of flag names, adding it when it is new. -1 for an empty name.
static inline s32 RegisterFlagName(const char* name, const s32* id) {
    s32 hash = *id;
    if (name == nullptr || name[0] == '\0') {
        return -1;
    }
    nn::os::LockMutex(&g_FlagNames.m_List.m_Mutex);
    u32 count = g_FlagNames.m_List.m_Count;
    struct Entry {
        u32 hash;
        char name[0x80];
    };
    Entry* entries = reinterpret_cast<Entry*>(g_FlagNames.m_List.m_Hashes);
    u32 i = 0;
    // `!=`, not `<`: main tests `i >= count` again after the search (the test is not folded into the loop's).
    for (; i != count; i++) {
        if (entries[i].hash == static_cast<u32>(hash) && strcmp(entries[i].name, name) == 0) {
            break;
        }
    }
    if (i >= count) {
        entries[count].hash = static_cast<u32>(hash);
        strcpy(entries[count].name, name);
        g_FlagNames.m_List.m_Count++;
    }
    nn::os::UnlockMutex(&g_FlagNames.m_List.m_Mutex);
    return static_cast<s32>(i);
}

// 0x710001a9b0
void SetupSeqVoiceInfo(const SeqVoiceData* data, SeqVoiceInfo* info, s32 first) {
    s32 elementNum = data->elementNum;
    info->first = first;
    info->elementNum = elementNum;
    ShuffleOrder(data, info);
    for (s32 i = 0; i < info->elementNum; i++) {
        const_cast<SeqVoiceData::Element&>(data->elements[i]).flagId =
            RegisterFlagName(data->elements[i].flagName, &data->elements[i].flagId);
        const_cast<SeqVoiceData::Element&>(data->elements[i]).m_EffectSignalId =
            RegisterFlagName(data->elements[i].m_EffectSignalName, &data->elements[i].m_EffectSignalId);
        const_cast<SeqVoiceData::Element&>(data->elements[i]).m_EventId =
            RegisterFlagName(data->elements[i].m_EventName, &data->elements[i].m_EventId);
        const SeqVoiceData::Element& source = data->elements[i];
        s32 delayType = source.delayType;
        f32 delay = source.delay;
        SeqVoiceInfo::Element& element = info->elements[i];
        element.time = 0;
        element.delay = 0;
        element.first = first;
        element.rate = 1.0f;
        if (delayType == SeqVoiceData::DELAY_RANDOM && !(delay <= -10000.0f)) {
            s32 range = static_cast<s32>(delay);
            element.delay = RandomIndex(range != 0 ? range : 1);
        }
        element.voice = &data->elements[i];
        element.index = info->base + i + 1;
        element.linkIndex = info->base + i + 1;
    }
    SeqVoiceData* mut = const_cast<SeqVoiceData*>(data);
    mut->m_Voice.flagId = RegisterFlagName(data->m_Voice.flagName, &data->m_Voice.flagId);
    mut->m_Voice.m_EffectSignalId =
        RegisterFlagName(data->m_Voice.m_EffectSignalName, &data->m_Voice.m_EffectSignalId);
    mut->m_Voice.m_EventId = RegisterFlagName(data->m_Voice.m_EventName, &data->m_Voice.m_EventId);
}

// 0x710001afe0
void FinalizeSeqVoiceData() { DestroyFind(s_SeqVoiceFind); }

// 0x710001b040
s32 GetSeqVoiceDataIndex(const char* name, u32 hash) {
    // Kept (possibly original): branch hint.
    if (__builtin_expect(s_SeqVoiceFind == nullptr, 0)) {
        InitializeSeqVoiceData();
    }
    if (s_SeqVoiceFind->m_Sorted == nullptr) {
        return -1;
    }
    return IndexOf(s_SeqVoiceFind, s_SeqVoiceFind->SearchHash(name, hash));
}

// 0x710001b0e0
SeqVoiceData* GetSeqVoiceData(u32 id, SeqVoiceInfo** info, bool unsorted) {
    if (s_SeqVoiceFind == nullptr) {
        InitializeSeqVoiceData();
    }
    if (unsorted) {
        if (s_SeqVoiceFind->m_Sorted == nullptr) {
            return nullptr;
        }
        *info = s_SeqVoiceFind->m_SearchData[id & 0xffffff].m_Info;
        return s_SeqVoiceFind->m_SearchData[id & 0xffffff].m_Data;
    }
    if (s_SeqVoiceFind->m_Sorted == nullptr) {
        return nullptr;
    }
    *info = s_SeqVoiceFind->m_Sorted[id & 0xffffff]->m_Info;
    return s_SeqVoiceFind->m_Sorted[id & 0xffffff]->m_Data;
}

// 0x710001b1a0
void ResetSeqVoiceInfo(const SeqVoiceData* data, SeqVoiceInfo* info) { ShuffleOrder(data, info); }

// 0x710001b430
const SurroundData* GetSurroundData(const char* name) {
    const DataList<SurroundData>* list = FindList<SurroundData>("snd::data::s_surroundDataList");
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

// 0x710001b4d0
const EffectData* GetEffectData(const char* name) {
    const DataList<EffectData>* list = FindList<EffectData>("snd::data::s_effectDataList");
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

// 0x710001b570
const BusData* GetAuxBusData(const char* name) {
    const DataList<BusData>* list = FindList<BusData>("snd::data::s_auxBusDataList");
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

// 0x710001b610
const FadeData* GetFadeData(const char* name) {
    const DataList<FadeData>* list = FindList<FadeData>("snd::data::s_fadeDataList");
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

// 0x710001b6b0
void InitializeSoundSignalData() {
    if (s_SoundSignalFind != nullptr) {
        return;
    }
    SoundSignalData* const* lists = static_cast<SoundSignalData* const*>(
        s_SoundSignalFile.DynamicCast<DataFile>()->FindFunction("snd::data::s_soundSignalData"));
    s32 count = 0;
    if (lists != nullptr) {
        for (s32 i = 0; lists[i] != nullptr; i++) {
            for (SoundSignalData* data = lists[i]; data->name != nullptr; data++) {
                count++;
            }
        }
    }
    s_SoundSignalFind = CreateFind<SoundSignalFind>(count);
    lists = static_cast<SoundSignalData* const*>(
        s_SoundSignalFile.DynamicCast<DataFile>()->FindFunction("snd::data::s_soundSignalData"));
    if (lists != nullptr) {
        for (s32 i = 0; lists[i] != nullptr; i++) {
            for (SoundSignalData* data = lists[i]; data->name != nullptr; data++) {
                s_SoundSignalFind->Push(data->name, data, nullptr);
            }
        }
    }
    if (s_SoundSignalFind->m_Sorted != nullptr) {
        SoundSignalFind::Sort(s_SoundSignalFind->m_Sorted, s_SoundSignalFind->m_Count);
    }
}

// 0x710001b980
void FinalizeSoundSignalData() { DestroyFind(s_SoundSignalFind); }

// 0x710001b9e0
s32 GetSoundSignalDataIndex(const char* name, u32 hash) {
    // Kept (possibly original): branch hint.
    if (__builtin_expect(s_SoundSignalFind == nullptr, 0)) {
        InitializeSoundSignalData();
    }
    if (s_SoundSignalFind->m_Sorted == nullptr) {
        return -1;
    }
    return IndexOf(s_SoundSignalFind, s_SoundSignalFind->SearchHash(name, hash));
}

// 0x710001ba80
SoundSignalData* GetSoundSignalData(u32 id, bool unsorted) {
    if (s_SoundSignalFind == nullptr) {
        InitializeSoundSignalData();
    }
    SoundSignalData* const* data;
    if (unsorted) {
        if (s_SoundSignalFind->m_Sorted == nullptr) {
            // FAKE: empty memory clobber (no instruction): keeps the table pointer in x8 like main
            FAKE_CLOBBER();
            return nullptr;
        }
        data = &s_SoundSignalFind->m_SearchData[id & 0xffffff].m_Data;
    } else {
        if (s_SoundSignalFind->m_Sorted == nullptr) {
            return nullptr;
        }
        data = &s_SoundSignalFind->m_Sorted[id & 0xffffff]->m_Data;
    }
    return *data;
}

// 0x710001bb20
void InitializeEffectSignalData() {
    if (s_EffectSignalFind != nullptr) {
        return;
    }
    EffectSignalData* const* lists = static_cast<EffectSignalData* const*>(
        s_EffectSignalFile.DynamicCast<DataFile>()->FindFunction("snd::data::s_effectSignalData"));
    s32 count = 0;
    if (lists != nullptr) {
        for (s32 i = 0; lists[i] != nullptr; i++) {
            for (EffectSignalData* data = lists[i]; data->name != nullptr; data++) {
                count++;
            }
        }
    }
    s_EffectSignalFind = CreateFind<EffectSignalFind>(count);
    lists = static_cast<EffectSignalData* const*>(
        s_EffectSignalFile.DynamicCast<DataFile>()->FindFunction("snd::data::s_effectSignalData"));
    if (lists != nullptr) {
        for (s32 i = 0; lists[i] != nullptr; i++) {
            // A guarded do-while: the inner loop's exit test is at its bottom, as in the game.
            s32 j = 0;
            if (lists[i][j].name != nullptr) {
                do {
                    EffectSignalData* data = &lists[i][j];
                    s_EffectSignalFind->Push(data->name, data, nullptr);
                    j++;
                } while (lists[i][j].name != nullptr);
            }
        }
    }
    if (s_EffectSignalFind->m_Sorted != nullptr) {
        EffectSignalFind::Sort(s_EffectSignalFind->m_Sorted, s_EffectSignalFind->m_Count);
    }
}

// 0x710001be00
void FinalizeEffectSignalData() { DestroyFind(s_EffectSignalFind); }

// 0x710001be60
s32 GetEffectSignalDataIndex(const char* name, u32 hash) {
    // Kept (possibly original): branch hint.
    if (__builtin_expect(s_EffectSignalFind == nullptr, 0)) {
        InitializeEffectSignalData();
    }
    if (s_EffectSignalFind->m_Sorted == nullptr) {
        return -1;
    }
    return IndexOf(s_EffectSignalFind, s_EffectSignalFind->SearchHash(name, hash));
}

// 0x710001bf00
EffectSignalData* GetEffectSignalData(u32 id, bool unsorted) {
    if (s_EffectSignalFind == nullptr) {
        InitializeEffectSignalData();
    }
    if (unsorted) {
        u32 index = id & 0xffffff;
        if (s_EffectSignalFind->m_Sorted == nullptr) {
            return nullptr;
        }
        return s_EffectSignalFind->m_SearchData[index].m_Data;
    }
    if (s_EffectSignalFind->m_Sorted == nullptr) {
        return nullptr;
    }
    return s_EffectSignalFind->m_Sorted[id & 0xffffff]->m_Data;
}

// 0x710001bfa0
const FinalMixData* FindFinalMixData(const char* name) {
    const DataList<FinalMixData>* list = FindList<FinalMixData>("snd::data::s_finalMixDataList");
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

// The general settings of the sound data.
// 0x710001c040
const SettingData* GetSettingData() {
    return static_cast<const SettingData*>(
        g_Target->FindDataList("snd::data::s_settingData", nullptr, nullptr, nullptr));
}

// 0x710001c070
void InitializeVibrationData() {
    if (s_VibrationFind != nullptr) {
        return;
    }
    const DataList<VibrationData>* list = FindList<VibrationData>("snd::data::s_vibrationDataList");
    if (list == nullptr) {
        return;
    }
    s32 num = list->num;
    if (num == 0) {
        return;
    }
    memset(s_VibrationInfo, 0, sizeof(VibrationInfo) * num);
    for (s32 i = 0; i < num; i++) {
        s_VibrationInfo[i].id = 200000 + i;
        s_VibrationInfo[i].linkId = 200000 + i;
    }
    s_VibrationFind = CreateFind<VibrationFind>(num);
    list = FindList<VibrationData>("snd::data::s_vibrationDataList");
    if (list != nullptr) {
        for (s32 i = 0; i < list->num; i++) {
            s_VibrationFind->Push(list->data[i].name, &list->data[i], &s_VibrationInfo[i]);
            s_VibrationInfo[i].data = &list->data[i];
        }
    }
    if (s_VibrationFind->m_Sorted != nullptr) {
        VibrationFind::Sort(s_VibrationFind->m_Sorted, s_VibrationFind->m_Count);
    }
}

// 0x710001c3c0
void FinalizeVibrationData() { DestroyFind(s_VibrationFind); }

// 0x710001c420
VibrationData* FindVibrationData(const char* name, VibrationInfo** info) {
    if (s_VibrationFind == nullptr) {
        InitializeVibrationData();
        if (s_VibrationFind == nullptr) {
            return nullptr;
        }
    }
    if (s_VibrationFind->m_Sorted == nullptr) {
        return nullptr;
    }
    VibrationFind::SearchData** found = s_VibrationFind->SearchHash(name, fnd::CalcCrc32(name, 0));
    if (found == nullptr) {
        return nullptr;
    }
    *info = (*found)->m_Info;
    return (*found)->m_Data;
}

// 0x710001c4d0
s32 GetVibrationDataIndex(const char* name, u32 hash) {
    auto* find = s_VibrationFind;
    if (find == nullptr) {
        InitializeVibrationData();
        find = s_VibrationFind;
        if (find == nullptr) {
            return -1;
        }
    }
    if (find->m_Sorted == nullptr) {
        return -1;
    }
    auto** found = find->SearchHash(name, hash);
    s32 index = static_cast<s32>(found - find->m_Sorted);
    return found != nullptr ? index : -1;
}

// 0x710001c570
VibrationData* GetVibrationData(u32 id, VibrationInfo** info, bool unsorted) {
    if (s_VibrationFind == nullptr) {
        InitializeVibrationData();
    }
    if (s_VibrationFind == nullptr || id == 0xffffffff) {
        return nullptr;
    }
    if (unsorted) {
        if (s_VibrationFind->m_Sorted == nullptr) {
            return nullptr;
        }
        *info = s_VibrationFind->m_SearchData[id & 0xffffff].m_Info;
        return s_VibrationFind->m_SearchData[id & 0xffffff].m_Data;
    }
    if (s_VibrationFind->m_Sorted == nullptr) {
        return nullptr;
    }
    *info = s_VibrationFind->m_Sorted[id & 0xffffff]->m_Info;
    return s_VibrationFind->m_Sorted[id & 0xffffff]->m_Data;
}

namespace {

// Builds the index of table `table` of the replacement data, a pair of lists (the badge and
// moon modes).
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) inline void CreateReplaceFlagFind(s32 table) {
    const DataList<ReplaceFlagData>* const* lists = static_cast<const DataList<ReplaceFlagData>* const*>(
        g_Target->FindDataList("snd::data::s_replaceFlagDataList", nullptr, nullptr, nullptr));
    s_ReplaceFlagFind[table] = CreateFind<ReplaceFlagFind>(lists[table]->num);
    for (s32 i = 0; i < lists[table]->num; i++) {
        ReplaceFlagData& data = lists[table]->data[i];
        s_ReplaceFlagFind[table]->Push(data.name, &data, nullptr);
    }
    if (s_ReplaceFlagFind[table]->m_Sorted != nullptr) {
        ReplaceFlagFind::Sort(s_ReplaceFlagFind[table]->m_Sorted, s_ReplaceFlagFind[table]->m_Count);
    }
}

}  // namespace

// 0x710001c650
void InitializeReplaceFlagData() {
    if (s_ReplaceFlagFind[0] != nullptr) {
        return;
    }
    CreateReplaceFlagFind(0);
    CreateReplaceFlagFind(1);
}

// 0x710001caf0
void FinalizeReplaceFlagData() {
    ReplaceFlagFind* find0 = s_ReplaceFlagFind[0];
    if (find0 != nullptr) {
        find0->~ReplaceFlagFind();
        Free(find0);
        ReplaceFlagFind* find1 = s_ReplaceFlagFind[1];
        s_ReplaceFlagFind[0] = nullptr;
        find1->~ReplaceFlagFind();
        Free(find1);
        s_ReplaceFlagFind[1] = nullptr;
    }
}

// 0x710001cb80
ReplaceFlagData* FindReplaceFlagData(const char* name, s32 table) {
    if (s_ReplaceFlagFind[0] == nullptr) {
        InitializeReplaceFlagData();
    }
    ReplaceFlagFind* find = s_ReplaceFlagFind[table];
    if (find->m_Sorted == nullptr) {
        return nullptr;
    }
    ReplaceFlagFind::SearchData** found = find->SearchHash(name, fnd::CalcCrc32(name, 0));
    return found != nullptr ? (*found)->m_Data : nullptr;
}

// 0x710001cc30
ReplaceFlagData* FindReplaceFlagData(const char* name, u32 hash, s32 table) {
    if (s_ReplaceFlagFind[0] == nullptr) {
        InitializeReplaceFlagData();
    }
    ReplaceFlagFind* find = s_ReplaceFlagFind[table];
    if (find->m_Sorted == nullptr) {
        return nullptr;
    }
    ReplaceFlagFind::SearchData** found = find->SearchHash(name, hash);
    return found != nullptr ? (*found)->m_Data : nullptr;
}

// 0x710001ccd0
const DefineData* GetDefineData(const char* name) {
    // The entry returned for a name the list lacks (0x7100e925f8).
    static const DefineData s_DefaultDefine = {"", {0.0f}};
    const DataList<DefineData>* list = FindList<DefineData>("snd::data::s_defineDataList");
    if (list != nullptr) {
        for (s32 i = 0; i < list->num; i++) {
            if (strcmp(list->data[i].name, name) == 0) {
                return &list->data[i];
            }
        }
    }
    return &s_DefaultDefine;
}

// 0x710001cd80
const EventFlagData* GetEventFlagData(s32 index) {
    const DataList<EventFlagData>* list = FindList<EventFlagData>("snd::data::s_eventFlagDataList");
    if (list == nullptr || index >= list->num) {
        return nullptr;
    }
    return &list->data[index];
}

// 0x710001cdf0
s32 GetEventFlagDataNum() {
    const DataList<EventFlagData>* list = FindList<EventFlagData>("snd::data::s_eventFlagDataList");
    return list != nullptr ? list->num : 0;
}

// 0x710001ce40
const EventData* GetEventData(const char* name) {
    const DataList<EventData>* list = FindList<EventData>("snd::data::s_eventDataList");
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

// 0x710001cee0
const EventData* GetEventData(s32 index) {
    const DataList<EventData>* list = FindList<EventData>("snd::data::s_eventDataList");
    if (list == nullptr || index >= list->num) {
        return nullptr;
    }
    return &list->data[index];
}

// 0x710001cf60
s32 GetEventDataNum() {
    const DataList<EventData>* list = FindList<EventData>("snd::data::s_eventDataList");
    return list != nullptr ? list->num : 0;
}

// Gives every name in the trigger and action data its number in the table of flag names, once, so that they can be
// compared as numbers.
// 0x710001cfb0
// FAKE: noinline: main calls it out of line from Get*Data.
__attribute__((noinline)) void InitializeTriggerData() {
    DataList<TriggerData>* triggerList =
        const_cast<DataList<TriggerData>*>(FindList<TriggerData>("snd::data::s_triggerDataList"));
    if (triggerList != nullptr) {
        for (s32 i = 0; i < triggerList->num; i++) {
            *reinterpret_cast<s32*>(triggerList->data[i].pad_08) = RegisterFlagName(
                triggerList->data[i].name, reinterpret_cast<s32*>(triggerList->data[i].pad_08));
// Kept (possibly original): the loop is unrolled as in main.
#pragma unroll
            for (s32 j = 0; j < 4; j++) {
                triggerList->data[i].actions[j] = RegisterFlagName(
                    reinterpret_cast<const char* const*>(triggerList->data[i].pad_94 + 4)[j],
                    &triggerList->data[i].actions[j]);
            }
        }
    }

    DataList<TriggerSetData>* triggerSetList =
        const_cast<DataList<TriggerSetData>*>(FindList<TriggerSetData>("snd::data::s_triggerSetDataList"));
    if (triggerSetList != nullptr) {
        for (s32 i = 0; i < triggerSetList->num; i++) {
// Kept (possibly original): the loop is unrolled as in main.
#pragma unroll
            for (s32 j = 0; j < TriggerSetData::TRIGGER_COUNT; j++) {
                *reinterpret_cast<s32*>(triggerSetList->data[i].triggers[j].pad_08) =
                    RegisterFlagName(triggerSetList->data[i].triggers[j].trigger,
                                     reinterpret_cast<s32*>(triggerSetList->data[i].triggers[j].pad_08));
            }
        }
    }

    DataList<ActionData>* actionList =
        const_cast<DataList<ActionData>*>(FindList<ActionData>("snd::data::s_actionDataList"));
    if (actionList != nullptr) {
        for (s32 i = 0; i < actionList->num; i++) {
            actionList->data[i].id = RegisterFlagName(actionList->data[i].name, &actionList->data[i].id);
        }
    }

    DataList<ActionSetData>* actionSetList =
        const_cast<DataList<ActionSetData>*>(FindList<ActionSetData>("snd::data::s_actionSetDataList"));
    if (actionSetList != nullptr) {
        for (s32 i = 0; i < actionSetList->num; i++) {
            *reinterpret_cast<s32*>(actionSetList->data[i].pad_08) = RegisterFlagName(
                actionSetList->data[i].name, reinterpret_cast<s32*>(actionSetList->data[i].pad_08));
// Kept (possibly original): the loop is unrolled as in main.
#pragma unroll
            for (s32 j = 0; j < ActionSetData::ACTION_COUNT; j++) {
                *reinterpret_cast<s32*>(actionSetList->data[i].actions[j].pad_08) =
                    RegisterFlagName(actionSetList->data[i].actions[j].action,
                                     reinterpret_cast<s32*>(actionSetList->data[i].actions[j].pad_08));
            }
        }
    }

    s_IsTriggerDataReady = true;
}

// The sound trigger called `name`, null when there is none.
// 0x710001e7c0
const TriggerData* GetTriggerData(const char* name) {
    if (!s_IsTriggerDataReady) {
        InitializeTriggerData();
    }
    const DataList<TriggerData>* list = FindList<TriggerData>("snd::data::s_triggerDataList");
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

// The set of sound triggers called `name`, null when there is none.
// 0x710001e870
const TriggerSetData* GetTriggerSetData(const char* name) {
    if (!s_IsTriggerDataReady) {
        InitializeTriggerData();
    }
    const DataList<TriggerSetData>* list = FindList<TriggerSetData>("snd::data::s_triggerSetDataList");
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

// The sound action called `name`, null when there is none.
// 0x710001e920
const ActionData* GetActionData(const char* name) {
    if (!s_IsTriggerDataReady) {
        InitializeTriggerData();
    }
    const DataList<ActionData>* list = FindList<ActionData>("snd::data::s_actionDataList");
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

// The set of sound actions called `name`, null when there is none.
// 0x710001e9d0
const ActionSetData* GetActionSetData(const char* name) {
    if (!s_IsTriggerDataReady) {
        InitializeTriggerData();
    }
    const DataList<ActionSetData>* list = FindList<ActionSetData>("snd::data::s_actionSetDataList");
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

}  // namespace data
}  // namespace snd
