// gfx::anim::Anim, one animation bound to a model, and gfx::ModelAnimSet, the animations a model plays on its
// layers. The second half of the file is gfx::CameraController, which moves a camera: it has nothing to do
// with animations, but the game has it in this place.

#include "fake.h"
#include "gfx/anim/anim_set.h"

#include <math.h>
#include <string.h>

#include "fs/crc32.h"
#include "fs/gfx_file.h"
#include "gfx/anim/skeletal_blend.h"
#include "gfx/camera.h"
#include <cstring>

#include "gfx/models/default_obj.h"
#include "mem/manager.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_SceneAnimObj.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_StringUtil.h"
#include "sys/time/manager.h"
#include "wld/cam/manager.h"

namespace gfx {

namespace anim {

namespace {

/** Frees a model animation's work buffer, which comes from the manager's second heap. */
inline void FreeAnimBuffer(void* buffer) {
    if (buffer != nullptr) {
        mem::g_Manager->GetAllocator(3)->Free(buffer);
    }
}

/** Unbinds a non-skeletal model animation and frees its buffer. */
template <class T>
inline void ReleaseAnimObj(T& anim) {
    anim.ResetResource();
    FreeAnimBuffer(anim.m_pBufferPtr);
}

/** Loads three floats into a vector, with 0 in the fourth lane. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) inline float32x4_t LoadFloat3(const float* p) {
    return vcombine_f32(vld1_f32(p), vreinterpret_f32_u64(vcreate_u64(*reinterpret_cast<const u32*>(p + 2))));
}

/** The sine and cosine of four angles in radians at once (the SDK's polynomial estimate). */
inline void VectorSinCosEstLocal(float32x4_t* pOutSin, float32x4_t* pOutCos, float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(::nn::util::detail::FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-::nn::util::detail::FloatPi), x), x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t sv0 = vdupq_n_f32(-SinCoefficients[0]);
    float32x4_t sv1 = vdupq_n_f32(SinCoefficients[1]);
    float32x4_t sv2 = vdupq_n_f32(-SinCoefficients[2]);
    float32x4_t sv3 = vdupq_n_f32(SinCoefficients[3]);
    float32x4_t sv4 = vdupq_n_f32(-SinCoefficients[4]);
    float32x4_t cv0 = vdupq_n_f32(-CosCoefficients[0]);
    float32x4_t cv1 = vdupq_n_f32(CosCoefficients[1]);
    float32x4_t cv2 = vdupq_n_f32(-CosCoefficients[2]);
    float32x4_t cv3 = vdupq_n_f32(CosCoefficients[3]);
    float32x4_t cv4 = vdupq_n_f32(-CosCoefficients[4]);
    float32x4_t c = vfmaq_f32(cv1, cv0, x2);
    float32x4_t s = vfmaq_f32(sv1, sv0, x2);
    c = vfmaq_f32(cv2, c, x2);
    s = vfmaq_f32(sv2, s, x2);
    c = vfmaq_f32(cv3, c, x2);
    s = vfmaq_f32(sv3, s, x2);
    c = vfmaq_f32(cv4, c, x2);
    s = vfmaq_f32(sv4, s, x2);
    c = vfmaq_f32(vdupq_n_f32(1.0f), c, x2);
    s = vfmaq_f32(vdupq_n_f32(1.0f), s, x2);
    s = vmulq_f32(x, s);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    *pOutSin = s;
    *pOutCos = c;
}

/**
 * Puts a bone's local transform back to its bind pose: the resource's flags (the rotation mode and identity
 * bits), scale, Euler rotation and translation.
 */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) inline void ResetLocalMtx(nn::g3d::LocalMtx* local,
                                                           const nn::g3d::ResBone& bone) {
    local->flag = bone.GetFlag() & 0x0f870000;
    local->scale._v = LoadFloat3(&bone.GetScale().x);

    const nn::util::Float4& rotate = bone.GetRotate();
    float32x4_t r = LoadFloat3(&rotate.x);
    const nn::util::Float3& pos = bone.GetTranslate();
    float32x4_t translate = LoadFloat3(&pos.x);
    float32x4_t s, c;
    VectorSinCosEstLocal(&s, &c, r);
    float32x2_t sinZw = vget_high_f32(s);
    float32x2_t cosZw = vget_high_f32(c);
    float32x2_t czsz = vzip1_f32(cosZw, sinZw);
    float32x2_t szcz2 = vzip1_f32(sinZw, cosZw);
    f32 sy = vgetq_lane_f32(s, 1);
    f32 cy = vgetq_lane_f32(c, 1);
    float32x4_t row0 = vcombine_f32(vmul_f32(czsz, float32x2_t{cy, cy}), vmul_f32(float32x2_t{sy, 0.0f}, float32x2_t{-1.0f, 0.0f}));
    // FAKE: __builtin_annotation has no effect; it keeps the operands of the product in order.
#if MATCHING
    float32x2_t sysy = vreinterpret_f32_u64(
        vcreate_u64(__builtin_annotation(vget_lane_u64(vreinterpret_u64_f32(float32x2_t{sy, sy}), 0), "fake")));
#else
    float32x2_t sysy = {sy, sy};
#endif
    float32x4_t q = vcombine_f32(vmul_f32(czsz, sysy), vmul_f32(float32x2_t{cy, 0.0f}, float32x2_t{1.0f, 0.0f}));
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x4_t row1 = vaddq_f32(vmulq_f32(vmulq_laneq_f32(szcz, c, 0), float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f}), vmulq_laneq_f32(q, s, 0));
    float32x4_t row2 = vaddq_f32(vmulq_f32(vmulq_laneq_f32(szcz, s, 0), float32x4_t{1.0f, -1.0f, 0.0f, 0.0f}), vmulq_laneq_f32(q, c, 0));
    local->mtx._m.val[0] = row0;
    local->mtx._m.val[1] = row1;
    local->mtx._m.val[2] = row2;
    local->mtx._m.val[3] = translate;
}

/** Frees the buffers of `count` animations of a scene. */
template <class T>
inline void ReleaseSceneAnims(T*& anims, const s32& count) {
    for (s32 i = 0; i < count; i++) {
        void* buffer = anims[i].m_pBufferPtr;
        anims[i].m_pRes = nullptr;
        FreeAnimBuffer(buffer);
    }
}

}  // namespace

