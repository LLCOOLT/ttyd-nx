// gfx::models::DefaultObj, the model object most of the game shows. Only some members are
// written so far.

#include "gfx/models/default_obj.h"

#include "gfx/depth_write_translucent_component.h"
#include "gfx/camera.h"
#include "gfx/element.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/model_translucent_renderer.h"
#include "gfx/scene_obj.h"

#include <algorithm>
#include <cstring>

#include "nn/util/util_MathTypes.h"

// NintendoWare g3d's name lookups, which main has out of line in this unit.
namespace nn {
namespace g3d {

int MaterialObj::FindShaderParamIndex(const char* name) const {
    const ResDic* dic = GetResource()->GetShaderParamDic();
    if (dic == nullptr) {
        return -1;
    }
    return dic->FindIndex(name);
}

}  // namespace g3d
}  // namespace nn

namespace gfx {

// The light handles' destructors are emitted with DefaultObj, which keeps lights of both kinds.
PointLight::~PointLight() {}

SpotLight::~SpotLight() {}

// The model's DepthWriteTranslucentComponent, made and given the model when it has none.
template <>
inline DepthWriteTranslucentComponent* ModelObj::getComponent<DepthWriteTranslucentComponent>() {
    DepthWriteTranslucentComponent* component = FindComponent<DepthWriteTranslucentComponent>(this);
    if (component == nullptr) {
        component = new DepthWriteTranslucentComponent();
        m_Components.emplace(DepthWriteTranslucentComponent::KIND, component);
        component->m_Model = static_cast<models::DefaultObj*>(this);
    }
    return component;
}

namespace models {

bool DefaultObj::destroy() {
    for (BatchObj* obj : m_BatchObjs) {
        m_Manager->m_GobjManager->removeBatchObj(obj);
    }
    m_BatchObjs.clear();
    return ModelObj::destroy();
}

void DefaultObj::calc() {
    m_CollectCount = 0;
    if (!m_SkipsAnim) {
        calcAnim();
    }
    m_SkipsAnim = false;
    calcAttachments();
    m_IsWorldCalculated = false;
}

void DefaultObj::calcWorld() {
    calcModelWorld();
    updateQueryResults();
    m_IsWorldCalculated = true;
}

void DefaultObj::calcModelWorld() {
    m_CalcBufferIndex = 1 - m_CalcBufferIndex;
    m_G3dModel.CalculateSkeleton(m_CalcBufferIndex);
    m_G3dModel.CalculateMaterial(m_CalcBufferIndex);
    m_G3dModel.CalculateShape(m_CalcBufferIndex);
    if (m_Scene != nullptr) {
        m_G3dModel.CalculateView(0, m_Scene->m_Camera->m_ViewMtx, m_CalcBufferIndex);
    }
    for (s32 i = 0; i < m_G3dModel.GetShapeCount(); i++) {
        s32 materialIndex = m_G3dModel.GetShape(i)->GetResource()->GetMaterialIndex();
        ShapeDraw* draw = m_ShapeDraws[i].get();
        s32 slot = m_Materials[materialIndex]->m_SettingSlot;
        if (draw->m_Params->m_MaterialSlot != slot) {
            draw->m_Params->m_MaterialSlot = slot;
            draw->m_ParamsWriteCount = 2;
        }
        m_ShapeDraws[i]->m_ParamBuffer.m_Current ^= 1;
        draw = m_ShapeDraws[i].get();
        if (draw->m_ParamsWriteCount >= 1) {
            UniformBuffer& uniform = draw->m_ParamBuffer;
            std::memcpy(uniform.m_Buffers[uniform.m_Current].Map(), draw->m_Params, uniform.m_Size);
            uniform.unmap();
            draw->m_ParamsWriteCount = draw->m_ParamsWriteCount > 0 ? draw->m_ParamsWriteCount - 1 : 0;
        }
    }
}

void DefaultObj::updateQueryResults() {
    if (!m_SilhouetteVisibilitySource || m_Scene == nullptr) {
        return;
    }
    u64 visible = 0;
    u64 hidden = 0;
    s32 shapeCount = m_G3dModel.GetShapeCount();
    for (s32 i = 0; i < shapeCount; i++) {
        if (!m_ShapeDraws[i]->m_CountsSamples) {
            continue;
        }
        m_ShapeDraws[i]->m_VisibleSamples.m_Current ^= 1;
        m_ShapeDraws[i]->m_HiddenSamples.m_Current ^= 1;
        if (!m_G3dModel.IsMatVisible(m_G3dModel.GetShape(i)->GetResource()->GetMaterialIndex()) ||
            !m_G3dModel.IsBoneVisible(m_G3dModel.GetShape(i)->GetResource()->GetBoneIndex())) {
            continue;
        }
        // Each buffer is reached from the shape's draw data again (main reloads it after every
        // call).
        u64 visibleCount = *static_cast<u64*>(
            m_ShapeDraws[i]->m_VisibleSamples.m_Buffers[m_ShapeDraws[i]->m_VisibleSamples.m_Current].Map());
        visible = std::max(visibleCount, visible);
        m_ShapeDraws[i]->m_VisibleSamples.m_Buffers[m_ShapeDraws[i]->m_VisibleSamples.m_Current].Unmap();
        u64 hiddenCount = *static_cast<u64*>(
            m_ShapeDraws[i]->m_HiddenSamples.m_Buffers[m_ShapeDraws[i]->m_HiddenSamples.m_Current].Map());
        hidden = std::max(hiddenCount, hidden);
        m_ShapeDraws[i]->m_HiddenSamples.m_Buffers[m_ShapeDraws[i]->m_HiddenSamples.m_Current].Unmap();
    }
    u64 total = hidden + visible;
    f32 ratio = 0.0f;
    if (total != 0) {
        ratio = std::min(static_cast<f32>(visible) / static_cast<f32>(total), 1.0f);
    }
    m_Renderer->m_SilhouetteVisibility = ratio;
}

void DefaultObj::draw(CommandBuffer& buffer) {}

// Incomplete: only the elements and their draw functions are written, in main's order (each
// shape's $_1-$_23, then the translucent pass's $_24), without the visibility and culling tests,
// the conditions that choose each element and the element settings, so the function stays U.
bool DefaultObj::collect(element::Manager& manager, CollectType type) const {
    // FAKE: main has a lambda without a std::function of its own before collect's ($_0); this
    // one keeps the numbers of collect's lambdas (FAKES.md).
    auto makeArg = [this]() {
        element::ElementArg arg;
        arg.m_Name = m_Name;
        return arg;
    };
    for (s32 shapeIndex = 0; shapeIndex < m_G3dModel.GetShapeCount(); shapeIndex++) {
        // $_1
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_2
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_3
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_4
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, static_cast<CollectType>(0xb),
                                                           shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_5
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, static_cast<CollectType>(0x18),
                                                           shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_6
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_7
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, static_cast<CollectType>(0xb),
                                                           shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_8
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_9
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_10
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_11
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, static_cast<ModelShaderType>(0x15),
                                                           static_cast<CollectType>(0x12), shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_12
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_13
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_14
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_15
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, static_cast<CollectType>(0xe),
                                                           shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_16
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, static_cast<CollectType>(0xe),
                                                           shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_17
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, static_cast<CollectType>(0xd),
                                                           shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_18
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, static_cast<CollectType>(0xe),
                                                           shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_19
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, static_cast<CollectType>(0xe),
                                                           shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_20
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_21
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_22
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, type, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, type, shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
        // $_23
        {
            element::ElementArg arg = makeArg();
            element::DrawFunc draw = [this, shapeIndex](CommandBuffer& buffer, ModelShaderType shaderType) {
                const_cast<DefaultObj*>(this)->drawElement(buffer, shaderType, static_cast<CollectType>(0xb),
                                                           shapeIndex);
            };
            manager.add(std::move(draw), arg);
        }
    }
    ModelTranslucentComponent* translucent = FindComponent<ModelTranslucentComponent>(this);
    if (translucent != nullptr) {
        element::ElementArg arg;
        arg.m_Name = "modelTranslucent";
        // $_24
        element::DrawFunc draw = [translucent](CommandBuffer& buffer, ModelShaderType shaderType) {
            translucent->drawTranslucent(buffer);
        };
        manager.add(std::move(draw), arg);
    }
    return true;
}

bool DefaultObj::isShapeVisible(s32 shapeIndex) const {
    if (shapeIndex < 0 && shapeIndex >= m_G3dModel.GetShapeCount()) {
        return false;
    }
    return m_G3dModel.IsBoneVisible(m_G3dModel.GetShape(shapeIndex)->GetResource()->GetBoneIndex());
}

nn::util::MatrixRowMajor4x3fType DefaultObj::getShapeMatrix(s32 shapeIndex) const {
    if (shapeIndex < 0 && shapeIndex >= m_G3dModel.GetShapeCount()) {
        return nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    }
    s32 boneIndex = m_G3dModel.GetShape(shapeIndex)->GetResource()->GetBoneIndex();
    return m_G3dModel.GetSkeleton()->GetWorldMtxArray()[boneIndex];
}

const char* DefaultObj::getShapeBoneName(s32 shapeIndex) const {
    if (shapeIndex < 0 && shapeIndex >= m_G3dModel.GetShapeCount()) {
        return nullptr;
    }
    const nn::g3d::ResDic* dic = m_G3dModel.GetSkeleton()->GetResource()->GetBoneDic();
    if (dic == nullptr) {
        return nullptr;
    }
    return dic->GetKeyString(m_G3dModel.GetShape(shapeIndex)->GetResource()->GetBoneIndex());
}

bool DefaultObj::isOpaque() const {
    return m_IsOpaque;
}

u32 DefaultObj::getDrawFlags() const {
    return m_DrawFlags;
}

s32 DefaultObj::getShapeCount() const {
    return m_G3dModel.GetShapeCount();
}

void* DefaultObj::getResFile() const {
    return m_ResFile;
}

void* DefaultObj::getG3dModel() {
    return &m_G3dModel;
}

void DefaultObj::forEachLight(const std::function<void(const std::string&, LightInfo&)>& func) {
    for (ModelLight& light : m_Lights) {
        if (light.m_Light.lock()) {
            func(light.m_Name, *light.m_Info);
        } else {
            func(light.m_Name, *light.m_DefaultInfo);
        }
    }
}

nn::g3d::MaterialObj* DefaultObj::findMaterial(const char* name) {
    s32 index = m_G3dModel.GetResource()->FindMaterialIndex(name);
    if (index < 0) {
        return nullptr;
    }
    return m_G3dModel.GetMaterial(index);
}

void DefaultObj::setEmission(const char* name, f32 emission) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("emission");
    if (index < 0) {
        return;
    }
    nn::util::Vector3fType value = {
        nn::util::neon::VectorSet(std::min(std::max(emission, 0.0f), 10.0f), 0.0f, 0.0f)};
    nn::util::VectorStore(static_cast<nn::util::Float3*>(material->EditShaderParam(index)), value);
}

void DefaultObj::setEmissionAllMaterial(f32 emission) {
    s32 count = m_G3dModel.GetMaterialCount();
    nn::util::Vector3fType value = {
        nn::util::neon::VectorSet(std::min(std::max(emission, 0.0f), 10.0f), 0.0f, 0.0f)};
    for (s32 i = 0; i < count; i++) {
        nn::g3d::MaterialObj* material = m_G3dModel.GetMaterial(i);
        s32 index = material->FindShaderParamIndex("emission");
        if (index >= 0) {
            nn::util::VectorStore(static_cast<nn::util::Float3*>(material->EditShaderParam(index)), value);
        }
    }
}

void DefaultObj::setOpacity(const char* name, f32 opacity) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("opacity");
    if (index < 0) {
        return;
    }
    nn::util::Vector3fType value = {
        nn::util::neon::VectorSet(std::min(std::max(opacity, 0.0f), 1.0f), 0.0f, 0.0f)};
    nn::util::VectorStore(static_cast<nn::util::Float3*>(material->EditShaderParam(index)), value);
}

