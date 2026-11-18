// Arduino-ESP32 3.3.12's ESP32 mbedTLS omits MBEDTLS_HAVE_TIME_DATE.
// This link wrapper adds dates without replacing the SDK's chain/name checks.
#include "validation.h"
#include <mbedtls/x509_crt.h>
#include <cstring>
#include <ctime>
#include <tuple>

#if defined(ARDUINO_ARCH_ESP32)
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>
#else
#include <mutex>
#endif

namespace {
char radiusName[254]{};
#if defined(ARDUINO_ARCH_ESP32)
portMUX_TYPE radiusLock = portMUX_INITIALIZER_UNLOCKED;
struct Lock {
    Lock() { portENTER_CRITICAL(&radiusLock); }
    ~Lock() { portEXIT_CRITICAL(&radiusLock); }
};
#else
std::mutex radiusLock;
using Lock = std::lock_guard<std::mutex>;
#endif

bool matchesRadius(const char* hostname) {
    if (!hostname) return false;
#if defined(ARDUINO_ARCH_ESP32)
    Lock lock;
#else
    Lock lock(radiusLock);
#endif
    return radiusName[0] && std::strcmp(hostname, radiusName) == 0;
}

using VerifyCallback = int (*)(void*, mbedtls_x509_crt*, int, uint32_t*);
struct DateCheck {
    VerifyCallback previous;
    void* previousContext;
    mbedtls_x509_time now;
};

auto dateFields(const mbedtls_x509_time& value) {
    return std::tie(value.year, value.mon, value.day, value.hour, value.min, value.sec);
}

int verifyDates(void* context, mbedtls_x509_crt* cert, int depth, uint32_t* flags) {
    const auto& check = *static_cast<DateCheck*>(context);
    const uint32_t inheritedFlags = *flags;
    if (check.previous) {
        const int result = check.previous(check.previousContext, cert, depth, flags);
        *flags |= inheritedFlags;
        if (result != 0) return result;
    }
    if (check.now.year == 0) {
        *flags |= MBEDTLS_X509_BADCERT_OTHER;
    } else {
        if (dateFields(check.now) < dateFields(cert->valid_from)) *flags |= MBEDTLS_X509_BADCERT_FUTURE;
        if (dateFields(check.now) > dateFields(cert->valid_to)) *flags |= MBEDTLS_X509_BADCERT_EXPIRED;
    }
    return 0;
}
} // namespace

bool eduroam_detail::setRadiusName(const char* name) {
    if (!name || !*name || strnlen(name, sizeof(radiusName)) >= sizeof(radiusName)) return false;
#if defined(ARDUINO_ARCH_ESP32)
    Lock lock;
#else
    Lock lock(radiusLock);
#endif
    std::strcpy(radiusName, name);
    return true;
}

extern "C" decltype(mbedtls_x509_crt_verify_restartable) __real_mbedtls_x509_crt_verify_restartable;
extern "C" decltype(mbedtls_x509_crt_verify_restartable) __wrap_mbedtls_x509_crt_verify_restartable;

extern "C" int __wrap_mbedtls_x509_crt_verify_restartable(
    mbedtls_x509_crt* chain, mbedtls_x509_crt* trusted, mbedtls_x509_crl* crl,
    const mbedtls_x509_crt_profile* profile, const char* hostname, uint32_t* flags,
    VerifyCallback callback, void* context, mbedtls_x509_crt_restart_ctx* restart) {
    if (!matchesRadius(hostname)) {
        return __real_mbedtls_x509_crt_verify_restartable(chain, trusted, crl, profile, hostname,
                                                         flags, callback, context, restart);
    }
    DateCheck check{callback, context, {}};
    const time_t current = std::time(nullptr);
    struct tm utc{};
    if (current >= eduroam_detail::minimumTime && gmtime_r(&current, &utc)) {
        check.now = {utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec};
    }
    return __real_mbedtls_x509_crt_verify_restartable(chain, trusted, crl, profile, hostname,
                                                     flags, verifyDates, &check, restart);
}
