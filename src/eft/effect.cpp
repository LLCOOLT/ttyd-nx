#include "eft/data.h"

#include <string.h>

#include <algorithm>
#include <new>

#include "eft/effect.h"
#include "eft/emitter.h"
#include "eft/manager.h"
#include "fs/file.h"
#include "nn/g3d/g3d_ResFile.h"
#include "eft/sound_signal.h"

#include "fs/elf_file.h"
#include "fs/manager.h"
#include "gfx/lct/locator.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

namespace eft {

/** the entry for a label the table does not have. */
EffectData g_DefaultEffectData = {"invalid", "Unknown", 0,  {}, nullptr, {}, 0, false, {}, {1, 0, 0, 0},
                                  0,         0,         EffectData::DRAW_TYPE_0, {}, {1.0f, 0.0f, 0.0f}};

DataTable::~DataTable() {
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
    }
}

namespace {

/** Orders the table's entries against a name, as the table is sorted. */
struct EntryNameLess {
    size_t m_Length;
    bool operator()(const EffectData& entry, const char* name) const { return strncmp(entry.m_Name, name, m_Length) < 0; }
    bool operator()(const char* name, const EffectData& entry) const { return strncmp(name, entry.m_Name, m_Length) < 0; }
};

}  // namespace

/**
 * The entry range called `name` through m_Cache, or g_DefaultEffectData (with `orDefault`) or null
 * (wld::chr::Chr::playMaterialEffect).
 */
std::pair<const EffectData*, const EffectData*> DataTable::findCached(const char* name, bool orDefault) {
    if (m_Data == nullptr) {
        const EffectData* notFound = orDefault ? &g_DefaultEffectData : nullptr;
        return {notFound, notFound};
    }
    if (name == nullptr || name[0] == '\0') {
        const EffectData* notFound = orDefault ? &g_DefaultEffectData : nullptr;
        return {notFound, notFound};
    }
    auto it = m_Cache.find(std::string(name));
    if (it != m_Cache.end()) {
        return it->second;
    }
    size_t length = strlen(name);
    const EffectData* end = m_Data + m_DataCount;
    std::pair<const EffectData*, const EffectData*> range =
        std::equal_range(m_Data, end, name, EntryNameLess{length});
    if (range.first != end) {
        m_Cache[name] = range;
        return range;
    }
    if (orDefault) {
        return {&g_DefaultEffectData, &g_DefaultEffectData};
    }
    // Kept (possibly original): branch weight; without it the null-entry insert is a cold call site and its key
    // string's __init stays a call.
    if (__builtin_expect(name[0] != '\0', 1)) {
        m_Cache[name] = std::pair<const EffectData*, const EffectData*>(nullptr, nullptr);
    }
    return {nullptr, nullptr};
}

/** Reads the tables from the data file once it is ready; true when it did. */
bool DataTable::load() {
    if (m_Data != nullptr || !m_File->isFlag(fs::File::FLAG_READY)) {
        return false;
    }
    m_Data = static_cast<const EffectData*>(m_File->getSymbol("eft::data::s_data"));
    const u32* dataCount = static_cast<const u32*>(m_File->getSymbol("eft::data::s_dataCount"));
    m_DataCount = dataCount != nullptr ? *dataCount : 0;
    m_Categories = m_File->getSymbol("eft::data::s_category");
    const u32* categoryCount =
        static_cast<const u32*>(m_File->getSymbol("eft::data::s_categoryCount"));
    m_CategoryCount = categoryCount != nullptr ? *categoryCount : 0;
    m_Cache.clear();
    return true;
}

/** Resets the effect and creates its emitters with `drawObj`, at the origin or at `pos`. */
void Effect::initialize(void* drawObj) {
    new (this) Effect(Fresh());
    m_SoundSignalTarget = new SoundSignalTarget(this);
    m_GroupId = "";
    createEmitter(drawObj);
    createSubEmitter(drawObj);
    snd::Handle signal = m_SoundSignalTarget->m_Signal;
    snd::SoundSignal* soundSignal = GetSoundSignal(signal);
    snd::SoundSignal::Start(soundSignal);
    snd::SoundSignal::SetTarget(soundSignal, m_SoundSignalTarget, m_Data->m_Name);
    m_SoundSignalTarget->m_IsActive = true;
}

