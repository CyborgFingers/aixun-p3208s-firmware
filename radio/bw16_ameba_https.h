#pragma once

#include "bw16_github.h"

struct Bw16TlsTime {
    int year, month, day, hour, minute, second;
};

// Supply authenticated UTC for this update check and a cryptographic RNG.
// The PEM CA bundle and RNG context must outlive the adapter.
class Bw16AmebaHttps final : public Bw16Https {
public:
    using Random = int (*)(void*, unsigned char*, size_t);
    Bw16AmebaHttps(const char* rootCAs, Bw16TlsTime time, Random random, void* randomContext)
        : rootCAs_(rootCAs), time_(time), random_(random), randomContext_(randomContext) {}
    ~Bw16AmebaHttps() { close(); }
    Bw16AmebaHttps(const Bw16AmebaHttps&) = delete;
    Bw16AmebaHttps& operator=(const Bw16AmebaHttps&) = delete;
    bool connect(const char* host) override;
    bool send(const char* request, size_t size) override;
    int receive(uint8_t* buffer, size_t capacity) override;
    void close() override;

private:
    struct Session;
    const char* rootCAs_;
    Bw16TlsTime time_;
    Random random_;
    void* randomContext_;
    Session* session_ = nullptr;
};
