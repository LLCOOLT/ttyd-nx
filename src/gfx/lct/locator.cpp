// gfx::lct::Locator and gfx::lct::Manager.

#include "gfx/lct/locator.h"

namespace gfx {
namespace lct {

Locator::~Locator() {}

Manager::WorldCallback::~WorldCallback() {}

Locator* Manager::find(const char* name) {
    s32 boneIndex = FindBoneIndex(m_Skeleton, name);
    if (boneIndex < 0) {
        return nullptr;
    }
    return add(boneIndex);
}

void Manager::WorldCallback::Exec(nn::g3d::CalculateWorldCallbackArg& arg,
                                  nn::g3d::WorldMtxManip& manip) {
    Locator* locator = m_Manager->findLocator(arg.GetBoneIndex());
    if (locator != nullptr && locator->m_IsEnabled) {
        if (locator->m_SetsWorldMatrix) {
            *manip.EditMtx() = locator->m_WorldMatrix;
        } else if (locator->m_SetsTranslation || locator->m_AddsTranslation) {
            if (locator->m_SetsTranslation) {
                manip.EditMtx()->_m.val[3] = locator->m_WorldMatrix._m.val[3];
            } else if (locator->m_AddsTranslation) {
                float32x4x4_t translate = nn::util::MatrixRowMajor4x3f::ConstantZero._m;
                translate.val[3] = locator->m_WorldMatrix._m.val[3];
                nn::util::MatrixRowMajor4x3fType* out = manip.EditMtx();
                out->_m = nn::util::neon::MatrixAdd(translate, manip.EditMtx()->_m);
            }
        }
    }
    arg.SetCallbackBoneIndex(arg.GetBoneIndex() + 1);
}

}  // namespace lct
}  // namespace gfx
