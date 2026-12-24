// The sound data's tables: the lists the back end finds by symbol name, the StringFind indexes over them and the
// per-entry state of the voices.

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
// Kept (possibly original): instantiated here, the file that has the code in the original.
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

/** The list called `name` in the loaded sound data. */
template <typename T>
inline const DataList<T>* FindList(const char* name) {
    return static_cast<const DataList<T>*>(g_Target->FindDataList(name, nullptr, nullptr, nullptr));
}

/** An empty index for `capacity` entries in the sound library's memory. */
template <typename Find>
inline Find* CreateFind(s32 capacity) {
    return new (Alloc(sizeof(Find), ALLOC_ALIGNMENT)) Find(capacity);
}

/** Deletes a name index and clears the pointer to it. */
template <typename Find>
inline void DestroyFind(Find*& find) {
    Find* old = find;
    if (old != nullptr) {
        old->~Find();
        Free(old);
        find = nullptr;
    }
}

/** The id of a found entry: its position in the sorted index, or -1. */
template <typename Find>
inline s32 IndexOf(const Find* find, typename Find::SearchData** found) {
    s32 position = static_cast<s32>(found - find->m_Sorted);
    return found != nullptr ? position : -1;
}

/** A random integer in [0, count). */
inline s32 RandomIndex(s32 count) {
    s32 last = count - 1;
    f32 r = static_cast<f32>(rand()) * (1.0f / RAND_MAX);
    f32 scaled = (static_cast<f32>(last) + 0.9f) * r;
    return static_cast<s32>(scaled);
}

// The two signal data modules.
Handle s_SoundSignalFile;
Handle s_EffectSignalFile;

// The name indexes, null until first used, and the play state of each voice, sequence voice and vibration.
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

/** The group of the voice or sequence voice whose flag is `flagId` into `out`; false if none has it. */
inline bool FindLinkIndex(const s32& flagId, s32& out) {
    for (s32 i = 0; i < s_VoiceFind->m_Count; i++) {
        const VoiceInfo& info = s_VoiceInfo[i];
        if (info.m_Data != nullptr && info.m_Data->flagId != -1 && flagId == info.m_Data->flagId) {
            out = info.m_GroupIndex;
            return true;
        }
    }
    for (s32 i = 0; i < s_SeqVoiceFind->m_Count; i++) {
        const SeqVoiceInfo& info = s_SeqVoiceInfo[i];
        if (info.m_Data != nullptr && info.m_Data->voice.flagId != -1 && flagId == info.m_Data->voice.flagId) {
            out = info.m_GroupIndex;
            return true;
        }
    }
    return false;
}

}  // namespace

/** Resets the play order of a sequence voice: in order, or shuffled for TYPE_SHUFFLE. */
// FAKE: noinline: the original calls it.
__attribute__((noinline)) static void ShuffleOrder(const SeqVoiceData* data, SeqVoiceInfo* info) {
    info->m_OrderPos = 0;
    info->m_DecimationVolume = 1.0f;
    switch (data->type) {
#define SEQUENTIAL_ORDER                       \
    for (s32 i = 0; i < info->m_Count; i++) {  \
        info->m_Order[i] = static_cast<u8>(i); \
    }                                          \
    break;
    case SeqVoiceBuffer::TYPE_RANDOM:
        SEQUENTIAL_ORDER
    case SeqVoiceBuffer::TYPE_SHUFFLE:
        for (s32 i = 0; i < info->m_Count; i++) {
            info->m_Order[i] = static_cast<u8>(i);
        }
        for (s32 n = 0; n < 1000; n++) {
            s32 a = RandomIndex(info->m_Count);
            s32 b = RandomIndex(info->m_Count);
            u8 swap = info->m_Order[a];
            info->m_Order[a] = info->m_Order[b];
            info->m_Order[b] = swap;
        }
        break;
    case SeqVoiceBuffer::TYPE_CYCLE:
        SEQUENTIAL_ORDER
    case SeqVoiceBuffer::TYPE_PARALLEL:
        SEQUENTIAL_ORDER
    case SeqVoiceBuffer::TYPE_SELECT:
        SEQUENTIAL_ORDER
    case SeqVoiceBuffer::TYPE_SEQUENCE:
        SEQUENTIAL_ORDER
    case SeqVoiceBuffer::TYPE_DISTANCE:
        SEQUENTIAL_ORDER
    case SeqVoiceBuffer::TYPE_BLEND:
        SEQUENTIAL_ORDER
    case SeqVoiceBuffer::TYPE_LAYER:
        SEQUENTIAL_ORDER
    case SeqVoiceBuffer::TYPE_EVENT:
        SEQUENTIAL_ORDER
#undef SEQUENTIAL_ORDER
    }
}

