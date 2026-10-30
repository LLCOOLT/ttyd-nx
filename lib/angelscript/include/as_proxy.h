// TTYD: added file. The game's build of AngelScript reports some errors through
// an interface that the application implements (as::ProxyAS) and installs with
// as::SetProxy(). The interface and class names come from the game's RTTI; the
// method names describe what as::ProxyAS does in each slot.

#ifndef AS_PROXY_H
#define AS_PROXY_H

namespace as
{

class IProxy
{
public:
	virtual ~IProxy() {}

	virtual void  Lock() = 0;
	virtual void  Unlock() = 0;
	virtual long  GetTick() = 0;
	virtual int   GetMilliSeconds(long tick) = 0;
	virtual int   GetMicroSeconds(long tick) = 0;
	virtual void  Sleep(int milliSeconds) = 0;
	virtual void *GetCurrentContextData() = 0;
	virtual int   GetThreadIndex() = 0;
	virtual void  SetFlags() = 0;
	virtual void  Printf(const char *format, ...) = 0;
};

// The installed proxy
extern IProxy *g_Proxy;

void SetProxy(IProxy *proxy);

}

#endif
