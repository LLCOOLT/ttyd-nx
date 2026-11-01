#include "snd/proxy.h"

namespace snd {

IProxyMem* g_ProxyMem;
IProxy* g_Proxy;

void SetProxyMem(IProxyMem* proxy) { g_ProxyMem = proxy; }

void SetProxy(IProxy* proxy) { g_Proxy = proxy; }

}  // namespace snd
