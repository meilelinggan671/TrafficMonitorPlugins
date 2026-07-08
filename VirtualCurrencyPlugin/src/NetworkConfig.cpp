#include "NetworkConfig.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cwctype>
#include <fstream>
#include <sstream>
#include <vector>

namespace
{
std::wstring Trim(std::wstring value)
{
    const auto first = std::find_if_not(value.begin(), value.end(), [](wchar_t ch) { return std::iswspace(ch) != 0; });
    const auto last = std::find_if_not(value.rbegin(), value.rend(), [](wchar_t ch) { return std::iswspace(ch) != 0; }).base();
    if (first >= last)
    {
        return L"";
    }

    return std::wstring(first, last);
}

bool StartsWith(const std::wstring& value, const wchar_t* prefix)
{
    const size_t prefix_length = wcslen(prefix);
    return value.size() >= prefix_length && value.compare(0, prefix_length, prefix) == 0;
}

std::wstring NormalizeProxyBaseUrl(std::wstring value)
{
    while (value.size() > 8 && !value.empty() && value.back() == L'/')
    {
        value.pop_back();
    }
    return value;
}

int ClampInt(int value, int min_value, int max_value)
{
    return std::max(min_value, std::min(max_value, value));
}

int ParseIntOrDefault(const std::wstring& value, int default_value)
{
    try
    {
        size_t parsed = 0;
        const int result = std::stoi(value, &parsed, 10);
        if (parsed != value.size())
        {
            return default_value;
        }
        return result;
    }
    catch (...)
    {
        return default_value;
    }
}

bool ParseBool(const std::wstring& value)
{
    std::wstring normalized = value;
    std::transform(normalized.begin(), normalized.end(), normalized.begin(), [](wchar_t ch) {
        return static_cast<wchar_t>(std::towlower(ch));
    });
    return normalized == L"true" || normalized == L"1" || normalized == L"yes" || normalized == L"on";
}

std::wstring ReadConfigText(const std::wstring& ini_path)
{
    std::ifstream file(ini_path, std::ios::binary);
    if (!file)
    {
        return {};
    }

    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (bytes.empty())
    {
        return {};
    }

    if (bytes.size() >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE)
    {
        std::wstring result;
        result.reserve((bytes.size() - 2) / 2);
        for (size_t i = 2; i + 1 < bytes.size(); i += 2)
        {
            const wchar_t ch = static_cast<wchar_t>(static_cast<unsigned short>(bytes[i]) |
                                                    (static_cast<unsigned short>(bytes[i + 1]) << 8));
            result.push_back(ch);
        }
        return result;
    }

    if (bytes.size() >= 2 && bytes[0] == 0xFE && bytes[1] == 0xFF)
    {
        std::wstring result;
        result.reserve((bytes.size() - 2) / 2);
        for (size_t i = 2; i + 1 < bytes.size(); i += 2)
        {
            const wchar_t ch = static_cast<wchar_t>((static_cast<unsigned short>(bytes[i]) << 8) |
                                                    static_cast<unsigned short>(bytes[i + 1]));
            result.push_back(ch);
        }
        return result;
    }

    size_t offset = 0;
    if (bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF)
    {
        offset = 3;
    }

    const int wide_size = MultiByteToWideChar(
        CP_UTF8,
        0,
        reinterpret_cast<const char*>(bytes.data() + offset),
        static_cast<int>(bytes.size() - offset),
        nullptr,
        0);
    if (wide_size <= 0)
    {
        return {};
    }

    std::wstring result(static_cast<size_t>(wide_size), L'\0');
    MultiByteToWideChar(
        CP_UTF8,
        0,
        reinterpret_cast<const char*>(bytes.data() + offset),
        static_cast<int>(bytes.size() - offset),
        result.data(),
        wide_size);
    return result;
}

bool WriteUtf8TextFile(const std::wstring& path, const std::wstring& text)
{
    const int utf8_size = WideCharToMultiByte(
        CP_UTF8,
        0,
        text.c_str(),
        static_cast<int>(text.size()),
        nullptr,
        0,
        nullptr,
        nullptr);
    if (utf8_size <= 0)
    {
        return false;
    }

    std::string utf8(static_cast<size_t>(utf8_size), '\0');
    WideCharToMultiByte(
        CP_UTF8,
        0,
        text.c_str(),
        static_cast<int>(text.size()),
        utf8.data(),
        utf8_size,
        nullptr,
        nullptr);

    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file)
    {
        return false;
    }

