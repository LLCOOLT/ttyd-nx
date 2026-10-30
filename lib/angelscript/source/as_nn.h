/*
   AngelCode Scripting Library
   Copyright (c) 2003-2017 Andreas Jonsson

   This software is provided 'as-is', without any express or implied
   warranty. In no event will the authors be held liable for any
   damages arising from the use of this software.

   Permission is granted to anyone to use this software for any
   purpose, including commercial applications, and to alter it and
   redistribute it freely, subject to the following restrictions:

   1. The origin of this software must not be misrepresented; you
      must not claim that you wrote the original software. If you use
      this software in a product, an acknowledgment in the product
      documentation would be appreciated but is not required.

   2. Altered source versions must be plainly marked as such, and
      must not be misrepresented as being the original software.

   3. This notice may not be removed or altered from any source
      distribution.

   The original version of this library can be located at:
   http://www.angelcode.com/angelscript/

   Andreas Jonsson
   andreas@angelcode.com
*/


//
// as_nn.h
//
// TTYD: This file is not part of the original library. It declares the
//       NintendoSDK operating system services that the game's build of
//       the library uses for multithreading on Nintendo Switch.
//

#ifndef AS_NN_H
#define AS_NN_H

#include <stdint.h>

namespace nn
{

class Result
{
public:
	bool IsSuccess() const { return value == 0; }
	bool IsFailure() const { return !IsSuccess(); }

	uint32_t value;
};

namespace os
{

struct MutexType
{
	uint64_t storage[4];
};

struct SemaphoreType
{
	uint64_t storage[5];
};

struct TlsSlot
{
	uint32_t innerValue;
};

typedef void (*TlsDestructor)(uintptr_t value);

void InitializeMutex(MutexType *mutex, bool isRecursive, int lockLevel);
void FinalizeMutex(MutexType *mutex);
void LockMutex(MutexType *mutex);
bool TryLockMutex(MutexType *mutex);
void UnlockMutex(MutexType *mutex);

void InitializeSemaphore(SemaphoreType *semaphore, int initialCount, int maxCount);
void FinalizeSemaphore(SemaphoreType *semaphore);
void AcquireSemaphore(SemaphoreType *semaphore);
void ReleaseSemaphore(SemaphoreType *semaphore);
void ReleaseSemaphore(SemaphoreType *semaphore, int count);

Result    AllocateTlsSlot(TlsSlot *outTlsSlot, TlsDestructor destructor);
void      FreeTlsSlot(TlsSlot tlsSlot);
uintptr_t GetTlsValue(TlsSlot tlsSlot);
void      SetTlsValue(TlsSlot tlsSlot, uintptr_t value);

} // namespace os

namespace diag
{
namespace detail
{

__attribute__((noreturn)) void AbortImpl(const ::nn::Result *result);

} // namespace detail
} // namespace diag

} // namespace nn

#define AS_NN_ABORT_UNLESS_RESULT_SUCCESS(expr) \
	{ \
		const ::nn::Result asNnResult = (expr); \
		if( asNnResult.IsFailure() ) \
			::nn::diag::detail::AbortImpl(&asNnResult); \
	}

#endif
