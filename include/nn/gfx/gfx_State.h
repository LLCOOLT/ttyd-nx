#pragma once

// nn::gfx pipeline state objects, samplers and buffers from the NintendoSDK (NVN build, statically
// linked into main). Only what the game calls is declared; sizes are inferred from where the game
// keeps them (each Finalize clears the object's last state byte).

#include "nn/gfx/gfx_Variation.h"
#include "types.h"

namespace nn {
namespace gfx {

template <class TTarget>
class TDevice;

template <class TTarget>
class TBlendState {
public:
    // The memory the state's target descriptions were given (0x7100205cf8).
    void* GetMemory();
    void Finalize(TDevice<TTarget>* device);  // 0x7100205f08

private:
    u8 m_Storage[0x28];
};

template <class TTarget>
class TRasterizerState {
public:
    void Finalize(TDevice<TTarget>* device);  // 0x7100205cc4

private:
    u8 m_Storage[0x30];
};

template <class TTarget>
class TViewportScissorState {
public:
    void Finalize(TDevice<TTarget>* device);  // 0x7100206694

private:
    u8 m_Storage[0x48];
};

template <class TTarget>
class TSampler {
public:
    void Finalize(TDevice<TTarget>* device);  // 0x7100204b90

private:
    u8 m_Storage[0x20];
};

template <class TTarget>
class TBuffer {
public:
    void Finalize(TDevice<TTarget>* device);  // 0x71001fe154

    // The SDK keeps the object's state in its first byte; 0 until it is initialized.
    bool IsInitialized() const { return m_State != 0; }

private:
    u8 m_State;
    u8 m_Storage[0x47];
};

typedef TBlendState<DefaultApi> BlendState;
typedef TRasterizerState<DefaultApi> RasterizerState;
typedef TViewportScissorState<DefaultApi> ViewportScissorState;
typedef TSampler<DefaultApi> Sampler;
typedef TBuffer<DefaultApi> Buffer;

namespace util {

// A viewport-scissor state with the storage for `N` viewports (nn::gfx::util, header-only).
template <int N>
class ViewportScissorStateHolder {
public:
    ViewportScissorState& Get() { return m_State; }

private:
    u8 m_Header[8];
    ViewportScissorState m_State;  // 0x08
};

}  // namespace util

}  // namespace gfx
}  // namespace nn
