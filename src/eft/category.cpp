#include "eft/manager.h"

namespace eft {

void Category::clear() {
    while (!m_Effects.empty()) {
        g_Manager->killEffect(&m_Effects.front());
    }
    while (!m_Emitters.empty()) {
        Emitter& emitter = m_Emitters.front();
        g_Manager->m_Categories[emitter.m_Category]->m_Emitters.erase(emitter);
        delete &emitter;
    }
}

Category::~Category() { clear(); }

}  // namespace eft
