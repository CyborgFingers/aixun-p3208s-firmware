#pragma once

#include "bw16_manifest.h"

class Bw16Https {
public:
    // Each connection must authenticate the hostname and certificate chain.
    virtual bool connect(const char* host) = 0;
    virtual bool send(const char* request, size_t size) = 0;
    // Return bytes read, 0 on clean EOF, or a negative value on failure.
    virtual int receive(uint8_t* buffer, size_t capacity) = 0;
    virtual void close() = 0;
protected:
    ~Bw16Https() = default;
};

class Bw16Staging {
public:
    // Use scratch storage that cannot boot. commit seals the download only.
    virtual bool begin(uint32_t size) = 0;
    virtual bool append(const uint8_t* data, size_t size) = 0;
    // Flush pending writes and start an independent read from the stored bytes.
    virtual bool rewindForVerification() = 0;
    virtual int read(uint8_t* buffer, size_t capacity) = 0;
    virtual bool commit() = 0;
    virtual void discard() = 0;
protected:
    ~Bw16Staging() = default;
};

enum class Bw16Download { staged, unavailable, rejected, failed };

Bw16Download downloadBw16Release(Bw16Https& https, Bw16Staging& storage,
                                 const uint8_t* key, size_t keyLength, const char* board,
                                 uint32_t installedBuild, uint32_t slotCapacity,
                                 Bw16Release& release);
