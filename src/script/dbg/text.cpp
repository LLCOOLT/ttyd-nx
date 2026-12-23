// The script namespace `dbg::text`: debug text on screen. The release build draws none.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/format.h"
#include "script/game.h"
#include "util/color.h"

namespace dbg {
namespace text {

// Script constants (registered by address).
const s32 AlignLeft = 1;
const s32 AlignRight = 2;
const s32 AlignHCenter = 4;
const s32 AlignTop = 32;
const s32 AlignBottom = 64;
const s32 AlignVCenter = 128;

/**
 * The process that draws the debug text (StartGame starts it as "as::dbg::text::Main"). It does nothing in
 * the release build.
 */
void Main() {}

}  // namespace text
}  // namespace dbg

/** Puts a debug text together, but shows nothing in this version. */
static void Show(f32 x, f32 y, s32 frame, const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9) {
    FormatArgs(s_FormatSpec, s_Format, s_FormatArgs, fmt, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9);
    as::Context::current()->done();
}

/** Puts a debug text together, but shows nothing in this version. */
static void Show(math::Vec3& pos, s32 frame, const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9) {
    FormatArgs(s_FormatSpec, s_Format, s_FormatArgs, fmt, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9);
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void Begin() {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void End() {
    as::Context::current()->done();
}

/** Puts a debug text together, for AddText. */
static void FormatText(const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9) {
    FormatArgs(s_FormatSpec, s_Format, s_FormatArgs, fmt, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9);
}

/** Puts a debug text together, but shows nothing in this version. */
static void AddText(const as::string& fmt, as::string p0, as::string p1, as::string p2, as::string p3, as::string p4, as::string p5, as::string p6, as::string p7, as::string p8, as::string p9) {
    FormatText(fmt, p0, p1, p2, p3, p4, p5, p6, p7, p8, p9);
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetPos(f32 x, f32 y) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetPos(const math::Vec3& pos) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetAlign(s32 flags) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetTextColor(util::Color4f col) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetTextScale(f32 x, f32 y) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetBGColor(util::Color4f col) {
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void SetFrame(u32 frame) {
    as::Context::current()->done();
}

/** The script API. */
static as::RegisterNamespace s_Namespace("dbg::text");
static as::RegisterGlobalProperty s_AlignLeft("dbg::text", "const as_s32 AlignLeft", &dbg::text::AlignLeft);
static as::RegisterGlobalProperty s_AlignRight("dbg::text", "const as_s32 AlignRight", &dbg::text::AlignRight);
static as::RegisterGlobalProperty s_AlignHCenter("dbg::text", "const as_s32 AlignHCenter", &dbg::text::AlignHCenter);
static as::RegisterGlobalProperty s_AlignTop("dbg::text", "const as_s32 AlignTop", &dbg::text::AlignTop);
static as::RegisterGlobalProperty s_AlignBottom("dbg::text", "const as_s32 AlignBottom", &dbg::text::AlignBottom);
static as::RegisterGlobalProperty s_AlignVCenter("dbg::text", "const as_s32 AlignVCenter", &dbg::text::AlignVCenter);
static as::RegisterGlobalFunction s_Show("dbg::text", asFUNCTIONPR(Show, (f32, f32, s32, const as::string&, as::string, as::string, as::string, as::string, as::string, as::string, as::string, as::string, as::string, as::string), void), "void Show(float x, float y, int frame, const ::string& fmt, ::string p0=\"0\",::string p1=\"0\",::string p2=\"0\",::string p3=\"0\",::string p4=\"0\",::string p5=\"0\",::string p6=\"0\",::string p7=\"0\",::string p8=\"0\",::string p9=\"0\")");
static as::RegisterGlobalFunction s_Show2("dbg::text", asFUNCTIONPR(Show, (math::Vec3&, s32, const as::string&, as::string, as::string, as::string, as::string, as::string, as::string, as::string, as::string, as::string, as::string), void), "void Show(math::Vec3& pos, int frame, const ::string& fmt, ::string p0=\"0\",::string p1=\"0\",::string p2=\"0\",::string p3=\"0\",::string p4=\"0\",::string p5=\"0\",::string p6=\"0\",::string p7=\"0\",::string p8=\"0\",::string p9=\"0\")");
static as::RegisterGlobalFunction s_Begin("dbg::text", asFUNCTION(Begin), "void Begin()");
static as::RegisterGlobalFunction s_End("dbg::text", asFUNCTION(End), "void End()");
static as::RegisterGlobalFunction s_AddText("dbg::text", asFUNCTION(AddText), "void AddText(const ::string& fmt, ::string p0=\"0\",::string p1=\"0\",::string p2=\"0\",::string p3=\"0\",::string p4=\"0\",::string p5=\"0\",::string p6=\"0\",::string p7=\"0\",::string p8=\"0\",::string p9=\"0\")");
static as::RegisterGlobalFunction s_SetPos("dbg::text", asFUNCTIONPR(SetPos, (f32, f32), void), "void SetPos(as_f32 x, as_f32 y)");
static as::RegisterGlobalFunction s_SetPos2("dbg::text", asFUNCTIONPR(SetPos, (const math::Vec3&), void), "void SetPos(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetAlign("dbg::text", asFUNCTION(SetAlign), "void SetAlign(int flags)");
static as::RegisterGlobalFunction s_SetTextColor("dbg::text", asFUNCTION(SetTextColor), "void SetTextColor(util::Color4f col)");
static as::RegisterGlobalFunction s_SetTextScale("dbg::text", asFUNCTION(SetTextScale), "void SetTextScale(as_f32 x, as_f32 y)");
static as::RegisterGlobalFunction s_SetBGColor("dbg::text", asFUNCTION(SetBGColor), "void SetBGColor(util::Color4f col)");
static as::RegisterGlobalFunction s_SetFrame("dbg::text", asFUNCTION(SetFrame), "void SetFrame(as_u32 frame)");
