#pragma once

#include <stddef.h>
#include <stdint.h>

struct Bw16Release {
    uint32_t build;
    uint32_t size;
    uint8_t digest[32];
};

// publicKey is the embedded release public key in DER form.
bool verifyBw16Manifest(const uint8_t* data, size_t length,
                        const uint8_t* signature, size_t signatureLength,
                        const uint8_t* publicKey, size_t keyLength,
                        const char* board, uint32_t installedBuild, uint32_t slotCapacity,
                        Bw16Release& release);

// Use a verified release. The reader returns bytes consumed, zero at EOF, or a negative error.
using Bw16Reader = int (*)(void* context, uint8_t* buffer, size_t capacity);
bool verifyBw16Image(const Bw16Release& release, Bw16Reader read, void* context);
