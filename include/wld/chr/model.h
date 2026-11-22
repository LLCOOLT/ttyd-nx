#pragma once

// A character's model, as the character natives reach it: the handle at Chr + 0x7d0 (RTTI
// gfx::Handle<wld::base::Model>) and the model (RTTI wld::base::Model). wld::base is not mapped
// yet; Model is a minimal stand-in with the members the natives use, to move to
// include/wld/base when that class is written.

#include <functional>
#include <vector>

#include "gfx/handle.h"
#include "gfx/models/default_obj.h"
#include "gfx/srt.h"
#include "nn/util/util_Vector.h"
#include "types.h"
#include "util/handle.h"

namespace wld {
namespace base {

// One of a model's render objects (the elements of Model::m_Objs; the class is not mapped).
struct ModelUnit {
    gfx::models::DefaultObj* obj;
};

// A model of the world (RTTI wld::base::Model: gfx::HandlePtr at 0, gfx::UpdateObj at 0x10 and
// wld::base::Srt, a gfx::Srt, at 0x40).
class Model : public gfx::HandlePtr {
public:
    // The render object shown now, or null.
    gfx::models::DefaultObj* getCurrentObj() const { return m_Objs.empty() ? nullptr : m_Objs[m_CurrentObj]->obj; }

    // Replaces the texture `base` of the render object shown now by `sub` (0x710026d6b8).
    void replaceTexture(const char* base, const char* sub) { getObj()->replaceTexture(base, sub); }
    // The render object shown now, without testing for none.
    gfx::models::DefaultObj* getObj() const {
        ModelUnit* const* objs = m_Objs.data();
        return objs[m_CurrentObj]->obj;
    }

    u8 pad_10[0x40 - 0x10];
    // The transform (RTTI wld::base::Srt, a gfx::Srt).
    gfx::Srt m_Srt;  // 0x40
    u8 pad_c0[0xf8 - 0xc0];
    u32 m_CurrentObj;  // 0xf8
    u8 pad_fc[0x100 - 0xfc];
    std::vector<ModelUnit*> m_Objs;  // 0x100
    bool m_Visible;  // 0x118 (chr::IsShow)
};

}  // namespace base
}  // namespace wld
