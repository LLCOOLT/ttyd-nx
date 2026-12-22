#pragma once

// Functions on parts of a wld::chr::Chr that main has only inlined in Chr's own functions.

namespace wld {
namespace chr {

class Chr;
class Footprints;
struct EmotionBalloon;
struct Tail;

// The tail of `chr` (wld/chr/tail.cpp).
Tail* CreateTail(Chr* chr);
// The footprints of `chr` (wld/chr/footprints.cpp).
Footprints* CreateFootprints(Chr* chr);
// Counts the balloon's time and kills its effect once it is up (wld/chr/pera_calculator_have_back_model.cpp).
void UpdateEmotionBalloon(EmotionBalloon* balloon);

}  // namespace chr
}  // namespace wld
