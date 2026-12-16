#include "bw16_ameba_https.h"

#include <Arduino.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <new>
#include <string.h>

namespace {
constexpr uint32_t idleTimeout = 15000;
constexpr uint32_t sessionTimeout = 120000;

int compareTime(const Bw16TlsTime& now, const mbedtls_x509_time& certificate) {
    const int current[] = {now.year, now.month, now.day, now.hour, now.minute, now.second};
    const int bound[] = {certificate.year, certificate.mon, certificate.day,
                         certificate.hour, certificate.min, certificate.sec};
    for (unsigned i = 0; i < sizeof(current) / sizeof(current[0]); ++i) {
        if (current[i] != bound[i])
            return current[i] < bound[i] ? -1 : 1;
    }
    return 0;
}

int verifyDates(void* context, mbedtls_x509_crt* certificate, int, uint32_t* flags) {
    const auto& now = *static_cast<const Bw16TlsTime*>(context);
    if (compareTime(now, certificate->valid_from) < 0)
        *flags |= MBEDTLS_X509_BADCERT_FUTURE;
    if (compareTime(now, certificate->valid_to) > 0)
        *flags |= MBEDTLS_X509_BADCERT_EXPIRED;
    return 0;
}
}

struct Bw16AmebaHttps::Session {
    mbedtls_net_context socket;
    mbedtls_ssl_context tls;
    mbedtls_ssl_config configuration;
    mbedtls_x509_crt roots;
    uint32_t opened = millis();

    Session() {
        mbedtls_net_init(&socket);
        mbedtls_ssl_init(&tls);
        mbedtls_ssl_config_init(&configuration);
        mbedtls_x509_crt_init(&roots);
    }
    ~Session() {
        mbedtls_net_free(&socket);
        mbedtls_ssl_free(&tls);
        mbedtls_ssl_config_free(&configuration);
        mbedtls_x509_crt_free(&roots);
    }

    bool retry(int status, uint32_t started) const {
        if (status != MBEDTLS_ERR_SSL_WANT_READ && status != MBEDTLS_ERR_SSL_WANT_WRITE)
            return false;
        delay(1);
        return millis() - started < idleTimeout && millis() - opened < sessionTimeout;
    }
};

bool Bw16AmebaHttps::connect(const char* host) {
    close();
    if (!host || !*host || !rootCAs_ || !*rootCAs_ || !random_ || time_.year < 2020 ||
        time_.month < 1 || time_.month > 12 || time_.day < 1 || time_.day > 31 ||
        time_.hour < 0 || time_.hour > 23 || time_.minute < 0 || time_.minute > 59 ||
        time_.second < 0 || time_.second > 59)
        return false;
    session_ = new (std::nothrow) Session;
    if (!session_)
        return false;
    auto& s = *session_;
    if (mbedtls_x509_crt_parse(&s.roots, reinterpret_cast<const uint8_t*>(rootCAs_),
                               strlen(rootCAs_) + 1) != 0 ||
        mbedtls_ssl_config_defaults(&s.configuration, MBEDTLS_SSL_IS_CLIENT,
                                    MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT) != 0) {
        close();
        return false;
    }
    mbedtls_ssl_conf_min_version(&s.configuration, MBEDTLS_SSL_MAJOR_VERSION_3, MBEDTLS_SSL_MINOR_VERSION_3);
    mbedtls_ssl_conf_authmode(&s.configuration, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&s.configuration, &s.roots, nullptr);
    mbedtls_ssl_conf_verify(&s.configuration, verifyDates, &time_);
    mbedtls_ssl_conf_rng(&s.configuration, random_, randomContext_);
    if (mbedtls_ssl_setup(&s.tls, &s.configuration) != 0 ||
        mbedtls_ssl_set_hostname(&s.tls, host) != 0 ||
        mbedtls_net_connect(&s.socket, host, "443", MBEDTLS_NET_PROTO_TCP) != 0 ||
        mbedtls_net_set_nonblock(&s.socket) != 0) {
        close();
        return false;
    }
    mbedtls_ssl_set_bio(&s.tls, &s.socket, mbedtls_net_send, mbedtls_net_recv, nullptr);
    int status;
    uint32_t started = millis();
    do {
        status = mbedtls_ssl_handshake(&s.tls);
    } while (s.retry(status, started));
    if (status == 0 && mbedtls_ssl_get_verify_result(&s.tls) == 0)
        return true;
    close();
    return false;
}

bool Bw16AmebaHttps::send(const char* request, size_t size) {
    if (!session_)
        return false;
    auto& s = *session_;
    uint32_t started = millis();
    while (size && millis() - s.opened < sessionTimeout) {
        int count = mbedtls_ssl_write(&s.tls, reinterpret_cast<const uint8_t*>(request), size);
        if (count > 0) {
            request += count;
            size -= count;
            started = millis();
        } else if (!s.retry(count, started)) {
            return false;
        }
    }
    return size == 0;
}

int Bw16AmebaHttps::receive(uint8_t* buffer, size_t capacity) {
    if (!session_ || millis() - session_->opened >= sessionTimeout)
        return -1;
    auto& s = *session_;
    uint32_t started = millis();
    int count;
    do {
        count = mbedtls_ssl_read(&s.tls, buffer, capacity);
    } while (s.retry(count, started));
    return count == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY ? 0 : count;
}

void Bw16AmebaHttps::close() {
    delete session_;
    session_ = nullptr;
}
