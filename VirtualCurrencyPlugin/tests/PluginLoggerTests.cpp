#include "PluginLogger.h"

#include "NetworkConfig.h"

#include <filesystem>
#include <fstream>
#include <iostream>

namespace
{
std::tm MakeDay(int year, int month, int day)
{
    std::tm value{};
    value.tm_year = year - 1900;
    value.tm_mon = month - 1;
    value.tm_mday = day;
    value.tm_hour = 12;
    return value;
}

void WriteTextFile(const std::filesystem::path& path, const wchar_t* text)
{
    std::filesystem::create_directories(path.parent_path());
    std::wofstream file(path);
    file << text;
}

void ResetTempRoot(const std::filesystem::path& root)
{
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
}
}

int RunPluginLoggerTests()
{
    const auto root = std::filesystem::temp_directory_path() / L"VirtualCurrencyPlugin-logger-tests";
    ResetTempRoot(root);
    const auto config_path = root / L"VirtualCurrencyPlugin.ini";

    const std::wstring log_dir = GetLogDirectory(config_path.wstring());
    if (std::filesystem::path(log_dir).filename() != L"logs")
    {
        std::wcerr << L"log directory should be named logs\n";
        return 1;
    }

    const std::wstring log_path = GetLogFilePath(config_path.wstring(), MakeDay(2026, 7, 6));
    if (std::filesystem::path(log_path).filename() != L"VirtualCurrencyPlugin-20260706.log")
    {
        std::wcerr << L"log file name should contain local day\n";
        return 1;
    }

    {
        ResetTempRoot(root);
        const auto logs = std::filesystem::path(GetLogDirectory(config_path.wstring()));
        WriteTextFile(logs / L"VirtualCurrencyPlugin-20260704.log", L"old");
        WriteTextFile(logs / L"VirtualCurrencyPlugin-20260705.log", L"yesterday");
        WriteTextFile(logs / L"VirtualCurrencyPlugin-20260706.log", L"today");

        CleanupOldLogs(config_path.wstring(), 2, MakeDay(2026, 7, 6));
        if (std::filesystem::exists(logs / L"VirtualCurrencyPlugin-20260704.log") ||
            !std::filesystem::exists(logs / L"VirtualCurrencyPlugin-20260705.log") ||
            !std::filesystem::exists(logs / L"VirtualCurrencyPlugin-20260706.log"))
        {
            std::wcerr << L"default retention should keep today and yesterday only\n";
            return 1;
        }
    }

    {
        ResetTempRoot(root);
        const auto logs = std::filesystem::path(GetLogDirectory(config_path.wstring()));
        WriteTextFile(logs / L"VirtualCurrencyPlugin-20260701.log", L"day one");

        CleanupOldLogs(config_path.wstring(), 2, MakeDay(2026, 7, 5));
        if (std::filesystem::exists(logs / L"VirtualCurrencyPlugin-20260701.log"))
        {
            std::wcerr << L"cleanup should remove stale logs after skipped run days\n";
            return 1;
        }
    }

    {
        ResetTempRoot(root);
        NetworkConfig config;
        config.log_enabled = false;
        WritePluginLog(config_path.wstring(), config, L"disabled");
        if (std::filesystem::exists(GetLogDirectory(config_path.wstring())))
        {
            std::wcerr << L"disabled logging should not create log directory\n";
            return 1;
        }
    }

    {
        ResetTempRoot(root);
        NetworkConfig config;
        config.log_enabled = true;
        config.log_retention_days = 2;
        WritePluginLog(config_path.wstring(), config, L"enabled log message");
        const auto logs = std::filesystem::path(GetLogDirectory(config_path.wstring()));
        bool found_log = false;
        for (const auto& entry : std::filesystem::directory_iterator(logs))
        {
            if (entry.path().filename().wstring().find(L"VirtualCurrencyPlugin-") == 0)
            {
                found_log = true;
            }
        }
        if (!found_log)
        {
            std::wcerr << L"enabled logging should create a dated log file\n";
            return 1;
        }
    }

    std::filesystem::remove_all(root);
    return 0;
}
