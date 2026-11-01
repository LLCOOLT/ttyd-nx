// The script namespace `gra_00`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace gra_00_native {
HIDDEN void CameraYure();
HIDDEN void Zoom();
HIDDEN void CamR();
}  // namespace gra_00_native

using namespace gra_00_native;


// The script API of namespace `gra_00`.
static as::RegisterGlobalFunction s_CameraYure("gra_00", asFUNCTION(CameraYure), "void CameraYure(const int times)");
static as::RegisterGlobalFunction s_Zoom("gra_00", asFUNCTION(Zoom), "void Zoom(math::Vec3& v, math::Vec3& at)");
static as::RegisterGlobalFunction s_CamR("gra_00", asFUNCTION(CamR), "void CamR(const int r)");
