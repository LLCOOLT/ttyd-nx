// gfx::FinalObj, and gfx::anim::SkeletalBlend which main places in the same unit.

#include "gfx/final_obj.h"

#include "gfx/anim/skeletal_blend.h"
#include "gfx/frame_buffer.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/texture.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

// 0x7100358a58
FinalObj::FinalObj(Manager& manager)
    : ScreenSpaceObj(manager, {0, false, 0, 0xff, 0xff, nn::gfx::ComparisonFunction_Equal, false}) {
    m_Shader = std::make_shared<Shader>("final", "final");
    m_Shader->selectProgram();
    nn::gfx::SamplerInfo info = {};
    info.SetDefault();
    m_Sampler.Initialize(&m_Manager->m_Device, info);
    m_SamplerSlot = m_Manager->registerSampler(&m_Sampler);
}

// 0x7100358b8c
FinalObj::~FinalObj() {
    m_Sampler.Finalize(&m_Manager->m_Device);
}

// 0x7100358cac
void FinalObj::calc() {}

// 0x7100358cb0
void FinalObj::draw(CommandBuffer& buffer) {
    nvnCommandBufferBarrier(buffer.currentNvn(), NVN_BARRIER_ORDER_PRIMITIVES_BIT | NVN_BARRIER_INVALIDATE_TEXTURE_BIT);
    buffer.current().SetRenderTargets(1, &m_Manager->m_DisplayTarget, nullptr);
    m_Shader->load(buffer.current());
    // The shared frame buffer's colour is read first and then replaced by the scene's.
    nn::gfx::DescriptorSlot texture;
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_SharedFrameBuffer;
        texture = frame->m_Colors[0]->getSlot();
    }
    nn::gfx::DescriptorSlot sampler = m_SamplerSlot;
    {
        std::shared_ptr<FrameBuffer> frame = m_Manager->m_SceneFrameBuffer;
        texture = frame->m_Colors[0]->getSlot();
    }
    buffer.current().SetTextureAndSampler(0, nn::gfx::ShaderStage_Pixel, texture, sampler);
    m_Manager->setSceneViewport(buffer);
    ScreenSpaceObj::draw(buffer);
}

// 0x7100358efc
bool FinalObj::onEvent(s32 event, const void* arg) {
    return false;
}

namespace anim {

namespace {

// FAKE (docs/FAKES.md): SkeletalAnimBlender::ApplyTo with its member function pointer called as the
// raw {function, adjustment} pair. Main has no virtual-bit test on the call (`ldp x8, x9; add x0,
// x19, x9, asr #1; blr x8`): its LTO module sees the SDK's s_pFuncApplyTo entries and folds the
// test; ours only declares the table.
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

}  // namespace

// 0x7100358f04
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
    m_Blender.ClearResult();
    for (s32 i = 0; i < static_cast<s32>(m_AnimSet->m_Anims.size()); i++) {
        ModelAnim* anim = m_AnimSet->m_Anims[i].get();
        if (anim == nullptr || !anim->m_SkeletalAnim.HasResource()) {
            continue;
        }
        f32 weight = m_AnimSet->m_Anims[i] != nullptr ? m_AnimSet->m_Alphas[i] : 0.0f;
        nn::g3d::SkeletalAnimObj& skel = anim->m_SkeletalAnim;
        skel.Calculate();
        m_Blender.Blend(&skel, weight);
    }
}

// 0x710035910c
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
