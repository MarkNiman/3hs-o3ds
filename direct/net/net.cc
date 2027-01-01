// SPDX-License-Identifier: GPL-3.0-only
#include "net.hh"

#ifdef __3DS__
#include <3ds.h>
#include <malloc.h>
#endif
#include <curl/curl.h>
#include <cstdio>

namespace direct {
namespace {
bool ready = false;
#ifdef __3DS__
uint32_t* soc_memory = nullptr;
bool ssl_ready = false;
constexpr unsigned soc_size = 1024 * 1024;
constexpr const char* ca_file = "romfs:/cacert.pem";
#else
// Host-only TLS tests can use a local trust bundle. This path is absent on 3DS.
constexpr const char* ca_file = "romfs/cacert.pem";
#endif

struct Download {
    CURL* handle;
    Target& target;
    std::string& error;
    bool begun = false;
    curl_off_t expected = -1;
    uint64_t received = 0;

    bool begin() {
        if (begun) return true;
        long status = 0;
        if (curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &status) != CURLE_OK ||
            status != 200) {
            char code[48];
            std::snprintf(code, sizeof code, "Expected HTTP 200, got %ld", status);
            error = code;
            return false;
        }
        char* content_type = nullptr;
        if (curl_easy_getinfo(handle, CURLINFO_CONTENT_TYPE, &content_type) == CURLE_OK &&
            content_type && (curl_strnequal(content_type, "text/html", 9) ||
                             curl_strnequal(content_type, "application/xhtml+xml", 21))) {
            error = "Server returned a web page, not a file";
            return false;
        }
        if (curl_easy_getinfo(handle, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &expected) != CURLE_OK) {
            error = "Cannot read response length";
            return false;
        }
        begun = target.begin(expected > 0 ? static_cast<uint64_t>(expected) : 0);
        if (!begun) error = "Destination rejected transfer";
        return begun;
    }
};

int progress(void* userdata, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    auto& d = *static_cast<Download*>(userdata);
    if (!d.error.empty()) return 1;
    if (d.target.progress()) return 0;
    d.error = "Cancelled";
    return 1;
}

size_t receive(char* data, size_t size, size_t items, void* userdata) {
    auto& d = *static_cast<Download*>(userdata);
    const size_t count = size * items;  // curl always supplies size == 1.
    if (!d.error.empty() || !d.begin()) return CURL_WRITEFUNC_ERROR;
    if (d.expected >= 0 && count > static_cast<uint64_t>(d.expected) - d.received) {
        d.error = "Response exceeds declared length";
        return CURL_WRITEFUNC_ERROR;
    }
    if (count && !d.target.write(reinterpret_cast<const unsigned char*>(data), count)) {
        d.error = "Destination write failed";
        return CURL_WRITEFUNC_ERROR;
    }
    d.received += count;
    return count;
}

bool perform(Download& d, const char* url) {
    // Fail closed on unsupported options, especially protocol/TLS restrictions.
    auto option = [&](CURLoption key, auto value) {
        const CURLcode result = curl_easy_setopt(d.handle, key, value);
        if (result == CURLE_OK) return true;
        d.error = std::string("curl setup: ") + curl_easy_strerror(result);
        return false;
    };
    if (!option(CURLOPT_URL, url) ||
        !option(CURLOPT_HTTPGET, 1L) ||
        !option(CURLOPT_PROXY, "") ||
        !option(CURLOPT_DISALLOW_USERNAME_IN_URL, 1L) ||
        !option(CURLOPT_PROTOCOLS_STR, "https") ||
        !option(CURLOPT_REDIR_PROTOCOLS_STR, "https") ||
        !option(CURLOPT_FOLLOWLOCATION, 1L) ||
        !option(CURLOPT_MAXREDIRS, 4L) ||
        !option(CURLOPT_CAINFO, ca_file) ||
        !option(CURLOPT_SSL_VERIFYPEER, 1L) ||
        !option(CURLOPT_SSL_VERIFYHOST, 2L) ||
        !option(CURLOPT_SSLVERSION, static_cast<long>(CURL_SSLVERSION_TLSv1_2)) ||
        !option(CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_1_1)) ||
        !option(CURLOPT_IPRESOLVE, static_cast<long>(CURL_IPRESOLVE_V4)) ||
        !option(CURLOPT_NOSIGNAL, 1L) ||
        !option(CURLOPT_CONNECTTIMEOUT, 20L) ||
        !option(CURLOPT_LOW_SPEED_LIMIT, 1L) ||
        !option(CURLOPT_LOW_SPEED_TIME, 60L) ||
        !option(CURLOPT_BUFFERSIZE, 128L * 1024) ||
        !option(CURLOPT_USERAGENT, "O3DS-Direct/1") ||
        !option(CURLOPT_WRITEFUNCTION, &receive) ||
        !option(CURLOPT_WRITEDATA, &d) ||
        !option(CURLOPT_XFERINFOFUNCTION, &progress) ||
        !option(CURLOPT_XFERINFODATA, &d) ||
        !option(CURLOPT_NOPROGRESS, 0L)) return false;

    const CURLcode result = curl_easy_perform(d.handle);
    if (!d.error.empty()) return false;
    if (result != CURLE_OK) {
        d.error = curl_easy_strerror(result);
        return false;
    }
    if (!d.begin()) return false; // Empty body still needs HTTP status validation.
    if (d.expected >= 0 && d.received != static_cast<uint64_t>(d.expected)) {
        d.error = "Incomplete response";
        return false;
    }
    return true;
}
} // namespace

bool net_init() {
    if (ready) return true;
#ifdef __3DS__
    if (R_FAILED(romfsInit())) return false;
    soc_memory = static_cast<uint32_t*>(memalign(4096, soc_size));
    if (!soc_memory || R_FAILED(socInit(soc_memory, soc_size))) {
        free(soc_memory);
        soc_memory = nullptr;
        romfsExit();
        return false;
    }
    // The 3DS Mbed TLS port delegates its entropy source to the ssl:C service.
    ssl_ready = R_SUCCEEDED(sslcInit(0));
    u8 check[16];
    if (!ssl_ready || R_FAILED(sslcGenerateRandomData(check, sizeof check))) {
        net_exit();
        return false;
    }
#endif
    ready = curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
    if (!ready) net_exit();
    return ready;
}

void net_exit() {
    if (ready) curl_global_cleanup();
    ready = false;
#ifdef __3DS__
    if (ssl_ready) { sslcExit(); ssl_ready = false; }
    if (soc_memory) {
        if (R_SUCCEEDED(socExit())) free(soc_memory);
        soc_memory = nullptr;
        romfsExit();
    }
#endif
}

bool fetch(const std::string& url, Target& target, std::string& error) {
    error.clear();
    if (!ready) {
        error = "Network not initialized";
        return false;
    }
    if (url.compare(0, 8, "https://") != 0 || url.find('\0') != std::string::npos) {
        error = "Expected an HTTPS URL";
        return false;
    }
    CURL* handle = curl_easy_init();
    if (!handle) {
        error = "Cannot allocate transfer";
        return false;
    }
    Download d{handle, target, error};
    bool ok = perform(d, url.c_str());
    curl_easy_cleanup(handle);
    return ok;
}
}