namespace {

/** The animations of one Anim run on one frame controller, the first one's. */
inline void ShareFrameCtrl(AnimFrameCtrl** shared, nn::g3d::AnimObj& anim) {
    if (*shared != nullptr) {
        anim.m_pFrameCtrl = *shared;
    } else {
        *shared = anim.m_pFrameCtrl;
    }
}

/** Makes `anim` over a buffer of the manager's second heap, playing `res` on `model`. */
inline void PlayAnim(nn::g3d::SkeletalAnimObj& anim, nn::g3d::ModelObj* model, nn::g3d::ResSkeletalAnim* res) {
    nn::g3d::SkeletalAnimObj::InitializeArgument arg;
    arg.m_MaxBoneCount = model->GetResource()->GetSkeleton()->GetBoneCount();
    arg.m_MaxBoneAnimCount = res->m_BoneAnimCount;
    arg.m_MaxCurveCount = res->m_CurveCount >= 0 ? res->m_CurveCount : -1;
    arg.m_IsBuilt = (~res->m_Flag & 1) != 0;
    arg.CalculateMemorySize();
    size_t size = arg.GetWorkMemorySize();
    void* buffer = mem::g_Manager->Alloc(size, 0x10, 3);
    anim.Initialize(arg, buffer, size);
    anim.SetResource(res);
    anim.BindFast(model->GetResource());
}

/**
 * Starts a bone visibility animation on `model`: sizes and allocates its work buffer, then binds it to the
 * model.
 */
inline void PlayAnim(nn::g3d::BoneVisibilityAnimObj& anim, nn::g3d::ModelObj* model,
                     nn::g3d::ResBoneVisibilityAnim* res) {
    nn::g3d::BoneVisibilityAnimObj::InitializeArgument arg;
    arg.m_MaxBoneCount = model->GetResource()->GetSkeleton()->GetBoneCount();
    arg.m_MaxBoneAnimCount = res->m_BoneAnimCount;
    arg.m_MaxCurveCount = res->m_CurveCount;
    arg.m_IsBuilt = (~res->m_Flag & 1) != 0;
    arg.CalculateMemorySize();
    size_t size = arg.GetWorkMemorySize();
    void* buffer = mem::g_Manager->Alloc(size, 8, 3);
    anim.Initialize(arg, buffer, size);
    anim.SetResource(res);
    anim.BindFast(model->GetResource());
}

/** Starts a material animation on `model`, with a work buffer of the size it needs. */
inline void PlayAnim(nn::g3d::MaterialAnimObj& anim, nn::g3d::ModelObj* model, nn::g3d::ResMaterialAnim* res) {
    nn::g3d::MaterialAnimObj::InitializeArgument arg;
    arg.m_MaxMatCount = model->GetResource()->GetMaterialCount();
    arg.m_MaxMatAnimCount = res->m_PerMaterialAnimCount;
    arg.m_MaxSubBindCount = res->m_ShaderParamAnimCount + res->m_TexturePatternAnimCount;
    arg.m_MaxCurveCount = res->m_CurveCount;
    arg.m_MaxTextureCount = res->m_TextureCount;
    arg.m_IsBuilt = (~res->m_Flag & 1) != 0;
    arg.CalculateMemorySize();
    size_t size = arg.GetWorkMemorySize();
    void* buffer = mem::g_Manager->Alloc(size, 8, 3);
    anim.Initialize(arg, buffer, size);
    anim.SetResource(res);
    anim.BindFast(model->GetResource());
}

/** Starts a shape animation on `model`, with a work buffer of the size it needs. */
inline void PlayAnim(nn::g3d::ShapeAnimObj& anim, nn::g3d::ModelObj* model, nn::g3d::ResShapeAnim* res) {
    nn::g3d::ShapeAnimObj::InitializeArgument arg;
    arg.m_MaxShapeCount = model->GetResource()->GetShapeCount();
    arg.m_MaxVertexShapeAnimCount = res->m_VertexShapeAnimCount;
    arg.m_MaxKeyShapeAnimCount = res->m_KeyShapeAnimCount;
    arg.m_MaxCurveCount = res->m_CurveCount;
    arg.m_IsBuilt = (~res->m_Flag & 1) != 0;
    arg.CalculateMemorySize();
    size_t size = arg.GetWorkMemorySize();
    void* buffer = mem::g_Manager->Alloc(size, 8, 3);
    anim.Initialize(arg, buffer, size);
    anim.SetResource(res);
    anim.BindFast(model->GetResource());
}

/**
 * Starts a camera, light or fog animation, which belongs to no model, with a work buffer of the size it
 * needs.
 */
template <class T, class Res>
inline void PlaySceneAnim(T& anim, const Res* res) {
    typename T::Builder builder;
    builder.Reserve(res);
    builder.CalculateMemorySize();
    size_t size = builder.GetWorkMemorySize();
    void* buffer = mem::g_Manager->Alloc(size, 8, 3);
    T::Builder::Build(&anim, builder, buffer, size);
    anim.SetResource(res);
}

/** Replaces the array `anims` (as std::unique_ptr's reset). */
template <class T>
inline void ResetAnims(T*& anims, T* newAnims) {
    T* old = anims;
    anims = newAnims;
    delete[] old;
}

}  // namespace

