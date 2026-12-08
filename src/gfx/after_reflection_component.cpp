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

namespace {

// The renderer's category switch for a setting's kind: "player", "npc", "item" and the others.
s32 GetAfterReflectionCategory(std::string_view kind) {
    if (kind == "player") {
        return 0;
    }
    if (kind == "npc") {
        return 1;
    }
    if (kind == "item") {
        return 2;
    }
    return 3;
}

}  // namespace

AfterReflectionComponent::AfterReflectionComponent() = default;

// The vectors and the shared setting destroy themselves.
// 0x7100a8ca14
AfterReflectionComponent::~AfterReflectionComponent() {}

// 0x7100a8cbb0
void AfterReflectionComponent::calc() {
    models::DefaultObj* model = m_Model;
    if (model->isHidden()) {
        return;
    }
    AfterReflectionSetting* setting = m_Setting.get();
    Renderer* renderer = g_Manager->m_Renderer;
    bool categoryOn = setting->m_IgnoreCategoryFlag ||
                      renderer->m_AfterReflectionCategories[GetAfterReflectionCategory(setting->m_Kind)];
    bool shown;
    bool culled;
    if (!setting->m_Enable || !categoryOn) {
        setting->m_Hidden = true;
        shown = false;
        culled = true;
    } else {
        setting->m_Hidden = true;
        if (!renderer->m_EnablesAfterReflection) {
            shown = false;
            culled = true;
        } else {
            if (!model->isHidden()) {
                setting->m_Hidden = false;
                SceneObjAfterReflection* scene = renderer->find<SceneObjAfterReflection>("AfterReflection");
                if (scene != nullptr) {
                    // Culled when the model's sphere is outside the reflection camera's view.
                    const nn::g3d::Sphere* sphere = model->m_HasWorldSphere ? &model->m_WorldSphere : nullptr;
                    culled = !scene->m_Camera->m_RenderView.TestIntersection(*sphere);
                    setting->m_Hidden = culled;
                } else {
                    culled = false;
                }
            } else {
                culled = true;
            }
            shown = true;
        }
    }
    if (setting->m_Link != nullptr) {
        AfterReflectionSetting::Link::Target* target = setting->m_Link->m_Target;
        target->m_Enable = !setting->m_DisableTexture && shown && !culled;
        target->m_SsrImageShading = g_Manager->m_Renderer->m_AfterReflectionSsrImageShading;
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