namespace {

/** Sets the three lanes of an order's vector from `v`, marking the owner dirty for each change. */
inline void SetOrder(gfx::SrtOrderVec3* order, const nn::util::Vector3fType& v) {
    if (order->m_Vec[0] != v._v[0]) {
        order->m_Vec[0] = v._v[0];
        *order->m_OwnerDirty = true;
    }
    if (order->m_Vec[1] != v._v[1]) {
        order->m_Vec[1] = v._v[1];
        *order->m_OwnerDirty = true;
    }
    if (order->m_Vec[2] != v._v[2]) {
        float32x4_t vec = order->m_Vec;
        vec[2] = v._v[2];
        vec[3] = 0.0f;
        order->m_Vec = vec;
        *order->m_OwnerDirty = true;
    }
}

/** Places an emitter at `pos`, rotated by `rot` and scaled by `scale`. */
inline void PlaceEmitter(Emitter* emitter, const nn::util::Vector3fType& pos,
                         const nn::util::Vector3fType& rot, f32 scale) {
    SetOrder(emitter->m_Translate, pos);
    gfx::SrtOrderVec3* scaleOrder = emitter->m_Scale;
    scaleOrder->setX(scale);
    scaleOrder->setY(scale);
    scaleOrder->setZ(scale);
    SetOrder(emitter->m_Rotate, rot);
}

}  // namespace

/**
 * Resets the effect and places its emitters at `pos`, turned by `rot` and scaled by `scale`; it gets a sound
 * signal unless `noSound`.
 */
void Effect::initialize(void* drawObj, const nn::util::Vector3fType& pos,
                        const nn::util::Vector3fType& rot, f32 scale, bool noSound) {
    new (this) Effect(Fresh());
    m_SoundSignalTarget = nullptr;
    m_GroupId = "";
    PlaceEmitter(createEmitter(drawObj), pos, rot, scale);
    Emitter* sub = createSubEmitter(drawObj);
    if (sub != nullptr) {
        PlaceEmitter(sub, pos, rot, scale);
    }
    if (!noSound) {
        m_SoundSignalTarget = new SoundSignalTarget(this);
        snd::Handle signal = m_SoundSignalTarget->m_Signal;
        snd::SoundSignal* soundSignal = GetSoundSignal(signal);
        snd::SoundSignal::Start(soundSignal);
        snd::SoundSignal::SetTarget(soundSignal, m_SoundSignalTarget, m_Data->m_Name);
        m_SoundSignalTarget->m_IsActive = true;
    }
}

namespace {

/** The translation of bone `bone` of `obj`, or null when it has no such bone. */
inline const float32x4_t* FindBonePosition(gfx::models::DefaultObj* obj, const char* bone) {
    const nn::g3d::SkeletonObj* skeleton =
        static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetSkeleton();
    s32 index = gfx::lct::FindBoneIndex(skeleton, bone);
    if (index < 0) {
        return nullptr;
    }
    return &skeleton->GetWorldMtxArray()[static_cast<u32>(index)]._m.val[3];
}

/**
 * The translation of bone `bone` of the model a character shows, or the character's position when it has no
 * such bone.
 */
inline const float32x4_t* ChrBonePosition(wld::chr::Chr* object, const char* bone) {
    if (bone != nullptr && bone[0] != 0) {
        const nn::g3d::SkeletonObj* skeleton =
            static_cast<nn::g3d::ModelObj*>(object->m_ModelLoads.m_Model->getObj()->getG3dModel())
                ->GetSkeleton();
        s32 index = gfx::lct::FindBoneIndex(skeleton, bone);
        if (index >= 0) {
            return &skeleton->GetWorldMtxArray()[static_cast<u32>(index)]._m.val[3];
        }
    }
    return &object->m_Position._v;
}

/** Places an emitter at `pos` with scale `scale`. */
inline void PlaceEmitter(Emitter* emitter, const nn::util::Vector3fType& pos, f32 scale) {
    SetOrder(emitter->m_Translate, pos);
    gfx::SrtOrderVec3* scaleOrder = emitter->m_Scale;
    scaleOrder->setX(scale);
    scaleOrder->setY(scale);
    scaleOrder->setZ(scale);
}

}  // namespace

