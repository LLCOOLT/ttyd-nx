#pragma once

// The nn::account imports the game uses to open the user it saves for.

#include <stdint.h>

#include "nn/account/account_Types.h"
#include "nn/nn_Result.h"

namespace nn {
namespace account {

/** An open user, 0x18 bytes. */
struct UserHandle {
    uint64_t _data[3];
};
static_assert(sizeof(UserHandle) == 0x18, "UserHandle layout");

void Initialize();
/** Opens the user the application was started with; false when there is none. */
bool TryOpenPreselectedUser(UserHandle* handle);
Result GetUserId(Uid* uid, const UserHandle& handle);

}  // namespace account
}  // namespace nn
