// wld::base::Srt, a model's scale/rotate/translate order. A unit of its own in main: after the node unit's
// vector throw stub, and Model::Model calls the constructor out of line.

#include "wld/base/srt.h"

#include <string.h>

namespace wld {
namespace base {

// 0x71003c9d08
Srt::Srt() : m_Pos(nullptr), m_Scale(nullptr), m_Rotate1(nullptr), m_Rotate2(nullptr), m_RotateOffset(nullptr), pad_a0() {
    m_WorldMatrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    m_Scale = createSrtOrder_MulScaleVec3(nullptr);
    m_Scale->m_Name = "スケール";
    m_RotateOffset = createSrtOrder_MulTranslateVec3(nullptr);
    m_RotateOffset->m_Name = "回転前のオフセット";
    m_Rotate1 = createSrtOrder_MulRotateVec3(0, nullptr);
    m_Rotate1->m_Name = "回転（１）";
    m_Rotate2 = createSrtOrder_MulRotateVec3(0, nullptr);
    m_Rotate2->m_Name = "回転（２）";
    gfx::SrtOrder* undo = createSrtOrder_MulTranslateVec3Inverse(m_RotateOffset);
    undo->m_Name = "回転後のオフセット戻す";
    m_Pos = createSrtOrder_MulTranslateVec3(nullptr);
    m_Pos->m_Name = "座標";
    memset(pad_a0, 0, sizeof(pad_a0));
}

// 0x71003ca0b4
// 0x71003ca148
Srt::~Srt() {}

}  // namespace base
}  // namespace wld
