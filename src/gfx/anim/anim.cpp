// gfx::anim::Anim, gfx::ModelAnimSet and gfx::CameraController (one unit in main: 0x7100237fa4-
// 0x710023bf84).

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
#include "sys/time/manager.h"
#include "wld/cam/manager.h"

namespace gfx {

namespace anim {

namespace {

// Frees a model animation work buffer (they come from the manager second heap).
inline void FreeAnimBuffer(void* buffer) {
    if (buffer != nullptr) {
        mem::g_Manager->GetAllocator(3)->Free(buffer);
    }
}

// Unbinds a non-skeletal model animation and frees its buffer.
inline void ReleaseAnimObj(nn::g3d::ModelAnimObj& anim) {
    anim.ResetResource();
    FreeAnimBuffer(anim.m_pBufferPtr);
}

// Puts a bone's local transform back to its bind pose: the resource's flags (the rotation
// mode and identity bits), scale, Euler rotation and translation (g3d's inline LocalMtx set
// from a ResBone).
__attribute__((always_inline)) inline float32x4_t LoadFloat3(const float* p) {
    return vcombine_f32(vld1_f32(p), vreinterpret_f32_u64(vcreate_u64(*reinterpret_cast<const u32*>(p + 2))));
}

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
    // FAKE: an annotation on {sy, sy} keeps q's product as czsz * {sy, sy} (InstCombine otherwise
    // commutes it; main's `fmul v10, v29, v10`). docs/FAKES.md.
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

// Frees the buffers of `count` material animations, then the array.
inline void ReleaseMaterialAnims(nn::g3d::MaterialAnimObj*& anims, const s32& count) {
    for (s32 i = 0; i < count; i++) {
        void* buffer = anims[i].m_pBufferPtr;
        anims[i].m_pRes = nullptr;
        FreeAnimBuffer(buffer);
    }
}

}  // namespace

struct AnimMemoryBlock {
    size_t m_Size = 0;
    size_t m_Alignment = 8;
    void* m_Ptr = nullptr;
    ptrdiff_t m_Offset = -1;
};

struct SkeletalAnimInitArg {
    u32 m_BoneCount = 0;
    u32 m_AnimBoneCount = 0;
    s32 m_CurveCount = -1;
    bool m_HasLoop = true;
    bool m_IsBaked = false;
    size_t m_WorkMemorySize = 0;
    void* m_pBuffer = nullptr;
    AnimMemoryBlock m_Blocks[4];

    void CalculateMemorySize();
};

struct BoneVisibilityAnimInitArg {
    u32 m_BoneCount = 0;
    u32 m_AnimBoneCount = 0;
    u32 m_CurveCount = 0;
    bool m_HasLoop = true;
    bool m_IsBaked = false;
    size_t m_WorkMemorySize = 0;
    void* m_pBuffer = nullptr;
    AnimMemoryBlock m_Blocks[3];

    void CalculateMemorySize();
};

struct MaterialAnimInitArg {
    u32 m_MaterialCount = 0;
    u32 m_PerMaterialCount = 0;
    u32 m_ParamAnimCount = 0;
    u32 m_TexturePatternCount = 0;
    u32 m_CurveCount = 0;
    bool m_HasLoop = true;
    bool m_IsBaked = false;
    size_t m_WorkMemorySize = 0;
    void* m_pBuffer = nullptr;
    AnimMemoryBlock m_Blocks[6];

    void CalculateMemorySize();
};

struct ShapeAnimInitArg {
    u32 m_ShapeCount = 0;
    u32 m_VertexShapeCount = 0;
    u32 m_KeyShapeCount = 0;
    u32 m_CurveCount = 0;
    bool m_HasLoop = true;
    bool m_IsBaked = false;
    size_t m_WorkMemorySize = 0;
    void* m_pBuffer = nullptr;
    AnimMemoryBlock m_Blocks[4];

    void CalculateMemorySize();
};

struct SceneAnimBuilder {
    u32 m_CurveCount = 0;
    bool m_HasLoop = true;
    bool m_IsBaked = false;
    size_t m_WorkMemorySize = 0;
    void* m_pBuffer = nullptr;
    AnimMemoryBlock m_Blocks[2];
};

}  // namespace anim
}  // namespace gfx

