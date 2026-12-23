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

/** The renderer's category switch for a setting's kind (src/gfx/scene_obj.cpp). */
s32 GetAfterReflectionCategory(std::string_view kind);

AfterReflectionComponent::AfterReflectionComponent() = default;

/** The vectors and the shared setting destroy themselves. */
AfterReflectionComponent::~AfterReflectionComponent() {}

/**
 * Decides each frame whether the model is drawn in the after reflection: its setting and its category must be
 * on and it must be inside the reflection camera's view. Passes the result on to the linked texture, if there
 * is one.
 */
void AfterReflectionComponent::calc() {
    models::DefaultObj* model = m_Model;
    if (model->isHidden()) {
        return;
    }
    AfterReflectionSetting* setting = m_Setting.get();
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

/** Binds the component to `model`, sharing `source`'s setting or making one from `arg`. */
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

/** Adds shape `shapeIndex` to m_Shapes, or to m_AlternateShapes. */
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

/** An alternate shape is never drawn; with no shapes listed every other shape is. */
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

/** Whether the reflection is on and its category is drawn. */
bool AfterReflectionComponent::isEnabled() const {
    if (m_Model->isHidden()) {
        return false;
    }
    const AfterReflectionSetting* setting = m_Setting.get();
    bool categoryOn = setting->m_IgnoreCategoryFlag ||
                     g_Manager->m_Renderer->m_AfterReflectionCategories[GetAfterReflectionCategory(setting->m_Kind)];
    return setting->m_Enable && categoryOn;
}

/** The flags of the setting the component shares. */
s32 AfterReflectionComponent::getFlags() const {
    return m_Setting->m_Flags;
}

}  // namespace gfx
