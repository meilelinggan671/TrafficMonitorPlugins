#include "RequestSigner.h"

#include <iostream>

int RunRequestSignerTests()
{
    if (Sha256Hex("abc") != "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
    {
        std::wcerr << L"Sha256Hex mismatch\n";
        return 1;
    }

    const std::string signature = HmacSha256Hex("key", "The quick brown fox jumps over the lazy dog");
    if (signature != "f7bc83f430538424b13298e6aa6fb143ef4d59a14946175997479dbc2d1a3cd8")
    {
        std::wcerr << L"HmacSha256Hex mismatch\n";
        return 1;
    }

    const std::string canonical = CanonicalProxyString("2026-07-04T12:00:00Z", "nonce", "hash");
    if (canonical != "POST\n/api/v1/proxy\n2026-07-04T12:00:00Z\nnonce\nhash")
    {
        std::wcerr << L"CanonicalProxyString mismatch\n";
        return 1;
    }

    if (GenerateNonce().empty() || CurrentUtcTimestamp().empty())
    {
        std::wcerr << L"nonce and timestamp should not be empty\n";
        return 1;
    }

    return 0;
}
