// gfx::FinalObj, and gfx::anim::SkeletalBlend.

#include "gfx/final_obj.h"

#include "fake.h"
#include "gfx/anim/skeletal_blend.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/texture.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

FinalObj::FinalObj(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    m_Shader = std::make_shared<Shader>("final", "final");
    m_Shader->selectProgram();
    nn::gfx::SamplerInfo info = {};
    info.SetDefault();
    m_Sampler.Initialize(&m_Manager->m_Device, info);
    m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
}

FinalObj::~FinalObj() {
    m_Sampler.Finalize(&m_Manager->m_Device);
}

/** Has nothing to update. */
void FinalObj::calc() {}

/** Copies the finished scene into the picture that goes to the display. */
void FinalObj::draw(CommandBuffer& buffer) {
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    Manager* manager = m_Manager;
    s32 current = buffer.m_Current;
    auto* target = &manager->m_DisplayTarget;
    buffer.m_Buffers[current].SetRenderTargets(1, target, nullptr);
    m_Shader->m_Program->Load(&buffer.current());
    // The shared frame buffer's colour is read first and then replaced by the scene's.
    nn::gfx::DescriptorSlot texture = std::shared_ptr<FrameBuffer>(m_Manager->m_SharedFrameBuffer)->m_Colors[0]->getSlot();
    texture = std::shared_ptr<FrameBuffer>(m_Manager->m_SceneFrameBuffer)->getColorSlot(0);
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, texture, m_SamplerSlot);
    m_Manager->setSceneViewport(buffer);
    ScreenSpaceObj::draw(buffer);
}

/** Takes no events. */
bool FinalObj::onEvent(s32 event, const void* arg) {
    return false;
}

