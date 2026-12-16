#include "bw16_github.h"

#include <new>
#include <stdio.h>
#include <string.h>

namespace {
constexpr char repo[] = "/CyborgFingers/aixun-p3208s-firmware/releases/";
constexpr char github[] = "github.com";
constexpr char assetHost[] = "release-assets.githubusercontent.com";
constexpr char legacyAssetHost[] = "objects.githubusercontent.com";

bool prefix(const char* text, const char* start) {
    return strncmp(text, start, strlen(start)) == 0;
}

bool headerIs(const char* text, const char* lower) {
    while (*text && *lower) {
        char ch = *text++;
        if (ch >= 'A' && ch <= 'Z')
            ch += 'a' - 'A';
        if (ch != *lower++)
            return false;
    }
    return *text == *lower;
}

bool decimal(const char* text, uint32_t& size) {
    if (!*text)
        return false;
    size = 0;
    for (; *text; ++text) {
        if (*text < '0' || *text > '9' || size > (UINT32_MAX - (*text - '0')) / 10)
            return false;
        size = size * 10 + (*text - '0');
    }
    return true;
}

struct Download {
    explicit Download(Bw16Https& connection) : https(connection) {}
    ~Download() { https.close(); }

    int open(const char* asset, uint32_t limit) {
        const char* host = github;
        int length = snprintf(path, sizeof(path), "%slatest/download/%s", repo, asset);
        if (length < 0 || static_cast<size_t>(length) >= sizeof(path))
            return 0;
        for (unsigned attempt = 0; attempt < 5; ++attempt) {
            https.close();
            length = snprintf(buffer, sizeof(buffer),
                              "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: P3208S-BW16/1\r\n"
                              "Accept: application/octet-stream\r\nAccept-Encoding: identity\r\n"
                              "Connection: close\r\n\r\n", path, host);
            if (length < 0 || static_cast<size_t>(length) >= sizeof(buffer) ||
                !https.connect(host) || !https.send(buffer, length))
                return 0;
            int status = response();
            if (status == 200)
                return haveLength && remaining <= limit && offset <= used && used - offset <= remaining ? 200 : 0;
            if (status == 404)
                return 404;
            if (status != 301 && status != 302 && status != 303 && status != 307 && status != 308)
                return 0;
            if (!location || !redirect(host, asset))
                return 0;
        }
        return 0;
    }

    int read(uint8_t* output, size_t capacity) {
        if (!remaining)
            return 0;
        if (capacity > remaining)
            capacity = remaining;
        if (offset != used) {
            if (capacity > used - offset)
                capacity = used - offset;
            memcpy(output, buffer + offset, capacity);
            offset += capacity;
            remaining -= capacity;
            return static_cast<int>(capacity);
        }
        int count = https.receive(output, capacity);
        if (count <= 0 || static_cast<size_t>(count) > capacity)
            return -1;
        remaining -= count;
        return count;
    }

    bool asset(const char* name, uint8_t* out, size_t capacity, size_t& size) {
        if (open(name, capacity) != 200)
            return false;
        return take(out, size);
    }

    bool take(uint8_t* out, size_t& size) {
        size = remaining;
        for (size_t readSize = 0; readSize < size;) {
            int count = read(out + readSize, size - readSize);
            if (count <= 0)
                return false;
            readSize += count;
        }
        return size != 0;
    }

    Bw16Https& https;
    uint32_t remaining = 0;
private:
    char path[3072];
    char buffer[8192];
    size_t used = 0;
    size_t offset = 0;
    bool haveLength = false;
    char* location = nullptr;

    bool redirect(const char*& host, const char* asset) {
        const char* target = location;
        if (prefix(target, "https://")) {
            target += sizeof("https://") - 1;
            const char* slash = strchr(target, '/');
            if (!slash)
                return false;
            size_t count = slash - target;
            const char* allowed[] = {github, assetHost, legacyAssetHost};
            host = nullptr;
            for (const char* name : allowed) {
                if (count == strlen(name) && memcmp(target, name, count) == 0)
                    host = name;
            }
            if (!host)
                return false;
            target = slash;
        } else if (*target != '/') {
            return false;
        }
        size_t size = strlen(target);
        if (size < 2 || size >= sizeof(path) || target[1] == '/')
            return false;
        for (const char* ch = target; *ch; ++ch) {
            if (static_cast<unsigned char>(*ch) < 33 || static_cast<unsigned char>(*ch) > 126 ||
                *ch == '\\' || *ch == '#')
                return false;
        }
        if (host == github) {
            constexpr char download[] = "download/";
            const char* last = strrchr(target, '/');
            if (!prefix(target, repo) || !prefix(target + strlen(repo), download) ||
                strcmp(last + 1, asset) != 0)
                return false;
            const char* tag = target + strlen(repo) + sizeof(download) - 1;
            if (tag >= last || *tag == '.')
                return false;
            for (const char* ch = tag; ch != last; ++ch) {
                if (!((*ch >= 'a' && *ch <= 'z') || (*ch >= 'A' && *ch <= 'Z') ||
                      (*ch >= '0' && *ch <= '9') || *ch == '.' || *ch == '-' || *ch == '_'))
                    return false;
            }
        }
        memcpy(path, target, size + 1);
        return true;
    }