/** Reads the data file of the sound signals (data/data_sndSignal.elf) at once. */
void LoadSoundSignalFile(const char* path) {
    s_SoundSignalFile = Manager::GetInstance()->m_FileManager->OpenElfFile(path, 0x40);
    static_cast<DataFile*>(s_SoundSignalFile.GetPtr())->LoadNow();
}

/** Reads the data file of the effect signals (data/data_eftSignal.elf) at once. */
void LoadEffectSignalFile(const char* path) {
    s_EffectSignalFile = Manager::GetInstance()->m_FileManager->OpenElfFile(path, 0x40);
    static_cast<DataFile*>(s_EffectSignalFile.GetPtr())->LoadNow();
}

/**
 * Gives all voices, sequences and sequence elements with the same flag the group number of the first of them, so that
 * they count as one sound. Runs after both indexes are built.
 */
void LinkVoiceInfo() {
    s32 voiceCount = s_VoiceFind->m_Count;
    for (s32 i = 0; i < voiceCount; i++) {
        VoiceInfo& info = s_VoiceInfo[i];
        if (info.m_Data != nullptr && info.m_Data->flagId != -1) {
            if (s32 link; FindLinkIndex(info.m_Data->flagId, link)) {
                info.m_GroupIndex = link;
            }
        }
    }
    s32 seqCount = s_SeqVoiceFind->m_Count;
    for (s32 i = 0; i < seqCount; i++) {
        SeqVoiceInfo& info = s_SeqVoiceInfo[i];
        if (info.m_Data == nullptr) {
            continue;
        }
        for (s32 j = 0; j < info.m_Count; j++) {
            SeqVoiceInfo::Element& element = info.m_Elements[j];
            if (element.m_Data->flagId != -1) {
                if (s32 link; FindLinkIndex(element.m_Data->flagId, link)) {
                    element.m_GroupIndex = link;
                }
            }
        }
        if (info.m_Data->voice.flagId != -1) {
            if (s32 link; FindLinkIndex(info.m_Data->voice.flagId, link)) {
                info.m_GroupIndex = link;
            }
        }
    }
}

/** Finds the list of the voice data's category names, once. */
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

/** Forgets the list of category names. */
void FinalizeCategoryData() {
    if (s_CategoryData != nullptr) {
        s_CategoryData = nullptr;
        s_CategoryDataNum = 0;
    }
}

/** The name of the category number `index`. */
const char* GetCategoryData(s32 index) {
    InitializeCategoryData();
    return s_CategoryData[index];
}

/** The number of categories. */
s32 GetCategoryDataNum() {
    InitializeCategoryData();
    return s_CategoryDataNum;
}

/** Builds the name index of the mixer slots' data, once. */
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

/** Frees the name index of the slot data. */
void FinalizeSlotData() {
    DestroyFind(s_SlotFind);
}

/** The slot data number `index` in the order of the data, or null. */
SlotData* GetSlotData(s32 index) {
    if (s_SlotFind == nullptr) {
        InitializeSlotData();
    }
    if (s_SlotFind->m_Sorted == nullptr) {
        return nullptr;
    }
    return s_SlotFind->m_SearchData[index].m_Data;
}

/** The number of slots in the data. */
s32 GetSlotDataNum() {
    if (s_SlotFind == nullptr) {
        InitializeSlotData();
    }
    return s_SlotFind->m_Count;
}

static inline s32 RegisterFlagName(const char* name, const s32* id);

