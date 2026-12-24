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

/** Whether getAs<T> has one shared path for every way of finding nothing. */
// FAKE: the game's getAs for models, scripts and files has it, for the other classes it does not.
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
        // FAKE: keeps the compiler from splitting the shared path.
        FAKE_BARRIER();
    }
    return nullptr;
}

}  // namespace res
}  // namespace wld
