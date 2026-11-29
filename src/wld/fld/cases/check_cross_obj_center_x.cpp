// The check of the cases cases::EntryCrossObjCenterX sets up: wld::fld::cases::Check_CrossObjCenterX
// (a character crosses the centre plane of a hit object's box along its X axis).

#include <string>

#include "collision/object/obj_root.h"
#include "script/game.h"
#include "wld/fld/cases/check_hit.h"
#include "wld/fld/gmap/gmap.h"

namespace wld {
namespace fld {
namespace cases {

// Which side of the centre plane of the box `locator` names the character of `point` is on:
// true on the negative side of the box's X axis. The box is the map's OBB of that name, or else
// the OBB shape of that name of the field map's object (whose bounds are then marked changed).
static bool IsOnNegativeSide(const std::string& locator, const collision::hit::RelayPoint* point) {
    // TODO: 0x71008b7270-0x71008b7ac4 (about 2 KB of vector code): the scene's CBShapeData OBBs
    // (CountObbs, GetObb) are searched for `locator`; failing that, gmap::Manager::getGmap's
    // collision object (+0xaf0) is searched with ObjRoot::FindShape and a shape of kind
    // SHAPE_KIND_OBB is taken (its owner's m_Changed is set). The box's corners are built from
    // its half extents and matrix, and the side is the sign of the cross product of the box's X
    // edge and the character's offset from the centre.
    (void)locator;
    (void)point;
    return false;
}

// True from the frame the touching character is first seen on the other side of the centre
// until the case has run; the sides are remembered while the touch lasts.
// 0x71008b7088
bool Check_CrossObjCenterX::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    collision::hit::RelayPoint* point = _isHit(obj, chr);
    if (point == nullptr || (ContactStayMask(obj, point) & ~point->m_Flags) != 0) {
        param->m_Left = false;
        param->m_Right = false;
        param->m_Side = 0;
        return false;
    }
    KeepContactChr(obj, point);
    std::string locator(obj->m_Locate);
    bool negative = IsOnNegativeSide(locator, point);
    if (param->m_Left && param->m_Right == !negative) {
        param->m_Side = 1;
    }
    param->m_Left = true;
    param->m_Right = negative;
    return param->m_Side != 0;
}

// 0x71008b7b5c
void Check_CrossObjCenterX::run(Obj* obj, chr::Chr* chr) {
    obj->m_Param.get<Param>()->m_Side = 0;
    ObjCheck::run(obj, chr);
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
