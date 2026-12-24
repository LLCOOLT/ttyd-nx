// gfx::TracingPaperComponent: lets gfx::TracingPaperObj draw a model's tracing paper layers with its own
// shader. The model's shapes whose material uses the "layerd_tracing_paper" shader archive get a shader each.

#include "gfx/tracing_paper_component.h"

#include <cstdlib>
#include <cstring>
#include <string>

#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/sampler_entry.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

TracingPaperComponent::~TracingPaperComponent() {}

/**
 * The bounding box of `shape`: the box around its submeshes, or around its bounding sphere for a skinned
 * shape.
 */
static nn::g3d::Aabb GetShapeBounds(const nn::g3d::ShapeObj* shape) {
    nn::g3d::Aabb box;
    if (shape->IsRigidBody()) {
        const nn::g3d::Aabb* subMeshBoxes = shape->GetSubMeshBoundingArray();
        box.min = subMeshBoxes[0].min;
        box.max = subMeshBoxes[0].max;
        for (s32 subMesh = 1; subMesh < shape->GetResource()->GetSubMeshCount(); subMesh++) {
            box.Merge(box, subMeshBoxes[subMesh]);
        }
    } else {
        const nn::g3d::Sphere* sphere = shape->GetBounding();
        box.min._v = vsetq_lane_f32(vgetq_lane_f32(sphere->center._v, 0) - sphere->radius, box.min._v, 0);
        box.min._v = vsetq_lane_f32(vgetq_lane_f32(sphere->center._v, 1) - sphere->radius, box.min._v, 1);
        box.min._v = vsetq_lane_f32(vgetq_lane_f32(sphere->center._v, 2) - sphere->radius, box.min._v, 2);
        box.max._v = vsetq_lane_f32(sphere->radius + vgetq_lane_f32(sphere->center._v, 0), box.max._v, 0);
        box.max._v = vsetq_lane_f32(vgetq_lane_f32(sphere->center._v, 1) + sphere->radius, box.max._v, 1);
        box.max._v = vsetq_lane_f32(vgetq_lane_f32(sphere->center._v, 2) + sphere->radius, box.max._v, 2);
    }
    return box;
}

/** Adds the bounding box of every visible layer shape to `arg` (called by TracingPaperObj::calc). */
void TracingPaperComponent::addLayerBounds(models::CalcViewArg* arg) {
    size_t count = m_LayerShapes.size();
    nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    for (size_t i = 0; i < count; i++) {
        u32 shapeIndex = m_LayerShapes[i];
        const nn::g3d::ShapeObj* shape = g3dModel->GetShape(shapeIndex);
        const nn::g3d::ResShape* res = shape->GetResource();
        if (!g3dModel->IsMatVisible(res->GetMaterialIndex()) || !g3dModel->IsBoneVisible(res->GetBoneIndex()) ||
            !m_Model->m_Shapes[shapeIndex]->m_Visible) {
            continue;
        }
        nn::g3d::Aabb bounds = GetShapeBounds(shape);
        arg->addBox(bounds);
    }
}

/** Has nothing to update. */
void TracingPaperComponent::calc() {}

/** Loads m_Shader, or in mode 1 the layer shader of shape `shapeIndex`. */
void TracingPaperComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    Shader* shader = m_Shader.get();
    if (shader == nullptr) {
        if (m_Mode != 1) {
            return;
        }
        shader = m_Shaders[shapeIndex].get();
        if (shader == nullptr) {
            return;
        }
    }
    shader->m_Program->Load(&buffer.current());
}