/** The same on the bone `bone` of a model or of a character's model, offset by `offset`. */
void Effect::initialize(u8 bindFlags, gfx::Handle<gfx::models::DefaultObj> model,
                        const char* bone, const nn::util::Vector3fType& offset, f32 scale) {
    new (this) Effect(Fresh());
    m_SoundSignalTarget = new SoundSignalTarget(this);
    m_GroupId = "";
    gfx::models::DefaultObj* obj = static_cast<gfx::models::DefaultObj*>(model.get());
    gfx::SceneObj* scene = obj->m_Scene;
    Emitter* emitter = createEmitter(scene);
    if (bindFlags != 0) {
        PlaceEmitter(emitter, offset, scale);
        emitter->bind(model, bone, bindFlags);
        if (emitter->m_Bind != nullptr) {
            emitter->m_Bind->m_KeepsMatrix = m_Data->m_KeepsBindMatrix;
        }
    } else {
        const float32x4_t* bonePos = nullptr;
        if (bone != nullptr && bone[0] != 0) {
            bonePos = FindBonePosition(obj, bone);
        }
        if (bonePos == nullptr) {
            bonePos = &obj->m_Translate->m_Vec;
        }
        nn::util::Vector3fType pos;
        pos._v = vaddq_f32(*bonePos, offset._v);
        PlaceEmitter(emitter, pos, scale);
    }
    Emitter* sub = createSubEmitter(scene);
    if (sub != nullptr) {
        if (bindFlags != 0) {
            PlaceEmitter(sub, offset, scale);
            sub->bind(model, bone, bindFlags);
            if (sub->m_Bind != nullptr) {
                sub->m_Bind->m_KeepsMatrix = m_Data->m_KeepsBindMatrix;
            }
        } else {
            const float32x4_t* bonePos = nullptr;
            if (bone != nullptr && bone[0] != 0) {
                bonePos = FindBonePosition(obj, bone);
            }
            if (bonePos == nullptr) {
                bonePos = &obj->m_Translate->m_Vec;
            }
            nn::util::Vector3fType pos;
            pos._v = vaddq_f32(*bonePos, offset._v);
            PlaceEmitter(sub, pos, scale);
        }
    }
    snd::Handle signal = m_SoundSignalTarget->m_Signal;
    snd::SoundSignal* soundSignal = GetSoundSignal(signal);
    snd::SoundSignal::Start(soundSignal);
    snd::SoundSignal::SetTarget(soundSignal, m_SoundSignalTarget, m_Data->m_Name);
    m_SoundSignalTarget->m_IsActive = true;
}

/**
 * Resets the effect and creates its emitters on the bone `bone` of the character `chr`, offset by `offset`.
 * `bindFlags` tells what they follow; with none they are only placed there.
 */
