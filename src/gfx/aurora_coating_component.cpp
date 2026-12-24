// gfx::AuroraCoatingComponent: draws chosen shapes of a model with the "aurora_coating" shading model of the
// "aurora_sheet" archive and writes its settings to their effect and clip parameters.

#include "gfx/aurora_coating_component.h"

#include <cstdlib>
#include <cstring>

#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/param_archive.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "scene/startup_data.h"

namespace gfx {

AuroraCoatingComponent::AuroraCoatingComponent() : m_Model(nullptr), m_Shapes(1) {
    m_Shader = std::make_shared<Shader>("aurora_sheet", "aurora_coating");
}

AuroraCoatingComponent::~AuroraCoatingComponent() {}

/** Sets the effect parameters of shape `shapeIndex` of `model`. */
static inline void SetShapeEffectParams(models::DefaultObj* model, size_t shapeIndex, f32 x, f32 y, f32 z) {
    models::ShapeDraw* draw = model->m_ShapeDraws[shapeIndex].get();
    draw->m_Params->m_EffectParams[0] = x;
    draw->m_Params->m_EffectParams[1] = y;
    draw->m_Params->m_EffectParams[2] = z;
    draw->m_ParamsWriteCount = 2;
}

/** Sets the clip parameters of shape `shapeIndex` of `model`. */
static inline void SetShapeClipParams(models::DefaultObj* model, size_t shapeIndex, f32 x, f32 y, f32 z, f32 w) {
    models::ShapeDraw* draw = model->m_ShapeDraws[shapeIndex].get();
    draw->m_Params->m_ClipParams[0] = x;
    draw->m_Params->m_ClipParams[1] = y;
    draw->m_Params->m_ClipParams[2] = z;
    draw->m_Params->m_ClipParams[3] = w;
    draw->m_ParamsWriteCount = 2;
}

/** Writes the settings to the parameters of every shape of m_Shapes. */
void AuroraCoatingComponent::calc() {
    f32 effectX = m_EffectX;
    f32 effectY = m_EffectY ? 1.0f : 0.0f;
    f32 effectZ = m_EffectZ;
    f32 clipX = m_ClipX;
    f32 clipY = m_ClipY;
    f32 clipZ = m_ClipZW[0];
    f32 clipW = m_ClipZW[1];
    for (size_t i = 0; i < static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShapeCount(); i++) {
        if (m_Shapes[i]) {
            SetShapeEffectParams(m_Model, i, effectX, effectY, effectZ);
            SetShapeClipParams(m_Model, i, clipX, clipY, clipZ, clipW);
        }
    }
}

/** Loads m_Shader for the shapes of m_Shapes drawn with the material's own shader (MODEL_SHADER_BASE). */
void AuroraCoatingComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (m_Shapes[shapeIndex] && shaderType == MODEL_SHADER_BASE) {
        m_Shader->m_Program->Load(&buffer.current());
    }
}

/**
 * Takes the settings from the user data of shape `shapeIndex`'s material and the shader options from its
 * shader assignment.
 */
void AuroraCoatingComponent::initialize(models::DefaultObj* model, s32 shapeIndex) {
    m_Model = model;
    size_t count = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetShapeCount();
    m_Shapes.resize(count);
    const nn::g3d::ResModel* res = static_cast<const nn::g3d::ResModel*>(m_Model->getResFile());
    s32 materialIndex = res->GetShape(shapeIndex)->GetMaterialIndex();
    const nn::g3d::ResMaterial* material =
        static_cast<const nn::g3d::ResModel*>(m_Model->getResFile())->GetMaterial(materialIndex);
    const nn::g3d::ResShaderAssign* assign = material->GetShaderAssign();
    // The settings are the material's user data.
    if (const nn::g3d::ResUserData* data = material->FindUserData("LoopTime")) {
        m_EffectX = data->GetFloat()[0];
    }
    if (const nn::g3d::ResUserData* data = material->FindUserData("AutoChange")) {
        m_EffectY = data->GetInt()[0] > 0;
    }
    if (const nn::g3d::ResUserData* data = material->FindUserData("AnimationTimeScale")) {
        m_EffectZ = data->GetFloat()[0];
    }
    if (const nn::g3d::ResUserData* data = material->FindUserData("ColorRange")) {
        m_ClipX = data->GetFloat()[0];
    }
    // The shader takes the material's options.
    for (s32 i = 0; i < assign->GetShaderOptionCount(); i++) {
        m_Shader->addOption(assign->GetShaderOptionName(i), std::atoi(assign->GetShaderOptionValue(i)));
    }
    m_Shader->selectProgram();
}

/** Reads or writes `scope` with its name through an archive over its property set of the startup data. */
template <typename Scope>
static inline void FindEffect(Scope& scope, const char* id, size_t length, bool immediate) {
    std::string& name = scope.name;
    scene::StartupData::PropertyRef effect = scene::g_StartupData->getProperty(scope.kind, id, length, immediate);
    scope.property = effect.m_Property;
    name = effect.m_Name;
    if (effect.m_Property != nullptr) {
        scope.archive.m_Property = effect.m_Property;
        scope.archive.m_Table = nullptr;
        scope.archive.m_IsReading = immediate;
    }
}

/** Switches to the effect parameters `id`. */
bool EffectParamsSet::change(const char* id, size_t length, bool immediate, bool tryOther) {
    if (tryOther && !scene::g_StartupData->hasProperty(scene::StartupData::KIND_EFFECT, id, length)) {
        return false;
    }
    if (immediate) {
        std::memset(reserved_0, 0, sizeof(reserved_0));
        m_MetalIBLIntensity._v = nn::util::neon::VectorSet(1.0f, 1.0f, 1.0f, 0.0f);
        m_NonMetalBeautyLightingRatio = 100;
        m_NonMetalExposureOnUnlit = 0.0f;
        m_MetalIBLToGray = 0;
        m_ReduceSceneEV = false;
        m_Id.clear();
    }

    struct {
        s32 kind = scene::StartupData::KIND_EFFECT;
        ParamArchive archive = {nullptr, nullptr, false};
        fs::ArchiveProperties::Property* property = nullptr;
        std::string name;
    } scope;
    ParamArchive& archive = scope.archive;
    FindEffect(scope, id, length, immediate);
    if (scope.property != nullptr) {
        archive.pushPrefix("0");
        archive.exchange("metalIBLIntensity", &m_MetalIBLIntensity, m_MetalIBLIntensity);
        archive.exchange("nonMetalBeautyLightingRatio", &m_NonMetalBeautyLightingRatio, m_NonMetalBeautyLightingRatio);
        archive.exchange("nonMetalExposureOnUnlit", &m_NonMetalExposureOnUnlit, m_NonMetalExposureOnUnlit);
        archive.exchange("metalIBLToGray", &m_MetalIBLToGray, m_MetalIBLToGray);
        archive.exchange("reduceSceneEV", &m_ReduceSceneEV, m_ReduceSceneEV);
        archive.popPrefix();
        if (immediate) {
            m_Id = scope.name;
        }
    }
    return true;
}

/** Marks shape `shapeIndex` as drawn with the coating. */
void AuroraCoatingComponent::addShape(s32 shapeIndex) {
    m_Shapes[shapeIndex] = true;
}

}  // namespace gfx
