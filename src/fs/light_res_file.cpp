// fs::LightResFile: a light setting archive (.bfres of scene animations), and gfx::LightAnimSet,
// the light animations a model plays from one (both in the unit of the file).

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

// The light types a light animation names.
const s32 LIGHT_TYPE_NONE = 0;

f32 Clamp01(f32 value) {
    if (value <= 0.0f) {
        value = 0.0f;
    }
    if (value > 1.0f) {
        value = 1.0f;
    }
    return value;
}

// The user data `name` of `anim` as one integer, or `fallback` without one.
s32 FindIntUserData(const nn::g3d::ResLightAnim* anim, const char* name, s32 fallback) {
    const nn::g3d::ResUserData* data = anim->FindUserData(name);
    if (data == nullptr || data->GetType() != nn::g3d::ResUserData::Type_Int || data->GetCount() < 1) {
        return fallback;
    }
    return data->GetInt()[0];
}

}  // namespace

LightResFile::LightResFile(Manager* manager, const char* name, nn::MemoryResource* memory)
    : GfxFile(manager, name, memory), m_ExternalFile(nullptr), m_ExternalData(nullptr) {}

// 0x71003947b8
LightResFile::~LightResFile() {
    if (getData() != nullptr && isFlag(FLAG_REGISTERED)) {
        nn::g3d::ResFile::ResCast(getData())->Cleanup(gfx::g_Manager->getDevice());
        nn::g3d::ResFile::ResCast(getData())->ReleaseMemoryPool();
        offFlag(FLAG_REGISTERED);
    }
}

