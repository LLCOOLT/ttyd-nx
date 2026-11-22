#pragma once

// The field's item manager (RTTI wld::fld::item::Manager, a wld::chr::Manager).

#include "types.h"
#include "wld/chr/manager.h"

namespace wld {
namespace fld {
namespace item {

class Manager : public chr::Manager {
public:
    u8 pad_18[0x50 - 0x18];
    s32 m_DropItemMax;           // 0x50 (item::SetItemMax)
    s32 m_DisposItemMax;         // 0x54
    bool m_VanishCount;          // 0x58 (item::SetVanishCountFlag)
    u8 pad_59[0x60 - 0x59];
    bool m_DropDisabled;         // 0x60 (item::DisableDropItem)
    bool m_CommonEventDisabled;  // 0x61 (item::DisableCommonEvent)
};

// The item manager, while a field is loaded (0x7102579ac8).
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace item
}  // namespace fld
}  // namespace wld
