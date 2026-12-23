#pragma once

// gfx::util helpers that work on a model's nodes (main has them next to gfx::util::Collect and
// SetSpecialMaskBit, whose names RTTI gives). The names of the others are invented
// (NAME_PROVENANCE.md).

#include <functional>
#include <string>
#include <vector>

#include "gfx/model_obj.h"
#include "nn/g3d/g3d_Bounding.h"
#include "types.h"

namespace gfx {
class Shape;
namespace element {
class Manager;
}
namespace models {
class DefaultObj;
}
namespace util {

// Lets every shown model of `models` collect its draw elements of `type` into `manager`, after
// emptying the manager when `clear` is set; a model that adds none is drawn as one element
// (0x71002514e0).
void Collect(const std::vector<ModelObj*>& models, element::Manager* manager, CollectType type, bool clear);

// Calls `func` with each shape of `model` that follows the node called `name` (every shape for an
// empty name or the root; 0x71002520f0).
void ForEachNodeShape(models::DefaultObj* model, const std::string& name, const std::function<void(Shape*)>& func);

// Calls `func` with `model` and the index of each of those shapes (0x7100252380).
void ForEachNodeShapeIndex(models::DefaultObj* model, const std::string& name,
                           const std::function<void(models::DefaultObj*, s32)>& func);

// The index of the first of those shapes, or -1 (0x71002527d0).
s32 FindNodeShapeIndex(models::DefaultObj* model, const std::string& name);

// Sets (`enable`) or clears `mask` in the special mask of those shapes that `filter`, when given,
// accepts (0x7100252670).
void SetSpecialMaskBit(models::DefaultObj* model, const std::string& name, u32 mask, bool enable,
                       std::function<bool(Shape*)> filter);

// Puts the shapes of `model` that follow the node called `name` (all of them for an empty name or
// the root) in render category `category` (a models::NodeCategory; 0x7100252510). Does nothing
// without a model or when the model has no such node.
void SetNodeCategory(models::DefaultObj* model, const std::string& name, u32 category);

// Binds library texture `texture` (group 6) to the textures of material `material` whose names
// end in "_MM" (the bake fade's source), "_MM2" (its destination) or "_DM" (the detail map)
// (0x71002531f0, 0x71002534b0, 0x7100253640; btl::unit::Model's setters).
void SetBakeFadeSrcTexture(ModelObj* model, const std::string& material, const std::string& texture);
void SetBakeFadeDstTexture(ModelObj* model, const std::string& material, const std::string& texture);
void SetDetailTexture(ModelObj* model, const std::string& material, const std::string& texture);
// Binds the battle stage's bake-fade and detail textures to every material of `model`
// (0x7100252920; mobj::Mobj::setup and the battle map's Init).
void SetupBattleStageTextures(ModelObj* model, bool flag);
// Gives `model` a new ChargeComponent (0x7100253990; btl::unit::Model::setup).
void AddChargeComponent(models::DefaultObj* model);
// The opacity the model is drawn with: its fade (component 6) times its translucency
// (component 7) (0x71002537e0).
f32 CalcModelAlpha(ModelObj* model);
// Writes `value` to shader parameter `param` of material `material` of `model`; false when the
// model has no such material or parameter (0x71009ded58; ExtraEmissionComponent's and
// MapOpenComponent's calc).
bool SetMaterialParam(models::DefaultObj* model, const char* material, const char* param,
                      nn::util::Vector3fType value);

// The boxes CalcModelBounds fills.
struct ModelBounds {
    nn::g3d::Aabb m_Box;               // 0x00: in model space
    nn::g3d::Aabb m_ShapeBox;          // 0x20: of the shapes' own bounds, before the bones
    nn::util::Vector4fType m_Size;     // 0x40: m_Box's extent
    nn::util::Vector4fType m_Center;   // 0x50: m_Box's centre
};
static_assert(sizeof(ModelBounds) == 0x60, "ModelBounds layout");
static_assert(offsetof(ModelBounds, m_Center) == 0x50, "ModelBounds layout");
// The bounds of the shapes of `model` whose bones are visible, with `fromBones` from the bones'
// matrices instead of the skinned ones; false when there are none (0x7100a8b148;
// ModelTranslucentComponent and ModelReflectionComponent fit their screen rectangles with it).
bool CalcModelBounds(ModelBounds* bounds, models::DefaultObj* model, bool fromBones);

}  // namespace util
}  // namespace gfx
