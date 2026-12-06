// The base of the field's item types (wld::fld::item::Action): the slots the types share.

#include "collision/hit/shape_obj_manager.h"
#include "wld/fld/data.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/item.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace item {

// The bit of Chr::m_StatusFlags setupStatus sets on every field item.
const u32 ITEM_STATUS_FIELD_ITEM = 0x8000000;
// The bit of Chr::m_StatusFlags set for an item whose model gives it no collision box.
const u32 ITEM_STATUS_NO_HIT_BOX = 0x2000;

// 0x7100557648
void Action::setupModel(Item* item) {
    const data::ModelData* model = data::FindModelItem(item->m_Data->model);
    item->m_Weight = static_cast<f32>(model->m_Weight);
    item->m_HitCorrect = model->m_HitCorrect;
    f32 width = model->m_HitWidth;
    f32 height = model->m_HitHeight;
    f32 depth = model->m_HitDepth;
    item->m_HitHeight = height;
    item->m_HitWidth = width;
    item->m_HitDepth = depth;
    item->refreshHitShape();
    if (width * height == 0.0f) {
        item->m_StatusFlags |= ITEM_STATUS_NO_HIT_BOX;
    } else {
        item->m_StatusFlags &= ~ITEM_STATUS_NO_HIT_BOX;
    }
    item->m_HitOffsetPos = math::Vec3(model->m_HitOffset.x, model->m_HitOffset.y, model->m_HitOffset.z);
    item->m_HitShapeKind = model->m_HitObjType;
    // The shape controller of the kind (none for -1) builds the shape.
    collision::hit::ShapeObjManager* shapes = g_Wld->m_ShapeObjManager;
    item->m_HitObject = reinterpret_cast<chr::HitObject*>(
        item->m_HitShapeKind != -1 ? shapes->m_Ctrls[static_cast<u32>(item->m_HitShapeKind)]
                                   : shapes->m_NoShapeCtrl);
    item->m_HitObject->setupShape(item->m_HitShape, item);
    item->refreshHitShape();
    item->m_RenderWidth = model->m_RenderWidth;
    item->m_RenderHeight = model->m_RenderHeight;
    item->m_RenderDepth = model->m_RenderDepth;
}

// 0x7100557750
void Action::setupStatus(Item* item) {
    item->m_StatusFlags |= ITEM_STATUS_FIELD_ITEM;
}

// 0x7100557760
void Action::onSetup(Item* item) {}

// 0x7100557764
void Action::onUpdate(Item* item) {}

// 0x7100557768
bool Action::onGet(Item* item) {
    return false;
}

// 0x7100557770
bool Action::isHeld(const ItemData* data) {
    return false;
}

// 0x7100557778
void Action::playGetSE(const ItemData* data, bool got, s32 arg2, s32 arg3) {}

// 0x710055777c
bool Action::hasGetEvent(const ItemData* data) {
    return false;
}

}  // namespace item
}  // namespace fld
}  // namespace wld
