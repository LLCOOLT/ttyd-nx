// gfx::SceneObjOffscreen.

#include "gfx/scene_obj_offscreen.h"

#include "gfx/param_archive.h"

namespace gfx {

void SceneObjOffscreen::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("offscreen_scene");
    Params& params = m_Params;
    archive.exchange("edgeColor", &params.m_EdgeColor, params.m_EdgeColor);
    archive.exchange("dirLightColor", &params.m_DirLightColor, params.m_DirLightColor);
    archive.exchange("useDetailParam", &params.m_UsesDetailParam, params.m_UsesDetailParam);
    archive.exchange("reflectance", &params.m_Reflectance, params.m_Reflectance);
    archive.exchange("glosiness", &params.m_Glossiness, params.m_Glossiness);
    archive.exchange("enableCustomParam", &params.m_EnablesCustomParam, params.m_EnablesCustomParam);
    archive.exchange("customParamNear", &params.m_CustomParamNear, params.m_CustomParamNear);
    archive.exchange("customParamFar", &params.m_CustomParamFar, params.m_CustomParamFar);
    archive.popPrefix();
    m_AppliedParams = m_Params;
}

}  // namespace gfx