    int response() {
        used = offset = remaining = 0;
        location = nullptr;
        haveLength = false;
        char* end = nullptr;
        while (!end) {
            size_t capacity = sizeof(buffer) - used - 1;
            if (!capacity)
                return 0;
            int count = https.receive(reinterpret_cast<uint8_t*>(buffer) + used, capacity);
            if (count <= 0 || static_cast<size_t>(count) > capacity)
                return 0;
            used += count;
            buffer[used] = '\0';
            end = strstr(buffer, "\r\n\r\n");
        }
        offset = end + 4 - buffer;
        if ((!prefix(buffer, "HTTP/1.1 ") && !prefix(buffer, "HTTP/1.0 ")) || end - buffer < 12 ||
            (buffer[12] != ' ' && buffer[12] != '\r'))
            return 0;
        int status = 0;
        for (unsigned i = 9; i < 12; ++i) {
            if (buffer[i] < '0' || buffer[i] > '9')
                return 0;
            status = status * 10 + buffer[i] - '0';
        }
        bool supportedBody = true;
        for (char* line = strstr(buffer, "\r\n") + 2; line <= end;) {
            char* next = strstr(line, "\r\n");
            if (!next || next == line)
                return 0;
            *next = '\0';
            char* value = strchr(line, ':');
            if (!value || value == line || *line == ' ' || *line == '\t')
                return 0;
            *value++ = '\0';
            while (*value == ' ' || *value == '\t')
                ++value;
            if (headerIs(line, "location")) {
                if (location)
                    return 0;
                location = value;
            } else if (headerIs(line, "content-length")) {
                if (haveLength || !decimal(value, remaining))
                    return 0;
                haveLength = true;
            } else if (headerIs(line, "transfer-encoding") ||
                       (headerIs(line, "content-encoding") && !headerIs(value, "identity"))) {
                supportedBody = false;
            }
            line = next + 2;
        }
        return status == 200 && !supportedBody ? 0 : status;
    }
};

struct Transfer {
    Transfer(Bw16Https& https, Bw16Staging& sink) : download(https), storage(sink) {}
    Download download;
    Bw16Staging& storage;
    uint8_t manifest[2048];
    uint8_t signature[512];

    static int read(void* context, uint8_t* bytes, size_t capacity) {
        auto& transfer = *static_cast<Transfer*>(context);
        int count = transfer.download.read(bytes, capacity);
        if (count > 0 && !transfer.storage.append(bytes, count))
            return -1;
        return count;
    }

    static int readStored(void* context, uint8_t* bytes, size_t capacity) {
        return static_cast<Bw16Staging*>(context)->read(bytes, capacity);
    }
};
}

Bw16Download downloadBw16Release(Bw16Https& https, Bw16Staging& storage,
                                 const uint8_t* key, size_t keyLength, const char* board,
                                 uint32_t installedBuild, uint32_t slotCapacity,
                                 Bw16Release& release) {
    release = {};
    if (!key || !keyLength || !board || !*board || slotCapacity < 64)
        return Bw16Download::rejected;
    auto* transfer = new (std::nothrow) Transfer(https, storage);
    if (!transfer)
        return Bw16Download::failed;
    size_t manifestSize = 0;
    size_t signatureSize;
    Bw16Release candidate = {};
    Bw16Download result = Bw16Download::failed;
    int status = transfer->download.open("p3208s-bw16-manifest.json", sizeof(transfer->manifest));
    if (status == 404) {
        result = Bw16Download::unavailable;
    } else if (status == 200) {
        if (transfer->download.take(transfer->manifest, manifestSize) &&
            transfer->download.asset("p3208s-bw16-manifest.sig", transfer->signature,
                                     sizeof(transfer->signature), signatureSize)) {
            if (!verifyBw16Manifest(transfer->manifest, manifestSize, transfer->signature, signatureSize,
                                    key, keyLength, board, installedBuild, slotCapacity, candidate)) {
                result = Bw16Download::rejected;
            } else if (transfer->download.open("p3208s-bw16-ota.bin", candidate.size) == 200 &&
                       transfer->download.remaining == candidate.size) {
                if (storage.begin(candidate.size) && verifyBw16Image(candidate, Transfer::read, transfer) &&
                    storage.rewindForVerification() && verifyBw16Image(candidate, Transfer::readStored, &storage) &&
                    storage.commit()) {
                    release = candidate;
                    result = Bw16Download::staged;
                } else {
                    storage.discard();
                }
            }
        }
    }
    delete transfer;
    return result;
}
