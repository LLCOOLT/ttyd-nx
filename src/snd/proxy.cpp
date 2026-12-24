#include "snd/proxy.h"

namespace snd {

IProxyMem* g_ProxyMem;
IProxy* g_Proxy;

/** Sets where the sound library gets its memory from. */
void SetProxyMem(IProxyMem* proxy) {
    g_ProxyMem = proxy;
}

/** Sets the object through which the sound library asks the game for things. */
void SetProxy(IProxy* proxy) {
    g_Proxy = proxy;
}

}  // namespace snd
