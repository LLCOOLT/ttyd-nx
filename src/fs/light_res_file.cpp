// fs::LightResFile: a light setting archive (.bfres of scene animations), and gfx::LightAnimSet,
// the light animations a model plays from one.

#include <algorithm>
#include <string.h>

#include "fs/crc32.h"
#include "fs/gfx_file.h"
#include "gfx/anim/anim_set.h"
#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "mem/manager.h"
#include "nn/g3d/g3d_ResFile.h"
#include "nn/g3d/g3d_SceneAnimObj.h"
#include "nn/util/util_MathTypes.h"

namespace fs {

namespace {

/** `value` limited to 0 to 1. */
f32 Clamp01(f32 value) {
    value = value < 0.0f ? 0.0f : value;
    return value > 1.0f ? 1.0f : value;
}

/** The user data `name` of `anim` as one integer, or `fallback` without one. */
s32 FindIntUserData(const nn::g3d::ResLightAnim* anim, const char* name, s32 fallback) {
    const nn::g3d::ResUserData* data = anim->FindUserData(name);
    if (data == nullptr || data->GetType() != nn::g3d::ResUserData::Type_Int) {
        return fallback;
    }
    return data->GetInt()[0];
}

}  // namespace

/** A light file called `name` that has not been read. */
LightResFile::LightResFile(Manager* manager, const char* name, nn::MemoryResource* memory)
    : GfxFile(manager, name, memory), m_ExternalFile(nullptr), m_ExternalData(nullptr) {}

/** Gives what the graphics library made for the file back. */
LightResFile::~LightResFile() {
    if (getData() != nullptr && isFlag(FLAG_REGISTERED)) {
        nn::g3d::ResFile::ResCast(getData())->Cleanup(gfx::g_Manager->getDevice());
        nn::g3d::ResFile::ResCast(getData())->ReleaseMemoryPool();
        offFlag(FLAG_REGISTERED);
    }
}

/** The index of the scene animation whose name has the CRC-32 `hash`, or -1. */
// FAKE: noinline: the original's house door natives call it, while LightAnimSet::play below has a copy of the lookup.
__attribute__((noinline)) s32 LightResFile::findAnimIndex(u32 hash) const {
    std::unordered_map<u32, s32>::const_iterator it = m_LightIndices.find(hash);
    if (it == m_LightIndices.end()) {
        return -1;
    }
    return it->second;
}

/** Registers the archive, then builds the lights and the tables. */
void LightResFile::_setupTask() {
    if (getData() != nullptr && !isFlag(FLAG_DISCARD)) {
        if (!isFlag(FLAG_REGISTERED)) {
            nn::g3d::ResFile::ResCast(getData())->Setup(gfx::g_Manager->getDevice());
            onFlag(FLAG_REGISTERED);
        }

        // The default lights: the light animations of the first scene animation that have
        // "LightParams".
        const nn::g3d::ResSceneAnim* scene = nn::g3d::ResFile::ResCast(getData())->GetSceneAnim(0);
        if (scene != nullptr) {
            for (s32 i = 0; i < scene->GetLightAnimCount(); i++) {
                const nn::g3d::ResLightAnim* anim = scene->GetLightAnim(i);
                const nn::g3d::ResUserData* params = anim->FindUserData("LightParams");
                if (params == nullptr) {
                    continue;
                }
                s32 count = params->GetCount();
                nn::g3d::LightAnimResult result = {};
                anim->Initialize(&result);

                Light light;
                gfx::LightInfo& info = light.m_Info;
                info.m_Color = {nn::util::neon::VectorSet(Clamp01(result.color[0][0]), Clamp01(result.color[0][1]),
                                                          Clamp01(result.color[0][2]), 0.0f)};
                info.m_AnimIntensity = Clamp01(result.pos[0]);
                if (strcmp(anim->GetLightType(), "point") == 0) {
                    const f32* p = params->GetFloat();
                    info.m_Type = gfx::LightInfo::TYPE_POINT;
                    info.m_Intensity = p[0];
                    info.m_InnerRadius = p[1];
                    info.m_OuterRadius = p[2];
                    if (count >= 4) {
                        info.m_CastShadow = info.m_DefaultCastShadow = static_cast<s32>(p[3]) != 0;
                    }
                    if (count >= 6) {
                        info.m_UsesMatrix = static_cast<s32>(p[4]);
                        info.m_ShaderParamTenths = static_cast<s32>(p[5] * 10.0f);
                    }
                    if (count >= 7) {
                        info.m_ScalesWithProbes = static_cast<s32>(p[6]) > 0;
                    }
                    if (count >= 8) {
                        info.m_UsesAltFalloff = static_cast<s32>(p[7]);
                    }
                    if (count >= 9) {
                        info.m_DiffuseOff = static_cast<s32>(p[8]) != 0;
                    }
                    if (count >= 10) {
                        info.m_ShaderFlag = static_cast<s32>(p[9]) != 0;
                    }
                    if (count >= 11) {
                        info.m_ShaderParams[0] = p[10];
                        if (count >= 12) {
                            info.m_ShaderParams[1] = p[11];
                        }
                    }
                    if (count >= 13) {
                        info.m_ApplyBackSurface = p[12] == 0.0f;
                    }
                    // FAKE: the odds are only a hint to the compiler; they don't change what happens.
                } else if (__builtin_expect_with_probability(strcmp(anim->GetLightType(), "spot") == 0, 1,
                                                             0.365)) {
                    const f32* p = params->GetFloat();
                    info.m_Type = gfx::LightInfo::TYPE_SPOT;
                    info.m_Intensity = p[0];
                    info.m_InnerConeAngle = p[1];
                    info.m_OuterConeAngle = p[2];
                    info.m_InnerRadius = p[3];
                    info.m_OuterRadius = p[4];
                    if (count >= 6) {
                        info.m_CastShadow = info.m_DefaultCastShadow = static_cast<s32>(p[5]) != 0;
                    }
                    if (count >= 7) {
                        info.m_DiffuseOff = static_cast<s32>(p[6]) != 0;
                    }
                    if (count >= 8) {
                        info.m_ScalesWithProbes = static_cast<s32>(p[7]) > 0;
                    }
                    if (count >= 9) {
                        info.m_ShaderFlag = static_cast<s32>(p[8]) != 0;
                    }
                    if (count >= 10) {
                        info.m_ShaderParams[0] = p[9];
                    }
                    if (count >= 11) {
                        info.m_ShaderParams[1] = p[10];
                    }
                    if (count >= 12) {
                        info.m_ApplyBackSurface = p[11] == 0.0f;
                    }
                }

                light.m_NameHash = crc32(0, anim->GetName(), strlen(anim->GetName()));
                m_Lights.push_back(std::move(light));
            }
        }

        // The scene animations by the CRC-32 of their names, and each one's "Enable" flags.
        m_IndexTables.resize(nn::g3d::ResFile::ResCast(getData())->GetSceneAnimCount());
        for (s32 i = 0; i < nn::g3d::ResFile::ResCast(getData())->GetSceneAnimCount(); i++) {
            const nn::g3d::ResSceneAnim* anim = nn::g3d::ResFile::ResCast(getData())->GetSceneAnim(i);
            const char* name = anim->GetName();
            m_LightIndices.emplace(crc32(0, name, strlen(name)), i);
            m_IndexTables[i].resize(anim->GetLightAnimCount());
            for (s32 j = 0; j < anim->GetLightAnimCount(); j++) {
                m_IndexTables[i][j] = FindIntUserData(anim->GetLightAnim(j), "Enable", 1);
            }
        }

        m_ExternalData = nullptr;
        m_ExternalFile = nullptr;
        if (nn::g3d::ResFile::ResCast(getData())->GetExternalFileCount() != 0) {
            u8* data = static_cast<u8*>(nn::g3d::ResFile::ResCast(getData())->GetExternalFile(0)->pData);
            m_ExternalFile = data;
            // The data follows an 8-byte header whose second word is its count.
            if (reinterpret_cast<const u32*>(data)[1] != 0) {
                m_ExternalData = data + 8;
            }
        }
    }
    onFlag(FLAG_READY);
}

}  // namespace fs