namespace anim {

namespace {

/** Writes the blended animation to `skeleton`. */
// FAKE: SkeletalAnimBlender::ApplyTo with its member function pointer called as the raw {function,
// adjustment} pair, without the test for a virtual function: the table's entries are only declared here, so
// the compiler can't leave that test out by itself.
inline void ApplyBlended(const nn::g3d::SkeletalAnimBlender& blender, nn::g3d::SkeletonObj* skeleton) {
    struct RawMemberFunction {
        void (*function)(const void* object, nn::g3d::SkeletonObj* skeleton);
        ptrdiff_t adjustment;
    };
    const RawMemberFunction& apply = reinterpret_cast<const RawMemberFunction&>(
        nn::g3d::SkeletalAnimBlender::s_pFuncApplyTo[(blender.m_Flag & 3) | ((blender.m_Flag >> 2) & 1)]);
    apply.function(reinterpret_cast<const char*>(&blender) + (apply.adjustment >> 1), skeleton);
    blender.m_Flag |= 4;
}

/** Adds one animation to a blend with `weight`. Without an animation the bind pose is added. */
inline void BlendAnim(nn::g3d::SkeletalAnimBlender& blender, nn::g3d::SkeletalAnimObj* anim, f32 weight) {
    blender.m_Flag &= ~4;
    u32 resFlag = anim != nullptr ? anim->m_pRes->m_Flag
                                  : blender.m_pSkeleton->GetResource()->GetFlag();
    u32 idx = ((resFlag >> 12) & 7) | (blender.m_Flag & 2);
    if (blender.m_pCallback != nullptr) {
        idx |= 4;
    }
    (blender.*nn::g3d::SkeletalAnimBlender::s_pFuncBlend[idx])(anim, weight);
}

/** Starts a blend over from the bind pose. */
inline void ClearBlenderResult(nn::g3d::SkeletalAnimBlender& blender) {
    blender.m_Flag |= 0xc;
    std::memset(blender.m_pResultBuffer, 0, sizeof(u8) * 0x50 * blender.m_BoneCount);
    BlendAnim(blender, nullptr, 1.0f);
}

}  // namespace

/** Inlined into ModelAnimSet::ModelAnimSet. */
SkeletalBlend::SkeletalBlend(ModelAnimSet* animSet) : m_AnimSet(animSet) {
    nn::g3d::SkeletonObj* skeleton = static_cast<nn::g3d::ModelObj*>(animSet->m_Model->getG3dModel())->GetSkeleton();
    m_Blender.m_pBufferPtr = nullptr;
    m_Blender.m_pCallback = nullptr;
    m_Blender.m_pSkeleton = skeleton;
    // The SDK's builder: one memory block for the result, laid out at offset 0 when it has bytes.
    u16 maxBones = static_cast<u16>(static_cast<nn::g3d::ModelObj*>(m_AnimSet->m_Model->getG3dModel())
                                        ->GetResource()
                                        ->GetSkeleton()
                                        ->GetBoneCount());
    size_t resultSize = static_cast<size_t>(maxBones) * 0x50;
    ptrdiff_t resultOffset = resultSize != 0 ? 0 : -1;
    void* buffer = mem::g_Manager->Alloc(maxBones != 0 ? resultSize : 0, 0x10, 3);
    m_Blender.m_pBufferPtr = buffer;
    m_Blender.m_MaxBoneCount = maxBones;
    m_Blender.m_BoneCount = maxBones;
    m_Blender.m_pResultBuffer =
        buffer == nullptr || resultOffset < 0 ? nullptr : static_cast<u8*>(buffer) + resultOffset;
    m_Blender.m_Flag = 8;
    u16 boneCount = static_cast<u16>(
        static_cast<nn::g3d::ModelObj*>(m_AnimSet->m_Model->getG3dModel())->GetSkeleton()->GetBoneCount());
    m_Blender.m_BoneCount = boneCount;
    m_Blender.m_Flag = (m_Blender.m_Flag & ~0xfu) | 0xeu;
    std::memset(m_Blender.m_pResultBuffer, 0, boneCount * 0x50);
}

/** Evaluates the active skeletal animations: the only one directly, several blended by their alphas. */
void SkeletalBlend::calculate() {
    s32 active = countActive();
    if (active == 0) {
        return;
    }
    std::vector<std::unique_ptr<ModelAnim>>& anims = m_AnimSet->m_Anims;
    s32 n = static_cast<s32>(anims.size());
    if (active == 1) {
        for (s32 i = 0; i < n; i++) {
            ModelAnim* anim = anims[i].get();
            if (anim != nullptr && anim->m_SkeletalAnim.HasResource()) {
                nn::g3d::SkeletalAnimObj& skel = anim->m_SkeletalAnim;
                skel.Calculate();
                return;
            }
        }
        return;
    }
    ClearBlenderResult(m_Blender);
    for (s32 i = 0; i < static_cast<s32>(m_AnimSet->m_Anims.size()); i++) {
        ModelAnim* anim = m_AnimSet->m_Anims[i].get();
        if (anim == nullptr || !anim->m_SkeletalAnim.HasResource()) {
            continue;
        }
        f32 weight = m_AnimSet->getAnime(i) != nullptr ? m_AnimSet->m_Alphas[i] : 0.0f;
        m_Blender.m_Flag &= ~4;
        // FAKE: FAKE_VALUE: keeps `anim` from folding `skel->m_pRes` with `HasResource()` across
        // `Calculate()`, matching the original's pre-index `[x20, #0x88]!` and `[x20, #0x68]` without
        // spilling `x24`.
        FAKE_VALUE(anim);
        nn::g3d::SkeletalAnimObj* skel = &anim->m_SkeletalAnim;
        skel->Calculate();
        u32 resFlag = skel->m_pRes->m_Flag;
        u32 idx = ((resFlag >> 12) & 7) | (m_Blender.m_Flag & 2);
        if (m_Blender.m_pCallback != nullptr) {
            idx |= 4;
        }
        (m_Blender.*nn::g3d::SkeletalAnimBlender::s_pFuncBlend[idx])(skel, weight);
    }
}

/** Writes the result into the model's skeleton and applies the bone visibility animations. */
void SkeletalBlend::applyTo() {
    bool appliedVisibility = false;
    if (m_AnimSet->m_Model->m_VisibilityAnimToScale) {
        for (s32 i = 0; i < static_cast<s32>(m_AnimSet->m_Anims.size()); i++) {
            ModelAnim* anim = m_AnimSet->m_Anims[i].get();
            if (anim != nullptr && anim->m_BoneVisibilityAnim.HasResource()) {
                anim->unbindVisibleBones();
                appliedVisibility = true;
            }
        }
    }
    s32 active = countActive();
    if (active != 0) {
        nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(m_AnimSet->m_Model->getG3dModel());
        nn::g3d::SkeletonObj* skeleton = const_cast<nn::g3d::SkeletonObj*>(model->GetSkeleton());
        if (active == 1) {
            for (s32 i = 0; i < static_cast<s32>(m_AnimSet->m_Anims.size()); i++) {
                ModelAnim* anim = m_AnimSet->m_Anims[i].get();
                if (anim != nullptr && anim->m_SkeletalAnim.HasResource()) {
                    anim->m_SkeletalAnim.ApplyTo(skeleton);
                    break;
                }
            }
        } else {
            ApplyBlended(m_Blender, skeleton);
        }
    }
    if (appliedVisibility) {
        for (s32 i = 0; i < static_cast<s32>(m_AnimSet->m_Anims.size()); i++) {
            ModelAnim* anim = m_AnimSet->m_Anims[i].get();
            if (anim == nullptr || !anim->m_BoneVisibilityAnim.HasResource()) {
                continue;
            }
            u16 bindCount = anim->m_BoneVisibilityAnim.m_BindCount;
            nn::g3d::SkeletonObj* skeleton = const_cast<nn::g3d::SkeletonObj*>(anim->m_ModelObj->GetSkeleton());
            for (u16 j = 0; j < bindCount; j++) {
                s32 boneIndex = static_cast<s32>(anim->m_BoneVisibilityAnim.m_pBindTable[j] & 0x7fff);
                if (boneIndex != 0x7fff && !anim->m_ModelObj->IsBoneVisible(boneIndex)) {
                    nn::g3d::LocalMtx* localMtx = skeleton->GetLocalMtxArray();
                    localMtx[boneIndex].scale = nn::util::Vector3fType{0.0f, 0.0f, 0.0f};
                    localMtx[boneIndex].flag &= ~0x03800000u;
                }
            }
        }
    }
}

}  // namespace anim

}  // namespace gfx
