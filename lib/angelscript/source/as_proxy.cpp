// TTYD: added file; see as_proxy.h

#include "as_proxy.h"

namespace as
{

IProxy *g_Proxy;

void SetProxy(IProxy *proxy)
{
	g_Proxy = proxy;
}

}
