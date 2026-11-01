#pragma once

// snd::Env, snd::EnvBGM and snd::Wind: environment sounds placed in groups of elements with
// positions, each kind kept in its own pools. Only the parts decompiled so far are declared.

#include "types.h"

namespace snd {

class Env {
public:
    class Group;
    class Element;
    class Pos;

    virtual ~Env();
};

class EnvBGM {
public:
    class Group;
    class Element;
    class Pos;

    virtual ~EnvBGM();
};

class Wind {
public:
    class Group;
    class Element;
    class Pos;

    virtual ~Wind();
};

}  // namespace snd
