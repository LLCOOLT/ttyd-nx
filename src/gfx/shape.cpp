// gfx::Shape: one shape of a model with its draw settings, most of which are read from the user data of its
// bones; and gfx::models::ModelMaterial, the material side of the same.

#include "gfx/shape.h"

#include <algorithm>
#include <cstring>
#include <string_view>

#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/memory_pool_set.h"
#include "gfx/models/default_obj.h"
#include "mem/manager.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ResShader.h"
#include "nn/g3d/g3d_ResUserData.h"

namespace gfx {

/** The bone the shape is on. */
inline const nn::g3d::ResBone* ShapeBone(const Shape::CreateArg& arg) {
    const s32 boneIndex = arg.m_Res->GetBoneIndex();
    return arg.m_Model->GetSkeleton()->GetBone(boneIndex);
}

/**
 * The user data `name` of the shape's bone or of the nearest bone above it that has it, or null; the bone
 * goes to `boneIndex`.
 */
static inline const nn::g3d::ResUserData* FindBoneUserData(const Shape::CreateArg& arg, const char* name, u32* boneIndex) {
    const u32 boneCount = arg.m_Model->GetSkeleton()->GetBoneCount();
    for (u32 b = arg.m_Res->GetBoneIndex(); b < boneCount;) {
        const nn::g3d::ResBone* bone = arg.m_Model->GetSkeleton()->GetBone(b);
        if (const nn::g3d::ResUserData* data = bone->FindUserData(name)) {
            *boneIndex = b;
            return data;
        }
        b = bone->GetParentIndex();
    }
    return nullptr;
}

Shape::Shape(models::DefaultObj* model, const CreateArg& arg)
    : m_Model(model),
      m_Res(arg.m_Res),
      m_ShaderAssign(arg.m_ShaderAssign),
      m_ShadingModel(arg.m_ShadingModel),
      m_VertexFlags(1),
      m_VertexStateInfo(),
      m_VertexBufferInfos(),
      m_VertexAttributeInfos(),
      pad_688(),
      m_Visible(true),
      m_DrawPass(0),
      m_ShadowBoneIndex(-1),
      m_CastsDynamicShadow(false),
      m_StaticShadow(false),
      m_HidesDepthShadow(false),
      m_CastsLateDepthShadow(false),
      m_OmniShadowSetting(false),
      m_RenderCategory(0),
      m_Category(0),
      m_SpecialMask(0),
      m_UsesSceneShader(true),
      m_PlaneReflectionCount(0),
      m_TracingPaperGroup(-1),
      m_HasPivotSort(false),
      m_PivotSortBone(-1),
      m_SubPriority(0),
      pad_6f0(),
      pad_730() {
    m_VertexBufferCount = 0;
    m_ShadowType = 0;
    std::memset(m_VertexAttrs, 0, sizeof(m_VertexAttrs));
    std::memset(m_VertexBuffers, 0, sizeof(m_VertexBuffers));
    std::memset(m_VertexBufferSizes, 0, sizeof(m_VertexBufferSizes));
    std::memset(m_VertexStrides, 0, sizeof(m_VertexStrides));
    std::memset(&m_BoundsOffset, 0, sizeof(m_BoundsOffset));
    m_DepthRWType = 0;
    m_ShadowBoneIndex = -1;
    m_CastsDynamicShadow = false;
    m_StaticShadow = true;
    m_HidesDepthShadow = false;
    m_CastsLateDepthShadow = false;

    const u32 boneCount = arg.m_Model->GetSkeleton()->GetBoneCount();
    // The shadow settings of the nearest bone that gives a shadow type.
    for (u32 b = arg.m_Res->GetBoneIndex(); b < boneCount;) {
        const nn::g3d::ResBone* bone = arg.m_Model->GetSkeleton()->GetBone(b);
        const nn::g3d::ResUserData* type = bone->FindUserData("ShadowType");
        if (type == nullptr) {
            type = bone->FindUserData("shadow");
        }
        if (type != nullptr) {
            m_ShadowType = type->GetInt()[0];
            m_ShadowBoneIndex = b;
            const nn::g3d::ResUserData* settings = bone->FindUserData("ShadowSettings");
            if (settings != nullptr && settings->GetType() == nn::g3d::ResUserData::Type_Int) {
                m_StaticShadow = settings->GetInt()[0] == 1;
                m_CastsDynamicShadow = settings->GetInt()[1] == 1;
            } else {
                const nn::g3d::ResUserData* data = bone->FindUserData("StaticShadow");
                if (data != nullptr && data->GetType() == nn::g3d::ResUserData::Type_Int) {
                    m_StaticShadow = data->GetInt()[0] == 1;
                }
            }
            const nn::g3d::ResUserData* target = bone->FindUserData("TargetSettings");
            if (target != nullptr && target->GetType() == nn::g3d::ResUserData::Type_Int) {
                m_HidesDepthShadow = target->GetInt()[0] == 1;
                if (target->GetCount() > 1) {
                    m_CastsLateDepthShadow = target->GetInt()[1] == 1;
                }
            }
            const nn::g3d::ResUserData* omni = bone->FindUserData("OmniShadowSettings");
            if (omni != nullptr && omni->GetType() == nn::g3d::ResUserData::Type_Int) {
                m_OmniShadowSetting = omni->GetInt()[0] == 1;
            }
            break;
        }
        b = bone->GetParentIndex();
    }
    m_DrawPass = m_ShadowType;

    // Each setting from the nearest bone that has it.
    bool hasRange = false;
    bool hasForce = false;
    bool hasIbl = false;
    for (u32 b = arg.m_Res->GetBoneIndex(); b < boneCount;) {
        const nn::g3d::ResBone* bone = arg.m_Model->GetSkeleton()->GetBone(b);
        if (!hasRange) {
            const nn::g3d::ResUserData* data = bone->FindUserData("SSR_Range");
            if (data != nullptr && data->GetType() == nn::g3d::ResUserData::Type_Int) {
                m_PlaneReflectionCount = data->GetInt()[0];
                hasRange = true;
            }
        }
        if (!hasForce) {
            const nn::g3d::ResUserData* data = bone->FindUserData("SSR_Force");
            if (data != nullptr && data->GetType() == nn::g3d::ResUserData::Type_Int) {
                m_SpecialMask |= SPECIAL_MASK_SSR_FORCE;
                hasForce = true;
            }
        }
        if (!hasIbl) {
            const nn::g3d::ResUserData* data = bone->FindUserData("ForwardIBL");
            if (data != nullptr && data->GetType() == nn::g3d::ResUserData::Type_String) {
                const char* specular = data->GetCount() > 0 ? data->GetString()[0]->chars : nullptr;
                const char* diffuse = data->GetCount() > 1 ? data->GetString()[1]->chars : nullptr;
                const char* metalSpecular = data->GetCount() > 2 ? data->GetString()[2]->chars : nullptr;
                model->setChangeIbl(arg.m_Index, specular, diffuse, metalSpecular);
                hasIbl = true;
            }
        }
        b = bone->GetParentIndex();
    }

    for (u32 b = arg.m_Res->GetBoneIndex(); b < boneCount;) {
        const nn::g3d::ResBone* bone = arg.m_Model->GetSkeleton()->GetBone(b);
        const nn::g3d::ResUserData* data = bone->FindUserData("GroupId");
        if (data != nullptr && data->GetType() == nn::g3d::ResUserData::Type_Int) {
            m_TracingPaperGroup = data->GetInt()[0];
            break;
        }
        b = bone->GetParentIndex();
    }

    for (u32 b = arg.m_Res->GetBoneIndex(); b < boneCount;) {
        const nn::g3d::ResBone* bone = arg.m_Model->GetSkeleton()->GetBone(b);
        if (const nn::g3d::ResUserData* ud = bone->FindUserData("SpecialMask")) {
            for (s32 i = 0; i < ud->GetCount(); i++) {
                const char* s = ud->GetString()[i]->chars;
                if (std::strcmp(s, "PaperWaterSurface") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_PAPER_WATER_SURFACE;
                } else if (std::strcmp(s, "IgnorePaperWaterFilter") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_IGNORE_PAPER_WATER_FILTER;
                } else if (std::strcmp(s, "PeraParticle") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_PERA_PARTICLE;
                } else if (std::strcmp(s, "PeraParticleNearEqual") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_PERA_PARTICLE_NEAR_EQUAL;
                } else if (std::strcmp(s, "EventSilhouetteTarget") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_EVENT_SILHOUETTE_TARGET;
                } else if (std::strcmp(s, "EventSilhouetteSource") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_EVENT_SILHOUETTE_SOURCE;
                } else if (std::strcmp(s, "EventSilhouetteTarget2") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_EVENT_SILHOUETTE_TARGET2;
                } else if (std::strcmp(s, "EventSilhouetteSource2") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_EVENT_SILHOUETTE_SOURCE2;
                } else if (std::strcmp(s, "OthersNoDraw") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_OTHERS_NO_DRAW;
                } else if (std::strcmp(s, "PlanarReflection") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_PLANAR_REFLECTION;
                } else if (std::strcmp(s, "Monitor") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_MONITOR;
                } else if (std::strcmp(s, "EffectMask") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_EFFECT_MASK;
                } else if (std::strcmp(s, "TwoPassTransparent") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_TWO_PASS_TRANSPARENT;
                } else if (std::strcmp(s, "DecalReceiver") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_DECAL_RECEIVER;
                } else if (std::strcmp(s, "DecalReceiverOnForward") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_DECAL_RECEIVER_ON_FORWARD;
                } else if (std::strcmp(s, "InsideShadow") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_INSIDE_SHADOW;
                } else if (std::strcmp(s, "SsrFace") == 0) {
                    m_SpecialMask |= SPECIAL_MASK_SSR_FACE;
                } else if (std::strcmp(s, "ReflectionFace") == 0) {
                    m_SpecialMask |= SPECIAL_MASK_REFLECTION_FACE;
                } else if (std::strcmp(s, "ReflectionFaceTarget") == 0) {
                    m_SpecialMask |= SPECIAL_MASK_REFLECTION_FACE_TARGET;
                } else if (std::strcmp(s, "CustomBloom") == 0) {
                    m_SpecialMask |= SPECIAL_MASK_CUSTOM_BLOOM;
                } else if (std::strcmp(s, "MeshFog") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_MESH_FOG;
                } else if (std::strcmp(s, "MaskedModel") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_MASKED_MODEL;
                } else if (std::strcmp(s, "SSR_Disable") == 0) {
                    m_SpecialMask |= SPECIAL_MASK_SSR_DISABLE;
                } else if (std::strcmp(s, "SSR_DisableMask") == 0) {
                    m_RenderCategory = RENDER_CATEGORY_SSR_DISABLE_MASK;
                } else if (std::strcmp(s, "AfterReflection") == 0) {
                    m_SpecialMask |= SPECIAL_MASK_AFTER_REFLECTION;
                } else if (std::strcmp(s, "DisableAfterReflection") == 0) {
                    m_SpecialMask |= SPECIAL_MASK_DISABLE_AFTER_REFLECTION;
                } else if (std::strcmp(s, "DisableSunShadow") == 0) {
                    m_SpecialMask |= SPECIAL_MASK_DISABLE_SUN_SHADOW;
                } else if (std::strcmp(s, "EarlyPass") == 0) {
                    m_SpecialMask |= SPECIAL_MASK_EARLY_PASS;
                }
            }
        }
        b = bone->GetParentIndex();
    }

    if (const nn::g3d::ResUserData* ud =
            arg.m_Model->GetMaterial(arg.m_Res->GetMaterialIndex())->FindUserData("SpecialMask")) {
        for (s32 i = 0; i < ud->GetCount(); i++) {
            if (std::strcmp(ud->GetString()[i]->chars, "PlanarShadow") == 0) {
                m_RenderCategory = RENDER_CATEGORY_PLANAR_SHADOW;
            }
        }
        for (s32 i = 0; i < ud->GetCount(); i++) {
            if (std::strcmp(ud->GetString()[i]->chars, "PlanarShadowReceiver") == 0) {
                m_RenderCategory = RENDER_CATEGORY_PLANAR_SHADOW_RECEIVER;
            }
        }
    }
    if (const nn::g3d::ResUserData* ud =
            arg.m_Model->GetMaterial(arg.m_Res->GetMaterialIndex())->FindUserData("Coating")) {
        const char* s = ud->GetString()[0]->chars;
        if (std::strcmp(s, "aniso") == 0) {
            m_RenderCategory = RENDER_CATEGORY_ANISO_COATING;
        } else if (std::strcmp(s, "reflection_cube") == 0) {
            m_SpecialMask |= SPECIAL_MASK_COATING_CUBE;
        } else if (std::strcmp(s, "reflection_plane") == 0) {
            m_SpecialMask |= SPECIAL_MASK_COATING_PLANE;
        } else if (std::strcmp(s, "aurora") == 0) {
            m_RenderCategory = RENDER_CATEGORY_AURORA_COATING;
        }
    }
    if (ShapeBone(arg)->FindUserData("ReflectionMap") != nullptr) {
        m_RenderCategory = RENDER_CATEGORY_REFLECTION_MAP;
    }
    if (ShapeBone(arg)->FindUserData("DecalShield") != nullptr) {
        m_RenderCategory = RENDER_CATEGORY_DECAL_SHIELD;
    } else if (m_RenderCategory == RENDER_CATEGORY_DEFAULT) {
        const nn::g3d::ResBone* bone = ShapeBone(arg);
        if (const nn::g3d::ResUserData* ud = bone->FindUserData("ReflectionPlane")) {
            if (static_cast<s32>(ud->GetFloat()[0]) == 1) {
                m_RenderCategory = RENDER_CATEGORY_REFLECTION_PLANE;
            }
        } else if (const nn::g3d::ResUserData* ud = bone->FindUserData("DecalParams")) {
            if (static_cast<s32>(ud->GetFloat()[0]) == 1) {
                m_RenderCategory = RENDER_CATEGORY_DECAL;
            }
        }
    }

    u32 boneIndex;
    if (FindBoneUserData(arg, "PivotSort", &boneIndex) != nullptr) {
        m_PivotSortBone = boneIndex;
        m_HasPivotSort = true;
    }
    if (const nn::g3d::ResUserData* data = FindBoneUserData(arg, "SubPriority", &boneIndex)) {
        m_SubPriority = data->GetInt()[0];
    }
    if (const nn::g3d::ResUserData* data = FindBoneUserData(arg, "DepthTestType", &boneIndex)) {
        m_DepthRWType = data->GetInt()[0];
    }


    _collectVertexBuffers();
    _initializeVertexState();
}

/**
 * The last two steps of the constructor: the vertex attributes and buffers, and the vertex state made from
 * them.
 */
void Shape::_collectVertexBuffers() {
    // The vertex attribute of the resource for each attribute of the shader, and the buffers they use.
    const nn::g3d::ResVertex* vertex = m_Res->GetVertex();
    const s32 attrCount = m_ShadingModel->GetAttrCount();
    for (s32 i = 0; i < attrCount; i++) {
        const char* name = m_ShadingModel->GetAttrName(i);
        const char* assign = m_ShaderAssign->FindAttrAssign(name);
        const s32 index = assign != nullptr ? vertex->FindVertexAttrIndex(assign) : -1;
        m_VertexAttrs[i] = index != -1 ? vertex->GetVertexAttr(index) : nullptr;
        const nn::g3d::ResVertexAttr* attr = m_VertexAttrs[i];
        if (attr == nullptr) {
            continue;
        }
        if (std::string_view(assign) == "_w0") {
            m_VertexFlags = std::max(m_VertexFlags, 4);
        } else if (std::string_view(assign) == "_w1") {
            m_VertexFlags = std::max(m_VertexFlags, 8);
        }
        const s32 bufferIndex = attr->GetBufferIndex();
        const nn::gfx::Buffer* buffer = vertex->GetVertexBuffer(bufferIndex);
        const size_t size = vertex->GetVertexBufferSize(bufferIndex);
        const ptrdiff_t stride = m_Res->GetVertex()->GetVertexBufferStride(bufferIndex);
        for (s32 k = 0; k < 16; k++) {
            if (m_VertexBuffers[k] == buffer) {
                break;
            }
            if (m_VertexBuffers[k] == nullptr) {
                m_VertexBuffers[k] = buffer;
                m_VertexBufferSizes[k] = size;
                m_VertexStrides[k] = stride;
                nn::gfx::GpuAddress address;
                buffer->GetGpuAddress(&address);
                m_VertexBufferAddresses[k] = address.ToData()->value;
                m_VertexBufferCount++;
                break;
            }
        }
    }

}

/** Describes the shape's vertex data to the GPU: which buffer and format each input of its shader reads. */
void Shape::_initializeVertexState() {
    m_VertexStateInfo.SetDefault();
    const s32 activeCount = 16 - std::count(m_VertexAttrs, m_VertexAttrs + 16, nullptr);
    const s32 slotCount = m_ShadingModel->GetAttrCount();
    s32 outIndex = 0;
    for (s32 i = 0; i < slotCount; i++) {
        const nn::g3d::ResVertexAttr* attr = m_VertexAttrs[i];
        if (attr == nullptr) {
            continue;
        }
        const s32 resBufferIndex = attr->GetBufferIndex();
        const nn::gfx::Buffer* const* found =
            std::find(m_VertexBuffers, m_VertexBuffers + m_VertexBufferCount,
                      m_Res->GetVertex()->GetVertexBuffer(resBufferIndex));
        const nn::g3d::ResShaderAttr* attrs = m_ShadingModel->GetAttrArray();
        const s32 bufferIndex = found - m_VertexBuffers;
        nn::gfx::VertexAttributeStateInfo& info = m_VertexAttributeInfos[outIndex];
        info.SetDefault();
        info.SetBufferIndex(bufferIndex);
        info.SetFormat(attr->GetFormat());
        info.SetOffset(attr->GetOffset());
        info.SetShaderSlot(attrs[i].m_Location);
        outIndex++;
    }
    m_VertexStateInfo.SetVertexAttributeStateInfoArray(m_VertexAttributeInfos, activeCount);

    for (s32 i = 0; i < m_VertexBufferCount; i++) {
        m_VertexBufferInfos[i].SetDefault();
        m_VertexBufferInfos[i].SetStride(m_VertexStrides[i]);
    }
    m_VertexStateInfo.SetVertexBufferStateInfoArray(m_VertexBufferInfos, m_VertexBufferCount);

    const size_t memorySize = nn::gfx::VertexState::GetRequiredMemorySize(m_VertexStateInfo);
    void* memory = memorySize != 0 ? mem::g_Manager->Alloc(memorySize, 8, 3) : nullptr;
    m_VertexState.SetMemory(memory, memorySize);
    m_VertexState.Initialize(&g_Manager->m_Device, m_VertexStateInfo, nullptr);
}

Shape::~Shape() {
    while (!m_Drawers.empty()) {
        ShapeObj& drawer = m_Drawers.front();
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

ShapeDraw::~ShapeDraw() {}

/** Allocates the constants and gives them a 0x20-byte double buffer of `memory`, cleared. */
void ShapeDraw::initializeParams(MemoryPoolSet* memory) {
    m_Params.reset(new ShapeParams());
    m_ParamBuffer.initialize(memory, 0x20);
    m_ParamBuffer.clear<ShapeParamBlock>();
}

/** Sets up the shape's sample-count buffers in `memory`. */
void ShapeDraw::initializeQuery(MemoryPoolSet* memory) {
    if (m_CountsSamples) {
        return;
    }
    // Query buffers: 16 bytes each, written by the GPU.
    m_VisibleSamples.initialize(memory, 0x10, nn::gfx::GpuAccess_Write | nn::gfx::GpuAccess_QueryBuffer);
    m_VisibleSamples.clear<SampleCountBlock>();
    m_HiddenSamples.initialize(memory, 0x10, nn::gfx::GpuAccess_Write | nn::gfx::GpuAccess_QueryBuffer);
    m_HiddenSamples.clear<SampleCountBlock>();
    m_CountsSamples = true;
}

ModelMaterial::~ModelMaterial() {}

/**
 * How the material is drawn over what is behind it, an element::BlendType: the draw type set for it, or its own
 * one.
 */
s32 ModelMaterial::getDrawType() const {
    s32 type = m_DrawType;
    if (type == DRAW_TYPE_DEFAULT) {
        type = element::BLEND_TYPE_OPAQUE;
        switch (m_DefaultDrawType) {
        case BLEND_TRANSLUCENT:
            type = m_WritesDepth ? element::BLEND_TYPE_TRANSLUCENT_DEPTH_WRITE : element::BLEND_TYPE_TRANSLUCENT;
            break;
        case BLEND_OTHER:
            type = element::BLEND_TYPE_OTHER;
            break;
        case BLEND_MUL:
            type = element::BLEND_TYPE_MUL;
            break;
        case BLEND_ADD_MUL:
            type = element::BLEND_TYPE_ADD_MUL;
            break;
        case BLEND_G_TRANS:
            type = element::BLEND_TYPE_G_TRANS;
            break;
        default:
            break;
        }
    }
    return type;
}

/** The name of the material's shading model. */
std::string ModelMaterial::getShadingModelName() const {
    return m_ShaderAssign->GetShadingModelName();
}

/** The name of the shader archive the material uses. */
std::string ModelMaterial::getShaderArchiveName() const {
    return m_ShaderAssign->GetShaderArchiveName();
}

}  // namespace models

}  // namespace gfx
