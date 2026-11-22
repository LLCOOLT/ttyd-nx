// gfx::Renderer, which keeps the render objects in the order of their draw priorities.

#include <algorithm>
#include <cstring>
#include <functional>
#include <memory>

#include "gfx/light_base.h"
#include "gfx/manager.h"
#include "gfx/render_obj.h"
#include "nn/util/util_StringUtil.h"

namespace gfx {

namespace {

// FAKE: hands the compare lambda back through a deduced return type, so that clang numbers it
// while the file is parsed: main numbers both sorts' lambdas ($_0, $_1) before add's deleter
// ($_2), as for element::MakeCompare.
template <class F>
auto MakeCompare(F&& compare) {
    return static_cast<F&&>(compare);
}

}  // namespace

void Renderer::_addImpl(RenderObj* obj, const char* name, s32 priority) {
    Entry entry(name, priority, obj, [](RenderObj* obj) {
        if (obj->destroy()) {
            delete obj;
        }
    });
    nn::util::Strlcpy(obj->m_Name, name, sizeof(obj->m_Name));
    m_Entries.push_back(std::move(entry));
    std::stable_sort(m_Entries.begin(), m_Entries.end(), MakeCompare([](const Entry& a, const Entry& b) {
                         return a.m_Priority < b.m_Priority;
                     }));
}

RenderObj* Renderer::findObj(const char* name) {
    std::vector<Entry>::iterator it = m_Entries.begin();
    std::vector<Entry>::iterator end = m_Entries.end();
    for (; it != end; ++it) {
        if (strcmp(it->m_Name, name) == 0) {
            break;
        }
    }
    if (it == end) {
        return nullptr;
    }
    return it->m_Obj.get();
}

void Renderer::setDrawPriority(const char* name, s32 priority) {
    std::vector<Entry>::iterator it = m_Entries.begin();
    std::vector<Entry>::iterator end = m_Entries.end();
    for (; it != end; ++it) {
        if (strcmp(it->m_Name, name) == 0) {
            break;
        }
    }
    if (it == end) {
        return;
    }
    it->m_Priority = priority;
    std::stable_sort(m_Entries.begin(), m_Entries.end(), MakeCompare([](const Entry& a, const Entry& b) {
                         return a.m_Priority < b.m_Priority;
                     }));
}

DirectionalLight::~DirectionalLight() {}

AmbientLight::~AmbientLight() {}

}  // namespace gfx
