#include "fade/fade.h"

namespace fade {

bool FadeStandard::exec() {
    if (m_IsWaiting != 0) {
        return true;
    }
    if (!isEnd()) {
        return true;
    }
    if (g_Manager->m_Fades[m_Channel] != nullptr) {
        g_Manager->m_Fades[m_Channel] = nullptr;
    }
    return false;
}

bool FadeStandard::isEnd() {
    FadeSub* sub = m_Sub;
    if (sub == nullptr || sys::proc::g_Manager->find(m_SubName.c_str()) == nullptr ||
        !sub->IsLinked()) {
        return true;
    }
    return sub->isEnd();
}

FadeSub* FadeStandard::getSub() {
    return sys::proc::g_Manager->find(m_SubName.c_str()) != nullptr ? m_Sub : nullptr;
}

f32 FadeStandard::getTime() {
    if (isEnd()) {
        return 0.0f;
    }
    return m_Sub->getTime();
}

void FadeStandard::skip() {
    if (isEnd()) {
        return;
    }
    m_Sub->skip();
    sys::proc::g_Manager->kill(m_Sub, false, false);
    sys::proc::g_Manager->release(m_Sub);
}

bool FadeStandard::isSkipping() {
    if (isEnd()) {
        return false;
    }
    return m_Sub->skip();
}

void FadeStandard::setCenter(const f32* center) { m_Sub->setCenter(center); }

bool FadeSubColor::isEnd() { return m_IsEnd; }

void* FadeSubColor::getParam() { return m_Color; }

void* FadeSubColor::getParam2() { return nullptr; }

const char* FadeSubColor::getName() { return m_Param->name; }

f32 FadeSubColor::getTime() { return m_TimeMs / (1000.0f / 60.0f); }

void FadeSubColor::finish() { m_IsEnd = true; }

bool FadeSubColor::skip() { return false; }

void FadeSubColor::setCenter(const f32* center) {}

void FadeSubColor::kill() {
    if (m_Obj != nullptr) {
        m_Obj->m_Flags |= 1;
    } else {
        m_IsKilled = true;
    }
}

bool FadeSubModel::isEnd() { return m_IsEnd; }

void* FadeSubModel::getParam() { return m_Param; }

void* FadeSubModel::getParam2() { return m_Param2; }

const char* FadeSubModel::getName() { return m_Name->name; }

void FadeSubModel::finish() { m_IsEnd = true; }

bool FadeSubModel::skip() {
    if (m_State == 0) {
        return false;
    }
    if (m_State == 1 && m_IsSkipped) {
        return false;
    }
    return true;
}

void FadeSubModel::kill() {
    if (m_Model != nullptr) {
        m_Model->m_Flags |= 1;
    } else {
        m_IsKilled = true;
    }
}

}  // namespace fade