Anim::Anim(const CreateArg& arg)
    : m_Owner(arg.m_Owner),
      m_Model(arg.m_Model),
      m_ModelObj(static_cast<nn::g3d::ModelObj*>(arg.m_ModelObj)),
      m_ResFile(arg.m_ResFile),
      m_CameraAnims(nullptr),
      m_LightAnims(nullptr),
      m_FogAnims(nullptr),
      m_pSceneAnim(nullptr),
      m_CameraAnimCount(0),
      m_LightAnimCount(0),
      m_FogAnimCount(0),
      m_FrameCtrl(nullptr),
      m_Speed(1.0f),
      m_IsPaused(false),
      m_IsEnded(false),
      m_IsLooped(false),
      m_BoundFrames(0),
      m_CollectBoxIndex(arg.m_SkeletalIndex) {
    nn::util::Strlcpy(m_Name, arg.m_Name != nullptr ? arg.m_Name : "<noname>", static_cast<int>(sizeof(m_Name)));
    memset(m_Kinds, 0, sizeof(m_Kinds));

    if (arg.m_SkeletalIndex >= 0) {
        PlayAnim(m_SkeletalAnim, m_ModelObj, m_ResFile->GetSkeletalAnim(arg.m_SkeletalIndex));
        ShareFrameCtrl(&m_FrameCtrl, m_SkeletalAnim);
        strcat(m_Kinds, "sk ");
    }
    if (arg.m_BoneVisibilityIndex >= 0) {
        PlayAnim(m_BoneVisibilityAnim, m_ModelObj, m_ResFile->GetBoneVisibilityAnim(arg.m_BoneVisibilityIndex));
        ShareFrameCtrl(&m_FrameCtrl, m_BoneVisibilityAnim);
        strcat(m_Kinds, "vb ");
    }
    if (arg.m_MaterialIndex >= 0) {
        PlayAnim(m_MaterialAnim, m_ModelObj, m_ResFile->GetMaterialAnim(arg.m_MaterialIndex));
        ShareFrameCtrl(&m_FrameCtrl, m_MaterialAnim);
        // The textures of its patterns come from the model's own texture files.
        if (m_Model->m_TextureFiles[0] != nullptr || m_Model->m_TextureFiles[1] != nullptr ||
            m_Model->m_TextureFiles[2] != nullptr || m_Model->m_TextureFiles[3] != nullptr) {
            s32 count = m_MaterialAnim.m_TextureCount;
            for (s32 i = 0; i < count; i++) {
                nn::g3d::TextureRef texture = m_Model->findTexture(
                    m_MaterialAnim.m_pRes->GetTextureName(i));
                if (texture.pTextureView != nullptr && texture.descriptorSlot.IsValid()) {
                    m_MaterialAnim.m_pTextureArray[i] = texture.pTextureView;
                    m_MaterialAnim.m_pDescriptorSlotArray[i] = texture.descriptorSlot;
                }
            }
        }
        strcat(m_Kinds, "ma ");
    }
    if (arg.m_ShapeIndex >= 0) {
        PlayAnim(m_ShapeAnim, m_ModelObj, m_ResFile->GetShapeAnim(arg.m_ShapeIndex));
        ShareFrameCtrl(&m_FrameCtrl, m_ShapeAnim);
        strcat(m_Kinds, "sh ");
    }
    if (arg.m_SceneIndex >= 0) {
        const nn::g3d::ResSceneAnim* scene = m_ResFile->GetSceneAnim(arg.m_SceneIndex);
        m_pSceneAnim = scene;
        m_CameraAnimCount = scene->GetCameraAnimCount();
        m_LightAnimCount = scene->GetLightAnimCount();
        m_FogAnimCount = scene->GetFogAnimCount();
        if (m_CameraAnimCount > 0) {
            ResetAnims(m_CameraAnims, new nn::g3d::CameraAnimObj[m_CameraAnimCount]);
            for (s32 i = 0; i < m_CameraAnimCount; i++) {
                const nn::g3d::ResCameraAnim* res = scene->GetCameraAnim(i);
                nn::g3d::CameraAnimObj& anim = m_CameraAnims[i];
                PlaySceneAnim(anim, res);
                if (m_FrameCtrl == nullptr) {
                    m_FrameCtrl = anim.m_pFrameCtrl;
                } else {
                    anim.m_pFrameCtrl = m_FrameCtrl;
                }
            }
        }
        if (m_LightAnimCount > 0) {
            ResetAnims(m_LightAnims, new nn::g3d::LightAnimObj[m_LightAnimCount]);
            for (s32 i = 0; i < m_LightAnimCount; i++) {
                const nn::g3d::ResLightAnim* res = scene->GetLightAnim(i);
                nn::g3d::LightAnimObj& anim = m_LightAnims[i];
                PlaySceneAnim(anim, res);
                if (m_FrameCtrl == nullptr) {
                    m_FrameCtrl = anim.m_pFrameCtrl;
                } else {
                    anim.m_pFrameCtrl = m_FrameCtrl;
                }
            }
        }
        if (m_FogAnimCount > 0) {
            ResetAnims(m_FogAnims, new nn::g3d::FogAnimObj[m_FogAnimCount]);
            for (s32 i = 0; i < m_FogAnimCount; i++) {
                const nn::g3d::ResFogAnim* res = scene->GetFogAnim(i);
                nn::g3d::FogAnimObj& anim = m_FogAnims[i];
                PlaySceneAnim(anim, res);
                if (m_FrameCtrl == nullptr) {
                    m_FrameCtrl = anim.m_pFrameCtrl;
                } else {
                    anim.m_pFrameCtrl = m_FrameCtrl;
                }
            }
        }
        strcat(m_Kinds, "sc ");
    }

    AnimFrameCtrl* ctrl = m_FrameCtrl;
    if (ctrl != nullptr) {
        ctrl->m_Frame = ctrl->m_PlayPolicy(0.0f, ctrl->m_StartFrame, ctrl->m_EndFrame, ctrl->m_UserData);
    }
}

Anim::~Anim() {
    ReleaseSceneAnims(m_FogAnims, m_FogAnimCount);
    ReleaseSceneAnims(m_LightAnims, m_LightAnimCount);
    ReleaseSceneAnims(m_CameraAnims, m_CameraAnimCount);
    ReleaseAnimObj(m_ShapeAnim);
    ReleaseAnimObj(m_MaterialAnim);
    ReleaseAnimObj(m_BoneVisibilityAnim);
    m_SkeletalAnim.ResetResource();
    FreeAnimBuffer(m_SkeletalAnim.m_pBufferPtr);
    nn::g3d::FogAnimObj* fogs = m_FogAnims;
    m_FogAnims = nullptr;
    delete[] fogs;
    nn::g3d::LightAnimObj* lights = m_LightAnims;
    m_LightAnims = nullptr;
    delete[] lights;
    nn::g3d::CameraAnimObj* cameras = m_CameraAnims;
    m_CameraAnims = nullptr;
    delete[] cameras;
}

/** Evaluates `anim` for the current frame if it has a resource. */
template <class T>
static inline void CalculateIfBound(T& anim) {
    if (anim.HasResource()) {
        anim.Calculate();
    }
}

/** Evaluates the bound non-skeletal animations. */
void Anim::calc() {
    CalculateIfBound(m_BoneVisibilityAnim);
    CalculateIfBound(m_MaterialAnim);
    CalculateIfBound(m_ShapeAnim);
    for (s32 i = 0; i < m_CameraAnimCount; i++) {
        if (m_CameraAnims[i].HasResource()) {
            m_CameraAnims[i].Calculate();
        }
    }
    for (s32 i = 0; i < m_LightAnimCount; i++) {
        if (m_LightAnims[i].HasResource()) {
            m_LightAnims[i].Calculate();
        }
    }
    for (s32 i = 0; i < m_FogAnimCount; i++) {
        if (m_FogAnims[i].HasResource()) {
            m_FogAnims[i].Calculate();
        }
    }
}

