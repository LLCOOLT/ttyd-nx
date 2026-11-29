// wld::chr::Tail: the tail a character trails (Vivian's in a battle and on the field).

#include "wld/chr/chr.h"

namespace wld {
namespace chr {

// 0x7100943984
void Tail::update() {
    // TODO: the whole body (7448 bytes). It picks the model of the character ("VVA",
    // "VVA_Back", "VVA_E", or Mario's "MJR"/"MRR" when he wears it), reads its body locators
    // ("Lct_Body%d_Jnt"), and moves `points` after them; hasPosY keeps the points at posY and
    // hasFixPos holds them at fixPos, and nothing moves unless `enabled`.
}

}  // namespace chr
}  // namespace wld