namespace gfx {

namespace {

// The g3d animations' work memory comes from heap 3.
const s32 ANIM_HEAP = 3;

}  // namespace

/** Frees the animation objects' work memory and resets the controls. */
void LightAnim::stop() {
    if (!m_IsPlaying) {
        return;
    }
    for (s32 i = 0; i < m_AnimObjCount; i++) {
        m_AnimObjs[i].m_pRes = nullptr;
        void* buffer = m_AnimObjs[i].m_pBufferPtr;
        if (buffer != nullptr) {
            mem::g_Manager->GetAllocator(ANIM_HEAP)->Free(buffer);
        }
    }
    m_AnimObjCount = 0;
    m_FrameCtrl = nullptr;
    m_Speed = 1.0f;
    m_IsPaused = false;
    m_IsLooped = false;
    m_IsEnd = false;
    m_IsPlaying = false;
}

/**
 * Makes room for the light animations of `file` on both channels. m_Clock starts at the base timer (read as an
 * AnimClock, as DefaultObj does); DefaultObj::createLights then sets the model's clock.
 */
LightAnimSet::LightAnimSet(fs::LightResFile* const& file)
    : m_File(file),
      m_Clock(reinterpret_cast<const AnimClock*>(&sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE])) {
    nn::g3d::ResFile* res = nn::g3d::ResFile::ResCast(static_cast<fs::LightResFile*>(m_File)->getData());
    const nn::g3d::ResSceneAnim* scene = nullptr;
    u16 count = 0;
    if (res->GetSceneAnimCount() != 0) {
        scene = nn::g3d::ResFile::ResCast(static_cast<fs::LightResFile*>(m_File)->getData())->GetSceneAnim(0);
        count = scene->GetLightAnimCount();
    }
    m_Enables.resize(count, 0);
    for (LightAnim& anim : m_Anims) {
        nn::g3d::LightAnimObj* objs = new nn::g3d::LightAnimObj[count];
        nn::g3d::LightAnimObj* oldObjs = anim.m_AnimObjs;
        anim.m_AnimObjs = objs;
        delete[] oldObjs;
        u32* hashes = new u32[count]();
        u32* oldHashes = anim.m_LightHashes;
        anim.m_LightHashes = hashes;
        delete[] oldHashes;
        for (s32 i = 0; i < count; i++) {
            const char* name = scene->GetLightAnimName(i);
            size_t length = strlen(name);
            anim.m_LightHashes[i] = crc32(0, name, length);
        }
    }
}