/**
 * Builds the name index of all voices: those of both sound archives, for every language that is
 * loaded.
 */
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
        for (s32 lang = 0; lang < g_Proxy->GetAddonArchiveCount(); lang++) {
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
        s_VoiceInfo[i].m_Index = i;
        s_VoiceInfo[i].m_GroupIndex = i;
    }
    s_VoiceFind = CreateFind<VoiceFind>(count);
    s32 voiceIdx = 0;
    for (s32 archive = 0; archive < 2; archive++) {
        if (!g_Target->IsArchiveOpen(archive)) {
            continue;
        }
        const void* id = g_Target->GetArchiveName(archive);
        for (s32 lang = 0; lang < g_Proxy->GetAddonArchiveCount(); lang++) {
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
                        const_cast<VoiceData&>(list->data[j]).triggerSetId =
                            RegisterFlagName(list->data[j].triggerSetName, &list->data[j].triggerSetId);
                        const_cast<VoiceData&>(list->data[j]).actionSetId =
                            RegisterFlagName(list->data[j].actionSetName, &list->data[j].actionSetId);
                        s_VoiceFind->Push(list->data[j].name, const_cast<VoiceData*>(&list->data[j]),
                                          &s_VoiceInfo[voiceIdx]);
                        VoiceInfo& info = s_VoiceInfo[voiceIdx];
                        const VoiceData& voice = list->data[j];
                        s32 intervalType = voice.intervalType;
                        f32 interval = voice.playInterval;
                        info.m_PlayCount = 0;
                        info.m_PlayTarget = 0;
                        info.m_Category = i;
                        info.m_DecimationVolume = 1.0f;
                        if (intervalType == VoiceData::INTERVAL_RANDOM && !(interval <= -10000.0f)) {
                            s32 range = static_cast<s32>(interval);
                            info.m_PlayTarget = RandomIndex(range != 0 ? range : 1);
                        }
                        info.m_Data = const_cast<VoiceData*>(&voice);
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
                    const_cast<VoiceData&>(list->data[j]).triggerSetId =
                        RegisterFlagName(list->data[j].triggerSetName, &list->data[j].triggerSetId);
                    const_cast<VoiceData&>(list->data[j]).actionSetId =
                        RegisterFlagName(list->data[j].actionSetName, &list->data[j].actionSetId);
                    s_VoiceFind->Push(list->data[j].name, const_cast<VoiceData*>(&list->data[j]),
                                      &s_VoiceInfo[voiceIdx]);
                    VoiceInfo& info = s_VoiceInfo[voiceIdx];
                    const VoiceData& voice = list->data[j];
                    s32 intervalType = voice.intervalType;
                    f32 interval = voice.playInterval;
                    info.m_PlayCount = 0;
                    info.m_PlayTarget = 0;
                    info.m_Category = i;
                    info.m_DecimationVolume = 1.0f;
                    if (intervalType == VoiceData::INTERVAL_RANDOM && !(interval <= -10000.0f)) {
                        s32 range = static_cast<s32>(interval);
                        info.m_PlayTarget = RandomIndex(range != 0 ? range : 1);
                    }
                    info.m_Data = const_cast<VoiceData*>(&voice);
                    voiceIdx++;
                }
            }
        }
    }
    if (s_VoiceFind->m_Sorted != nullptr) {
        s_VoiceFind->Sort();
    }
}

/** Frees the name index of the voices. */
void FinalizeVoiceData() {
    DestroyFind(s_VoiceFind);
}

/** The voice called `name`, null when there is none. `info` receives its present state. */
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

/**
 * The voice data called `name`, whose hash is `hash`, with its play state in `info`; null if there
 * is none.
 */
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

/** The position of the voice in the index, -1 when there is none. */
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

/**
 * The voice at the position in the low 24 bits of `id`, with its state in `info`. `unsorted` counts
 * in the order of the data instead of the index.
 */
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