    file.write(utf8.data(), static_cast<std::streamsize>(utf8.size()));
    return file.good();
}

bool IsHttpsProxyBaseUrl(const std::wstring& value)
{
    if (!StartsWith(value, L"https://"))
    {
        return false;
    }

    const std::wstring host_part = value.substr(8);
    if (host_part.empty())
    {
        return false;
    }

    return host_part.find(L'/') == std::wstring::npos &&
           host_part.find(L'?') == std::wstring::npos &&
           host_part.find(L'#') == std::wstring::npos;
}
}

NetworkConfig LoadNetworkConfig(const std::wstring& ini_path)
{
    NetworkConfig config;
    std::wistringstream file(ReadConfigText(ini_path));

    enum class Section
    {
        None,
        Network,
        Log,
        Display
    };

    Section section = Section::None;
    std::wstring line;
    while (std::getline(file, line))
    {
        line = Trim(line);
        if (line.empty() || line[0] == L';' || line[0] == L'#')
        {
            continue;
        }

        if (line.front() == L'[' && line.back() == L']')
        {
            const std::wstring section_name = Trim(line.substr(1, line.size() - 2));
            if (section_name == L"network")
            {
                section = Section::Network;
            }
            else if (section_name == L"log")
            {
                section = Section::Log;
            }
            else if (section_name == L"display")
            {
                section = Section::Display;
            }
            else
            {
                section = Section::None;
            }
            continue;
        }

        if (section == Section::None)
        {
            continue;
        }

        const auto equals = line.find(L'=');
        if (equals == std::wstring::npos)
        {
            continue;
        }

        const std::wstring key = Trim(line.substr(0, equals));
        const std::wstring value = Trim(line.substr(equals + 1));
        if (section == Section::Network && key == L"mode")
        {
            config.mode = value == L"signed_proxy" ? NetworkMode::SignedProxy : NetworkMode::Direct;
        }
        else if (section == Section::Network && key == L"proxy_base_url")
        {
            config.proxy_base_url = NormalizeProxyBaseUrl(value);
        }
        else if (section == Section::Network && key == L"key_id")
        {
            config.key_id = value;
        }
        else if (section == Section::Network && key == L"secret")
        {
            config.secret = value;
        }
        else if (section == Section::Network && key == L"refresh_interval_seconds")
        {
            config.refresh_interval_seconds = ClampInt(ParseIntOrDefault(value, 5), 5, 300);
        }
        else if (section == Section::Log && key == L"enabled")
        {
            config.log_enabled = ParseBool(value);
        }
        else if (section == Section::Log && key == L"retention_days")
        {
            config.log_retention_days = ClampInt(ParseIntOrDefault(value, 2), 1, 30);
        }
        else if (section == Section::Display && key == L"value_suffix")
        {
            config.value_suffix = value;
        }
    }

    return config;
}

bool SaveNetworkConfig(const std::wstring& ini_path, const NetworkConfig& config)
{
    NetworkConfig normalized = config;
    normalized.proxy_base_url = NormalizeProxyBaseUrl(normalized.proxy_base_url);
    normalized.refresh_interval_seconds = ClampInt(normalized.refresh_interval_seconds, 5, 300);
    normalized.log_retention_days = ClampInt(normalized.log_retention_days, 1, 30);

    std::wostringstream text;
    text << L"[network]\n";
    text << L"mode=" << (normalized.mode == NetworkMode::SignedProxy ? L"signed_proxy" : L"direct") << L"\n";
    text << L"proxy_base_url=" << normalized.proxy_base_url << L"\n";
    text << L"key_id=" << normalized.key_id << L"\n";
    text << L"secret=" << normalized.secret << L"\n";
    text << L"refresh_interval_seconds=" << normalized.refresh_interval_seconds << L"\n";
    text << L"\n";
    text << L"[log]\n";
    text << L"enabled=" << (normalized.log_enabled ? L"true" : L"false") << L"\n";
    text << L"retention_days=" << normalized.log_retention_days << L"\n";
    text << L"\n";
    text << L"[display]\n";
    text << L"value_suffix=" << normalized.value_suffix << L"\n";

    return WriteUtf8TextFile(ini_path, text.str());
}

bool IsSignedProxyConfigValid(const NetworkConfig& config)
{
    return config.mode == NetworkMode::SignedProxy &&
           IsHttpsProxyBaseUrl(config.proxy_base_url) &&
           !config.key_id.empty() &&
           !config.secret.empty();
}
