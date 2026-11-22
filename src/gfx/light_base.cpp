// gfx::LightBase, the script's handle to a light (see include/gfx/light_base.h). Only the test the
// gfx natives inline is decompiled so far.

#include "gfx/light_base.h"

namespace gfx {

LightBase::LightBase() : m_Light(nullptr) {}

LightBase::LightBase(const LightBase& other) : m_Data(other.m_Data), m_Light(other.m_Light) {}

LightBase::~LightBase() {
    m_Data.reset();
}

bool LightBase::isValid() const {
    std::shared_ptr<LightData> data = m_Data.lock();
    return data != nullptr;
}

}  // namespace gfx