/** Builds the name index of the sequence data and the play state of every sequence, once. */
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
        for (s32 lang = 0; lang < g_Proxy->GetAddonArchiveCount(); lang++) {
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
    // A number for each sequence and one for each of its elements, above the numbers of the voices.
    for (s32 i = 0; i < count; i++) {
        s_SeqVoiceInfo[i].m_Index = 100000 + 0x6000 + i * (SeqVoiceInfo::ELEMENT_MAX + 1);
        s_SeqVoiceInfo[i].m_GroupIndex = 100000 + 0x6000 + i * (SeqVoiceInfo::ELEMENT_MAX + 1);
        s_SeqVoiceInfo[i].m_DecimationVolume = 1.0f;
    }
    s_SeqVoiceFind = CreateFind<SeqVoiceFind>(count);
    s32 archive;
    s32 seqIdx = 0;
    for (archive = 0; archive < 2; archive++) {
        if (!g_Target->IsArchiveOpen(archive)) {
            continue;
        }
        const void* id = g_Target->GetArchiveName(archive);
        for (s32 lang = 0; lang < g_Proxy->GetAddonArchiveCount(); lang++) {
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
                        s_SeqVoiceInfo[seqIdx].m_Data = data;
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
                    s_SeqVoiceInfo[seqIdx].m_Data = data;
                    seqIdx++;
                }
            }
        }
    }
    if (s_SeqVoiceFind->m_Sorted != nullptr) {
        // FAKE: Sort written out, which only changes places on the stack.
        SeqVoiceFind::Less less;
        u32 count32 = s_SeqVoiceFind->m_Count;
        std::__1::__sort<SeqVoiceFind::Less&>(s_SeqVoiceFind->m_Sorted, s_SeqVoiceFind->m_Sorted + count32, less);
    }
}

