// The script namespace `gra_00`: camera effects of a gra_00 event.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"

// Frames the camera has shaken so far.
static s32 s_YureCount;

/** Waits for `times` frames in all, counted over every call. */
static void CameraYure(const s32 times) {
    if (s_YureCount++ >= times) {
        as::Context::current()->done();
    }
    as::Context::running()->wait();
}

/** Does nothing in this version. */
static void Zoom(math::Vec3& v, math::Vec3& at) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void CamR(const s32 r) {
    as::Context::current()->done();
}

/** The script API of namespace `gra_00`. */
static as::RegisterGlobalFunction s_CameraYure("gra_00", asFUNCTION(CameraYure), "void CameraYure(const int times)");
static as::RegisterGlobalFunction s_Zoom("gra_00", asFUNCTION(Zoom), "void Zoom(math::Vec3& v, math::Vec3& at)");
static as::RegisterGlobalFunction s_CamR("gra_00", asFUNCTION(CamR), "void CamR(const int r)");