namespace nn {
namespace g3d {

class ResBoneVisibilityAnim;
class ResMaterialAnim;
class ResShapeAnim;
class ResSkeletalAnim;
class ResCameraAnim;
class ResFogAnim;

class BoneVisibilityAnimObj {
public:
    static bool Initialize(ModelAnimObj* pObj, const ::gfx::anim::BoneVisibilityAnimInitArg& arg, void* buffer,
                           size_t size);
    static void SetResource(ModelAnimObj* pObj, const ResBoneVisibilityAnim* pRes);
};

class ShapeAnimObj {
public:
    static bool Initialize(ModelAnimObj* pObj, const ::gfx::anim::ShapeAnimInitArg& arg, void* buffer, size_t size);
    static void SetResource(ModelAnimObj* pObj, const ResShapeAnim* pRes);
};

class CameraAnimObj {
public:
    virtual ~CameraAnimObj();
    virtual void Reserved1();
    virtual void Reserved2();
    virtual void Calculate();

    ::gfx::AnimFrameCtrl* m_pFrameCtrl;
    ::gfx::AnimFrameCtrl m_DefaultFrameCtrl;
    u8 pad_30[0x68 - 0x30];
};

class FogAnimObj {
public:
    virtual ~FogAnimObj();
    virtual void Reserved1();
    virtual void Reserved2();
    virtual void Calculate();

    ::gfx::AnimFrameCtrl* m_pFrameCtrl;
    ::gfx::AnimFrameCtrl m_DefaultFrameCtrl;
    u8 pad_30[0x68 - 0x30];
};

}  // namespace g3d
}  // namespace nn

