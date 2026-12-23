// gfx::AfterReflectionComponent: a model's reflection drawn after the scene by
// SceneObjAfterReflection.

#include "gfx/model_component.h"

#include <cstring>
#include <string_view>

#include "gfx/camera.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"

namespace gfx {

// The renderer's category switch for a setting's kind (src/gfx/scene_obj.cpp; main inlines it
// only at the link, so the kind names are loaded from memory).
s32 GetAfterReflectionCategory(std::string_view kind);

AfterReflectionComponent::AfterReflectionComponent() = default;

// The vectors and the shared setting destroy themselves.
// 0x7100a8ca14
AfterReflectionComponent::~AfterReflectionComponent() {}

// Decides each frame whether the model is drawn in the after reflection: its setting and its category must be on and
// it must be inside the reflection camera's view. Passes the result on to the linked texture, if there is one.
// 0x7100a8d5a0
void AfterReflectionComponent::calc() {
    models::DefaultObj* model = m_Model;
    if (model->isHidden()) {
        return;
    }
    AfterReflectionSetting* setting = m_Setting.get();
    // An int, not a bool: the "!categoryOn" test then folds early into the
    // m_Enable branch and keeps the category flag positive, as in the original.
    s32 categoryOn = setting->m_IgnoreCategoryFlag ||
                     g_Manager->m_Renderer->m_AfterReflectionCategories[GetAfterReflectionCategory(setting->m_Kind)];
    bool shown = false;
    if (!setting->m_Enable || !categoryOn) {
        setting->m_Hidden = true;
    } else {
        bool enables = g_Manager->m_Renderer->m_EnablesAfterReflection;
        setting->m_Hidden = true;
        if (enables) {
            shown = true;
            if (!model->isHidden()) {
                setting->m_Hidden = false;
                SceneObjAfterReflection* scene = g_Manager->m_Renderer->find<SceneObjAfterReflection>("AfterReflection");
                if (scene != nullptr) {
                    // Hidden when the model's sphere is outside the reflection camera's view.
                    const nn::g3d::Sphere* sphere = model->m_HasWorldSphere ? &model->m_WorldSphere : nullptr;
                    setting->m_Hidden = !scene->m_Camera->m_RenderView.TestIntersection(*sphere);
                }
            }
        }
    }
    if (setting->m_Link != nullptr) {
        bool visible = !setting->m_Hidden && shown;
        setting->m_Link->m_Target->m_Enable = !setting->m_DisableTexture && visible;
        setting->m_Link->m_Target->m_SsrImageShading = g_Manager->m_Renderer->m_AfterReflectionSsrImageShading;
    }
}

// 0x7100a8ce1c
void AfterReflectionComponent::attach(models::DefaultObj* model, const AfterReflectionComponent* source,
                                      const AfterReflectionSetting::InitArg& arg) {
    if (m_Model != nullptr) {
        return;
    }
    if (source == nullptr) {
        m_Setting = std::make_shared<AfterReflectionSetting>();
        AfterReflectionSetting* setting = m_Setting.get();
        setting->m_Link = arg.m_Link;
        setting->m_Flag = arg.m_Flag;
        setting->m_Kind = arg.m_Kind;
        setting->m_Flags = arg.m_Flags;
        setting->m_Priority = arg.m_Priority;
        setting->m_Enable = false;
        if (setting->m_Link != nullptr) {
            setting->m_Link->m_Target->m_Enable = false;
        }
    } else {
        m_Setting = source->m_Setting;
    }
    m_Model = model;
    m_Link = arg.m_Link;
}

// 0x7100a8cf84
void AfterReflectionComponent::addShape(s32 shapeIndex, bool alternate) {
    if (shapeIndex < 0) {
        return;
    }
    if (!alternate) {
        m_Shapes.push_back(shapeIndex);
    } else {
        m_AlternateShapes.push_back(shapeIndex);
    }
}

// An alternate shape is never drawn; with no shapes listed every other shape is.
// 0x7100a8d16c
bool AfterReflectionComponent::isShapeDrawn(s32 shapeIndex) const {
    for (s32 shape : m_AlternateShapes) {
        if (shape == shapeIndex) {
            return false;
        }
    }
    if (m_Shapes.empty()) {
        return true;
    }
    for (s32 shape : m_Shapes) {
        if (shape == shapeIndex) {
            return true;
        }
    }
    return false;
}

// 0x7100a8d1c0
bool AfterReflectionComponent::isEnabled() const {
    if (m_Model->isHidden()) {
        return false;
    }
    const AfterReflectionSetting* setting = m_Setting.get();
    bool categoryOn = setting->m_IgnoreCategoryFlag ||
                     g_Manager->m_Renderer->m_AfterReflectionCategories[GetAfterReflectionCategory(setting->m_Kind)];
    return setting->m_Enable && categoryOn;
}

s32 AfterReflectionComponent::getFlags() const {
    return m_Setting->m_Flags;
}

}  // namespace gfx