void DefaultObj::setBakeFade(const char* name, f32 bake_fade) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("param_0f");
    if (index < 0) {
        return;
    }
    *static_cast<f32*>(material->EditShaderParam(index)) = bake_fade;
}

void DefaultObj::setParam0f(const char* name, f32 param) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("param_0f");
    if (index < 0) {
        return;
    }
    *static_cast<f32*>(material->EditShaderParam(index)) = param;
}

void DefaultObj::setFakeHighlightAnisoSpin(const char* name, f32 rate) {
    nn::g3d::MaterialObj* material = findMaterial(name);
    if (material == nullptr) {
        return;
    }
    s32 index = material->FindShaderParamIndex("param_0f");
    if (index < 0) {
        return;
    }
    *static_cast<f32*>(material->EditShaderParam(index)) = rate;
}

lct::Locator* DefaultObj::addLocator(s32 boneIndex) {
    return m_Locators->add(boneIndex);
}

void DefaultObj::setDepthWriteTranslucentOpacity(f32 opacity) {
    nn::g3d::ModelObj* model = static_cast<nn::g3d::ModelObj*>(getG3dModel());
    if (opacity < 1.0f) {
        // The opaque shapes shown as a layer are drawn by the component, with depth writes.
        s32 shapeCount = model->GetShapeCount();
        for (s32 i = 0; i < shapeCount; i++) {
            s32 materialIndex = model->GetShape(i)->GetResource()->GetMaterialIndex();
            ModelMaterial* material = m_Materials[materialIndex];
            if (material->m_DisplayType == DISPLAY_TYPE_LAYER &&
                (material->m_DrawType == ModelMaterial::DRAW_TYPE_OPAQUE ||
                 (material->m_DrawType == ModelMaterial::DRAW_TYPE_DEFAULT &&
                  !ModelMaterial::IsTranslucentDrawType(material->m_DefaultDrawType)))) {
                m_Shapes[i]->m_SpecialMask |= Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT;
            }
        }
        s32 materialCount = m_G3dModel.GetMaterialCount();
        for (s32 i = 0; i < materialCount; i++) {
            ModelMaterial* material = m_Materials[i];
            if (material->m_DisplayType == DISPLAY_TYPE_LAYER ||
                (m_DisplayType == DISPLAY_TYPE_LAYER && m_RenderPass == RENDER_PASS_LAYER)) {
                material->m_DrawType = ModelMaterial::DRAW_TYPE_DEPTH_WRITE_TRANSLUCENT;
            }
        }
        getComponent<DepthWriteTranslucentComponent>();
    } else {
        s32 shapeCount = model->GetShapeCount();
        for (s32 i = 0; i < shapeCount; i++) {
            Shape* shape = m_Shapes[i];
            if (shape->m_SpecialMask & Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT) {
                shape->m_SpecialMask &= ~Shape::SPECIAL_MASK_DEPTH_WRITE_TRANSLUCENT;
            }
        }
        s32 materialCount = model->GetMaterialCount();
        for (s32 i = 0; i < materialCount; i++) {
            ModelMaterial* material = m_Materials[i];
            if (material->m_DrawType == ModelMaterial::DRAW_TYPE_DEPTH_WRITE_TRANSLUCENT) {
                material->m_DrawType = ModelMaterial::DRAW_TYPE_DEFAULT;
            }
        }
    }
    s32 materialCount = model->GetMaterialCount();
    for (s32 i = 0; i < materialCount; i++) {
        setOpacity(model->GetMaterial(i)->GetResource()->GetName(), opacity);
    }
}

}  // namespace models
}  // namespace gfx

namespace nn {
namespace g3d {

int ResModel::FindMaterialIndex(const char* name) const {
    const ResDic* dic = GetMaterialDic();
    if (dic == nullptr) {
        return -1;
    }
    return dic->FindIndex(name);
}

}  // namespace g3d
}  // namespace nn