/** Gives a name a number in the table of flag names, adding it when it is new. -1 for an empty name. */
static inline s32 RegisterFlagName(const char* name, const s32* id) {
    s32 hash = *id;
    if (name == nullptr || name[0] == '\0') {
        return -1;
    }
    nn::os::LockMutex(&g_FlagNames.m_List.m_Mutex);
    u32 count = g_FlagNames.m_List.m_Count;
    fnd::Crc32List::Entry* entries = g_FlagNames.m_List.m_Entries;
    u32 i = 0;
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

/**
 * Prepares the play state of a sequence and of each of its elements, and gives the flag, trigger and
 * action names of the data their numbers.
 */
void SetupSeqVoiceInfo(const SeqVoiceData* data, SeqVoiceInfo* info, s32 category) {
    s32 elementNum = data->elementNum;
    info->m_Category = category;
    info->m_Count = elementNum;
    ShuffleOrder(data, info);
    for (s32 i = 0; i < info->m_Count; i++) {
        const_cast<SeqVoiceData::Element&>(data->elements[i]).flagId =
            RegisterFlagName(data->elements[i].flagName, &data->elements[i].flagId);
        const_cast<SeqVoiceData::Element&>(data->elements[i]).triggerSetId =
            RegisterFlagName(data->elements[i].triggerSetName, &data->elements[i].triggerSetId);
        const_cast<SeqVoiceData::Element&>(data->elements[i]).actionSetId =
            RegisterFlagName(data->elements[i].actionSetName, &data->elements[i].actionSetId);
        const SeqVoiceData::Element& source = data->elements[i];
        s32 intervalType = source.intervalType;
        f32 interval = source.playInterval;
        SeqVoiceInfo::Element& element = info->m_Elements[i];
        element.m_PlayCount = 0;
        element.m_PlayTarget = 0;
        element.m_Category = category;
        element.m_DecimationVolume = 1.0f;
        if (intervalType == VoiceData::INTERVAL_RANDOM && !(interval <= -10000.0f)) {
            s32 range = static_cast<s32>(interval);
            element.m_PlayTarget = RandomIndex(range != 0 ? range : 1);
        }
        element.m_Data = &data->elements[i];
        element.m_Index = info->m_Index + i + 1;
        element.m_GroupIndex = info->m_Index + i + 1;
    }
    SeqVoiceData* mut = const_cast<SeqVoiceData*>(data);
    mut->voice.flagId = RegisterFlagName(data->voice.flagName, &data->voice.flagId);
    mut->voice.triggerSetId =
        RegisterFlagName(data->voice.triggerSetName, &data->voice.triggerSetId);
    mut->voice.actionSetId = RegisterFlagName(data->voice.actionSetName, &data->voice.actionSetId);
}

/** Frees the name index of the sequence data. */
void FinalizeSeqVoiceData() {
    DestroyFind(s_SeqVoiceFind);
}

/** The position of the sequence `name` in the index, -1 if there is none. */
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

/**
 * The sequence at the position in the low 24 bits of `id`, with its state in `info`. `unsorted`
 * counts in the order of the data instead of the index.
 */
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

/** Starts the play order of a sequence anew: in order, or shuffled if its type says so. */
void ResetSeqVoiceInfo(const SeqVoiceData* data, SeqVoiceInfo* info) {
    ShuffleOrder(data, info);
}

/** The distance settings called `name`, null if there are none. */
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

/** The effect set `name`, null if there is none. */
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

/** The effect bus set `name`, null if there is none. */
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

/** The fade data called `name`, or null. */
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

/** Builds the name index of the sound signals, once. */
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

/** Frees the name index of the sound signals. */
void FinalizeSoundSignalData() {
    DestroyFind(s_SoundSignalFind);
}

/** The position of the sound signal `name` in the index, -1 if there is none. */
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

/**
 * The sound signal at the position in the low 24 bits of `id`. `unsorted` counts in the order of
 * the data instead of the index.
 */
SoundSignalData* GetSoundSignalData(u32 id, bool unsorted) {
    if (s_SoundSignalFind == nullptr) {
        InitializeSoundSignalData();
    }
    SoundSignalData* const* data;
    if (unsorted) {
        if (s_SoundSignalFind->m_Sorted == nullptr) {
            // FAKE: an empty asm that counts as a write to memory; no code.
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

/** Builds the name index of the effect signals, once. */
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

/** Frees the name index of the effect signals. */
void FinalizeEffectSignalData() {
    DestroyFind(s_EffectSignalFind);
}

/** The position of the effect signal `name` in the index, -1 if there is none. */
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

/**
 * The effect signal at the position in the low 24 bits of `id`. `unsorted` counts in the order of
 * the data instead of the index.
 */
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

/** The settings for the final mix called `name`, null if there are none. */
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

/** The general settings of the sound data. */
const SettingData* GetSettingData() {
    return static_cast<const SettingData*>(
        g_Target->FindDataList("snd::data::s_settingData", nullptr, nullptr, nullptr));
}

/** Builds the name index of the vibrations and the play state of every vibration, once. */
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
        s_VibrationInfo[i].m_Index = 200000 + i;
        s_VibrationInfo[i].m_GroupIndex = 200000 + i;
    }
    s_VibrationFind = CreateFind<VibrationFind>(num);
    list = FindList<VibrationData>("snd::data::s_vibrationDataList");
    if (list != nullptr) {
        for (s32 i = 0; i < list->num; i++) {
            s_VibrationFind->Push(list->data[i].name, &list->data[i], &s_VibrationInfo[i]);
            s_VibrationInfo[i].m_Data = &list->data[i];
        }
    }
    if (s_VibrationFind->m_Sorted != nullptr) {
        VibrationFind::Sort(s_VibrationFind->m_Sorted, s_VibrationFind->m_Count);
    }
}

/** Frees the name index of the vibrations. */
void FinalizeVibrationData() {
    DestroyFind(s_VibrationFind);
}

/** The vibration `name` and its play state, null if there is none. */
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

/** The number of the vibration `name` in the order of the hashes, -1 if there is none. */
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

/**
 * The vibration at the position in the low 24 bits of `id`, with its state in `info`. `unsorted`
 * counts in the order of the data instead of the index.
 */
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

/**
 * Builds the index of table `table` of the replacement data, a pair of lists (the badge and
 * moon modes).
 */
// FAKE: always_inline: the original has a copy at every use.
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

/** Builds the two name indexes of the replaced sounds, one for the badges and one for the moon. */
void InitializeReplaceFlagData() {
    if (s_ReplaceFlagFind[0] != nullptr) {
        return;
    }
    CreateReplaceFlagFind(0);
    CreateReplaceFlagFind(1);
}

/** Frees the two search tables of the replaced names. */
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

/**
 * The replacement for the sound `name` under a badge (`table` 0) or the moon (1), null if there is
 * none.
 */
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

/**
 * What a sound called `name` is replaced with under the badge or moon that `table` stands for;
 * null if it stays. `hash` is the hash of the name.
 */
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

/** The constant called `name` of the sound data, or an entry with the value 0. */
const DefineData* GetDefineData(const char* name) {
    // The entry returned for a name the list lacks.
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

/** The event flag number `index`, null if there is none. */
const EventFlagData* GetEventFlagData(s32 index) {
    const DataList<EventFlagData>* list = FindList<EventFlagData>("snd::data::s_eventFlagDataList");
    if (list == nullptr || index >= list->num) {
        return nullptr;
    }
    return &list->data[index];
}

/** The number of event flags in the data. */
s32 GetEventFlagDataNum() {
    const DataList<EventFlagData>* list = FindList<EventFlagData>("snd::data::s_eventFlagDataList");
    return list != nullptr ? list->num : 0;
}

/** The event `name`, null if there is none. */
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

/** The event number `index`, null if there is none. */
const EventData* GetEventData(s32 index) {
    const DataList<EventData>* list = FindList<EventData>("snd::data::s_eventDataList");
    if (list == nullptr || index >= list->num) {
        return nullptr;
    }
    return &list->data[index];
}

/** The number of events in the data. */
s32 GetEventDataNum() {
    const DataList<EventData>* list = FindList<EventData>("snd::data::s_eventDataList");
    return list != nullptr ? list->num : 0;
}

/**
 * Gives every name in the trigger and action data its number in the table of flag names, once, so
 * that they can be compared as numbers.
 */
// FAKE: noinline: the original has it as a function of its own, called from the Get*Data functions.
__attribute__((noinline)) void InitializeTriggerData() {
    DataList<TriggerData>* triggerList =
        const_cast<DataList<TriggerData>*>(FindList<TriggerData>("snd::data::s_triggerDataList"));
    if (triggerList != nullptr) {
        for (s32 i = 0; i < triggerList->num; i++) {
            triggerList->data[i].id = RegisterFlagName(triggerList->data[i].name, &triggerList->data[i].id);
// Kept (possibly original): the loop is unrolled as in the original.
#pragma unroll
            for (s32 j = 0; j < 4; j++) {
                triggerList->data[i].actions[j] = RegisterFlagName(
                    triggerList->data[i].actionNames[j], &triggerList->data[i].actions[j]);
            }
        }
    }

    DataList<TriggerSetData>* triggerSetList =
        const_cast<DataList<TriggerSetData>*>(FindList<TriggerSetData>("snd::data::s_triggerSetDataList"));
    if (triggerSetList != nullptr) {
        for (s32 i = 0; i < triggerSetList->num; i++) {
// Kept (possibly original): the loop is unrolled as in the original.
#pragma unroll
            for (s32 j = 0; j < TriggerSetData::TRIGGER_COUNT; j++) {
                triggerSetList->data[i].triggers[j].id = RegisterFlagName(
                    triggerSetList->data[i].triggers[j].trigger, &triggerSetList->data[i].triggers[j].id);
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
            actionSetList->data[i].id = RegisterFlagName(actionSetList->data[i].name, &actionSetList->data[i].id);
// Kept (possibly original): the loop is unrolled as in the original.
#pragma unroll
            for (s32 j = 0; j < ActionSetData::ACTION_COUNT; j++) {
                actionSetList->data[i].actions[j].id = RegisterFlagName(
                    actionSetList->data[i].actions[j].action, &actionSetList->data[i].actions[j].id);
            }
        }
    }

    s_IsTriggerDataReady = true;
}

/** The sound trigger called `name`, null when there is none. */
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

/** The set of sound triggers called `name`, null when there is none. */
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

/** The sound action called `name`, null when there is none. */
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

/** The set of sound actions called `name`, null when there is none. */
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
