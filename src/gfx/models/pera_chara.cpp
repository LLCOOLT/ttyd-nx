// gfx::models::PeraChara.

#include "gfx/models/pera_chara.h"

namespace gfx {
namespace models {

static_assert(offsetof(PeraChara, m_Tables) == 0x950, "");

PeraChara::~PeraChara() {}

}  // namespace models
}  // namespace gfx
