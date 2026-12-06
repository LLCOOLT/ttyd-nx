#pragma once

// wld::cam::RoadPlayModelControl (RTTI names the lambda of OnOff after it): the road camera seen
// as the controller of the hidden play models. Main inlines OnOff into the natives that call it.

#include "wld/cam/road_camera.h"
#include "wld/cam/road_data.h"

namespace wld {
namespace cam {

class RoadPlayModelControl : public RoadCamera {
public:
    // Hides (`on` false) or shows the play models of the curves called `name`.
    void OnOff(const RoadData* data, const char* name, bool on, bool startWith, bool exclusive);
};

}  // namespace cam
}  // namespace wld
