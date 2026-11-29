#pragma once

// AES-256-GCM and random bytes from the NintendoSDK's nn::crypto. The two GCM functions are
// linked into main (0x710093b9f0, 0x710093bc80); the random bytes are an import.

#include <stddef.h>

namespace nn {
namespace crypto {

// Encrypts or decrypts `srcSize` bytes of `src` into `dst` and gives the tag in `mac`; the size
// written.
size_t EncryptAes256Gcm(void* dst, size_t dstSize, void* mac, size_t macSize, const void* key, size_t keySize,
                        const void* iv, size_t ivSize, const void* src, size_t srcSize, const void* aad,
                        size_t aadSize);
size_t DecryptAes256Gcm(void* dst, size_t dstSize, void* mac, size_t macSize, const void* key, size_t keySize,
                        const void* iv, size_t ivSize, const void* src, size_t srcSize, const void* aad,
                        size_t aadSize);

void GenerateCryptographicallyRandomBytes(void* buffer, size_t size);

}  // namespace crypto
}  // namespace nn
