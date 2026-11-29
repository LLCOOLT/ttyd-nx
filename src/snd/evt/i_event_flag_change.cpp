#include "snd/evt/evt.h"

#include <stddef.h>

#include "snd/fnd/fast_alloc.h"
#include "snd/proxy.h"

namespace snd {
namespace evt {

namespace {

// Gives `pool` storage for `count` objects, every slot free.
template <typename T>
void InitPool(fnd::FastAlloc<T, 0>& pool, u16 count) {
    pool.m_List.Destroy();
    pool.m_List.m_Buffer = static_cast<T*>(Alloc(sizeof(T) * count, ALLOC_ALIGNMENT));
    pool.m_List.m_Indices = static_cast<u16*>(Alloc(sizeof(u16) * count, ALLOC_ALIGNMENT));
    pool.m_List.m_Used = 0;
    pool.m_List.m_Capacity = count;
    for (u32 i = 0; i < count; i++) {
        pool.m_List.m_Indices[i] = i;
    }
    pool.m_Initialized = true;
}

}  // namespace

// 0x710008d50c
// TODO: the pool sizes come from three IProxyMem methods (vtable offsets 0x78, 0x80, 0x88,
// ProxyMemSnd 0x71003c02d0, 0x71003c02d8, 0x71003c02e0) that include/snd/proxy.h does not declare
// yet; the names below are placeholders for them.
Manager::Manager(snd::Manager* owner)
    : m_Owner(owner), m_Events(offsetof(Event, m_Link)), m_Flags(offsetof(EventFlag, m_Link)),
      m_Scripts(offsetof(Script, m_Link)), m_ScriptFuncs(offsetof(ScriptFuncBase, m_Owner)) {
    InitPool(m_EventPool, g_ProxyMem->GetEventCount());
    InitPool(m_FlagPool, g_ProxyMem->GetEventFlagCount());
    InitPool(m_ScriptPool, g_ProxyMem->GetScriptCount());
}

}  // namespace evt
}  // namespace snd