/** Takes the animation off its model before it is deleted. */
void Anim::unbind() {
    if (m_SkeletalAnim.HasResource() && m_ModelObj->GetSkeleton() != nullptr) {
        s32 bindCount = m_SkeletalAnim.m_BindCount;
        for (s32 i = 0; i < bindCount; i++) {
            s32 boneIndex = m_SkeletalAnim.m_pBindTable[i] & 0x7fff;
            if (boneIndex == 0x7fff) {
                continue;
            }
            const nn::g3d::SkeletonObj* skeleton = m_ModelObj->GetSkeleton();
            const nn::g3d::ResBone& bone = skeleton->GetBoneArray()[boneIndex];
            ResetLocalMtx(&skeleton->GetLocalMtxArray()[boneIndex], bone);
        }
    }
    if (m_BoneVisibilityAnim.HasResource() && m_ModelObj->GetSkeleton() != nullptr) {
        s32 bindCount = m_BoneVisibilityAnim.m_BindCount;
        for (s32 i = 0; i < bindCount; i++) {
            s32 boneIndex = m_BoneVisibilityAnim.m_pBindTable[i] & 0x7fff;
            if (boneIndex == 0x7fff) {
                continue;
            }
            m_ModelObj->SetBoneVisibility(boneIndex, m_ModelObj->GetSkeleton()->GetBoneArray()[boneIndex].IsVisible());
        }
        if (m_Model->m_VisibilityAnimToScale) {
            for (s32 i = 0; i < bindCount; i++) {
                s32 boneIndex = m_BoneVisibilityAnim.m_pBindTable[i] & 0x7fff;
                if (boneIndex == 0x7fff) {
                    continue;
                }
                const nn::g3d::SkeletonObj* skeleton = m_ModelObj->GetSkeleton();
                const nn::g3d::ResBone& bone = skeleton->GetBoneArray()[boneIndex];
                ResetLocalMtx(&skeleton->GetLocalMtxArray()[boneIndex], bone);
            }
        }
    }
    if (m_MaterialAnim.HasResource()) {
        s32 bindCount = m_MaterialAnim.m_BindCount;
        for (s32 i = 0; i < bindCount; i++) {
            s32 matIndex = m_MaterialAnim.m_pBindTable[i] & 0x7fff;
            if (matIndex == 0x7fff) {
                continue;
            }
            m_ModelObj->SetMatVisibility(matIndex, m_ModelObj->GetMaterial(matIndex)->GetResource()->IsVisible());
            nn::g3d::MaterialObj* mat = m_ModelObj->GetMaterial(matIndex);
            mat->ClearDirtyFlag();
            memcpy(mat->GetSrcParam(), mat->GetResource()->GetSrcParam(), mat->GetResource()->GetSrcParamSize());
            mat->UpdateSrcParamPtr();
        }
    }
    if (m_ShapeAnim.HasResource()) {
        s32 bindCount = m_ShapeAnim.m_BindCount;
        for (s32 i = 0; i < bindCount; i++) {
            s32 shapeIndex = m_ShapeAnim.m_pBindTable[i] & 0x7fff;
            if (shapeIndex == 0x7fff) {
                continue;
            }
            m_ModelObj->GetShape(shapeIndex)->ClearBlendWeights();
        }
    }
}

/** Undoes the bone visibility animation on the model. */
void Anim::unbindVisibleBones() {
    s32 bindCount = m_BoneVisibilityAnim.m_BindCount;
    for (s32 i = 0; i < bindCount; i++) {
        s32 boneIndex = m_BoneVisibilityAnim.m_pBindTable[i] & 0x7fff;
        if (boneIndex == 0x7fff || !m_ModelObj->IsBoneVisible(boneIndex)) {
            continue;
        }
        const nn::g3d::SkeletonObj* skeleton = m_ModelObj->GetSkeleton();
        const nn::g3d::ResBone& bone = skeleton->GetBoneArray()[boneIndex];
        ResetLocalMtx(&skeleton->GetLocalMtxArray()[boneIndex], bone);
    }
}

}  // namespace anim

ModelAnimSet::ModelAnimSet(const CreateArg& arg)
    : m_Model(arg.m_Model),
      m_ResFile(arg.m_ResFile),
      m_ModelObj(arg.m_Model->getG3dModel()),
      m_Anims(16),
      m_Alphas(16, 1.0f),
      m_SkeletalBlend(),
      m_Callbacks(),
      m_Timer(&sys::time::g_TimeManager->m_Timers[1]),
      m_Table(arg.m_Model->m_File != nullptr ? arg.m_Model->m_File->m_AnimTable : nullptr) {
    if (m_Table == nullptr) {
        m_Table = new AnimTable(nullptr, arg.m_Model->m_G3dFile);
    }
    anim::SkeletalBlend* blend = new anim::SkeletalBlend(this);
    m_SkeletalBlend.reset(blend);
    // The file's animations are bound to the model's resource ahead of use.
    for (int i = 0; i < m_ResFile->GetSkeletalAnimCount(); i++) {
        m_ResFile->GetSkeletalAnim(i)->PreBind(static_cast<nn::g3d::ModelObj*>(m_ModelObj)->GetResource()->GetSkeleton());
    }
    for (int i = 0; i < m_ResFile->GetBoneVisibilityAnimCount(); i++) {
        m_ResFile->GetBoneVisibilityAnim(i)->PreBind(static_cast<nn::g3d::ModelObj*>(m_ModelObj)->GetResource());
    }
    for (int i = 0; i < m_ResFile->GetMaterialAnimCount(); i++) {
        m_ResFile->GetMaterialAnim(i)->PreBind(static_cast<nn::g3d::ModelObj*>(m_ModelObj)->GetResource());
    }
    for (int i = 0; i < m_ResFile->GetShapeAnimCount(); i++) {
        m_ResFile->GetShapeAnim(i)->PreBind(static_cast<nn::g3d::ModelObj*>(m_ModelObj)->GetResource());
    }
}

ModelAnimSet::~ModelAnimSet() {
    if (m_Model->m_File == nullptr) {
        delete m_Table;
    }
}

