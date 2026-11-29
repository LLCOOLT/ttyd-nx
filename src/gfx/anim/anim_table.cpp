// gfx::AnimTable: the animations of a model resource by name, and the collect boxes of its
// skeletal animations.

#include <string.h>

#include <algorithm>

#include "fs/gfx_file.h"
#include "gfx/anim/anim_set.h"
#include "nn/g3d/g3d_ResFile.h"

namespace gfx {

// The 32-bit hash the animation table is keyed by (0x7100000860; an SDK routine, seed 0).
u32 CalcNameHash(u32 seed, const char* data, size_t length);

namespace {

// The name of the collect box user data of a skeletal animation.
const char* const COLLECT_BOX_USER_DATA = "FskShapeBbox";

// One collect box as the user data holds it: a validity flag and two corners.
struct CollectBoxData {
    s32 m_Type;  // 1: valid
    f32 m_Min[3];
    f32 m_Max[3];
};

// The name of animation `index` in `dic`, or null without a dictionary.
inline const char* GetAnimName(const nn::g3d::ResDic* dic, s32 index) {
    return dic != nullptr ? dic->GetKeyString(index) : nullptr;
}

}  // namespace

// 0x7100922d90
static bool CompareAnimNames(const AnimTableEntry& a, const AnimTableEntry& b) {
    return strcmp(a.m_Name.c_str(), b.m_Name.c_str()) < 0;
}

// 0x7100921608
AnimTable::AnimTable(fs::ResFile* file, nn::g3d::ResFile* res) : m_File(file), m_AnimCount(0), m_EntryCount(0) {
    if (res == nullptr) {
        res = nn::g3d::ResFile::ResCast(file->getData());
        if (res == nullptr) {
            return;
        }
    }
    m_AnimCount += res->GetSkeletalAnimCount();
    m_AnimCount += res->GetBoneVisibilityAnimCount();
    m_AnimCount += res->GetMaterialAnimCount();
    m_AnimCount += res->GetShapeAnimCount();
    m_AnimCount += res->GetSceneAnimCount();
    if (m_AnimCount == 0) {
        return;
    }
    m_AnimEntries.reserve(m_AnimCount);

    for (s32 i = 0; i < res->GetSkeletalAnimCount(); i++) {
        addAnim(GetAnimName(res->GetSkeletalAnimDic(), i), AnimTableEntry::KIND_SKELETAL, i);
    }
    for (s32 i = 0; i < res->GetBoneVisibilityAnimCount(); i++) {
        addAnim(GetAnimName(res->GetBoneVisibilityAnimDic(), i), AnimTableEntry::KIND_BONE_VISIBILITY, i);
    }
    for (s32 i = 0; i < res->GetMaterialAnimCount(); i++) {
        addAnim(GetAnimName(res->GetMaterialAnimDic(), i), AnimTableEntry::KIND_MATERIAL, i);
    }
    for (s32 i = 0; i < res->GetShapeAnimCount(); i++) {
        addAnim(GetAnimName(res->GetShapeAnimDic(), i), AnimTableEntry::KIND_SHAPE, i);
    }
    for (s32 i = 0; i < res->GetSceneAnimCount(); i++) {
        addAnim(GetAnimName(res->GetSceneAnimDic(), i), AnimTableEntry::KIND_SCENE, i);
    }

    // Sorting moves the entries: key the map again.
    std::sort(m_AnimEntries.begin(), m_AnimEntries.end(), CompareAnimNames);
    m_Entries.clear();
    for (s32 i = 0; i < m_EntryCount; i++) {
        m_Entries.emplace(m_AnimEntries[i].m_Hash, &m_AnimEntries[i]);
    }

    // The collect boxes of each skeletal animation, from its "FskShapeBbox" user data.
    for (s32 i = 0; i < res->GetSkeletalAnimCount(); i++) {
        const nn::g3d::ResFile::ResAnim& anim = res->GetSkeletalAnimArray()[i];
        if (anim.pUserDataDic == nullptr) {
            continue;
        }
        s32 index = anim.pUserDataDic->FindIndex(COLLECT_BOX_USER_DATA);
        if (index == -1 || anim.pUserData == nullptr) {
            continue;
        }
        const nn::g3d::ResFile::ResUserData& userData = anim.pUserData[index];
        std::vector<AnimCollectBox> boxes;
        // The first value is skipped; seven follow for each box.
        const s32* values = static_cast<const s32*>(userData.pData);
        for (s32 j = 1; j < userData.count; j += 7) {
            const CollectBoxData* data = reinterpret_cast<const CollectBoxData*>(&values[j]);
            AnimCollectBox box;
            box.m_IsValid = data->m_Type == 1;
            box.m_Min[0] = data->m_Min[0];
            box.m_Min[1] = data->m_Min[1];
            box.m_Min[2] = data->m_Min[2];
            box.m_Max[0] = data->m_Max[0];
            box.m_Max[1] = data->m_Max[1];
            box.m_Max[2] = data->m_Max[2];
            boxes.push_back(box);
        }
        AnimCollectBoxes entry;
        entry.m_AnimIndex = i;
        entry.m_Boxes = boxes;
        m_CollectBoxes.push_back(entry);
    }
}

// 0x7100922664
AnimTable::~AnimTable() {}

// 0x7100922124
void AnimTable::addAnim(const char* name, s32 kind, s32 index) {
    u32 length = 0;
    while (name[length] != '.' && name[length] != '\0') {
        length++;
    }
    u32 hash = CalcNameHash(0, name, length);
    std::unordered_map<u32, AnimTableEntry*>::iterator it = m_Entries.find(hash);
    if (it != m_Entries.end()) {
        AnimTableEntry* entry = it->second;
        entry->m_Kinds |= 1 << kind;
        entry->m_Indices[kind] = index;
        return;
    }
    m_AnimEntries.push_back(AnimTableEntry());
    AnimTableEntry& entry = m_AnimEntries.back();
    entry.m_Name = std::string(name, length);
    entry.m_Hash = hash;
    entry.m_Kinds = 1 << kind;
    entry.m_Indices[kind] = index;
    m_Entries.emplace(hash, &entry);
    m_EntryCount++;
}

}  // namespace gfx
