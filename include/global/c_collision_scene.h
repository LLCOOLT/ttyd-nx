#pragma once

// The collision scene of a map (global-namespace classes from RTTI: CCollisionScene and the
// CCollisionSceneWiiU that reads the Wii U collision format). Not mapped yet.

#include "types.h"

class CCollisionScene {
public:
    virtual ~CCollisionScene();  // 0x710021c044
};

class CCollisionSceneWiiU : public CCollisionScene {
public:
    virtual ~CCollisionSceneWiiU();  // 0x710021da50

    // Reads the scene from the collision file (0x710021cbe4).
    void Load(const void* data);
};