/** Steps the frame of each channel's animation, then runs the channels' callbacks. */
void ModelAnimSet::calc() {
    for (const std::unique_ptr<ModelAnim>& slot : m_Anims) {
        ModelAnim* anim = slot.get();
        if (anim == nullptr) {
            continue;
        }
        if (anim->m_BoundFrames != 2) {
            anim->m_BoundFrames++;
        }
        AnimFrameCtrl* ctrl = anim->m_FrameCtrl;
        if (ctrl == nullptr) {
            continue;
        }
        anim->m_IsLooped = false;
        f32 speed = anim->m_Speed;
        if (anim->m_IsPaused) {
            speed = 0.0f;
        }
        f32 step = speed * anim->m_Owner->m_Timer->m_Rate;
        f32 frame = ctrl->m_Frame;
        f32 end = ctrl->m_EndFrame;
        if (ctrl->m_PlayPolicy == nn::g3d::PlayPolicy_Onetime) {
            bool atStart = frame <= ctrl->m_StartFrame;
            bool atEnd = frame >= end;
            s32 ended = speed < 0.0f ? atStart : atEnd;
            // FAKE: FAKE_VALUE has no effect; it decides how the flag is tested (as in VAT_WaitAnimeEnd).
            FAKE_VALUE(ended);
            if (ended == 1) {
                anim->m_IsEnded = true;
                anim->m_IsLooped = true;
            }
        } else if (frame < end && frame + step >= end) {
            anim->m_IsEnded = true;
            anim->m_IsLooped = true;
        }
        ctrl->m_Step = step;
        ctrl = anim->m_FrameCtrl;
        ctrl->m_Frame = ctrl->m_PlayPolicy(ctrl->m_Frame + ctrl->m_Step, ctrl->m_StartFrame, ctrl->m_EndFrame,
                                           ctrl->m_UserData);
    }
    for (AnimChannelCallback& callback : m_Callbacks) {
        if (!callback.m_Func || callback.m_Channel < 0 || m_Anims[callback.m_Channel] == nullptr) {
            callback.m_Channel = -1;
        } else {
            callback.m_Func(callback);
        }
    }
}

/**
 * Plays the animation called `name` on channel `index`. Bits 0 to 4 of `flags` keep the frame range and the
 * flags of the animation's resource instead of the table's.
 */
ModelAnim* ModelAnimSet::play(const char* name, s32 index, u64 flags) {
    static_cast<nn::g3d::ModelObj*>(m_ModelObj)->GetSkeleton()->ClearLocalMtx();
    if (m_Anims[index] != nullptr) {
        m_Anims[index]->unbind();
        m_Anims[index].reset();
    }
    anim::Anim::CreateArg arg;
    arg.m_Owner = this;
    arg.m_Model = m_Model;
    arg.m_ModelObj = m_ModelObj;
    arg.m_ResFile = m_ResFile;
    arg.m_Name = name;
    arg.m_SkeletalIndex = -1;
    arg.m_BoneVisibilityIndex = -1;
    arg.m_MaterialIndex = -1;
    arg.m_ShapeIndex = -1;
    arg.m_SceneIndex = -1;
    u32 hash = crc32(0, name, strlen(name));
    std::unordered_map<u32, AnimTableEntry*>::iterator it = m_Table->m_Entries.find(hash);
    if (it == m_Table->m_Entries.end()) {
        return nullptr;
    }
    // FAKE: a use of `hash` that does nothing.
    FAKE_USE_VOLATILE(static_cast<u64>(hash));
    if ((flags & 1) == 0) {
        arg.m_SkeletalIndex = it->second->m_Indices[AnimTableEntry::KIND_SKELETAL];
    }
    if ((flags & 2) == 0) {
        arg.m_BoneVisibilityIndex = it->second->m_Indices[AnimTableEntry::KIND_BONE_VISIBILITY];
    }
    if ((flags & 4) == 0) {
        arg.m_MaterialIndex = it->second->m_Indices[AnimTableEntry::KIND_MATERIAL];
    }
    if ((flags & 8) == 0) {
        arg.m_ShapeIndex = it->second->m_Indices[AnimTableEntry::KIND_SHAPE];
    }
    if ((flags & 0x10) == 0) {
        arg.m_SceneIndex = it->second->m_Indices[AnimTableEntry::KIND_SCENE];
    }
    m_Alphas[index] = 1.0f;
    ModelAnim* anim = new ModelAnim(arg);
    m_Anims[index].reset(anim);
    // The first callback waiting for a channel follows this one.
    for (AnimChannelCallback& callback : m_Callbacks) {
        if (callback.m_Channel == -1) {
            if (callback.m_Func) {
                callback.m_Frame = 0;
                callback.m_Channel = index;
                callback.m_Func(callback);
            }
            break;
        }
    }
    // A model whose bounds follow its animation has its locators recomputed.
    if (m_Anims[index]->m_SkeletalAnim.HasResource() &&
        m_Model->m_BoundingType == models::DefaultObj::BOUNDING_TYPE_DEFAULT) {
        m_Model->m_LocatorChanged = true;
    }
    return m_Anims[index].get();
}

/** The animation playing on layer `index`, null when there is none. */
ModelAnim* ModelAnimSet::getAnime(s32 index) const {
    return m_Anims[index].get();
}

/** Whether the model has an animation called `name`. */
bool ModelAnimSet::hasAnime(const char* name) {
    u32 hash = crc32(0, name, strlen(name));
    return m_Table->m_Entries.find(hash) != m_Table->m_Entries.end();
}

/** Whether the animation on the first layer has collect box `index`. */
bool ModelAnimSet::hasCollectBox(s32 index) const {
    const ModelAnim* anim = m_Anims[0].get();
    if (anim == nullptr || anim->m_CollectBoxIndex < 0 ||
        static_cast<u32>(anim->m_CollectBoxIndex) >= m_Table->m_CollectBoxes.size()) {
        return false;
    }
    const std::vector<AnimCollectBox>& boxes = m_Table->m_CollectBoxes[anim->m_CollectBoxIndex].m_Boxes;
    if (boxes.size() <= static_cast<size_t>(index)) {
        return false;
    }
    return boxes[index].m_IsValid;
}

/**
 * Reads the collect box of shape `index` in the animation playing on the first layer: its lowest corner into
 * box[0], its highest into box[1]. `box` is left alone when the animation has no such box.
 */
void ModelAnimSet::getCollectBox(math::Vec3* box, s32 index) const {
    const ModelAnim* anim = m_Anims[0].get();
    if (anim == nullptr || anim->m_CollectBoxIndex < 0 ||
        static_cast<u32>(anim->m_CollectBoxIndex) >= m_Table->m_CollectBoxes.size()) {
        return;
    }
    const std::vector<AnimCollectBox>& boxes = m_Table->m_CollectBoxes[anim->m_CollectBoxIndex].m_Boxes;
    if (boxes.size() <= static_cast<size_t>(index)) {
        return;
    }
    const AnimCollectBox& collectBox = boxes[index];
    if (!collectBox.m_IsValid) {
        return;
    }
    box[0].Set(collectBox.m_Min[0], collectBox.m_Min[1], collectBox.m_Min[2]);
    box[1].Set(collectBox.m_Max[0], collectBox.m_Max[1], collectBox.m_Max[2]);
}

