#pragma once

// The C++ ABI's demangler (an import of main). <cxxabi.h> is not in the build's header set, so
// the one declaration fs::Elf needs is repeated here.

#include <stddef.h>

namespace __cxxabiv1 {
extern "C" char* __cxa_demangle(const char* mangledName, char* buffer, size_t* length, int* status);
}  // namespace __cxxabiv1

namespace abi = __cxxabiv1;