void Effect::initialize(u8 bindFlags, wld::chr::ChrHandle chr, const char* bone,
                        const nn::util::Vector3fType& offset, f32 scale) {
    new (this) Effect(Fresh());
    m_SoundSignalTarget = new SoundSignalTarget(this);
    m_GroupId = "";
    // The plain handle lookup, cast afterwards: the tests for an empty handle and slot stay.
    wld::chr::Chr* object = static_cast<wld::chr::Chr*>(chr.util::HandleBase::get());
    gfx::SceneObj* scene = object->m_ModelLoads.m_Model->getObj()->m_Scene;
    Emitter* emitter = createEmitter(scene);
    if (bindFlags != 0) {
        PlaceEmitter(emitter, offset, scale);
        emitter->bind(chr, bone, bindFlags);
        if (emitter->m_Bind != nullptr) {
            emitter->m_Bind->m_KeepsMatrix = m_Data->m_KeepsBindMatrix;
        }
    } else {
        nn::util::Vector3fType pos;
        pos._v = vaddq_f32(*ChrBonePosition(object, bone), offset._v);
        PlaceEmitter(emitter, pos, scale);
    }
    Emitter* sub = createSubEmitter(scene);
    if (sub != nullptr) {
        if (bindFlags != 0) {
            PlaceEmitter(sub, offset, scale);
            sub->bind(chr, bone, bindFlags);
            if (sub->m_Bind != nullptr) {
                sub->m_Bind->m_KeepsMatrix = m_Data->m_KeepsBindMatrix;
            }
        } else {
            nn::util::Vector3fType pos;
            pos._v = vaddq_f32(*ChrBonePosition(object, bone), offset._v);
            PlaceEmitter(sub, pos, scale);
        }
    }
    snd::Handle signal = m_SoundSignalTarget->m_Signal;
    snd::SoundSignal* soundSignal = GetSoundSignal(signal);
    snd::SoundSignal::Start(soundSignal);
    snd::SoundSignal::SetTarget(soundSignal, m_SoundSignalTarget, m_Data->m_Name);
    m_SoundSignalTarget->m_IsActive = true;
}

}  // namespace eft

namespace eft {

/**
 * Set the scale of every emitter, its x alone or the y of their rotation (wld::chr::Chr::updateHit turns
 * effects with these).
 */
void Effect::setScale(f32 x, f32 y, f32 z) {
    for (u32 i = 0; i < static_cast<u32>(m_EmitterCount); i++) {
        Emitter* emitter = getEmitter(i);
        if (emitter != nullptr) {
            gfx::SrtOrderVec3* scale = emitter->m_Scale;
            scale->setX(x);
            scale->setY(y);
            scale->setZ(z);
        }
    }
}

/** Sets the x scale of every emitter. */
void Effect::setScaleX(f32 x) {
    for (u32 i = 0; i < static_cast<u32>(m_EmitterCount); i++) {
        Emitter* emitter = getEmitter(i);
        if (emitter != nullptr) {
            emitter->m_Scale->setX(x);
        }
    }
}

/** Sets the y rotation of every emitter. */
void Effect::setRotateY(f32 y) {
    for (u32 i = 0; i < static_cast<u32>(m_EmitterCount); i++) {
        Emitter* emitter = getEmitter(i);
        if (emitter != nullptr) {
            emitter->m_Rotate->setY(y);
        }
    }
}

}  // namespace eft