/** Resizes the channels. */
void ModelAnimSet::setChannelCount(s32 count) {
    m_Anims.resize(count);
    m_Anims.shrink_to_fit();
    m_Alphas.resize(count, 1.0f);
    m_Alphas.shrink_to_fit();
}

/** Zooms by scaling the distance, never to nothing. */
// FAKE: it stands outside the unnamed namespace, which decides how the distance is passed.
inline void UpdateDistance(CameraController::ScalarBlend& blend, const Camera* camera,
                           const CameraController::Input* input, f32 step) {
    blend.follow(camera->m_View->m_TargetDistance);
    if (!blend.m_Blending || input == nullptr || !(input->m_Flags & CameraController::Input::FLAG_LIFT_ZOOM)) {
        return;
    }
    f32 speed = *blend.m_Speed;
    f32 factor = std::max((-0.5f * step) * speed * (input->m_Look.y * 0.02f) + 1.0f, 0.00001f);
    blend.m_Adjust = std::max(blend.m_Adjust * factor, 0.001f);
}

namespace {

/** One blended vector of the camera controller (CameraController::VectorBlend). */
struct CameraLook : public CameraController::VectorBlend {};

/** `v` times half of `step`. */
// FAKE: nodebug, which keeps the order of the two multiplications.
__attribute__((nodebug)) static inline f32 HalfStepTimes(f32 v, f32 step) {
    return (step * 0.5f) * v;
}

/**
 * Takes the view's look-at point when it moved on its own, then, while the free camera is driving this
 * blender (`state` is its input), moves the offset by the input: up with the lift, otherwise along the
 * camera's right and forward directions on the ground.
 */
void UpdateCameraLook(CameraLook* look, const Camera* camera, const void* state, f32 step) {
    look->follow(camera->m_View->m_At);
    if (!look->m_Blending || state == nullptr) {
        return;
    }
    const CameraController::Input* input = static_cast<const CameraController::Input*>(state);
    f32 scale = (input->m_Flags & CameraController::Input::FLAG_FAST) ? 3.0f : 1.0f;
    math::Vec3 offset(look->m_Offset._v);
    if (input->m_Flags & CameraController::Input::FLAG_LIFT_ZOOM) {
        f32 y = offset.get_y();
        f32 lift = input->m_Move.y * *look->m_Speed;
        lift = (lift * 0.1f) * 50.0f;
        f32 move = (step * 0.5f) * lift;
        offset.set_y(y + scale * move);
    } else {
        // The camera's right and forward directions on the ground, from its view matrix.
        const float32x4_t row0 = camera->m_ViewMtx._m.val[0];
        const float32x4_t row2 = camera->m_ViewMtx._m.val[2];
        math::Vec3 right(vgetq_lane_f32(row0, 0), 0.0f, vgetq_lane_f32(row2, 0));
        math::Vec3 forward(vgetq_lane_f32(row0, 2), 0.0f, vgetq_lane_f32(row2, 2));
        if (nn::util::VectorNormalize(&right, right) == 0.0f) {
            right = math::Vec3(1.0f, 0.0f, 0.0f);
        }
        if (nn::util::VectorNormalize(&forward, forward) == 0.0f) {
            forward = math::Vec3(0.0f, 0.0f, -1.0f);
        }
        const float32x4_t mx = vld1q_f32(&input->m_Move.x);
        f32 moveX = (right * vgetq_lane_f32(mx, 0) - forward * vgetq_lane_f32(mx, 1)).get_x();
        offset.set_x(offset.get_x() + scale * HalfStepTimes(((*look->m_Speed * moveX) * 0.1f) * 50.0f, step));
        look->m_Offset._v = offset._v;
        const float32x4_t mz = vld1q_f32(&input->m_Move.x);
        f32 moveZ = right.get_z() * vgetq_lane_f32(mz, 0) - forward.get_z() * vgetq_lane_f32(mz, 1);
        offset.set_z(offset.get_z() + scale * HalfStepTimes(((*look->m_Speed * moveZ) * 0.1f) * 50.0f, step));
    }
    look->m_Offset._v = offset._v;
}

/**
 * The blended look-at point, target rotation and distance, remade from the view after it was rebuilt: the
 * offsets absorb the change.
 */
inline void TakeViewLook(CameraController* controller) {
    controller->m_Blend->m_At.m_Value = controller->m_Camera->m_View->m_At;
    controller->m_Blend->m_TargetRot.m_Value = controller->m_Camera->m_View->m_TargetRotDeg;
    controller->m_Blend->m_Distance.m_Value = controller->m_Camera->m_View->m_TargetDistance;
    controller->m_Blend->m_At.m_Offset._v =
        vsubq_f32(controller->m_Blend->m_At.m_Value._v, controller->m_Blend->m_At.m_Target._v);
    controller->m_Blend->m_TargetRot.m_Offset._v =
        vsubq_f32(controller->m_Blend->m_TargetRot.m_Value._v, controller->m_Blend->m_TargetRot.m_Target._v);
    controller->m_Blend->m_Distance.m_Adjust =
        controller->m_Blend->m_Distance.m_Value / controller->m_Blend->m_Distance.m_Target;
}

/** Each puts a blended value back on the camera and tells whether it is off its target. */
inline bool IsMoved(const CameraController::VectorBlend& blend) {
    return nn::util::neon::VectorLengthSquared(vsubq_f32(blend.m_Target._v, blend.m_Value._v)) != 0.0f;
}
/** Moves the camera's target point; whether the controller has changed it. */
inline bool ApplyAt(CameraController::VectorBlend& blend, Camera* camera) {
    blend.compose();
    static_cast<nn::util::Vector3fType&>(camera->m_View->m_At) = blend.m_Value;
    return IsMoved(blend);
}
/** Sets the camera's rotation around the target; whether the controller has changed it. */
inline bool ApplyTargetRot(CameraController::VectorBlend& blend, Camera* camera) {
    blend.compose();
    static_cast<nn::util::Vector3fType&>(camera->m_View->m_TargetRotDeg) = blend.m_Value;
    return IsMoved(blend);
}
/** Sets the camera's own rotation; whether the controller has changed it. */
inline bool ApplyRot(CameraController::VectorBlend& blend, Camera* camera) {
    blend.compose();
    static_cast<nn::util::Vector3fType&>(camera->m_View->m_RotDeg) = blend.m_Value;
    return IsMoved(blend);
}
/** Sets the distance to the target; whether the controller has changed it. */
inline bool ApplyDistance(CameraController::ScalarBlend& blend, Camera* camera) {
    blend.m_Value = blend.m_Target * blend.m_Adjust;
    camera->m_View->m_TargetDistance = blend.m_Value;
    return blend.m_Target != blend.m_Value;
}
/** The fovy stays within 1 to 180 degrees. */
inline bool ApplyFovy(CameraController::ScalarBlend& blend, Camera* camera) {
    f32 fovy = blend.m_Target + blend.m_Adjust;
    if (fovy <= 0.0f) {
        blend.m_Adjust = 1.0f - blend.m_Target;
        fovy = blend.m_Target + blend.m_Adjust;
    } else if (fovy > 180.0f) {
        blend.m_Adjust = 180.0f - blend.m_Target;
        fovy = blend.m_Target + blend.m_Adjust;
    }
    blend.m_Value = fovy;
    camera->m_Projection->m_FovyDeg = blend.m_Value;
    return blend.m_Target != blend.m_Value;
}
/** Sets the near plane; whether the controller has changed it. */
inline bool ApplyNear(CameraController::ScalarBlend& blend, Camera* camera) {
    blend.m_Value = blend.m_Target + blend.m_Adjust;
    camera->m_Projection->m_Near = blend.m_Value;
    return blend.m_Target != blend.m_Value;
}
/** Sets the far plane; whether the controller has changed it. */
inline bool ApplyFar(CameraController::ScalarBlend& blend, Camera* camera) {
    blend.m_Value = blend.m_Target + blend.m_Adjust;
    camera->m_Projection->m_Far = blend.m_Value;
    return blend.m_Target != blend.m_Value;
}
/** Makes the view's vector the target, with no offset. */
inline void Restart(CameraController::VectorBlend& blend, const nn::util::Vector3f& view) {
    blend.m_Target = view;
    blend.reset();
}

/** What a turn speed makes of one axis of the look input. */
inline f32 LookTurn(f32 look, f32 turn) {
    f32 twice = look * 2.0f;
    f32 amount = turn * twice;
    return amount;
}
/** Adds `amount` to a vector's x. */
inline void AddX(math::Vec3& v, f32 amount) {
    f32 x = v.get_x();
    x += amount;
    v.set_x(x);
}
/** Turns a vector's x by the look input. */
inline void AddLook(math::Vec3& v, f32 look, f32 turn) {
    f32 amount = LookTurn(look, turn);
    AddX(v, amount);
}
/** Adds `amount` to a vector's y. */
inline void AddY(math::Vec3& v, f32 amount) {
    f32 y = v.get_y() + amount;
    v.set_y(y);
}

/** Turns the camera around the look-at point; the pitch stays within 89 degrees. */
inline void UpdateTargetRot(CameraController::VectorBlend& blend, const Camera* camera,
                            const CameraController::Input* input, f32 step) {
    typedef CameraController::Input Input;
    blend.follow(camera->m_View->m_TargetRotDeg);
    if (!blend.m_Blending || input == nullptr || (input->m_Flags & Input::FLAG_LIFT_ZOOM)) {
        return;
    }
    if ((input->m_Flags & Input::FLAG_LOOK_DOWN) == Input::FLAG_LOOK_DOWN) {
        blend.m_Offset._v = vsetq_lane_f32(89.0f, vsetq_lane_f32(0.0f, blend.m_Offset._v, 1), 0);
    } else if (!(input->m_Flags & Input::FLAG_TURN_VIEW)) {
        math::Vec3 offset(blend.m_Offset._v);
        f32 oldPitch = offset.get_x();
        f32 turn = (step * 0.5f) * *blend.m_Speed;
        f32 lookY = input->m_Look.y * 2.0f;
        f32 pitchTurn = turn * lookY;
        f32 newPitch = offset.get_x() + pitchTurn;
        offset.set_x(newPitch);
        blend.m_Offset._v = offset._v;
        offset.set_y(offset.get_y() + turn * (input->m_Look.x * 2.0f));
        blend.m_Offset._v = offset._v;
        f32 pitch = (offset.get_x() + vgetq_lane_f32(blend.m_Target._v, 0)) +
                    vgetq_lane_f32(blend.m_Extra._v, 0);
        if (pitch <= -89.0f || pitch >= 89.0f) {
            offset.set_x(oldPitch);
            blend.m_Offset._v = offset._v;
        }
    }
}

/** Turns the camera on the spot. */
inline void UpdateRot(CameraController::VectorBlend& blend, const Camera* camera,
                      const CameraController::Input* input, f32 step) {
    typedef CameraController::Input Input;
    blend.follow(camera->m_View->m_RotDeg);
    if (!blend.m_Blending || input == nullptr || (input->m_Flags & Input::FLAG_LIFT_ZOOM)) {
        return;
    }
    bool down = (input->m_Flags & Input::FLAG_LOOK_DOWN) == Input::FLAG_LOOK_DOWN;
    if (!down && (input->m_Flags & Input::FLAG_TURN_VIEW)) {
        f32 speed = *blend.m_Speed;
        f32 turn = (step * 0.5f) * speed;
        math::Vec3 offset(blend.m_Offset._v);
        f32 lookY = input->m_Look.y;
        AddLook(offset, lookY, turn);
        blend.m_Offset._v = offset._v;
        f32 lookX = input->m_Look.x;
        AddY(offset, -LookTurn(lookX, turn));
        blend.m_Offset._v = offset._v;
    }
}

/** The view's rotation in radians from the one in degrees, then the rest from it. */
inline void CalcRotCamDeg(cam::View* view) {
    view->m_RotRad._v = nn::util::neon::VectorSetLanes(nn::util::DegreeToRadian(view->m_RotDeg.GetX()),
                                                       nn::util::DegreeToRadian(view->m_RotDeg.GetY()),
                                                       nn::util::DegreeToRadian(view->m_RotDeg.GetZ()));
    view->calcRotCam();
}

/** Makes the projection again from its fovy, near and far. */
inline void CalcProjection(cam::Projection* projection) {
    if (projection->m_IsPerspective) {
        projection->m_FovyRad = nn::util::DegreeToRadian(projection->m_FovyDeg);
        projection->setTypeToPerspective(false);
    } else {
        projection->setTypeToOrtho(true);
    }
}

}  // namespace

