#pragma once

// nn::vi from the NintendoSDK (imported by main): the display and its layer.

#include "nn/nn_Result.h"

namespace nn {
namespace vi {

struct Display;
struct Layer;

void Initialize();
Result OpenDefaultDisplay(Display** outDisplay);
Result CreateLayer(Layer** outLayer, Display* display);

}  // namespace vi
}  // namespace nn