namespace eft {

namespace {

/** A vector with the three floats of `value` and 0 in w. */
// FAKE: z goes in as the bits of a 64-bit lane (the original loads it with an integer `ldr w`).
inline nn::util::Vector3fType LoadVector3(const nn::util::Float3& value) {
    nn::util::Vector3fType vector;
    vector._v = vcombine_f32(vld1_f32(&value.x),
                             vcreate_f32(*reinterpret_cast<const u32*>(&value.z)));
    return vector;
}

/**
 * The id of the first registered vfx resource the effect needs, in each 64-bit word of the masks (a later
 * word wins), or 0xff.
 */
inline s32 FindResourceId(const EffectData* data, const ResourceManager* resources) {
    s32 resourceId = 0xff;
    for (s32 word = 0; word < 4; word++) {
        u64 bits = data->m_Resources[word];
        if (bits != 0) {
            bits &= resources->m_RegisteredResources[word];
            if (bits != 0) {
                for (s32 bit = 0; bit < 64; bit++) {
                    if (bits & 1) {
                        resourceId = word * 64 + bit;
                        break;
                    }
                    bits >>= 1;
                }
            }
        }
    }
    return resourceId;
}

}  // namespace

/**
 * Places a new emitter in the next slot, names the effect after it and adds it to the last category's
 * emitters.
 */
// FAKE: always_inline; the original has this tail in both creators.
__attribute__((always_inline)) inline void Effect::addEmitter(Emitter* emitter) {
    nn::util::Vector3fType translate = LoadVector3(m_Data->m_Translate);
    nn::util::Vector3fType rotate = LoadVector3(m_Data->m_Rotate);
    nn::util::Vector3fType scale = LoadVector3(m_Data->m_Scale);
    emitter->setTransform(translate, rotate, scale);
    emitter->m_IsSkip = m_IsSkip;
    emitter->m_PauseFlags = m_PauseFlags;
    s32 index = m_EmitterCount++;
    emitter->m_Effect = this;
    emitter->m_Index = index;
    if (m_Name[0] == '\0' && m_Id != 0 && emitter->m_Name != nullptr && emitter->m_Name[0] != '\0') {
        size_t length = std::min<size_t>(strlen(emitter->m_Name), NAME_LENGTH - 1);
        memcpy(m_Name, emitter->m_Name, length);
        m_Name[length] = '\0';
    }
    m_Emitters[index] = emitter;
    g_Manager->m_Categories.back()->m_Emitters.push_back(*emitter);
}

/** Creates the effect's vfx or model emitter and its second emitter with `drawObj`. */
Emitter* Effect::createEmitter(void* drawObj) {
    gfx::SceneObj* scene = static_cast<gfx::SceneObj*>(drawObj);
    Emitter* emitter;
    if (m_Data->m_SetName == nullptr) {
        fs::File* file = g_Manager->m_Resources->findModelFile(m_Data);
        if (file != nullptr) {
            emitter = new ModelEmitter(m_Category, scene,
                                       nn::g3d::ResFile::ResCast(file->getData())->GetName(),
                                       file, m_Data);
        } else {
            emitter = new NormalEmitter(m_Category, scene, 0xff, "!", m_Data);
        }
    } else {
        s32 resourceId = FindResourceId(m_Data, g_Manager->m_Resources);
        emitter = new NormalEmitter(m_Category, scene, resourceId, m_Data->m_SetName, m_Data);
    }
    addEmitter(emitter);
    return emitter;
}

/**
 * Creates the effect's second emitter, if its data names one: a model emitter when the model's file is
 * loaded, else one without particles.
 */
Emitter* Effect::createSubEmitter(void* drawObj) {
    if (m_Data->m_SetName == nullptr || m_Data->m_ModelName == nullptr) {
        return nullptr;
    }
    gfx::SceneObj* scene = static_cast<gfx::SceneObj*>(drawObj);
    fs::File* file = g_Manager->m_Resources->findModelFile(m_Data);
    Emitter* emitter;
    if (file != nullptr) {
        emitter = new ModelEmitter(m_Category, scene,
                                   nn::g3d::ResFile::ResCast(file->getData())->GetName(), file,
                                   m_Data);
    } else {
        emitter = new NormalEmitter(m_Category, scene, 0xff, "!", m_Data);
    }
    addEmitter(emitter);
    return emitter;
}

/** The emitter in slot `index`, or null past the last one. */
Emitter* Effect::getEmitter(s32 index) const {
    if (index >= m_EmitterCount) {
        return nullptr;
    }
    return m_Emitters[index];
}

/** A copy of the emitter's light `id`, or an empty light. */
// FAKE: in this file rather than emitter.cpp, so that it is inlined into the light callbacks at the link
// only.
EmitterLight FindLight(const Emitter* emitter, u64 id) {
    auto it = std::find_if(emitter->m_Lights.begin(), emitter->m_Lights.end(),
                           [id](const EmitterLight& entry) { return entry.m_Id == id; });
    return it != emitter->m_Lights.end() ? *it : EmitterLight();
}

}  // namespace eft
