#pragma once

// nn::atk::EffectBase and nn::atk::EffectAux from the NintendoSDK's audio toolkit (statically
// linked into main): the device effects (reverb, delay, ...) and the user (AUX) effects that the
// sound library's back end puts on a bus. Only the parts the game's code uses are declared; the
// virtual functions after the destructor follow the SDK's order as far as the game needs it.

#include <stddef.h>
#include <stdint.h>

namespace nn {
namespace atk {

class EffectBase {
public:
    virtual ~EffectBase();
    virtual bool Initialize();
    virtual void Finalize();
    virtual bool AddEffect(void* config, void* mixer);
    virtual void RemoveEffect(void* config, void* mixer);
    // Whether the effect has finished and can be taken off the bus.
    virtual bool IsRemovable() const;
};

class EffectAux {
public:
    virtual ~EffectAux();

    bool IsRemovable() const;
    bool IsEnabled() const;
    void SetEnabled(bool enabled);
};

}  // namespace atk
}  // namespace nn
