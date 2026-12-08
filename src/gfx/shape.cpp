// gfx::Shape: the draw settings of one shape of a model.

#include "gfx/shape.h"

#include <cstring>
#include <string>

#include "gfx/manager.h"
#include "gfx/memory_pool_set.h"
#include "gfx/models/default_obj.h"
#include "mem/manager.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ResShader.h"
#include "nn/g3d/g3d_ResUserData.h"

namespace gfx {

// 0x7100273484
Shape::Shape(models::DefaultObj* model, const CreateArg& arg)
    : m_Model(model), m_Res(arg.m_Res), m_ShapeObj(arg.m_ShapeObj), m_Material(arg.m_Material) {
    m_VertexBufferCount = 0;
    *reinterpret_cast<s32*>(pad_2a4) = 1;
    std::memset(pad_020, 0, sizeof(pad_020));
    std::memset(m_VertexBufferSizes, 0, sizeof(m_VertexBufferSizes));
    std::memset(m_VertexStrides, 0, sizeof(m_VertexStrides));
    std::memset(m_VertexBufferAddresses, 0, sizeof(m_VertexBufferAddresses));
    std::memset(pad_2c8, 0, sizeof(pad_2c8));
    m_Visible = true;
    m_DrawPass = 0;
    *reinterpret_cast<u32*>(pad_690) = 0;
    m_ShadowBoneIndex = -1;
    m_CastsDynamicShadow = false;
    m_StaticShadow = false;
    m_HidesDepthShadow = false;
    m_CastsLateDepthShadow = false;
    m_OmniShadowSetting = false;
    m_RenderCategory = RENDER_CATEGORY_NONE;
    m_Category = 0;
    m_SpecialMask = 0;
    m_UsesSceneShader = true;
    m_PlaneReflectionCount = 0;
    m_TracingPaperGroup = -1;
    m_HasPivotSort = false;
    m_PivotSortBone = -1;
    m_SubPriority = 0;
    std::memset(&m_BoundsOffset, 0, sizeof(m_BoundsOffset));
    m_DepthRWType = 0;
    std::memset(pad_6e4, 0, sizeof(pad_6e4));

    const nn::g3d::ResModel* resModel = static_cast<const nn::g3d::ResModel*>(arg.m_Model);
    const nn::g3d::ResShape* resShape = static_cast<const nn::g3d::ResShape*>(arg.m_Res);
    const nn::g3d::ResSkeleton* skeleton = resModel->GetSkeleton();
    const u32 boneCount = static_cast<u32>(skeleton->GetBoneCount());

    u32 boneIdx = static_cast<u16>(resShape->GetBoneIndex());
    if (boneIdx < boneCount) {
        const nn::g3d::ResBone* bone = skeleton->GetBone(boneIdx);
        const nn::g3d::ResUserData* ud = bone->FindUserData("ShadowType");
        if (ud == nullptr) {
            ud = bone->FindUserData("shadow");
            while (ud == nullptr) {
                boneIdx = static_cast<u16>(bone->GetParentIndex());
                if (boneCount <= boneIdx) {
                    goto doneShadow;
                }
                bone = skeleton->GetBone(boneIdx);
                ud = bone->FindUserData("ShadowType");
                if (ud != nullptr) {
                    break;
                }
                ud = bone->FindUserData("shadow");
            }
        }
        m_ShadowBoneIndex = static_cast<s32>(boneIdx);
        *reinterpret_cast<s32*>(pad_690) = ud->GetInt()[0];
        if (const nn::g3d::ResUserData* settings = bone->FindUserData("ShadowSettings")) {
            if (settings->GetType() == nn::g3d::ResUserData::Type_Int) {
                m_StaticShadow = settings->GetInt()[0] == 1;
                m_CastsDynamicShadow = settings->GetInt()[1] == 1;
            } else if (const nn::g3d::ResUserData* stat = bone->FindUserData("StaticShadow")) {
                if (stat->GetType() == nn::g3d::ResUserData::Type_Int) {
                    m_StaticShadow = stat->GetInt()[0] == 1;
                }
            }
        } else if (const nn::g3d::ResUserData* stat = bone->FindUserData("StaticShadow")) {
            if (stat->GetType() == nn::g3d::ResUserData::Type_Int) {
                m_StaticShadow = stat->GetInt()[0] == 1;
            }
        }
        if (const nn::g3d::ResUserData* target = bone->FindUserData("TargetSettings")) {
            if (target->GetType() == nn::g3d::ResUserData::Type_Int) {
                m_HidesDepthShadow = target->GetInt()[0] == 1;
                if (target->GetCount() > 1) {
                    m_CastsLateDepthShadow = target->GetInt()[1] == 1;
                }
            }
        }
        if (const nn::g3d::ResUserData* omni = bone->FindUserData("OmniShadowSettings")) {
            if (omni->GetType() == nn::g3d::ResUserData::Type_Int) {
                m_OmniShadowSetting = omni->GetInt()[0] == 1;
            }
        }
    }
doneShadow:
    m_DrawPass = static_cast<u32>(*reinterpret_cast<s32*>(pad_690));

    boneIdx = static_cast<u16>(resShape->GetBoneIndex());
    if (boneIdx < boneCount) {
        bool foundRange = false;
        bool foundForce = false;
        bool foundIbl = false;
        while (boneIdx < boneCount) {
            const nn::g3d::ResBone* bone = skeleton->GetBone(boneIdx);
            if (!foundRange) {
                if (const nn::g3d::ResUserData* ud = bone->FindUserData("SSR_Range")) {
                    if (ud->GetType() == nn::g3d::ResUserData::Type_Int) {
                        *reinterpret_cast<s32*>(&m_SpecialMask + 1) = ud->GetInt()[0];
                        foundRange = true;
                    }
                }
            }
            if (!foundForce) {
                if (const nn::g3d::ResUserData* ud = bone->FindUserData("SSR_Force")) {
                    if (ud->GetType() == nn::g3d::ResUserData::Type_Int) {
                        m_SpecialMask |= 0x80;
                        foundForce = true;
                    }
                }
            }
            if (!foundIbl) {
                if (const nn::g3d::ResUserData* ud = bone->FindUserData("ForwardIBL")) {
                    if (static_cast<u8>(ud->GetType()) == 2) {
                        const nn::util::BinString* const* strs = ud->GetString();
                        const char* s0 = strs[0] != nullptr ? strs[0]->chars : nullptr;
                        const char* s1 = ud->GetCount() > 1 && strs[1] != nullptr ? strs[1]->chars : nullptr;
                        const char* s2 = ud->GetCount() > 2 && strs[2] != nullptr ? strs[2]->chars : nullptr;
                        model->setChangeIbl(arg.m_Index, s0, s1, s2);
                        foundIbl = true;
                    }
                }
            }
            boneIdx = static_cast<u16>(bone->GetParentIndex());
        }
    }

    for (u32 b = static_cast<u16>(resShape->GetBoneIndex()); b < boneCount;
         b = static_cast<u16>(skeleton->GetBone(b)->GetParentIndex())) {
        if (const nn::g3d::ResUserData* ud = skeleton->GetBone(b)->FindUserData("GroupId")) {
            if (ud->GetType() == nn::g3d::ResUserData::Type_Int) {
                m_TracingPaperGroup = ud->GetInt()[0];
                break;
            }
        }
    }

    for (u32 b = static_cast<u16>(resShape->GetBoneIndex()); b < boneCount;
         b = static_cast<u16>(skeleton->GetBone(b)->GetParentIndex())) {
        if (const nn::g3d::ResUserData* ud = skeleton->GetBone(b)->FindUserData("SpecialMask")) {
            for (s32 i = 0; i < ud->GetCount(); i++) {
                const char* s = ud->GetString()[i]->chars;
                if (std::strcmp(s, "PaperWaterSurface") == 0) {
                    m_RenderCategory = 1;
                } else if (std::strcmp(s, "IgnorePaperWaterFilter") == 0) {
                    m_RenderCategory = 2;
                } else if (std::strcmp(s, "PeraParticle") == 0) {
                    m_RenderCategory = 3;
                } else if (std::strcmp(s, "PeraParticleNearEqual") == 0) {
                    m_RenderCategory = 4;
                } else if (std::strcmp(s, "EventSilhouetteTarget") == 0) {
                    m_RenderCategory = 10;
                } else if (std::strcmp(s, "EventSilhouetteSource") == 0) {
                    m_RenderCategory = 9;
                } else if (std::strcmp(s, "EventSilhouetteTarget2") == 0) {
                    m_RenderCategory = 0xc;
                } else if (std::strcmp(s, "EventSilhouetteSource2") == 0) {
                    m_RenderCategory = 0xb;
                } else if (std::strcmp(s, "OthersNoDraw") == 0) {
                    m_RenderCategory = 0xd;
                } else if (std::strcmp(s, "PlanarReflection") == 0) {
                    m_RenderCategory = 0xe;
                } else if (std::strcmp(s, "Monitor") == 0) {
                    m_RenderCategory = 0xf;
                } else if (std::strcmp(s, "EffectMask") == 0) {
                    m_RenderCategory = 0x10;
                } else if (std::strcmp(s, "TwoPassTransparent") == 0) {
                    m_RenderCategory = 0x17;
                } else if (std::strcmp(s, "DecalReceiver") == 0) {
                    m_RenderCategory = 6;
                } else if (std::strcmp(s, "DecalReceiverOnForward") == 0) {
                    m_RenderCategory = 7;
                } else if (std::strcmp(s, "InsideShadow") == 0) {
                    m_RenderCategory = 0x20;
                } else if (std::strcmp(s, "SsrFace") == 0) {
                    m_SpecialMask |= 1;
                } else if (std::strcmp(s, "ReflectionFace") == 0) {
                    m_SpecialMask |= 2;
                } else if (std::strcmp(s, "ReflectionFaceTarget") == 0) {
                    m_SpecialMask |= 0x10;
                } else if (std::strcmp(s, "CustomBloom") == 0) {
                    m_SpecialMask |= 0x20;
                } else if (std::strcmp(s, "MeshFog") == 0) {
                    m_RenderCategory = 0x26;
                } else if (std::strcmp(s, "MaskedModel") == 0) {
                    m_RenderCategory = 0x27;
                } else if (std::strcmp(s, "SSR_Disable") == 0) {
                    m_SpecialMask |= 0x100;
                } else if (std::strcmp(s, "SSR_DisableMask") == 0) {
                    m_RenderCategory = 0x2e;
                } else if (std::strcmp(s, "AfterReflection") == 0) {
                    m_SpecialMask |= 0x800;
                } else if (std::strcmp(s, "DisableAfterReflection") == 0) {
                    m_SpecialMask |= 0x1000;
                } else if (std::strcmp(s, "DisableSunShadow") == 0) {
                    m_SpecialMask |= 0x8000;
                } else if (std::strcmp(s, "EarlyPass") == 0) {
                    m_SpecialMask |= 0x10000;
                }
            }
        }
    }

    const nn::g3d::ResMaterial* resMat = resModel->GetMaterial(resShape->GetMaterialIndex());
    if (const nn::g3d::ResUserData* ud = resMat->FindUserData("SpecialMask")) {
        for (s32 i = 0; i < ud->GetCount(); i++) {
            if (std::strcmp(ud->GetString()[i]->chars, "PlanarShadow") == 0) {
                m_RenderCategory = 0x30;
            }
        }
        for (s32 i = 0; i < ud->GetCount(); i++) {
            if (std::strcmp(ud->GetString()[i]->chars, "PlanarShadowReceiver") == 0) {
                m_RenderCategory = 0x31;
            }
        }
    }
    if (const nn::g3d::ResUserData* ud = resMat->FindUserData("Coating")) {
        const char* s = ud->GetString()[0]->chars;
        if (std::strcmp(s, "aniso") == 0) {
            m_RenderCategory = 0x11;
        } else if (std::strcmp(s, "reflection_cube") == 0) {
            m_SpecialMask |= 4;
        } else if (std::strcmp(s, "reflection_plane") == 0) {
            m_SpecialMask |= 8;
        } else if (std::strcmp(s, "aurora") == 0) {
            m_RenderCategory = 0x29;
        }
    }
    const nn::g3d::ResBone* shapeBone = skeleton->GetBone(resShape->GetBoneIndex());
    if (shapeBone->FindUserData("ReflectionMap") != nullptr) {
        m_RenderCategory = 0x16;
    }
    if (shapeBone->FindUserData("DecalShield") != nullptr) {
        m_RenderCategory = 0x2d;
    } else if (m_RenderCategory == 0) {
        if (const nn::g3d::ResUserData* ud = shapeBone->FindUserData("ReflectionPlane")) {
            if (static_cast<s32>(ud->GetFloat()[0]) == 1) {
                m_RenderCategory = 0x32;
            }
        } else if (const nn::g3d::ResUserData* ud = shapeBone->FindUserData("DecalParams")) {
            if (static_cast<s32>(ud->GetFloat()[0]) == 1) {
                m_RenderCategory = 5;
            }
        }
    }

    for (u32 b = static_cast<u16>(resShape->GetBoneIndex()); b < boneCount;
         b = static_cast<u16>(skeleton->GetBone(b)->GetParentIndex())) {
        if (skeleton->GetBone(b)->FindUserData("PivotSort") != nullptr) {
            m_PivotSortBone = static_cast<s32>(b);
            m_HasPivotSort = true;
            break;
        }
    }
    for (u32 b = static_cast<u16>(resShape->GetBoneIndex()); b < boneCount;
         b = static_cast<u16>(skeleton->GetBone(b)->GetParentIndex())) {
        if (const nn::g3d::ResUserData* ud = skeleton->GetBone(b)->FindUserData("SubPriority")) {
            m_SubPriority = ud->GetInt()[0];
            break;
        }
    }
    for (u32 b = static_cast<u16>(resShape->GetBoneIndex()); b < boneCount;
         b = static_cast<u16>(skeleton->GetBone(b)->GetParentIndex())) {
        if (const nn::g3d::ResUserData* ud = skeleton->GetBone(b)->FindUserData("DepthTestType")) {
            m_DepthRWType = ud->GetInt()[0];
            break;
        }
    }

    auto* selfBytes = reinterpret_cast<u8*>(this);
    const auto* resVertex = *reinterpret_cast<const u8* const*>(reinterpret_cast<const u8*>(resShape) + 0x10);
    const auto* vertexAttrArray = *reinterpret_cast<const u8* const*>(resVertex + 0x08);
    const auto* vertexAttrDic = *reinterpret_cast<const nn::util::ResDic* const*>(resVertex + 0x10);
    const auto* vertexBufSizeArray = *reinterpret_cast<const u8* const*>(resVertex + 0x30);
    const auto* vertexBufStrideArray = *reinterpret_cast<const u8* const*>(resVertex + 0x38);
    const auto* const* shapeVertexBuffers =
        *reinterpret_cast<const nn::gfx::Buffer* const* const*>(resVertex + 0x28);

    const auto* shaderAssign = static_cast<const nn::g3d::ResShaderAssign*>(m_ShapeObj);
    const auto* attrAssignArray = *reinterpret_cast<const nn::util::BinString* const* const*>(reinterpret_cast<const u8*>(shaderAssign) + 0x10);
    const auto* attrAssignDic = *reinterpret_cast<const nn::util::ResDic* const*>(reinterpret_cast<const u8*>(shaderAssign) + 0x18);

    const auto* shadingModel = static_cast<const u8*>(m_Material);
    const int attrCount = shadingModel[0xec];
    const auto* shaderAttrSlots = *reinterpret_cast<const s8* const*>(shadingModel + 0x28);
    const auto* shaderAttrDic = *reinterpret_cast<const nn::util::ResDic* const*>(shadingModel + 0x30);

    const void** vertexAttrs = reinterpret_cast<const void**>(selfBytes + 0x020);
    const nn::gfx::Buffer** vertexBuffers = reinterpret_cast<const nn::gfx::Buffer**>(selfBytes + 0x0a0);
    s32& specialVertexFlags = *reinterpret_cast<s32*>(selfBytes + 0x2a4);

    for (int i = 0; i < attrCount; ++i) {
        const char* shaderAttrName = shaderAttrDic->GetKeyString(i);
        const char* vertexAttrName = nullptr;
        if (attrAssignDic != nullptr) {
            int assignIdx = attrAssignDic->FindIndex(shaderAttrName);
            if (assignIdx != -1) {
                vertexAttrName = attrAssignArray[assignIdx]->chars;
            }
        }
        int vtxAttrIdx = vertexAttrDic->FindIndex(vertexAttrName);
        if (vtxAttrIdx == -1) {
            continue;
        }
        const u8* resAttr = vertexAttrArray + vtxAttrIdx * 0x10;
        vertexAttrs[i] = resAttr;

        if (std::strcmp(shaderAttrName, "_w0") == 0) {
            if (specialVertexFlags < 4) {
                specialVertexFlags = 4;
            }
        } else if (std::strcmp(shaderAttrName, "_w1") == 0) {
            if (specialVertexFlags < 8) {
                specialVertexFlags = 8;
            }
        }

        u8 bufIdx = resAttr[0x0e];
        const nn::gfx::Buffer* buf = shapeVertexBuffers[bufIdx];
        for (int k = 0; k < 16; ++k) {
            if (vertexBuffers[k] == buf) {
                break;
            }
            if (vertexBuffers[k] == nullptr) {
                vertexBuffers[k] = buf;
                m_VertexBufferSizes[k] = *reinterpret_cast<const u32*>(vertexBufSizeArray + bufIdx * 0x10);
                m_VertexStrides[k] = *reinterpret_cast<const s32*>(vertexBufStrideArray + bufIdx * 0x10);
                nn::gfx::GpuAddress addr;
                buf->GetGpuAddress(&addr);
                m_VertexBufferAddresses[k] = addr.ToData()->value;
                ++m_VertexBufferCount;
                break;
            }
        }
    }

    auto* stateInfo = reinterpret_cast<nn::gfx::VertexStateInfo*>(selfBytes + 0x2c8);
    stateInfo->SetDefault();
    auto* bufInfos = reinterpret_cast<nn::gfx::VertexBufferStateInfo*>(selfBytes + 0x2f8);
    auto* attrInfos = reinterpret_cast<nn::gfx::VertexAttributeStateInfo*>(selfBytes + 0x3f8);

    int activeAttrCount = 0;
    for (int i = 0; i < 16; ++i) {
        if (vertexAttrs[i] != nullptr) {
            ++activeAttrCount;
        }
    }

    int outIdx = 0;
    for (int i = 0; i < attrCount; ++i) {
        const u8* resAttr = static_cast<const u8*>(vertexAttrs[i]);
        if (resAttr == nullptr) {
            continue;
        }
        u8 bufIdx = resAttr[0x0e];
        const nn::gfx::Buffer* buf = shapeVertexBuffers[bufIdx];
        int bufferIndex = 0;
        for (int k = 0; k < m_VertexBufferCount; ++k) {
            if (vertexBuffers[k] == buf) {
                bufferIndex = k;
                break;
            }
        }
        nn::gfx::VertexAttributeStateInfo& attrInfo = attrInfos[outIdx++];
        attrInfo.SetDefault();
        attrInfo.SetBufferIndex(bufferIndex);
        attrInfo.SetFormat(static_cast<nn::gfx::AttributeFormat>(*reinterpret_cast<const u32*>(resAttr + 0x08)));
        attrInfo.SetOffset(*reinterpret_cast<const u16*>(resAttr + 0x0c));
        attrInfo.SetShaderSlot(shaderAttrSlots[i * 2 + 1]);
    }
    stateInfo->SetVertexAttributeStateInfoArray(attrInfos, activeAttrCount);

    for (int k = 0; k < m_VertexBufferCount; ++k) {
        bufInfos[k].SetDefault();
        bufInfos[k].SetStride(m_VertexStrides[k]);
    }
    stateInfo->SetVertexBufferStateInfoArray(bufInfos, m_VertexBufferCount);

    size_t memSize = nn::gfx::VertexState::GetRequiredMemorySize(*stateInfo);
    void* mem = memSize != 0 ? mem::g_Manager->Alloc(memSize, 8, 3) : nullptr;
    m_VertexState.SetMemory(mem, memSize);
    m_VertexState.Initialize(&gfx::g_Manager->m_Device, *stateInfo, nullptr);
}

// 0x7100274904
Shape::~Shape() {
    while (!m_Drawers.empty()) {
        ShapeDrawer& drawer = m_Drawers.front();
        m_Drawers.erase(drawer);
        delete &drawer;
    }
    void* memory = m_VertexState.GetMemory();
    m_VertexState.Finalize(&g_Manager->m_Device);
    if (memory != nullptr) {
        mem::g_Manager->GetAllocator(3)->Free(memory);
    }
}

namespace models {

// 0x71002749b8
ShapeDraw::~ShapeDraw() {}

// 0x7100274b44
void ShapeDraw::initializeParams(MemoryPoolSet* memory) {
    m_Params.reset(new ShapeParams());
    m_ParamBuffer.initialize(memory, 0x20);
    m_ParamBuffer.clear<ShapeParamBlock>();
}

// 0x7100274a3c
void ShapeDraw::initializeQuery(MemoryPoolSet* memory) {
    if (m_CountsSamples) {
        return;
    }
    // Query buffers: 16 bytes each, GPU-written (access flags 0x802).
    m_VisibleSamples.initialize(memory, 0x10, 0x802);
    m_VisibleSamples.clear<SampleCountBlock>();
    m_HiddenSamples.initialize(memory, 0x10, 0x802);
    m_HiddenSamples.clear<SampleCountBlock>();
    m_CountsSamples = true;
}

// ModelMaterial's destructor and draw type are in this unit in main (DefaultObj::_createMaterials
// calls the destructor where a definition in its own unit would be inlined).
// 0x7100273088
ModelMaterial::~ModelMaterial() {}

// 0x71002731cc
s32 ModelMaterial::getDrawType() const {
    s32 type = m_DrawType;
    if (type == DRAW_TYPE_DEFAULT) {
        type = 0;
        switch (m_DefaultDrawType) {
        case BLEND_TRANSLUCENT:
            type = m_WritesDepth ? 1 : 2;
            break;
        case BLEND_OTHER:
            type = 3;
            break;
        case BLEND_MUL:
            type = 4;
            break;
        case BLEND_ADD_MUL:
            type = 5;
            break;
        case BLEND_G_TRANS:
            type = 6;
            break;
        default:
            break;
        }
    }
    return type;
}

// Inlined into its callers at link time (DefaultObj::_createComponents, whose copies call this
// unit's string length-error function, 0x7100273478).
std::string ModelMaterial::getShadingModelName() const {
    return m_ShaderAssign->GetShadingModelName();
}

}  // namespace models

}  // namespace gfx
