#pragma once

// The base of the field's character managers (RTTI wld::chr::Manager; the player, NPC, partner,
// item and map object managers derive from it). Only what the natives use is mapped.

#include <list>

#include "nn/util/util_IntrusiveList.h"
#include "types.h"
#include "wld/chr/chr.h"

namespace wld {
namespace chr {

class Manager {
public:
    virtual ~Manager();

    // The manager's characters that are set up and not being removed (0x7100420840).
    std::list<Chr*> getChrList();

    // The manager's characters, linked through their node at Chr + 0x10.
    nn::util::IntrusiveList<Chr, nn::util::IntrusiveListBaseNodeTraits<Chr>> m_ChrList;  // 0x8
};

}  // namespace chr
}  // namespace wld
