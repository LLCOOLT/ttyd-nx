// gfx::post::Dof, gfx::post::EventDof.

#include "gfx/post/dof.h"

#include "gfx/param_archive.h"

namespace gfx {
namespace post {

void Dof::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_NearStart = 0.0f;
        m_NearEnd = 10.0f;
        m_FarStart = 100.0f;
        m_FarEnd = 1000.0f;
        m_BlurSize = 4.0f;
        m_OnlyFarOptimization = false;
    }
    archive.pushPrefix("dof");
    if (exchangeVisible(archive)) {
        archive.exchange("nearStart", &m_NearStart, m_NearStart);
        archive.exchange("nearEnd", &m_NearEnd, m_NearEnd);
        archive.exchange("farStart", &m_FarStart, m_FarStart);
        archive.exchange("farEnd", &m_FarEnd, m_FarEnd);
        archive.exchange("blurSize", &m_BlurSize, m_BlurSize);
        archive.exchange("onlyFarOptimization", &m_OnlyFarOptimization, m_OnlyFarOptimization);
    }
    archive.popPrefix();
}

void EventDof::exchangeParams(ParamArchive& archive) {}

}  // namespace post
}  // namespace gfx