/** Sets how the camera moves (a Mode). Only MODE_FOLLOW, the field camera's, blends towards the state. */
void CameraController::setMode(u32 mode) {
    m_Mode = mode;
    switch (mode) {
    case MODE_STILL:
    case MODE_STILL_1:
    case MODE_COPY_SOURCE:
        m_Blend->m_At.m_Blending = false;
        m_Blend->m_TargetRot.m_Blending = false;
        m_Blend->m_Distance.m_Blending = false;
        m_Blend->m_Aim.m_Blending = false;
        m_Blend->m_Rot.m_Blending = false;
        m_IsBlending = false;
        break;
    case MODE_FOLLOW:
        // Starts blending from where the camera is.
        m_Target = nullptr;
        m_Blend->m_At.m_Blending = true;
        m_Blend->m_TargetRot.m_Blending = true;
        m_Blend->m_Distance.m_Blending = true;
        m_Blend->m_Aim.m_Blending = true;
        m_Blend->m_Rot.m_Blending = true;
        m_IsBlending = true;
        break;
    }
    if (m_State != nullptr) {
        m_State->reset(0);
    }
    m_Blend->m_At.reset();
    m_Blend->m_Distance.reset();
    m_Blend->m_TargetRot.reset();
    m_Blend->m_Aim.reset();
    m_Blend->m_Rot.reset();
    m_Blend->m_Fovy.reset();
    m_Blend->m_Near.reset();
    m_Blend->m_Far.reset();
}

