#pragma once

// wld::cam::RoadPlayModelControl: the part of the road camera that hides and shows the play models. The names
// are the game's.

#include "wld/cam/road_camera.h"
#include "wld/cam/road_data.h"

namespace wld {
namespace cam {

/** A road camera, for hiding and showing the play models of its road. */
class RoadPlayModelControl : public RoadCamera {
public:
    /**
     * Shows (`on`) or hides the play models of `data` that RoadData::forEachPlayModel picks for `name`; with
     * `exclusive` the others are set the other way round.
     */
    void OnOff(const RoadData* data, const char* name, bool on, bool startWith, bool exclusive);
};

}  // namespace cam
}  // namespace wld