namespace gfx {
namespace anim {

namespace {

inline void ShareFrameCtrl(AnimFrameCtrl*& shared, AnimFrameCtrl*& objCtrl) {
    if (shared == nullptr) {
        shared = objCtrl;
    } else {
        objCtrl = shared;
    }
}

}  // namespace

// 0x7100237fa4
Anim::Anim(const CreateArg& arg)
    : m_Owner(arg.m_Owner),
      m_Model(arg.m_Model),
      m_ModelObj(static_cast<nn::g3d::ModelObj*>(arg.m_ModelObj)),
      m_FrameCtrl(nullptr),
      m_Speed(1.0f),
      m_IsPaused(false),
      m_IsEnded(false),
      m_IsLooped(false),
      m_BoundFrames(0),
      m_CollectBoxIndex(arg.m_StartFrame) {
    nn::g3d::ResFile* resFile = reinterpret_cast<nn::g3d::ResFile*>(arg.m_ResFile);
    std::memcpy(pad_020, &resFile, sizeof(resFile));

    const char* name = arg.m_Name != nullptr ? arg.m_Name : "<noname>";
    strncpy(m_Name, name, sizeof(m_Name) - 1);
    m_Name[sizeof(m_Name) - 1] = '\0';

    char* animTypes = reinterpret_cast<char*>(pad_068);
    memset(animTypes, 0, sizeof(pad_068));

    const nn::g3d::ResModel* resModel = m_ModelObj != nullptr ? m_ModelObj->GetResource() : nullptr;

    if (arg.m_StartFrame >= 0) {
        const u8* res = reinterpret_cast<const u8*>(&resFile->GetSkeletalAnimArray()[arg.m_StartFrame]);
        SkeletalAnimInitArg initArg;
        initArg.m_BoneCount = resModel->GetSkeleton()->GetBoneCount();
        initArg.m_AnimBoneCount = *reinterpret_cast<const u16*>(res + 0x4c);
        s32 curveCount = *reinterpret_cast<const s32*>(res + 0x44);
        initArg.m_CurveCount = curveCount < 0 ? -1 : curveCount;
        initArg.m_HasLoop = true;
        initArg.m_IsBaked = (~res[4] & 1) != 0;
        initArg.CalculateMemorySize();
        void* buf = mem::g_Manager->Alloc(initArg.m_WorkMemorySize, 0x10, 3);
        (void)buf;
        reinterpret_cast<void (*)(nn::g3d::SkeletalAnimObj*, const nn::g3d::ResModel*)>(
            (*reinterpret_cast<void***>(&m_SkeletalAnim))[6])(&m_SkeletalAnim, resModel);
        ShareFrameCtrl(m_FrameCtrl, *reinterpret_cast<AnimFrameCtrl**>(reinterpret_cast<u8*>(&m_SkeletalAnim) + 8));
        strcat(animTypes, "sk ");
    }

    if (arg.m_EndFrame >= 0) {
        const u8* res = *reinterpret_cast<const u8* const*>(reinterpret_cast<const u8*>(resFile) + 0x78) +
                        static_cast<size_t>(arg.m_EndFrame) * 0x60;
        BoneVisibilityAnimInitArg initArg;
        initArg.m_BoneCount = resModel->GetSkeleton()->GetBoneCount();
        initArg.m_AnimBoneCount = *reinterpret_cast<const u16*>(res + 0x58);
        initArg.m_CurveCount = *reinterpret_cast<const u16*>(res + 0x5a);
        initArg.m_HasLoop = true;
        initArg.m_IsBaked = (~res[4] & 1) != 0;
        initArg.CalculateMemorySize();
        void* buf = mem::g_Manager->Alloc(initArg.m_WorkMemorySize, 8, 3);
        nn::g3d::BoneVisibilityAnimObj::Initialize(&m_BoneVisibilityAnim, initArg, buf, initArg.m_WorkMemorySize);
        nn::g3d::BoneVisibilityAnimObj::SetResource(&m_BoneVisibilityAnim,
                                                    reinterpret_cast<const nn::g3d::ResBoneVisibilityAnim*>(res));
        reinterpret_cast<void (*)(nn::g3d::ModelAnimObj*, const nn::g3d::ResModel*)>(
            (*reinterpret_cast<void***>(&m_BoneVisibilityAnim))[6])(&m_BoneVisibilityAnim, resModel);
        ShareFrameCtrl(m_FrameCtrl,
                       *reinterpret_cast<AnimFrameCtrl**>(reinterpret_cast<u8*>(&m_BoneVisibilityAnim) + 8));
        strcat(animTypes, "vb ");
    }

    if (arg.m_LoopFrame >= 0) {
        const u8* res = *reinterpret_cast<const u8* const*>(reinterpret_cast<const u8*>(resFile) + 0x68) +
                        static_cast<size_t>(arg.m_LoopFrame) * 0x70;
        MaterialAnimInitArg initArg;
        initArg.m_MaterialCount = resModel->GetMaterialCount();
        initArg.m_PerMaterialCount = *reinterpret_cast<const u16*>(res + 0x62);
        initArg.m_ParamAnimCount =
            *reinterpret_cast<const u16*>(res + 0x68) + *reinterpret_cast<const u16*>(res + 0x66);
        initArg.m_TexturePatternCount = *reinterpret_cast<const u16*>(res + 0x6c);
        initArg.m_CurveCount = *reinterpret_cast<const u16*>(res + 0x64);
        initArg.m_HasLoop = true;
        initArg.m_IsBaked = (~res[4] & 1) != 0;
        initArg.CalculateMemorySize();
        void* buf = mem::g_Manager->Alloc(initArg.m_WorkMemorySize, 8, 3);
        (void)buf;
        ShareFrameCtrl(m_FrameCtrl,
                       *reinterpret_cast<AnimFrameCtrl**>(reinterpret_cast<u8*>(&m_VisibilityAnim) + 8));
        if (m_Model->m_TextureFiles[0] != nullptr || m_Model->m_TextureFiles[1] != nullptr ||
            m_Model->m_TextureFiles[2] != nullptr || m_Model->m_TextureFiles[3] != nullptr) {
            s32 texCount = *reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(this) + 0x218);
            const nn::util::BinString* const* texNames = *reinterpret_cast<const nn::util::BinString* const* const*>(
                *reinterpret_cast<const u8* const*>(reinterpret_cast<const u8*>(this) + 0x200) + 0x38);
            const nn::gfx::TextureView** texViews =
                *reinterpret_cast<const nn::gfx::TextureView***>(reinterpret_cast<u8*>(this) + 0x228);
            nn::gfx::DescriptorSlot* descSlots =
                *reinterpret_cast<nn::gfx::DescriptorSlot**>(reinterpret_cast<u8*>(this) + 0x230);
            for (s32 i = 0; i < texCount; i++) {
                nn::g3d::TextureRef tex = m_Model->findTexture(texNames[i]->chars);
                if (tex.pTextureView != nullptr && tex.descriptorSlot.IsValid()) {
                    texViews[i] = tex.pTextureView;
                    descSlots[i] = tex.descriptorSlot;
                }
            }
        }
        strcat(animTypes, "ma ");
    }

