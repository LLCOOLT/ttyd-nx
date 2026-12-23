#pragma once

// wld::res::ResHandle::getAs: the handle's resource when it is a T, found by walking the type
// tree from the resource's own node. Instantiated in res_light.cpp and res_script.cpp.

#include "fake.h"
#include "wld/res/res.h"

namespace wld {
namespace res {

class ResModel;
class ResScript;
class ResFile;

// FAKE: main's getAs<ResModel/ResScript/ResFile> send every null case to one `mov x19, xzr` block,
// the others let the slot's null test branch straight to the return. An empty asm in the shared
// not-found path gives the first.
template <class T>
struct GetAsSharedNull {
    static const bool value = false;
};
template <>
struct GetAsSharedNull<ResModel> {
    static const bool value = true;
};
template <>
struct GetAsSharedNull<ResScript> {
    static const bool value = true;
};
template <>
struct GetAsSharedNull<ResFile> {
    static const bool value = true;
};

template <class T>
T* ResHandle::getAs() const {
    Res* res = get();
    if (res != nullptr && res->getType()->isKindOf(GetResType<T>())) {
        return static_cast<T*>(res);
    }
    if (GetAsSharedNull<T>::value) {
        // FAKE: an empty asm, so that the code before and after it is not merged or moved.
        FAKE_BARRIER();
    }
    return nullptr;
}

}  // namespace res
}  // namespace wld
