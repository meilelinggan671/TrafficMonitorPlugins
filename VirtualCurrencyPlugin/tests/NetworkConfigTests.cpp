#include "NetworkConfig.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace
{
void WriteBinaryFile(const std::filesystem::path& path, const std::uint8_t* data, size_t size)
{
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
}
}

int RunNetworkConfigTests()
{
    const auto temp_path = std::filesystem::temp_directory_path() / L"VirtualCurrencyPlugin-test.ini";
    std::filesystem::remove(temp_path);

    const NetworkConfig missing = LoadNetworkConfig(temp_path.wstring());
    if (missing.mode != NetworkMode::Direct ||
        missing.refresh_interval_seconds != 5 ||
        missing.log_enabled ||
        missing.log_retention_days != 2 ||
        missing.value_suffix != L"")
    {
        std::wcerr << L"missing config should use default values\n";
        return 1;
    }

    {
        std::wofstream file(temp_path);
        file << L"[network]\n";
        file << L"mode=signed_proxy\n";
        file << L"proxy_base_url=https://example.com\n";
        file << L"key_id=test-key\n";
        file << L"secret=test-secret\n";
        file << L"refresh_interval_seconds=12\n";
        file << L"\n";
        file << L"[log]\n";
        file << L"enabled=true\n";
        file << L"retention_days=9\n";
        file << L"\n";
        file << L"[display]\n";
        file << L"value_suffix=USD\n";
    }

    const NetworkConfig proxy = LoadNetworkConfig(temp_path.wstring());
    if (proxy.mode != NetworkMode::SignedProxy ||
        proxy.proxy_base_url != L"https://example.com" ||
        proxy.key_id != L"test-key" ||
        proxy.secret != L"test-secret" ||
        proxy.refresh_interval_seconds != 12 ||
        !proxy.log_enabled ||
        proxy.log_retention_days != 9 ||
        proxy.value_suffix != L"USD" ||
        !IsSignedProxyConfigValid(proxy))
    {
        std::wcerr << L"signed proxy config parsed incorrectly\n";
        return 1;
    }

    {
        std::wofstream file(temp_path);
        file << L"[network]\n";
        file << L"mode=signed_proxy\n";
        file << L"proxy_base_url=https://example.com/\n";
        file << L"key_id=test-key\n";
        file << L"secret=test-secret\n";
    }

    const NetworkConfig normalized = LoadNetworkConfig(temp_path.wstring());
    if (normalized.proxy_base_url != L"https://example.com" || !IsSignedProxyConfigValid(normalized))
    {
        std::wcerr << L"trailing slash should be normalized for signed proxy base url\n";
        return 1;
    }

    {
        std::wofstream file(temp_path);
        file << L"[network]\n";
        file << L"mode=signed_proxy\n";
        file << L"proxy_base_url=http://example.com\n";
        file << L"key_id=test-key\n";
        file << L"secret=test-secret\n";
    }

    const NetworkConfig invalid = LoadNetworkConfig(temp_path.wstring());
    if (IsSignedProxyConfigValid(invalid))
    {
        std::wcerr << L"http signed proxy config should be invalid\n";
        return 1;
    }

    {
        std::wofstream file(temp_path);
        file << L"[network]\n";
        file << L"refresh_interval_seconds=1\n";
        file << L"\n";
        file << L"[log]\n";
        file << L"enabled=false\n";
        file << L"retention_days=99\n";
    }

    const NetworkConfig clamped = LoadNetworkConfig(temp_path.wstring());
    if (clamped.refresh_interval_seconds != 5 ||
        clamped.log_enabled ||
        clamped.log_retention_days != 30)
    {
        std::wcerr << L"numeric settings should be clamped\n";
        return 1;
    }

    NetworkConfig saved;
    saved.mode = NetworkMode::SignedProxy;
    saved.proxy_base_url = L"https://example.com/";
    saved.key_id = L"test-key";
    saved.secret = L"saved-secret";
    saved.refresh_interval_seconds = 25;
    saved.log_enabled = true;
    saved.log_retention_days = 3;
    saved.value_suffix = L"美元";
    if (!SaveNetworkConfig(temp_path.wstring(), saved))
    {
        std::wcerr << L"SaveNetworkConfig should succeed\n";
        return 1;
    }

    const NetworkConfig saved_reload = LoadNetworkConfig(temp_path.wstring());
    if (saved_reload.mode != NetworkMode::SignedProxy ||
        saved_reload.proxy_base_url != L"https://example.com" ||
        saved_reload.key_id != L"test-key" ||
        saved_reload.secret != L"saved-secret" ||
        saved_reload.refresh_interval_seconds != 25 ||
        !saved_reload.log_enabled ||
        saved_reload.log_retention_days != 3 ||
        saved_reload.value_suffix != L"美元")
    {
        std::wcerr << L"saved config should reload with normalized values\n";
        return 1;
    }

    {
        static constexpr std::uint8_t utf8_bom_ini[] = {
            0xEF, 0xBB, 0xBF,
            '[', 'n', 'e', 't', 'w', 'o', 'r', 'k', ']', '\n',
            'm', 'o', 'd', 'e', '=', 's', 'i', 'g', 'n', 'e', 'd', '_', 'p', 'r', 'o', 'x', 'y', '\n',
            'p', 'r', 'o', 'x', 'y', '_', 'b', 'a', 's', 'e', '_', 'u', 'r', 'l', '=', 'h', 't', 't', 'p', 's', ':', '/', '/', 'p', 'v', 'e', '.', 'm', 'l', 'l', 'g', '.', 't', 'o', 'p', ':', '1', '2', '3', '3', '3', '\n',
            'k', 'e', 'y', '_', 'i', 'd', '=', 'p', 'l', 'u', 'g', 'i', 'n', '\n',
            's', 'e', 'c', 'r', 'e', 't', '=', 't', 'e', 's', 't', '-', 's', 'e', 'c', 'r', 'e', 't', '\n'
        };
        WriteBinaryFile(temp_path, utf8_bom_ini, sizeof(utf8_bom_ini));
    }

    const NetworkConfig utf8_bom = LoadNetworkConfig(temp_path.wstring());
    if (utf8_bom.mode != NetworkMode::SignedProxy || !IsSignedProxyConfigValid(utf8_bom))
    {
        std::wcerr << L"utf8 bom config should parse network section\n";
        return 1;
    }

    {
        static constexpr std::uint8_t utf16le_bom_ini[] = {
            0xFF, 0xFE,
            0x5B, 0x00, 0x6E, 0x00, 0x65, 0x00, 0x74, 0x00, 0x77, 0x00, 0x6F, 0x00, 0x72, 0x00, 0x6B, 0x00, 0x5D, 0x00, 0x0A, 0x00,
            0x6D, 0x00, 0x6F, 0x00, 0x64, 0x00, 0x65, 0x00, 0x3D, 0x00, 0x73, 0x00, 0x69, 0x00, 0x67, 0x00, 0x6E, 0x00, 0x65, 0x00, 0x64, 0x00, 0x5F, 0x00, 0x70, 0x00, 0x72, 0x00, 0x6F, 0x00, 0x78, 0x00, 0x79, 0x00, 0x0A, 0x00,
            0x70, 0x00, 0x72, 0x00, 0x6F, 0x00, 0x78, 0x00, 0x79, 0x00, 0x5F, 0x00, 0x62, 0x00, 0x61, 0x00, 0x73, 0x00, 0x65, 0x00, 0x5F, 0x00, 0x75, 0x00, 0x72, 0x00, 0x6C, 0x00, 0x3D, 0x00, 0x68, 0x00, 0x74, 0x00, 0x74, 0x00, 0x70, 0x00, 0x73, 0x00, 0x3A, 0x00, 0x2F, 0x00, 0x2F, 0x00, 0x70, 0x00, 0x76, 0x00, 0x65, 0x00, 0x2E, 0x00, 0x6D, 0x00, 0x6C, 0x00, 0x6C, 0x00, 0x67, 0x00, 0x2E, 0x00, 0x74, 0x00, 0x6F, 0x00, 0x70, 0x00, 0x3A, 0x00, 0x31, 0x00, 0x32, 0x00, 0x33, 0x00, 0x33, 0x00, 0x33, 0x00, 0x0A, 0x00,
            0x6B, 0x00, 0x65, 0x00, 0x79, 0x00, 0x5F, 0x00, 0x69, 0x00, 0x64, 0x00, 0x3D, 0x00, 0x70, 0x00, 0x6C, 0x00, 0x75, 0x00, 0x67, 0x00, 0x69, 0x00, 0x6E, 0x00, 0x0A, 0x00,
            0x73, 0x00, 0x65, 0x00, 0x63, 0x00, 0x72, 0x00, 0x65, 0x00, 0x74, 0x00, 0x3D, 0x00, 0x74, 0x00, 0x65, 0x00, 0x73, 0x00, 0x74, 0x00, 0x2D, 0x00, 0x73, 0x00, 0x65, 0x00, 0x63, 0x00, 0x72, 0x00, 0x65, 0x00, 0x74, 0x00, 0x0A, 0x00
        };
        WriteBinaryFile(temp_path, utf16le_bom_ini, sizeof(utf16le_bom_ini));
    }

    const NetworkConfig utf16_bom = LoadNetworkConfig(temp_path.wstring());
    if (utf16_bom.mode != NetworkMode::SignedProxy || !IsSignedProxyConfigValid(utf16_bom))
    {
        std::wcerr << L"utf16 bom config should parse network section\n";
        return 1;
    }

    std::filesystem::remove(temp_path);
    return 0;
}