    if (arg.m_BlendFrame >= 0) {
        const u8* res = *reinterpret_cast<const u8* const*>(reinterpret_cast<const u8*>(resFile) + 0x88) +
                        static_cast<size_t>(arg.m_BlendFrame) * 0x50;
        ShapeAnimInitArg initArg;
        initArg.m_ShapeCount = resModel->GetShapeCount();
        initArg.m_VertexShapeCount = *reinterpret_cast<const u16*>(res + 0x4a);
        initArg.m_KeyShapeCount = *reinterpret_cast<const u16*>(res + 0x4c);
        initArg.m_CurveCount = *reinterpret_cast<const u16*>(res + 0x4e);
        initArg.m_HasLoop = true;
        initArg.m_IsBaked = (~res[4] & 1) != 0;
        initArg.CalculateMemorySize();
        void* buf = mem::g_Manager->Alloc(initArg.m_WorkMemorySize, 8, 3);
        nn::g3d::ShapeAnimObj::Initialize(&m_ShapeAnim, initArg, buf, initArg.m_WorkMemorySize);
        nn::g3d::ShapeAnimObj::SetResource(&m_ShapeAnim, reinterpret_cast<const nn::g3d::ResShapeAnim*>(res));
        reinterpret_cast<void (*)(nn::g3d::ModelAnimObj*, const nn::g3d::ResModel*)>(
            (*reinterpret_cast<void***>(&m_ShapeAnim))[6])(&m_ShapeAnim, resModel);
        ShareFrameCtrl(m_FrameCtrl, *reinterpret_cast<AnimFrameCtrl**>(reinterpret_cast<u8*>(&m_ShapeAnim) + 8));
        strcat(animTypes, "sh ");
    }

    if (arg.m_Flags >= 0) {
        const nn::g3d::ResSceneAnim* sceneAnim = resFile->GetSceneAnim(arg.m_Flags);
        *reinterpret_cast<const nn::g3d::ResSceneAnim**>(pad_2d8) = sceneAnim;
        const u8* sceneBytes = reinterpret_cast<const u8*>(sceneAnim);
        m_ShaderParamAnimCount = *reinterpret_cast<const u16*>(sceneBytes + 0x5a);
        m_TexPatternAnimCount = *reinterpret_cast<const u16*>(sceneBytes + 0x5c);
        m_MatVisibilityAnimCount = *reinterpret_cast<const u16*>(sceneBytes + 0x5e);

        if (m_ShaderParamAnimCount > 0) {
            nn::g3d::CameraAnimObj* arr = new nn::g3d::CameraAnimObj[m_ShaderParamAnimCount];
            delete[] reinterpret_cast<nn::g3d::CameraAnimObj*>(m_ShaderParamAnims);
            m_ShaderParamAnims = reinterpret_cast<nn::g3d::MaterialAnimObj*>(arr);
            for (s32 i = 0; i < m_ShaderParamAnimCount; i++) {
                ShareFrameCtrl(m_FrameCtrl, arr[i].m_pFrameCtrl);
            }
        }
        if (m_TexPatternAnimCount > 0) {
            nn::g3d::LightAnimObj* arr = new nn::g3d::LightAnimObj[m_TexPatternAnimCount];
            delete[] reinterpret_cast<nn::g3d::LightAnimObj*>(m_TexPatternAnims);
            m_TexPatternAnims = reinterpret_cast<nn::g3d::MaterialAnimObj*>(arr);
            for (s32 i = 0; i < m_TexPatternAnimCount; i++) {
                const nn::g3d::ResLightAnim* res = sceneAnim->GetLightAnim(i);
                nn::g3d::LightAnimObj::Builder builder;
                builder.Reserve(res);
                builder.CalculateMemorySize();
                size_t size = builder.GetWorkMemorySize();
                void* buf = mem::g_Manager->Alloc(size, 8, 3);
                nn::g3d::LightAnimObj::Builder::Build(&arr[i], builder, buf, size);
                arr[i].SetResource(res);
                ShareFrameCtrl(m_FrameCtrl, arr[i].m_pFrameCtrl);
            }
        }
        if (m_MatVisibilityAnimCount > 0) {
            nn::g3d::FogAnimObj* arr = new nn::g3d::FogAnimObj[m_MatVisibilityAnimCount];
            delete[] reinterpret_cast<nn::g3d::FogAnimObj*>(m_MatVisibilityAnims);
            m_MatVisibilityAnims = reinterpret_cast<nn::g3d::MaterialAnimObj*>(arr);
            for (s32 i = 0; i < m_MatVisibilityAnimCount; i++) {
                ShareFrameCtrl(m_FrameCtrl, arr[i].m_pFrameCtrl);
            }
        }
        strcat(animTypes, "sc ");
    }

