#pragma once

// A character's model, as the character natives reach it: the handle at Chr + 0x7d0 (RTTI
// gfx::Handle<wld::base::Model>) and the model (RTTI wld::base::Model). Neither area is mapped
// yet; these are minimal stand-ins with the members the natives use, to move to include/gfx and
// include/wld/base when those classes are written.

#include <vector>

#include "nn/util/util_Vector.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "types.h"
#include "util/handle.h"

namespace gfx {

// A handle to a graphics object (RTTI gfx::Handle<T>, derived from util::Handle<T>).
template <class T>
class Handle : public util::Handle<T> {
public:
    virtual ~Handle();

    // The object, without testing for an empty handle or slot (as wld::Handle::operator->).
    T* operator->() const {
        u32 index = this->m_Index;
        util::HandleSlot* slots = util::g_HandleSlots[this->m_Type];
        util::HandleSlot& slot = slots[index];
        T* object = reinterpret_cast<T*>(slot.object);
        return slot.serial == this->m_Serial ? object : nullptr;
    }
};

}  // namespace gfx

namespace wld {
namespace base {

// The transform part of a model (RTTI wld::base::Srt, a gfx::Srt). gfx/srt.h cannot be included
// next to the effect library's stand-ins for gfx (eft/detail/gfx.h, which chr.h needs for
// eft::Handle), so the members of gfx::Srt that the natives use are repeated here.
struct ModelSrt {
    // gfx::Srt::setWorldMatrix (0x710024d5d4), which the natives inline.
    void setWorldMatrix(const nn::util::MatrixRowMajor4x3fType& matrix) {
        m_IsDirty = true;
        m_IsMatrixSet = true;
        m_WorldMatrix = matrix;
        m_IsIdentity = isIdentity();
    }

    bool isIdentity() const {
        const float32x4x4_t& m = m_WorldMatrix._m;
        return m.val[0][0] == 1.0f && m.val[0][1] == 0.0f && m.val[0][2] == 0.0f &&
               m.val[1][0] == 0.0f && m.val[1][1] == 1.0f && m.val[1][2] == 0.0f &&
               m.val[2][0] == 0.0f && m.val[2][1] == 0.0f && m.val[2][2] == 1.0f &&
               m.val[3][0] == 0.0f && m.val[3][1] == 0.0f && m.val[3][2] == 0.0f;
    }

    u8 pad_0[0x20];
    nn::util::MatrixRowMajor4x3fType m_WorldMatrix;  // 0x20
    bool m_IsDirty;      // 0x60
    bool m_IsMatrixSet;  // 0x61
    bool m_KeepMatrix;   // 0x62
    bool m_IsIdentity;   // 0x63
    u8 pad_64[0x70 - 0x64];
};

// One of a model's g3d models (the elements of Model::m_Objs; the class is not mapped).
struct ModelUnit {
    nn::g3d::ModelObj* g3d;
};

// A model of the world (RTTI wld::base::Model: gfx::HandlePtr at 0, gfx::UpdateObj at 0x10 and
// wld::base::Srt, a gfx::Srt, at 0x40).
class Model {
public:
    // The g3d model shown now, or null.
    nn::g3d::ModelObj* getCurrentG3d() const { return m_Objs.empty() ? nullptr : m_Objs[m_CurrentObj]->g3d; }

    u8 pad_0[0x40];
    ModelSrt m_Srt;  // 0x40
    u8 pad_b0[0xf8 - 0xb0];
    u32 m_CurrentObj;  // 0xf8
    u8 pad_fc[0x100 - 0xfc];
    std::vector<ModelUnit*> m_Objs;  // 0x100
    bool m_Visible;  // 0x118 (chr::IsShow)
};

}  // namespace base
}  // namespace wld
