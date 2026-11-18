// Exercise the production wrapper with the pinned SDK headers and a stand-in
// for its chain verifier. No network or private credentials are involved.
#include <mbedtls/x509_crt.h>
#include <cassert>
#include <cstring>
#include <ctime>
#include "detail/validation.h"

extern "C" decltype(mbedtls_x509_crt_verify_restartable) __wrap_mbedtls_x509_crt_verify_restartable;

namespace {
using Callback = int (*)(void*, mbedtls_x509_crt*, int, uint32_t*);
constexpr mbedtls_x509_time earliest{2000, 1, 1, 0, 0, 0};
constexpr mbedtls_x509_time latest{9999, 12, 31, 23, 59, 59};
mbedtls_x509_crt leaf{}, issuer{};
mbedtls_x509_crt_profile profile{};
time_t currentTime = 1795000000;
uint32_t sdkFlags = 0;
int callbackCalls = 0;
int callbackResult = 0;
bool clearFlags = false;
bool wrapped = true;

int previous(void* context, mbedtls_x509_crt*, int, uint32_t* flags) {
    assert(context == &callbackCalls);
    ++callbackCalls;
    if (clearFlags) *flags = 0;
    return callbackResult;
}

uint32_t verify(const char* hostname, int expectedResult, Callback callback = previous) {
    uint32_t flags = 0;
    const int result = __wrap_mbedtls_x509_crt_verify_restartable(
        &leaf, &issuer, nullptr, &profile, hostname, &flags, callback,
        &callbackCalls, nullptr);
    assert(result == expectedResult);
    return flags;
}
} // namespace

extern "C" time_t time(time_t* output) noexcept {
    if (output) *output = currentTime;
    return currentTime;
}

extern "C" int __real_mbedtls_x509_crt_verify_restartable(
    mbedtls_x509_crt* chain, mbedtls_x509_crt* trust, mbedtls_x509_crl* crl,
    const mbedtls_x509_crt_profile* policy, const char*, uint32_t* flags,
    Callback callback, void* context, mbedtls_x509_crt_restart_ctx* restart) {
    assert(chain == &leaf && trust == &issuer && crl == nullptr && policy == &profile && restart == nullptr);
    if (!wrapped) assert(callback == previous && context == &callbackCalls);
    *flags |= sdkFlags;
    int result = callback ? callback(context, trust, 1, flags) : 0;
    if (!result && callback) result = callback(context, chain, 0, flags);
    if (result) return result;
    return *flags ? MBEDTLS_ERR_X509_CERT_VERIFY_FAILED : 0;
}

int main() {
    char name[] = "radius.example.org";
    assert(eduroam_detail::setRadiusName(name));
    name[0] = 'x'; // The wrapper owns its copy of the runtime target.
    const char* radius = "radius.example.org";
    leaf.valid_from = issuer.valid_from = earliest;
    leaf.valid_to = issuer.valid_to = latest;
    assert(verify(radius, 0) == 0 && callbackCalls == 2);

    leaf.valid_to = earliest;
    assert(verify(radius, MBEDTLS_ERR_X509_CERT_VERIFY_FAILED) == MBEDTLS_X509_BADCERT_EXPIRED);
    leaf.valid_to = latest;
    issuer.valid_from = latest;
    assert(verify(radius, MBEDTLS_ERR_X509_CERT_VERIFY_FAILED) == MBEDTLS_X509_BADCERT_FUTURE);
    sdkFlags = MBEDTLS_X509_BADCERT_NOT_TRUSTED | MBEDTLS_X509_BADCERT_CN_MISMATCH;
    clearFlags = true;
    assert(verify(radius, MBEDTLS_ERR_X509_CERT_VERIFY_FAILED) == (sdkFlags | MBEDTLS_X509_BADCERT_FUTURE));
    clearFlags = false;
    sdkFlags = 0;

    wrapped = false;
    assert(verify("unrelated.example.org", 0) == 0);
    assert(verify(nullptr, 0) == 0);
    wrapped = true;
    callbackResult = MBEDTLS_ERR_X509_FATAL_ERROR;
    verify(radius, callbackResult);
    callbackResult = 0;

    issuer.valid_from = earliest;
    assert(verify(radius, 0, nullptr) == 0);
    currentTime = 0;
    assert(verify(radius, MBEDTLS_ERR_X509_CERT_VERIFY_FAILED) == MBEDTLS_X509_BADCERT_OTHER);
    currentTime = 1795000000;
    tm utc{};
    assert(gmtime_r(&currentTime, &utc));
    leaf.valid_from = leaf.valid_to = {utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday,
                                     utc.tm_hour, utc.tm_min, utc.tm_sec};
    assert(verify(radius, 0) == 0); // Both validity boundaries are inclusive.

    assert(!eduroam_detail::setRadiusName(nullptr));
    assert(!eduroam_detail::setRadiusName(""));
    char tooLong[255];
    std::memset(tooLong, 'a', sizeof(tooLong) - 1);
    tooLong[sizeof(tooLong) - 1] = 0;
    assert(!eduroam_detail::setRadiusName(tooLong));
    assert(verify(radius, 0) == 0); // Invalid updates do not clear the target.

    assert(eduroam_detail::setRadiusName("radius.new.example.org"));
    leaf.valid_to = earliest;
    assert(verify("radius.new.example.org", MBEDTLS_ERR_X509_CERT_VERIFY_FAILED) == MBEDTLS_X509_BADCERT_EXPIRED);
}
