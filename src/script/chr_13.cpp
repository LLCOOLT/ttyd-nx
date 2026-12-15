// The script namespace `chr`: whether a character is on screen.

#include <algorithm>
#include <cmath>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "gfx/cam/viewproj.h"
#include "gfx/camera.h"
#include "math/vector.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

#define HIDDEN __attribute__((visibility("hidden")))

// The screen extent the test allows past the edges (-1 to 1 across the screen).
static const f32 SCREEN_MARGIN = 1.05f;

// Whether the character's hit box, grown by `expand_w` and `expand_h`, shows on
// the 3D camera. The box is taken across the view: from its foot on one side to above its head
// on the other.
// 0x71005d87e0
bool IsInScreen(ChrHandle handle, f32 expand_w, f32 expand_h) {
    gfx::Camera* camera = ::g_Wld->m_GfxObj->getCamera3d();
    const gfx::cam::View* view = camera->m_View;
    math::Vec3 up(view->m_Up._v);
    math::Vec3 side = (math::Vec3(view->m_At._v) - math::Vec3(view->m_Eye._v)).Cross(up);
    side.Normalize();
    Chr* chr = handle.operator->();
    f32 width = chr->m_HitWidth + expand_w;
    f32 halfX = width * side.get_x() * 0.5f;
    f32 halfZ = width * side.get_z() * 0.5f;
    const math::Vec3& pos = chr->m_Position;
    f32 top = pos.get_y() + (chr->m_HitHeight + expand_h) * up.get_y() * 1.3f;
    math::Vec3 upper(pos.get_x() + halfX, top, pos.get_z() + halfZ);
    math::Vec3 lower(pos.get_x() - halfX, pos.get_y(), pos.get_z() - halfZ);
    math::Vec3 screenUpper(0.0f, 0.0f, 0.0f);
    math::Vec3 screenLower(0.0f, 0.0f, 0.0f);
    if (!camera->calcScreenPos(&screenUpper, upper) || !camera->calcScreenPos(&screenLower, lower)) {
        return false;
    }
    f32 upperY = screenUpper.get_y();
    f32 lowerY = screenLower.get_y();
    auto [minY, maxY] = std::minmax(lowerY, upperY);
    bool upperRight = screenLower.get_x() < screenUpper.get_x();
    f32 minX = upperRight ? screenLower.get_x() : screenUpper.get_x();
    f32 maxX = upperRight ? screenUpper.get_x() : screenLower.get_x();
    // The y bounds taken as values (main reads them out of the pair before the x tests).
    f32 hiY = maxY, loY = minY;
    bool out = (maxX < -SCREEN_MARGIN) | (minX > SCREEN_MARGIN);
    // Each y test joins as its own select (main keeps the earlier result as the first operand).
    out = out ? true : hiY < -SCREEN_MARGIN;
    out = out ? true : loY > SCREEN_MARGIN;
    if (!out) {
        as::Context::current()->done();
    }
    return !out;
}

static bool IsInScreen(ChrHandle handle) {
    return IsInScreen(handle, 0.0f, 0.0f);
}

static as::RegisterGlobalFunction s_IsInScreen("chr", asFUNCTIONPR(IsInScreen, (ChrHandle, f32, f32), bool), "bool IsInScreen( Handle handle, float expand_w, float expand_h) ");
static as::RegisterGlobalFunction s_IsInScreen2("chr", asFUNCTIONPR(IsInScreen, (ChrHandle), bool), "bool IsInScreen( Handle handle) ");
