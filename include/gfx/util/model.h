#pragma once

// gfx::util helpers that work on a model's nodes (main has them next to gfx::util::Collect and
// SetSpecialMaskBit, whose names RTTI gives). The names of the others are invented
// (NAME_PROVENANCE.md).

#include <functional>
#include <string>
#include <vector>

#include "gfx/model_obj.h"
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

}  // namespace util
}  // namespace gfx