/** Stops both animations. */
LightAnimSet::~LightAnimSet() {
    m_Anims[0].stop();
    m_Anims[1].stop();
}

/** Moves both channels' frames (DefaultObj::calcAnim). */
void LightAnimSet::calc() {
    for (s32 channel = 0; channel < CHANNEL_COUNT; channel++) {
        LightAnim& anim = m_Anims[channel];
        if (!anim.m_IsPlaying) {
            continue;
        }
        for (s32 i = 0; i < anim.m_AnimObjCount; i++) {
            if (m_Enables[i] != 0) {
                anim.m_AnimObjs[i].Calculate();
            }
        }
        anim.m_IsEnd = false;
        f32 step = anim.m_IsPaused ? 0.0f : anim.m_Speed;
        step *= m_Clock->m_Step;
        AnimFrameCtrl* ctrl = anim.m_FrameCtrl;
        // The end test reads the first channel's state and play policy for both channels: past
        // the last frame while it is stopped or plays once, otherwise when this step crosses it.
        f32 frame = ctrl->m_Frame;
        f32 end = ctrl->m_EndFrame;
        if (!m_Anims[0].m_IsPlaying) {
            if (frame >= end) {
                anim.m_IsLooped = true;
                anim.m_IsEnd = true;
            }
        } else {
            bool once = m_Anims[0].m_FrameCtrl->m_PlayPolicy == nn::g3d::PlayPolicy_Onetime;
            if (once && frame >= end) {
                anim.m_IsLooped = true;
                anim.m_IsEnd = true;
            } else if (!once && frame < end && frame + step >= end) {
                anim.m_IsLooped = true;
                anim.m_IsEnd = true;
            }
        }
        ctrl->m_Step = step;
        ctrl = anim.m_FrameCtrl;
        ctrl->m_Frame = ctrl->m_PlayPolicy(ctrl->m_Frame + ctrl->m_Step, ctrl->m_StartFrame, ctrl->m_EndFrame,
                                           ctrl->m_UserData);
    }
}

/** Plays the scene animation called `name` on channel `channel`. */
bool LightAnimSet::play(const char* name, s32 channel) {
    m_Anims[channel].stop();
    fs::LightResFile* file = static_cast<fs::LightResFile*>(m_File);
    // The lookup of findAnimIndex, written out (findAnimIndex is kept out of line for the natives).
    std::unordered_map<u32, s32>::const_iterator it = file->m_LightIndices.find(crc32(0, name, strlen(name)));
    s32 index = it == file->m_LightIndices.end() ? -1 : it->second;
    if (index < 0) {
        return false;
    }
    bindAnim(index, channel);
    strncpy(m_Anims[channel].m_Name, name, sizeof(m_Anims[channel].m_Name));
    m_Anims[channel].m_Name[sizeof(m_Anims[channel].m_Name) - 1] = '\0';
    return true;
}

