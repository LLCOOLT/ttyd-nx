#pragma once

// gfx::Texture and the render targets built on it (RTTI: gfx::ColorBuffer and gfx::DepthBuffer
// derive from gfx::Texture). Only declared so far; the layouts are not mapped.

#include "types.h"

namespace gfx {

class Texture {
public:
    virtual ~Texture();  // 0x7100253e2c
};

class ColorBuffer : public Texture {
public:
    ~ColorBuffer() override;  // 0x7100915268
    // Destroys the views and the texture (0x71009150cc).
    void finalize();
};

class DepthBuffer : public Texture {
public:
    ~DepthBuffer() override;  // 0x71009156fc
    // Destroys the views and the texture (0x7100915564).
    void finalize();
};

}  // namespace gfx
