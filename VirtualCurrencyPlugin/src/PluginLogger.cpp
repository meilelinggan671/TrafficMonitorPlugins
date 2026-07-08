#include "PluginLogger.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace
{
std::tm CurrentLocalDay()
{
    const std::time_t now = std::time(nullptr);
    std::tm local_time{};
    localtime_s(&local_time, &now);
    local_time.tm_hour = 12;
    local_time.tm_min = 0;
    local_time.tm_sec = 0;
    return local_time;
}

std::time_t ToLocalNoon(std::tm value)
{
    value.tm_hour = 12;
    value.tm_min = 0;
    value.tm_sec = 0;
    value.tm_isdst = -1;
    return std::mktime(&value);
}

int ClampRetentionDays(int value)
{
    return std::max(1, std::min(30, value));
}

bool ParseLogDate(const std::wstring& filename, std::tm& day)
{
    static constexpr wchar_t prefix[] = L"VirtualCurrencyPlugin-";
    static constexpr wchar_t suffix[] = L".log";
    const std::wstring name = filename;
    if (name.size() != 34 ||
        name.compare(0, 22, prefix) != 0 ||
        name.compare(30, 4, suffix) != 0)
    {
        return false;
    }

    const std::wstring digits = name.substr(22, 8);
    if (!std::all_of(digits.begin(), digits.end(), [](wchar_t ch) { return ch >= L'0' && ch <= L'9'; }))
    {
        return false;
    }

    const int year = std::stoi(digits.substr(0, 4));
    const int month = std::stoi(digits.substr(4, 2));
    const int month_day = std::stoi(digits.substr(6, 2));
    if (month < 1 || month > 12 || month_day < 1 || month_day > 31)
    {
        return false;
    }

    day = {};
    day.tm_year = year - 1900;
    day.tm_mon = month - 1;
    day.tm_mday = month_day;
    day.tm_hour = 12;
    return true;
}

bool WriteUtf8Line(const std::filesystem::path& path, const std::wstring& line)
{
    const int utf8_size = WideCharToMultiByte(
        CP_UTF8,
        0,
        line.c_str(),
        static_cast<int>(line.size()),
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
        line.c_str(),
        static_cast<int>(line.size()),
        utf8.data(),
        utf8_size,
        nullptr,
        nullptr);

    std::ofstream file(path, std::ios::binary | std::ios::app);
    if (!file)
    {
        return false;
    }

    file.write(utf8.data(), static_cast<std::streamsize>(utf8.size()));
    file.write("\r\n", 2);
    return file.good();
}
}

std::wstring GetLogDirectory(const std::wstring& config_path)
{
    std::filesystem::path path(config_path);
    return (path.parent_path() / L"logs").wstring();
}

std::wstring GetLogFilePath(const std::wstring& config_path, const std::tm& local_day)
{
    std::wostringstream file_name;
    file_name << L"VirtualCurrencyPlugin-"
              << std::setw(4) << std::setfill(L'0') << local_day.tm_year + 1900
              << std::setw(2) << std::setfill(L'0') << local_day.tm_mon + 1
              << std::setw(2) << std::setfill(L'0') << local_day.tm_mday
              << L".log";
    return (std::filesystem::path(GetLogDirectory(config_path)) / file_name.str()).wstring();
}

void CleanupOldLogs(const std::wstring& config_path, int retention_days, const std::tm& today)
{
    const std::filesystem::path log_dir(GetLogDirectory(config_path));
    if (!std::filesystem::exists(log_dir))
    {
        return;
    }

    const int clamped_retention = ClampRetentionDays(retention_days);
    const std::time_t today_time = ToLocalNoon(today);
    const std::time_t cutoff_time = today_time - static_cast<std::time_t>(clamped_retention - 1) * 24 * 60 * 60;

    for (const auto& entry : std::filesystem::directory_iterator(log_dir))
    {
        if (!entry.is_regular_file())
        {
            continue;
        }

        std::tm file_day{};
        if (!ParseLogDate(entry.path().filename().wstring(), file_day))
        {
            continue;
        }

        if (ToLocalNoon(file_day) < cutoff_time)
        {
            std::error_code ignored;
            std::filesystem::remove(entry.path(), ignored);
        }
    }
}

void CleanupOldLogs(const std::wstring& config_path, int retention_days)
{
    CleanupOldLogs(config_path, retention_days, CurrentLocalDay());
}

void ClearPluginLogs(const std::wstring& config_path)
{
    const std::filesystem::path log_dir(GetLogDirectory(config_path));
    if (!std::filesystem::exists(log_dir))
    {
        return;
    }

    for (const auto& entry : std::filesystem::directory_iterator(log_dir))
    {
        if (entry.is_regular_file())
        {
            std::error_code ignored;
            std::filesystem::remove(entry.path(), ignored);
        }
    }
}

void WritePluginLog(const std::wstring& config_path, const NetworkConfig& config, const std::wstring& message)
{
    if (!config.log_enabled)
    {
        return;
    }

    const std::tm today = CurrentLocalDay();
    CleanupOldLogs(config_path, config.log_retention_days, today);

    const std::filesystem::path log_dir(GetLogDirectory(config_path));
    std::error_code ignored;
    std::filesystem::create_directories(log_dir, ignored);
    if (!std::filesystem::exists(log_dir))
    {
        return;
    }

    const std::filesystem::path log_file(GetLogFilePath(config_path, today));
    std::wostringstream line;
    line << L"[" << std::setw(4) << std::setfill(L'0') << today.tm_year + 1900
         << L"-" << std::setw(2) << std::setfill(L'0') << today.tm_mon + 1
         << L"-" << std::setw(2) << std::setfill(L'0') << today.tm_mday
         << L"] " << message;
    (void)WriteUtf8Line(log_file, line.str());
}
