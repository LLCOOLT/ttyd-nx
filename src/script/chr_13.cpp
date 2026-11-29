// The script namespace `chr`: whether a character is on screen.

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
    math::Vec3 eye(view->m_Eye._v);
    math::Vec3 at(view->m_At._v);
    math::Vec3 up(view->m_Up._v);
    math::Vec3 side = (at - eye).Cross(up);
    side.Normalize();
    Chr* chr = handle.operator->();
    f32 width = chr->m_HitWidth + expand_w;
    f32 halfX = width * side.get_x() * 0.5f;
    f32 halfZ = width * side.get_z() * 0.5f;
    const math::Vec3& pos = chr->m_Position;
    f32 top = pos.get_y() + (chr->m_HitHeight + expand_h) * up.get_y() * 1.3f;
    math::Vec3 upper(pos.get_x() + halfX, top, pos.get_z() + halfZ);
    math::Vec3 lower(pos.get_x() - halfX, pos.get_y(), pos.get_z() - halfZ);
    math::Vec3 screenUpper = math::Vec3Static::Zero();
    math::Vec3 screenLower = math::Vec3Static::Zero();
    if (!camera->calcScreenPos(&screenUpper, upper) || !camera->calcScreenPos(&screenLower, lower)) {
        return false;
    }
    f32 minX = std::fmin(screenUpper.get_x(), screenLower.get_x());
    f32 maxX = std::fmax(screenUpper.get_x(), screenLower.get_x());
    f32 minY = std::fmin(screenUpper.get_y(), screenLower.get_y());
    f32 maxY = std::fmax(screenUpper.get_y(), screenLower.get_y());
    bool in = maxX >= -SCREEN_MARGIN && minX <= SCREEN_MARGIN && maxY >= -SCREEN_MARGIN && minY <= SCREEN_MARGIN;
    if (in) {
        as::Context::current()->done();
    }
    return in;
}

static bool IsInScreen(ChrHandle handle) {
    return IsInScreen(handle, 0.0f, 0.0f);
}

static as::RegisterGlobalFunction s_IsInScreen("chr", asFUNCTIONPR(IsInScreen, (ChrHandle, f32, f32), bool), "bool IsInScreen( Handle handle, float expand_w, float expand_h) ");
static as::RegisterGlobalFunction s_IsInScreen2("chr", asFUNCTIONPR(IsInScreen, (ChrHandle), bool), "bool IsInScreen( Handle handle) ");