/** Binds the scene animation `animIndex` of the file to channel `channel`. */
bool LightAnimSet::bindAnim(s32 animIndex, s32 channel) {
    const nn::g3d::ResSceneAnim* scene =
        nn::g3d::ResFile::ResCast(static_cast<fs::LightResFile*>(m_File)->getData())->GetSceneAnim(animIndex);
    LightAnim& anim = m_Anims[channel];
    anim.m_AnimObjCount = scene->GetLightAnimCount();
    for (s32 i = 0; i < anim.m_AnimObjCount; i++) {
        m_Enables[i] = static_cast<fs::LightResFile*>(m_File)->m_IndexTables[animIndex][i];
    }
    for (s32 i = 0; i < anim.m_AnimObjCount; i++) {
        const nn::g3d::ResLightAnim* res = scene->GetLightAnim(i);
        nn::g3d::LightAnimObj* obj = &anim.m_AnimObjs[i];
        nn::g3d::LightAnimObj::Builder builder;
        builder.Reserve(res);
        builder.CalculateMemorySize();
        size_t size = builder.GetWorkMemorySize();
        void* buffer = mem::g_Manager->Alloc(size, 8, ANIM_HEAP);
        nn::g3d::LightAnimObj::Builder::Build(obj, builder, buffer, size);
        obj->SetResource(res);
        // The channel's objects share the first one's frame controller.
        if (anim.m_FrameCtrl == nullptr) {
            anim.m_FrameCtrl = obj->m_pFrameCtrl;
        } else {
            obj->m_pFrameCtrl = anim.m_FrameCtrl;
        }
    }
    anim.m_IsPlaying = true;
    return true;
}

/** Plays the file's first scene animation on channel 0. */
bool LightAnimSet::playDefault() {
    m_Anims[0].stop();
    bindAnim(0, 0);
    fs::LightResFile* file = static_cast<fs::LightResFile*>(m_File);
    const char* name = nn::g3d::ResFile::ResCast(file->getData())->GetSceneAnimDic()->GetKeyString(0);
    strncpy(m_Anims[0].m_Name, name, sizeof(m_Anims[0].m_Name));
    m_Anims[0].m_Name[sizeof(m_Anims[0].m_Name) - 1] = '\0';
    return true;
}

/**
 * Writes the colour and intensity of the light whose name has the CRC-32 `nameHash` into `info`; false
 * when no channel animates it.
 */
bool LightAnimSet::applyTo(LightInfo* info, u32 nameHash) const {
    bool applied = false;
    for (s32 channel = 0; channel < CHANNEL_COUNT; channel++) {
        const LightAnim& anim = m_Anims[channel];
        if (!anim.m_IsPlaying) {
            continue;
        }
        for (s32 i = 0; i < anim.m_AnimObjCount; i++) {
            if (anim.m_LightHashes[i] != nameHash || m_Enables[i] == 0) {
                continue;
            }
            const nn::g3d::LightAnimResult* result = anim.m_AnimObjs[i].m_pResult;
            info->m_Color._v[0] = std::min(std::max(result->color[0][0], 0.0f), 1.0f);
            info->m_Color._v[1] = std::min(std::max(result->color[0][1], 0.0f), 1.0f);
            info->m_Color._v[2] = std::min(std::max(result->color[0][2], 0.0f), 1.0f);
            info->m_Color._v[3] = 0.0f;
            applied = true;
            // The animation keeps the intensity in the position's x.
            info->m_AnimIntensity = std::min(std::max(result->pos[0], 0.0f), 100.0f);
        }
    }
    return applied;
}

/** Whether the file has a scene animation called `name`. */
bool LightAnimSet::hasAnim(const char* name) const {
    return static_cast<fs::LightResFile*>(m_File)->findAnimIndex(crc32(0, name, strlen(name))) >= 0;
}

/** The name of the scene animation channel `channel` plays, or "". */
std::string LightAnimSet::getAnimName(s32 channel) const {
    if (!m_Anims[channel].m_IsPlaying) {
        return "";
    }
    return m_Anims[channel].m_Name;
}

}  // namespace gfx