/** Gives each layer shape of `model` its shader (called once by the model's component factory). */
void TracingPaperComponent::initialize(models::DefaultObj* model) {
    m_Model = model;
    nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
    s32 shapeCount = g3dModel->GetShapeCount();
    m_Shaders.resize(shapeCount);
    for (s32 i = 0; i < shapeCount; i++) {
        m_Shaders[i].reset();
        nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
        s32 materialIndex = model->GetShape(i)->GetResource()->GetMaterialIndex();
        models::ModelMaterial* material = m_Model->m_Materials[materialIndex];
        std::string archive(material->m_ShaderAssign->GetShaderArchiveName());
        if (std::strcmp("layerd_tracing_paper", archive.c_str()) == 0) {
            const nn::g3d::ResShaderAssign* assign = material->m_ShaderAssign;
            s32 optionCount = assign->GetShaderOptionCount();
            m_Shaders[i] = std::make_shared<Shader>("layerd_tracing_paper", "base");
            for (s32 option = 0; option < optionCount; option++) {
                s32 value = std::atoi(assign->GetShaderOptionValue(option));
                m_Shaders[i]->addOption(assign->GetShaderOptionName(option), value);
            }
            m_Shaders[i]->addOption("use_add_light", 1);
            m_Shaders[i]->selectProgram();
            m_LayerShapes.push_back(i);
        }
    }
}

ExtraSampler::ExtraSampler(const char* label, size_t labelLength, Manager* manager,
                           const nn::gfx::Sampler* sampler, s32 index, const char* name, size_t nameLength)
    : m_Label(label, labelLength), m_Index(index), m_DefaultIndex(index) {
    for (s32 level = 0; level < LEVEL_COUNT; level++) {
        if (level == 2) {
            m_Slots[level] = -1;
            continue;
        }
        const NVNsampler* source = sampler->ToData()->pNvnSampler;
        NVNsampler* copy = new NVNsampler;
        NVNsamplerBuilder builder;
        nvnSamplerBuilderSetDefaults(&builder);
        nvnSamplerBuilderSetDevice(&builder, manager->m_Device.ToNvnDevice());
        {
            NVNminFilter minFilter;
            NVNmagFilter magFilter;
            nvnSamplerGetMinMagFilter(source, &minFilter, &magFilter);
            if (nameLength == 3 && std::memcmp(name, "_l0", 3) == 0) {
                minFilter = NVN_MIN_FILTER_LINEAR;
            }
            nvnSamplerBuilderSetMinMagFilter(&builder, minFilter, magFilter);
        }
        {
            NVNwrapMode wrapS, wrapT, wrapR;
            nvnSamplerGetWrapMode(source, &wrapS, &wrapT, &wrapR);
            nvnSamplerBuilderSetWrapMode(&builder, wrapS, wrapT, wrapR);
        }
        {
            float minLod, maxLod;
            nvnSamplerGetLodClamp(source, &minLod, &maxLod);
            nvnSamplerBuilderSetLodClamp(&builder, minLod, maxLod);
        }
        nvnSamplerBuilderSetLodBias(&builder, nvnSamplerGetLodBias(source));
        {
            NVNcompareMode compareMode;
            NVNcompareFunc compareFunc;
            nvnSamplerGetCompare(source, &compareMode, &compareFunc);
            nvnSamplerBuilderSetCompare(&builder, compareMode, compareFunc);
        }
        {
            float borderColor[4] = {};
            nvnSamplerGetBorderColor(source, borderColor);
            nvnSamplerBuilderSetBorderColor(&builder, borderColor);
        }
        // The source's anisotropy is read and dropped: each copy gets its own level.
        nvnSamplerGetMaxAnisotropy(source);
        nvnSamplerBuilderSetMaxAnisotropy(&builder, static_cast<float>(level + 1));
        nvnSamplerBuilderSetReductionFilter(&builder, nvnSamplerGetReductionFilter(source));
        nvnSamplerInitialize(copy, &builder);
        m_Slots[level] = manager->registerNvnSampler(copy).ToData()->value;
        delete copy;
    }
    m_LevelSlots[0] = 0;
    m_LevelSlots[1] = 0;
    m_LevelSlots[2] = 1;
    m_LevelSlots[3] = 3;
}

}  // namespace gfx