/** Moves the camera to its state, by `step` frames. */
void CameraController::update(f32 step) {
    f32 frameStep = sys::time::g_TimeManager->m_Timers[0].m_Rate;
    if (m_IsBlending && m_Target != nullptr) {
        if (m_BlendFrames >= 30.0f) {
            // The free camera's buttons have been held for 30 frames: start over from the state.
            if (m_State != nullptr) {
                m_State->reset(0);
            }
            m_Blend->m_At.reset();
            m_Blend->m_Distance.reset();
            m_Blend->m_TargetRot.reset();
            m_Blend->m_Aim.reset();
            m_Blend->m_Rot.reset();
            m_Blend->m_Fovy.reset();
            m_Blend->m_Near.reset();
            m_Blend->m_Far.reset();
        }
        u32 held = Input::FLAG_LIFT_ZOOM;
        m_BlendFrames = (m_Target->m_Flags & held) == held ? m_BlendFrames + frameStep : 0.0f;
    }
    switch (m_Mode) {
    case MODE_FOLLOW:
        updateFromState(step, frameStep);
        break;
    case MODE_COPY_SOURCE:
        if (m_Source != nullptr) {
            m_Camera->copyTo(m_Source);
        }
        break;
    }
}

/**
 * One frame of the camera controller: moves the blended offsets by the free camera's input, lets the camera
 * state move the view, then puts target and offset together back on the camera. The view and the projection
 * are rebuilt only when a value was off its target.
 */
inline void CameraController::updateFromState(f32 step, f32 frameStep) {
    Input* input = m_Target;
    // The free camera moves the look-at point, or aims it when FLAG_AIM is set.
    UpdateCameraLook(static_cast<CameraLook*>(&m_Blend->m_At), m_Camera,
                     input != nullptr && !(input->m_Flags & Input::FLAG_AIM) ? input : nullptr, frameStep);

    // The values the state or the natives changed on the view become the new targets, and the
    // input moves the offsets.
    UpdateTargetRot(m_Blend->m_TargetRot, m_Camera, input, frameStep);
    UpdateDistance(m_Blend->m_Distance, m_Camera, input, frameStep);
    // With FLAG_AIM the input moves the look-at point's second blender.
    UpdateCameraLook(static_cast<CameraLook*>(&m_Blend->m_Aim), m_Camera,
                     input != nullptr && (input->m_Flags & Input::FLAG_AIM) ? input : nullptr, frameStep);
    UpdateRot(m_Blend->m_Rot, m_Camera, input, frameStep);
    m_Blend->m_Fovy.follow(m_Camera->m_Projection->m_FovyDeg);
    m_Blend->m_Near.follow(m_Camera->m_Projection->m_Near);
    m_Blend->m_Far.follow(m_Camera->m_Projection->m_Far);

    // The state moves the view, and the blended values are rebuilt from it.
    m_State->update(step);
    m_Blend->m_At.m_Target = m_Camera->m_View->m_At;
    m_Blend->m_TargetRot.m_Target = m_Camera->m_View->m_TargetRotDeg;
    m_Blend->m_Distance.m_Target = m_Camera->m_View->m_TargetDistance;
    m_Blend->m_Fovy.m_Target = m_Camera->m_Projection->m_FovyDeg;
    m_Blend->m_Near.m_Target = m_Camera->m_Projection->m_Near;
    m_Blend->m_Far.m_Target = m_Camera->m_Projection->m_Far;

    bool atMoved = ApplyAt(m_Blend->m_At, m_Camera);
    bool distanceMoved = ApplyDistance(m_Blend->m_Distance, m_Camera);
    bool rotMoved = ApplyTargetRot(m_Blend->m_TargetRot, m_Camera);
    if (rotMoved || distanceMoved || atMoved) {
        m_Camera->m_View->calcTargetDeg();
    }

    // The aim: the second look-at blender moves the look-at point without the eye, so the up
    // vector is made again from the new direction.
    m_Blend->m_Aim.m_Target = m_Camera->m_View->m_At;
    if (ApplyAt(m_Blend->m_Aim, m_Camera)) {
        math::Vec3 direction = math::Vec3(m_Camera->m_View->m_At) - math::Vec3(m_Camera->m_View->m_Eye);
        math::Vec3 side(-direction.get_z(), 0.0f, direction.get_x());
        side.Normalize();
        math::Vec3 up = side.Cross(direction);
        up.Normalize();
        m_Camera->m_View->m_Up = up;
        m_Camera->m_View->calcLookAt(true);
        TakeViewLook(this);
        Restart(m_Blend->m_Aim, m_Camera->m_View->m_At);
        m_Camera->m_View->calcTargetDeg();
    }

    // The rotation: the view's own, turned by its blender.
    m_Blend->m_Rot.m_Target = m_Camera->m_View->m_RotDeg;
    if (ApplyRot(m_Blend->m_Rot, m_Camera)) {
        CalcRotCamDeg(m_Camera->m_View);
        TakeViewLook(this);
        Restart(m_Blend->m_Rot, m_Camera->m_View->m_RotDeg);
        m_Camera->m_View->calcTargetDeg();
    }

    // The projection.
    bool fovyMoved = ApplyFovy(m_Blend->m_Fovy, m_Camera);
    bool nearMoved = ApplyNear(m_Blend->m_Near, m_Camera);
    bool farMoved = ApplyFar(m_Blend->m_Far, m_Camera);
    if (farMoved || nearMoved || fovyMoved) {
        CalcProjection(m_Camera->m_Projection);
    }
}

}  // namespace gfx