    if (m_FrameCtrl != nullptr) {
        m_FrameCtrl->m_Frame =
            m_FrameCtrl->m_PlayPolicy(0.0f, m_FrameCtrl->m_StartFrame, m_FrameCtrl->m_EndFrame, m_FrameCtrl->m_UserData);
    }
}

// 0x7100238c9c
Anim::~Anim() {
    ReleaseMaterialAnims(m_MatVisibilityAnims, m_MatVisibilityAnimCount);
    ReleaseMaterialAnims(m_TexPatternAnims, m_TexPatternAnimCount);
    ReleaseMaterialAnims(m_ShaderParamAnims, m_ShaderParamAnimCount);
    ReleaseAnimObj(m_ShapeAnim);
    ReleaseAnimObj(m_VisibilityAnim);
    ReleaseAnimObj(m_BoneVisibilityAnim);
    m_SkeletalAnim.ResetResource();
    FreeAnimBuffer(m_SkeletalAnim.m_pBufferPtr);
    nn::g3d::MaterialAnimObj* matVis = m_MatVisibilityAnims;
    m_MatVisibilityAnims = nullptr;
    delete[] matVis;
    nn::g3d::MaterialAnimObj* texPat = m_TexPatternAnims;
    m_TexPatternAnims = nullptr;
    delete[] texPat;
    nn::g3d::MaterialAnimObj* shaderParam = m_ShaderParamAnims;
    m_ShaderParamAnims = nullptr;
    delete[] shaderParam;
}

// Evaluates `anim` if it has a resource (through its vtable, as main calls it).
static inline void CalculateIfBound(nn::g3d::ModelAnimObj& anim) {
    if (anim.HasResource()) {
        anim.Calculate();
    }
}

// 0x7100238f98
void Anim::calc() {
    CalculateIfBound(m_BoneVisibilityAnim);
    CalculateIfBound(m_VisibilityAnim);
    CalculateIfBound(m_ShapeAnim);
    for (s32 i = 0; i < m_ShaderParamAnimCount; i++) {
        if (m_ShaderParamAnims[i].HasResource()) {
            m_ShaderParamAnims[i].Calculate();
        }
    }
    for (s32 i = 0; i < m_TexPatternAnimCount; i++) {
        if (m_TexPatternAnims[i].HasResource()) {
            m_TexPatternAnims[i].Calculate();
        }
    }
    for (s32 i = 0; i < m_MatVisibilityAnimCount; i++) {
        if (m_MatVisibilityAnims[i].HasResource()) {
            m_MatVisibilityAnims[i].Calculate();
        }
    }
}

// 0x71002390e8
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
    if (m_VisibilityAnim.HasResource()) {
        s32 bindCount = m_VisibilityAnim.m_BindCount;
        for (s32 i = 0; i < bindCount; i++) {
            s32 matIndex = m_VisibilityAnim.m_pBindTable[i] & 0x7fff;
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

// 0x710023986c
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

// 0x7100239b40
ModelAnimSet::ModelAnimSet(const CreateArg& arg)
    : m_Model(arg.m_Model),
      m_ResFile(arg.m_ResFile),
      m_ModelObj(arg.m_Model->getG3dModel()),
      m_Anims(16),
      m_Alphas(16, 1.0f),
      m_SkeletalBlend(),
      m_Callbacks(),
      m_Timer(&sys::time::g_Manager->m_Timers[1]),
      m_Table(arg.m_Model->m_File != nullptr ? reinterpret_cast<AnimTable*>(arg.m_Model->m_File->m_Bindings)
                                             : nullptr) {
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

// 0x7100239ebc
ModelAnimSet::~ModelAnimSet() {
    if (m_Model->m_File == nullptr) {
        delete m_Table;
    }
}

// 0x710023a0ac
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
            // FAKE: (docs/FAKES.md) main tests the selected flag with `cmp w10, #1`, which a bool
            // test folds to `tbnz` (as VAT_WaitAnimeEnd).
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

// 0x710023a224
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
    arg.m_ResFile = reinterpret_cast<fs::File*>(m_ResFile);
    arg.m_Name = name;
    arg.m_StartFrame = -1;
    arg.m_EndFrame = -1;
    arg.m_LoopFrame = -1;
    arg.m_BlendFrame = -1;
    arg.m_Flags = -1;
    u32 hash = crc32(0, name, strlen(name));
    std::unordered_map<u32, AnimTableEntry*>::iterator it = m_Table->m_Entries.find(hash);
    if (it == m_Table->m_Entries.end()) {
        return nullptr;
    }
    FAKE_USE_VOLATILE(static_cast<u64>(hash));
    if ((flags & 1) == 0) {
        arg.m_StartFrame = it->second->m_StartFrame;
    }
    if ((flags & 2) == 0) {
        arg.m_EndFrame = it->second->m_EndFrame;
    }
    if ((flags & 4) == 0) {
        arg.m_LoopFrame = it->second->m_LoopFrame;
    }
    if ((flags & 8) == 0) {
        arg.m_BlendFrame = it->second->m_BlendFrame;
    }
    if ((flags & 0x10) == 0) {
        arg.m_Flags = it->second->m_Flags;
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

// SkeletalBlend::calculate (src/gfx/final_obj.cpp) gets this inlined at the link.
ModelAnim* ModelAnimSet::getAnime(s32 index) const {
    return m_Anims[index].get();
}

// 0x710023a4fc
bool ModelAnimSet::hasAnime(const char* name) {
    u32 hash = crc32(0, name, strlen(name));
    return m_Table->m_Entries.find(hash) != m_Table->m_Entries.end();
}

// 0x710023a634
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

// 0x710023a6ac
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

// 0x710023a760
void ModelAnimSet::setChannelCount(s32 count) {
    m_Anims.resize(count);
    m_Anims.shrink_to_fit();
    m_Alphas.resize(count, 1.0f);
    m_Alphas.shrink_to_fit();
}

namespace {

// One blended vector of the camera controller (CameraController::VectorBlend).
struct CameraLook : public CameraController::VectorBlend {};

// 0x710023bd20
// Takes the view's look-at point when it moved on its own, then, while the free camera is
// driving this blender (`state` is its input), moves the offset by the input: up with the
// lift, otherwise along the camera's right and forward directions on the ground.
// `v` times half of `step`. FAKE (docs/FAKES.md): nodebug, so no variable location is recorded
// between the two multiplies; main's code is scheduled as if the half had no debug value there.
__attribute__((nodebug)) static inline f32 HalfStepTimes(f32 v, f32 step) {
    return (step * 0.5f) * v;
}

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

// The blended look-at point, target rotation and distance, remade from the view after it was
// rebuilt: the offsets absorb the change.
inline void TakeViewLook(CameraController::Blend* blend, const cam::View* view) {
    blend->m_At.m_Value._v = view->m_At._v;
    blend->m_TargetRot.m_Value._v = view->m_TargetRotDeg._v;
    blend->m_Distance.m_Value = view->m_TargetDistance;
    blend->m_At.m_Offset._v = vsubq_f32(blend->m_At.m_Value._v, blend->m_At.m_Target._v);
    blend->m_TargetRot.m_Offset._v = vsubq_f32(blend->m_TargetRot.m_Value._v, blend->m_TargetRot.m_Target._v);
    blend->m_Distance.m_Adjust = blend->m_Distance.m_Value / blend->m_Distance.m_Target;
}

// The view's rotation in radians from the one in degrees.
inline nn::util::Vector3f RotationRad(const nn::util::Vector3f& deg) {
    f32 toRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
    nn::util::Vector3f rad;
    rad._v = nn::util::neon::VectorSet(deg.GetX() * toRad, deg.GetY() * toRad, deg.GetZ() * toRad);
    return rad;
}

// The squared length of all four lanes of a difference.
inline f32 LengthSquared4(float32x4_t a, float32x4_t b) {
    float32x4_t d = vsubq_f32(a, b);
    d = vmulq_f32(d, d);
    return vgetq_lane_f32(d, 2) + vgetq_lane_f32(d, 0) + vgetq_lane_f32(d, 3) + vgetq_lane_f32(d, 1);
}

}  // namespace

// 0x710023ad80
void CameraController::setMode(u32 mode) {
    m_Mode = mode;
    switch (mode) {
    case 0:
    case 1:
    case 3:
        m_Blend->m_At.m_Blending = false;
        m_Blend->m_TargetRot.m_Blending = false;
        m_Blend->m_Distance.m_Blending = false;
        m_Blend->m_Aim.m_Blending = false;
        m_Blend->m_Rot.m_Blending = false;
        m_IsBlending = false;
        break;
    case 2:
        // Mode 2 (the field camera) starts blending from where the camera is; 0, 1 and 3 jump.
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

// 0x710023af60
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void CameraController::update(f32 step) {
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
    if (m_Mode == 3) {
        if (m_Source != nullptr) {
            m_Camera->copyTo(m_Source);
        }
        return;
    }
    if (m_Mode != 2) {
        return;
    }

    Input* input = m_Target;
    // The free camera moves the look-at point, or aims it when FLAG_AIM is set.
    const Input* moveInput = input != nullptr && !(input->m_Flags & Input::FLAG_AIM) ? input : nullptr;
    UpdateCameraLook(static_cast<CameraLook*>(&m_Blend->m_At), m_Camera, moveInput, frameStep);

    // The values the state or the natives changed on the view become the new targets, and the
    // input moves the offsets.
    m_Blend->m_TargetRot.follow(m_Camera->m_View->m_TargetRotDeg);
    if (m_Blend->m_TargetRot.m_Blending && input != nullptr && !(input->m_Flags & Input::FLAG_LIFT_ZOOM)) {
        u32 flags = input->m_Flags;
        if ((flags & Input::FLAG_LOOK_DOWN) == Input::FLAG_LOOK_DOWN) {
            float32x4_t offset = m_Blend->m_TargetRot.m_Offset._v;
            m_Blend->m_TargetRot.m_Offset._v = vsetq_lane_f32(89.0f, vsetq_lane_f32(0.0f, offset, 1), 0);
        } else if (!(flags & Input::FLAG_TURN_VIEW)) {
            // Turns the camera around the look-at point; the pitch stays within 89 degrees.
            f32 turn = (frameStep * 0.5f) * *m_Blend->m_TargetRot.m_Speed;
            float32x4_t offset = m_Blend->m_TargetRot.m_Offset._v;
            f32 pitchOffset = vgetq_lane_f32(offset, 0) + turn * (input->m_Look.y * 2.0f);
            float32x4_t rotated = vsetq_lane_f32(pitchOffset, offset, 0);
            rotated = vsetq_lane_f32(vgetq_lane_f32(offset, 1) + turn * (input->m_Look.x * 2.0f), rotated, 1);
            f32 pitch = (pitchOffset + vgetq_lane_f32(m_Blend->m_TargetRot.m_Target._v, 0)) +
                        vgetq_lane_f32(m_Blend->m_TargetRot.m_Extra._v, 0);
            if (!(pitch > -89.0f && pitch < 89.0f)) {
                rotated = vsetq_lane_f32(vgetq_lane_f32(offset, 0), rotated, 0);
            }
            m_Blend->m_TargetRot.m_Offset._v = rotated;
        }
    }
    m_Blend->m_Distance.follow(m_Camera->m_View->m_TargetDistance);
    if (m_Blend->m_Distance.m_Blending && input != nullptr && (input->m_Flags & Input::FLAG_LIFT_ZOOM) != 0) {
        // Zooms by scaling the distance, never to nothing.
        f32 factor = (-0.5f * frameStep) * *m_Blend->m_Distance.m_Speed * (input->m_Look.y * 0.02f) + 1.0f;
        m_Blend->m_Distance.m_Adjust = fmaxf(m_Blend->m_Distance.m_Adjust * fmaxf(factor, 0.00001f), 0.001f);
    }
    // With FLAG_AIM the input moves the look-at point's second blender.
    const Input* aimInput = input != nullptr && (input->m_Flags & Input::FLAG_AIM) ? input : nullptr;
    UpdateCameraLook(static_cast<CameraLook*>(&m_Blend->m_Aim), m_Camera, aimInput, frameStep);
    m_Blend->m_Rot.follow(m_Camera->m_View->m_RotDeg);
    if (m_Blend->m_Rot.m_Blending && input != nullptr && !(input->m_Flags & Input::FLAG_LIFT_ZOOM) &&
        (input->m_Flags & Input::FLAG_LOOK_DOWN) != Input::FLAG_LOOK_DOWN && (input->m_Flags & Input::FLAG_TURN_VIEW)) {
        // Turns the camera on the spot.
        f32 turn = (frameStep * 0.5f) * *m_Blend->m_Rot.m_Speed;
        float32x4_t offset = m_Blend->m_Rot.m_Offset._v;
        offset = vsetq_lane_f32(vgetq_lane_f32(offset, 0) + turn * (input->m_Look.y * 2.0f), offset, 0);
        offset = vsetq_lane_f32(vgetq_lane_f32(offset, 1) - turn * (input->m_Look.x * 2.0f), offset, 1);
        m_Blend->m_Rot.m_Offset._v = offset;
    }
    m_Blend->m_Fovy.follow(m_Camera->m_Projection->m_FovyDeg);
    m_Blend->m_Near.follow(m_Camera->m_Projection->m_Near);
    m_Blend->m_Far.follow(m_Camera->m_Projection->m_Far);

    // The state moves the view, and the blended values are rebuilt from it.
    m_State->update(step);
    m_Blend->m_At.m_Target._v = m_Camera->m_View->m_At._v;
    m_Blend->m_TargetRot.m_Target._v = m_Camera->m_View->m_TargetRotDeg._v;
    m_Blend->m_Distance.m_Target = m_Camera->m_View->m_TargetDistance;
    m_Blend->m_Fovy.m_Target = m_Camera->m_Projection->m_FovyDeg;
    m_Blend->m_Near.m_Target = m_Camera->m_Projection->m_Near;
    m_Blend->m_Far.m_Target = m_Camera->m_Projection->m_Far;

    m_Blend->m_At.compose();
    m_Camera->m_View->m_At._v = m_Blend->m_At.m_Value._v;
    float32x4_t atTarget = m_Blend->m_At.m_Target._v;
    float32x4_t atValue = m_Blend->m_At.m_Value._v;
    m_Blend->m_Distance.m_Value = m_Blend->m_Distance.m_Target * m_Blend->m_Distance.m_Adjust;
    m_Camera->m_View->m_TargetDistance = m_Blend->m_Distance.m_Value;
    f32 distanceTarget = m_Blend->m_Distance.m_Target;
    f32 distanceValue = m_Blend->m_Distance.m_Value;
    m_Blend->m_TargetRot.compose();
    m_Camera->m_View->m_TargetRotDeg._v = m_Blend->m_TargetRot.m_Value._v;
    if (LengthSquared4(m_Blend->m_TargetRot.m_Target._v, m_Blend->m_TargetRot.m_Value._v) != 0.0f ||
        distanceTarget != distanceValue || LengthSquared4(atTarget, atValue) != 0.0f) {
        m_Camera->m_View->calcTargetDeg();
    }

    // The aim: the second look-at blender moves the look-at point without the eye, so the up
    // vector is made again from the new direction.
    m_Blend->m_Aim.m_Target._v = m_Camera->m_View->m_At._v;
    m_Blend->m_Aim.compose();
    m_Camera->m_View->m_At._v = m_Blend->m_Aim.m_Value._v;
    if (m_Blend->m_Aim.moved()) {
        math::Vec3 direction = math::Vec3(m_Camera->m_View->m_At) - math::Vec3(m_Camera->m_View->m_Eye);
        math::Vec3 side(-direction.get_z(), 0.0f, direction.get_x());
        side.Normalize();
        math::Vec3 up = side.Cross(direction);
        up.Normalize();
        m_Camera->m_View->m_Up = up;
        m_Camera->m_View->calcLookAt(true);
        TakeViewLook(m_Blend, m_Camera->m_View);
        m_Blend->m_Aim.m_Target._v = m_Camera->m_View->m_At._v;
        m_Blend->m_Aim.reset();
        m_Camera->m_View->calcTargetDeg();
    }

    // The rotation: the view's own, turned by its blender.
    m_Blend->m_Rot.m_Target._v = m_Camera->m_View->m_RotDeg._v;
    m_Blend->m_Rot.compose();
    m_Camera->m_View->m_RotDeg._v = m_Blend->m_Rot.m_Value._v;
    if (m_Blend->m_Rot.moved()) {
        m_Camera->m_View->m_RotRad = RotationRad(m_Camera->m_View->m_RotDeg);
        m_Camera->m_View->calcRotCam();
        TakeViewLook(m_Blend, m_Camera->m_View);
        m_Blend->m_Rot.m_Target._v = m_Camera->m_View->m_RotDeg._v;
        m_Blend->m_Rot.reset();
        m_Camera->m_View->calcTargetDeg();
    }

    // The projection: the fovy stays within 1 to 180 degrees.
    f32 fovy = m_Blend->m_Fovy.m_Target + m_Blend->m_Fovy.m_Adjust;
    if (fovy <= 0.0f || fovy > 180.0f) {
        f32 limit = fovy <= 0.0f ? 1.0f : 180.0f;
        m_Blend->m_Fovy.m_Adjust = limit - m_Blend->m_Fovy.m_Target;
        fovy = m_Blend->m_Fovy.m_Target + m_Blend->m_Fovy.m_Adjust;
    }
    m_Blend->m_Fovy.m_Value = fovy;
    m_Camera->m_Projection->m_FovyDeg = fovy;
    m_Blend->m_Near.m_Value = m_Blend->m_Near.m_Target + m_Blend->m_Near.m_Adjust;
    m_Camera->m_Projection->m_Near = m_Blend->m_Near.m_Value;
    m_Blend->m_Far.m_Value = m_Blend->m_Far.m_Target + m_Blend->m_Far.m_Adjust;
    m_Camera->m_Projection->m_Far = m_Blend->m_Far.m_Value;
    if (m_Blend->m_Far.m_Target != m_Blend->m_Far.m_Value || m_Blend->m_Near.m_Target != m_Blend->m_Near.m_Value ||
        m_Blend->m_Fovy.m_Target != m_Blend->m_Fovy.m_Value) {
        if (m_Camera->m_Projection->m_IsPerspective) {
            m_Camera->m_Projection->m_FovyRad = m_Camera->m_Projection->m_FovyDeg * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
            m_Camera->m_Projection->setTypeToPerspective(false);
        } else {
            m_Camera->m_Projection->setTypeToOrtho(true);
        }
    }
}

}  // namespace gfx
