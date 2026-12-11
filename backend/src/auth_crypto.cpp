#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#include <bcrypt.h>
#else
// Только для тестирования переносимой части на Linux.
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif

#include "auth_internal.h"

using namespace std;

namespace auth_internal {
constexpr int ROUNDS = 600000;

bool randomBytes(Bytes& bytes) {
#ifdef _WIN32
    return BCryptGenRandom(nullptr, bytes.data(), static_cast<ULONG>(bytes.size()),
                           BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
#else
    return RAND_bytes(bytes.data(), static_cast<int>(bytes.size())) == 1;
#endif
}
// PBKDF2 использует соль и 600000 итераций HMAC-SHA256.
bool derive(const string& password, const Bytes& salt, Bytes& hash) {
#ifdef _WIN32
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr,
                                    BCRYPT_ALG_HANDLE_HMAC_FLAG) != 0) {
        return false;
    }
    NTSTATUS result = BCryptDeriveKeyPBKDF2(
        alg, reinterpret_cast<PUCHAR>(const_cast<char*>(password.data())),
        static_cast<ULONG>(password.size()), const_cast<PUCHAR>(salt.data()),
        static_cast<ULONG>(salt.size()), ROUNDS, hash.data(), static_cast<ULONG>(hash.size()), 0);
    BCryptCloseAlgorithmProvider(alg, 0);
    return result == 0;
#else
    return PKCS5_PBKDF2_HMAC(password.data(), static_cast<int>(password.size()), salt.data(),
                             static_cast<int>(salt.size()), ROUNDS, EVP_sha256(),
                             static_cast<int>(hash.size()), hash.data()) == 1;
#endif
}
// Сравниваем все байты хеша, не останавливаясь на первом различии.
bool equal(const Bytes& a, const Bytes& b) {
    unsigned diff = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}
string tokenString(const Bytes& data) {
    const char* hex = "0123456789abcdef";
    string s;
    for (auto b : data) {
        s += hex[b >> 4];
        s += hex[b & 15];
    }
    return s;
}
} // namespace auth_internal
