#include "RequestSigner.h"

#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")

#include <iomanip>
#include <random>
#include <sstream>

namespace
{
std::string Hex(const unsigned char* data, size_t size)
{
    std::ostringstream stream;
    stream << std::hex << std::setfill('0');
    for (size_t i = 0; i < size; ++i)
    {
        stream << std::setw(2) << static_cast<int>(data[i]);
    }
    return stream.str();
}
}

std::string Sha256Hex(const std::string& body)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    unsigned char output[32]{};
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0)
    {
        return {};
    }
    if (BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) != 0)
    {
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return {};
    }
    NTSTATUS status = BCryptHashData(hash, reinterpret_cast<PUCHAR>(const_cast<char*>(body.data())), static_cast<ULONG>(body.size()), 0);
    if (status != 0)
    {
        BCryptDestroyHash(hash);
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return {};
    }
    status = BCryptFinishHash(hash, output, sizeof(output), 0);
    if (status != 0)
    {
        BCryptDestroyHash(hash);
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return {};
    }
    BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return Hex(output, sizeof(output));
}

std::string HmacSha256Hex(const std::string& secret, const std::string& message)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    unsigned char output[32]{};
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) != 0)
    {
        return {};
    }
    if (BCryptCreateHash(algorithm, &hash, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(secret.data())), static_cast<ULONG>(secret.size()), 0) != 0)
    {
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return {};
    }
    NTSTATUS status = BCryptHashData(hash, reinterpret_cast<PUCHAR>(const_cast<char*>(message.data())), static_cast<ULONG>(message.size()), 0);
    if (status != 0)
    {
        BCryptDestroyHash(hash);
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return {};
    }
    status = BCryptFinishHash(hash, output, sizeof(output), 0);
    if (status != 0)
    {
        BCryptDestroyHash(hash);
        BCryptCloseAlgorithmProvider(algorithm, 0);
        return {};
    }
    BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return Hex(output, sizeof(output));
}

std::string CanonicalProxyString(const std::string& timestamp, const std::string& nonce, const std::string& body_hash)
{
    return "POST\n/api/v1/proxy\n" + timestamp + "\n" + nonce + "\n" + body_hash;
}

std::string GenerateNonce()
{
    std::random_device device;
    std::uniform_int_distribution<int> distribution(0, 255);
    unsigned char bytes[16]{};
    for (auto& byte : bytes)
    {
        byte = static_cast<unsigned char>(distribution(device));
    }
    return Hex(bytes, sizeof(bytes));
}

std::string CurrentUtcTimestamp()
{
    SYSTEMTIME time{};
    GetSystemTime(&time);
    char buffer[32]{};
    sprintf_s(buffer, "%04u-%02u-%02uT%02u:%02u:%02uZ", time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);
    return buffer;
}
