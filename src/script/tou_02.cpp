// The script namespace `tou_02`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace tou_02_native {
HIDDEN void evt_ext_entry();
}  // namespace tou_02_native

using namespace tou_02_native;

namespace tou_02 {

// The fans that have finished. Hidden: the fans' update, not decompiled yet, is in this file in
// main (0x710260a480).
extern __attribute__((visibility("hidden"))) s32 g_EndCount;

// The range the fans stand in (0x710260a490 to 0x710260a49c). Hidden: set by the fans' set-up, not
// decompiled yet.
extern __attribute__((visibility("hidden"))) f32 g_FanMinX;
extern __attribute__((visibility("hidden"))) f32 g_FanMaxX;
extern __attribute__((visibility("hidden"))) f32 g_FanMinZ;
extern __attribute__((visibility("hidden"))) f32 g_FanMaxZ;

}  // namespace tou_02

static void evt_ext_init() {
    tou_02::g_EndCount = 0;
    as::Context::current()->done();
}

static s32 evt_end_count() {
    as::Context::current()->done();
    return tou_02::g_EndCount;
}

static void get_fan_pos_range(f32& min_x, f32& max_x, f32& min_z, f32& max_z) {
    min_x = tou_02::g_FanMinX;
    max_x = tou_02::g_FanMaxX;
    min_z = tou_02::g_FanMinZ;
    max_z = tou_02::g_FanMaxZ;
    as::Context::current()->done();
}


// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(0.0f, 0.0f, -14.5f);

// The script API of namespace `tou_02`.
static as::RegisterGlobalFunction s_evt_ext_init("tou_02", asFUNCTION(evt_ext_init), "void evt_ext_init()");
static as::RegisterGlobalFunction s_evt_ext_entry("tou_02", asFUNCTION(evt_ext_entry), "void evt_ext_entry(int pose_num, int flag)");
static as::RegisterGlobalFunction s_evt_end_count("tou_02", asFUNCTION(evt_end_count), "as_s32 evt_end_count()");
static as::RegisterGlobalFunction s_get_fan_pos_range("tou_02", asFUNCTION(get_fan_pos_range), "void get_fan_pos_range(as_f32& min_x, as_f32& max_x, as_f32& min_z, as_f32& max_z)");
