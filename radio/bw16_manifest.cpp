#include "bw16_manifest.h"

#ifdef ARDUINO
#include <Arduino.h>
#endif
#include <string.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>

namespace {
struct Cursor {
    const uint8_t* next;
    const uint8_t* end;

    bool take(const char* value) {
        size_t length = strlen(value);
        if (static_cast<size_t>(end - next) < length || memcmp(next, value, length) != 0)
            return false;
        next += length;
        return true;
    }

    bool number(uint32_t& result) {
        if (next == end || *next < '1' || *next > '9')
            return false;
        result = 0;
        while (next != end && *next >= '0' && *next <= '9') {
            uint8_t digit = *next++ - '0';
            if (result > (UINT32_MAX - digit) / 10)
                return false;
            result = result * 10 + digit;
        }
        return true;
    }

    bool sha256(uint8_t (&digest)[32]) {
        for (uint8_t& byte : digest) {
            if (end - next < 2)
                return false;
            int high = hex(*next++);
            int low = hex(*next++);
            if (high < 0 || low < 0)
                return false;
            byte = static_cast<uint8_t>((high << 4) | low);
        }
        return true;
    }

    static int hex(uint8_t character) {
        if (character >= '0' && character <= '9')
            return character - '0';
        if (character >= 'a' && character <= 'f')
            return character - 'a' + 10;
        return -1;
    }
};
}

bool verifyBw16Manifest(const uint8_t* data, size_t length,
                        const uint8_t* signature, size_t signatureLength,
                        const uint8_t* publicKey, size_t keyLength,
                        const char* board, uint32_t installedBuild, uint32_t slotCapacity,
                        Bw16Release& release) {
    release = {};
    if (!data || !signature || !publicKey || !board || !*board || !length || length > 2048 ||
        !signatureLength || signatureLength > 512 || !keyLength)
        return false;

    Bw16Release candidate = {};
    Cursor input = {data, data + length};
    if (!input.take("{\"board\":\"") || !input.take(board) ||
        !input.take("\",\"build\":") || !input.number(candidate.build) ||
        !input.take(",\"image\":\"p3208s-bw16-ota.bin\",\"model\":\"AIXUN_P3208S\",\"schema\":1,\"sha256\":\"") ||
        !input.sha256(candidate.digest) || !input.take("\",\"size\":") ||
        !input.number(candidate.size) || !input.take("}\n") || input.next != input.end ||
        candidate.build <= installedBuild || candidate.size < 64 || candidate.size > slotCapacity)
        return false;

    uint8_t hash[32];
    mbedtls_sha256(data, length, hash, 0);
    mbedtls_pk_context key;
    mbedtls_pk_init(&key);
    bool valid = mbedtls_pk_parse_public_key(&key, publicKey, keyLength) == 0 &&
                 mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256, hash, sizeof(hash),
                                   signature, signatureLength) == 0;
    mbedtls_pk_free(&key);
    if (valid)
        release = candidate;
    return valid;
}

bool verifyBw16Image(const Bw16Release& release, Bw16Reader read, void* context) {
    if (!read || release.size < 64)
        return false;

    mbedtls_sha256_context hash;
    mbedtls_sha256_init(&hash);
    mbedtls_sha256_starts(&hash, 0);
    uint8_t buffer[512];
    uint32_t remaining = release.size;
    while (remaining) {
        size_t requested = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
        int count = read(context, buffer, requested);
        if (count <= 0 || static_cast<size_t>(count) > requested) {
            mbedtls_sha256_free(&hash);
            return false;
        }
        mbedtls_sha256_update(&hash, buffer, count);
        remaining -= count;
    }

    uint8_t digest[32];
    mbedtls_sha256_finish(&hash, digest);
    mbedtls_sha256_free(&hash);
    return read(context, buffer, 1) == 0 && memcmp(digest, release.digest, sizeof(digest)) == 0;
}