// 0x7100394994
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the housedoor natives (not imported
// by ThinLTO there); LightAnimSet::play, in this file, has the lookup inline.
__attribute__((noinline)) s32 LightResFile::findAnimIndex(u32 hash) const {
    std::unordered_map<u32, s32>::const_iterator it = m_LightIndices.find(hash);
    if (it == m_LightIndices.end()) {
        return -1;
    }
    return it->second;
}

// 0x7100394aa4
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
                const f32* p = params->GetFloat();
                nn::g3d::LightAnimResult result = {};
                anim->Initialize(&result);

                Light light;
                gfx::LightInfo& info = light.m_Info;
                s32 type = LIGHT_TYPE_NONE;
                f32 intensity = 1.0f;
                f32 innerRadius = 1.0f;
                f32 outerRadius = 5.0f;
                f32 outerCone = 80.0f;
                f32 innerCone = 20.0f;
                bool castShadow = false;
                s32 usesMatrix = 0;
                s32 param5Tenths = 0;
                bool scalesWithProbes = true;
                s32 paramD8 = 0;
                bool diffuseOff = false;
                bool paramD6 = false;
                f32 shaderParam0 = 1.0f;
                f32 shaderParam1 = 1.0f;
                bool appliesBackSurface = true;
                if (strcmp(anim->GetLightType(), "point") == 0) {
                    type = gfx::LightInfo::TYPE_POINT;
                    intensity = p[0];
                    innerRadius = p[1];
                    outerRadius = p[2];
                    if (count >= 4) {
                        castShadow = static_cast<s32>(p[3]) != 0;
                    }
                    if (count >= 6) {
                        usesMatrix = static_cast<s32>(p[4]);
                        param5Tenths = static_cast<s32>(p[5] * 10.0f);
                    }
                    if (count >= 7) {
                        scalesWithProbes = static_cast<s32>(p[6]) > 0;
                    }
                    if (count >= 8) {
                        paramD8 = static_cast<s32>(p[7]);
                    }
                    if (count >= 9) {
                        diffuseOff = static_cast<s32>(p[8]) != 0;
                    }
                    if (count >= 10) {
                        paramD6 = static_cast<s32>(p[9]) != 0;
                    }
                    if (count >= 11) {
                        shaderParam0 = p[10];
                    }
                    if (count >= 12) {
                        shaderParam1 = p[11];
                    }
                    if (count >= 13) {
                        appliesBackSurface = p[12] == 0.0f;
                    }
                } else if (strcmp(anim->GetLightType(), "spot") == 0) {
                    type = gfx::LightInfo::TYPE_SPOT;
                    intensity = p[0];
                    innerCone = p[1];
                    outerCone = p[2];
                    innerRadius = p[3];
                    outerRadius = p[4];
                    if (count >= 6) {
                        castShadow = static_cast<s32>(p[5]) != 0;
                    }
                    if (count >= 7) {
                        diffuseOff = static_cast<s32>(p[6]) != 0;
                    }
                    if (count >= 8) {
                        scalesWithProbes = static_cast<s32>(p[7]) > 0;
                    }
                    if (count >= 9) {
                        paramD6 = static_cast<s32>(p[8]) != 0;
                    }
                    if (count >= 10) {
                        shaderParam0 = p[9];
                    }
                    if (count >= 11) {
                        shaderParam1 = p[10];
                    }
                    if (count >= 12) {
                        appliesBackSurface = p[11] == 0.0f;
                    }
                }

                light.m_NameHash = crc32(0, anim->GetName(), strlen(anim->GetName()));
                info.m_Type = type;
                info.m_Direction = {nn::util::neon::VectorSet(0.0f, -1.0f, 0.0f, 0.0f)};
                info.m_Color = {nn::util::neon::VectorSet(Clamp01(result.color[0][0]), Clamp01(result.color[0][1]),
                                                    Clamp01(result.color[0][2]), 0.0f)};
                info.m_Position = {nn::util::neon::VectorZero()};
                info.m_OuterConeAngle = outerCone;
                info.m_InnerConeAngle = innerCone;
                info.m_OuterRadius = outerRadius;
                info.m_InnerRadius = innerRadius;
                info.m_Visible = true;
                info.m_Azimuth = 0.0f;
                info.m_Altitude = 90.0f;
                info.m_AnimIntensity = Clamp01(result.pos[0]);
                info.m_IntensitySubMul = 1.0f;
                info.m_Intensity = intensity;
                info.m_ShaderParams[0] = shaderParam0;
                info.m_ShaderParams[1] = shaderParam1;
                info.m_RadiusScale = false;
                info.m_RadiusScaleFactor = 1.0f;
                info.m_Matrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
                info.m_BoneIndex = -1;
                info.m_UsesMatrix = usesMatrix;
                info.m_Param5Tenths = param5Tenths;
                info.m_CastShadow = castShadow;
                info.m_DefaultCastShadow = castShadow;
                info.m_ScaleWithoutProbes = false;
                info.m_ModelControlled = true;
                info.pad_d0 = false;
                info.m_Animated = true;
                info.m_ScalesWithProbes = scalesWithProbes;
                info.m_ApplyBackSurface = appliesBackSurface;
                info.m_BackFlag = false;
                info.m_DiffuseOff = diffuseOff;
                info.m_ParamD6 = paramD6;
                info.m_ParamD8 = paramD8;
                memset(info.m_Name, 0, sizeof(info.m_Name));
                m_Lights.push_back(light);
            }
        }

        // The scene animations by the CRC-32 of their names, and each one's "Enable" flags.
        m_IndexTables.resize(nn::g3d::ResFile::ResCast(getData())->GetSceneAnimCount());
        for (s32 i = 0; i < nn::g3d::ResFile::ResCast(getData())->GetSceneAnimCount(); i++) {
            const nn::g3d::ResSceneAnim* anim = nn::g3d::ResFile::ResCast(getData())->GetSceneAnim(i);
            const char* name = anim->GetName();
            m_LightIndices.emplace(crc32(0, name, strlen(name)), i);
            std::vector<s32>& enables = m_IndexTables[i];
            enables.resize(anim->GetLightAnimCount());
            for (s32 j = 0; j < anim->GetLightAnimCount(); j++) {
                enables[j] = FindIntUserData(anim->GetLightAnim(j), "Enable", 1);
            }
        }

        m_ExternalData = nullptr;
        m_ExternalFile = nullptr;
        if (nn::g3d::ResFile::ResCast(getData())->GetExternalFileCount() != 0) {
            nn::g3d::ResFile::ExternalFile* file = nn::g3d::ResFile::ResCast(getData())->GetExternalFile(0);
            m_ExternalFile = file->data;
            // The data follows an 8-byte header whose second word is its count.
            if (reinterpret_cast<const u32*>(file->data)[1] != 0) {
                m_ExternalData = file->data + 8;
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

// 0x7100395d4c
// m_Clock starts at the base timer (read as an AnimClock, as DefaultObj does); DefaultObj::createLights
// then sets the model's clock.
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

// 0x710039621c
LightAnimSet::~LightAnimSet() {
    m_Anims[0].stop();
    m_Anims[1].stop();
}

// 0x710039643c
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

// 0x7100396654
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

// 0x7100396898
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

// 0x7100396a98
bool LightAnimSet::playDefault() {
    m_Anims[0].stop();
    bindAnim(0, 0);
    fs::LightResFile* file = static_cast<fs::LightResFile*>(m_File);
    const char* name = nn::g3d::ResFile::ResCast(file->getData())->GetSceneAnimDic()->GetKeyString(0);
    strncpy(m_Anims[0].m_Name, name, sizeof(m_Anims[0].m_Name));
    m_Anims[0].m_Name[sizeof(m_Anims[0].m_Name) - 1] = '\0';
    return true;
}

// 0x7100396b8c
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

bool LightAnimSet::hasAnim(const char* name) const {
    return static_cast<fs::LightResFile*>(m_File)->findAnimIndex(crc32(0, name, strlen(name))) >= 0;
}

std::string LightAnimSet::getAnimName(s32 channel) const {
    if (!m_Anims[channel].m_IsPlaying) {
        return "";
    }
    return m_Anims[channel].m_Name;
}

}  // namespace gfx
