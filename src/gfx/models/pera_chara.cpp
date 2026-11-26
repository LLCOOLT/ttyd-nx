// gfx::models::PeraChara.

#include "gfx/models/pera_chara.h"

#include "gfx/shape.h"

namespace gfx {
namespace models {

static_assert(offsetof(PeraChara, m_Flag) == 0x934, "");
static_assert(offsetof(PeraChara, m_KeepsYFlipBits) == 0x946, "");
static_assert(offsetof(PeraChara, m_ParamIndices) == 0x950, "");
static_assert(sizeof(PeraChara) == 0x970, "");

PeraChara::PeraChara(Manager& manager, SceneObj* scene, const CreateArg& arg) : DefaultObj(manager, scene, arg) {
    m_ParamIndices.resize(m_G3dModel.GetMaterialCount());
    for (s32 i = 0; i < m_G3dModel.GetMaterialCount(); i++) {
        m_ParamIndices[i].resize(PARAM_COUNT, -1);
        nn::g3d::MaterialObj* material = m_G3dModel.GetMaterial(i);
        if (material != nullptr) {
            m_ParamIndices[i][PARAM_YFLIP] = material->FindShaderParamIndex("yflip");
            m_ParamIndices[i][PARAM_WHITE_BACK] = material->FindShaderParamIndex("white_back");
            m_ParamIndices[i][PARAM_RESOLUTION] = material->FindShaderParamIndex("resolution");
            m_ParamIndices[i][PARAM_PARAM_0F] = material->FindShaderParamIndex("param_0f");
        }
    }
    m_FirstCalcFlags[0] = true;
    m_FirstCalcFlags[1] = true;
    m_FirstCalcFlags[2] = true;
    if (!m_KeepsYFlipBits) {
        for (bool& bit : m_YFlipBits) {
            bit = false;
        }
    }
    m_Param0f = -1.0f;
    for (Shape* shape : m_Shapes) {
        shape->m_PlaneReflectionCount = -1;
    }
}

PeraChara::~PeraChara() {}

}  // namespace models
}  // namespace gfx
