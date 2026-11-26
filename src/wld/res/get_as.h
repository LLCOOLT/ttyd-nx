#pragma once

// wld::res::ResHandle::getAs: the handle's resource when it is a T, found by walking the type
// tree from the resource's own node. Instantiated in res_light.cpp and res_script.cpp.

#include "wld/res/res.h"

namespace wld {
namespace res {

template <class T>
T* ResHandle::getAs() const {
    Res* res = get();
    if (res == nullptr) {
        return nullptr;
    }
    return res->getType()->isKindOf(GetResType<T>()) ? static_cast<T*>(res) : nullptr;
}

}  // namespace res
}  // namespace wld
