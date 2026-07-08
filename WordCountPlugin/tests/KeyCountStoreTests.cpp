#include "KeyCountStore.h"

#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <regex>
#include <sstream>
#include <thread>

namespace
{
HourKey H(int y, int m, int d, int h)
{
    return HourKey{y, m, d, h};
}

std::string ReadFileBytes(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

bool ContainsSensitiveField(const std::string& text)
{
    static const char* const kSensitiveTokens[] = {"VK_", "Window", "Process", "Title", "Key="};
    for (const char* token : kSensitiveTokens)
    {
        if (text.find(token) != std::string::npos)
        {
            return true;
        }
    }

    return false;
}

bool MatchesIniLines(
    const std::string& text,
    const std::string& expected_header,
    const std::regex& entry_pattern,
    size_t expected_entry_count)
{
    std::istringstream stream(text);
    std::string line;
    bool saw_header = false;
    size_t entry_count = 0;

    while (std::getline(stream, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }

        if (line.empty())
        {
            continue;
        }

        if (!saw_header)
        {
            if (line != expected_header)
            {
                return false;
            }
            saw_header = true;
            continue;
        }

        if (!std::regex_match(line, entry_pattern))
        {
            return false;
        }

        ++entry_count;
    }

    return saw_header && entry_count == expected_entry_count;
}

std::filesystem::path CreateCleanDirectory(const wchar_t* name)
{
    const auto path = std::filesystem::temp_directory_path() / name;
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    return path;
}
}

int RunKeyCountStoreTests()
{
    const auto temp_path = std::filesystem::temp_directory_path() / L"WordCountPlugin-store-test.ini";
    std::filesystem::remove(temp_path);

    KeyCountStore store(temp_path.wstring());
    if (store.HasUnsavedChanges())
    {
        std::wcerr << L"store should start clean\n";
        return 1;
    }
    if (store.GetValueSuffix() != L"")
    {
        std::wcerr << L"value suffix should default to empty\n";
        return 1;
    }

    store.RecordKeyPressAt(H(2026, 7, 6, 9));
    store.RecordKeyPressAt(H(2026, 7, 6, 9));
    store.RecordKeyPressAt(H(2026, 7, 6, 10));
    store.RecordKeyPressAt(H(2026, 7, 5, 23));
    store.RecordKeyPressAt(H(2026, 7, 12, 8));
    store.RecordKeyPressAt(H(2026, 7, 31, 18));
    store.RecordKeyPressAt(H(2026, 8, 1, 9));

    if (!store.HasUnsavedChanges())
    {
        std::wcerr << L"recording key presses should mark store dirty\n";
        return 1;
    }

    if (store.GetTodayCount(H(2026, 7, 6, 12)) != 3)
    {
        std::wcerr << L"today count should sum all current-day hours\n";
        return 1;
    }

    const auto hourly = store.Query(H(2026, 7, 6, 9), H(2026, 7, 6, 10), AggregateDimension::Hour);
    if (hourly.size() != 2 || hourly[0].label != L"2026-07-06 09" || hourly[0].count != 2 || hourly[1].count != 1)
    {
        std::wcerr << L"hour aggregation should return each hour bucket\n";
        return 1;
    }

    const auto daily = store.Query(H(2026, 7, 5, 0), H(2026, 7, 6, 23), AggregateDimension::Day);
    if (daily.size() != 2 || daily[0].label != L"2026-07-05" || daily[0].count != 1 || daily[1].count != 3)
    {
        std::wcerr << L"day aggregation should sum hours per day\n";
        return 1;
    }

    store.Save();
    if (store.HasUnsavedChanges())
    {
        std::wcerr << L"save should clear dirty state\n";
        return 1;
    }

    if (!store.SetRetentionDays(365) || store.GetRetentionDays() != 365)
    {
        std::wcerr << L"retention should accept 365\n";
        return 1;
    }

    if (!store.HasUnsavedChanges())
    {
        std::wcerr << L"successful retention update should mark store dirty\n";
        return 1;
    }

    const auto weekly = store.Query(H(2026, 7, 5, 0), H(2026, 7, 12, 23), AggregateDimension::Week);
    if (weekly.size() != 2 || weekly[0].label != L"2026-W27" || weekly[0].count != 1 || weekly[1].label != L"2026-W28" || weekly[1].count != 4)
    {
        std::wcerr << L"week aggregation should group by ISO week with Monday as first day\n";
        return 1;
    }

    const auto monthly = store.Query(H(2026, 7, 5, 0), H(2026, 8, 1, 23), AggregateDimension::Month);
    if (monthly.size() != 2 || monthly[0].label != L"2026-07" || monthly[0].count != 6 || monthly[1].label != L"2026-08" || monthly[1].count != 1)
    {
        std::wcerr << L"monthly.size=" << monthly.size();
        for (const auto& point : monthly)
        {
            std::wcerr << L" [" << point.label << L":" << point.count << L"]";
        }
        std::wcerr << L"\n";
        std::wcerr << L"month aggregation should separate month buckets\n";
        return 1;
    }

    if (store.SetRetentionDays(0) || store.SetRetentionDays(366))
    {
        std::wcerr << L"retention should reject values outside 1-365\n";
        return 1;
    }
    if (!store.SetValueSuffix(L"次") || store.GetValueSuffix() != L"次")
    {
        std::wcerr << L"value suffix should be configurable\n";
        return 1;
    }
    if (!store.HasUnsavedChanges())
    {
        std::wcerr << L"value suffix update should mark store dirty\n";
        return 1;
    }

    const auto switch_dir = CreateCleanDirectory(L"WordCountPlugin-config-switch");
    const auto config_a = switch_dir / L"config-a" / L"WordCountPlugin.ini";
    const auto config_b = switch_dir / L"config-b" / L"WordCountPlugin.ini";
    {
        KeyCountStore store_a(config_a.wstring());
        store_a.RecordKeyPressAt(H(2026, 7, 6, 9));
        if (!store_a.Save())
        {
            std::wcerr << L"config A save should succeed\n";
            return 1;
        }
    }
    {
        KeyCountStore store_b(config_b.wstring());
        store_b.SetRetentionDays(45);
        store_b.RecordKeyPressAt(H(2026, 7, 8, 10));
        store_b.RecordKeyPressAt(H(2026, 7, 8, 10));
        if (!store_b.Save())
        {
            std::wcerr << L"config B save should succeed\n";
            return 1;
        }
    }

    KeyCountStore switched_store(config_a.wstring());
    if (!switched_store.Load())
    {
        std::wcerr << L"initial load should succeed before switching config path\n";
        return 1;
    }
    switched_store.SetConfigPath(config_b.wstring());
    if (!switched_store.Load())
    {
        std::wcerr << L"load after switching config path should succeed\n";
        return 1;
    }
    if (switched_store.GetRetentionDays() != 45 || switched_store.GetTodayCount(H(2026, 7, 8, 12)) != 2)
    {
        std::wcerr << L"switching config path should reload from the new directory\n";
        return 1;
    }
    if (!switched_store.Query(H(2026, 7, 6, 0), H(2026, 7, 6, 23), AggregateDimension::Day).empty())
    {
        std::wcerr << L"switching config path should discard previous directory data\n";
        return 1;
    }

    const auto late_host_dir = CreateCleanDirectory(L"WordCountPlugin-late-host-retention");
    const auto fallback_config = late_host_dir / L"fallback" / L"WordCountPlugin.ini";
    const auto host_config = late_host_dir / L"host" / L"WordCountPlugin.ini";
    {
        KeyCountStore host_store(host_config.wstring());
        host_store.SetRetentionDays(90);
        host_store.RecordKeyPressAt(H(2026, 7, 8, 9));
        if (!host_store.Save())
        {
            std::wcerr << L"host config save should succeed\n";
            return 1;
        }
    }

    KeyCountStore late_store(fallback_config.wstring());
    late_store.RecordKeyPressAt(H(2026, 7, 8, 10));
    if (!late_store.Save())
    {
        std::wcerr << L"fallback save should succeed before late host migration\n";
        return 1;
    }
    if (late_store.GetRetentionDays() != 30)
    {
        std::wcerr << L"fallback store should keep default retention before migration\n";
        return 1;
    }
    if (!late_store.MoveToConfigPathPreservingCounts(host_config.wstring()))
    {
        std::wcerr << L"late host migration should succeed\n";
        return 1;
    }
    if (late_store.GetRetentionDays() != 90)
    {
        std::wcerr << L"late host migration should preserve host retention days\n";
        return 1;
    }
    if (!late_store.Save())
    {
        std::wcerr << L"late host migration save should succeed\n";
        return 1;
    }

    KeyCountStore migrated_host(host_config.wstring());
    if (!migrated_host.Load())
    {
        std::wcerr << L"migrated host reload should succeed\n";
        return 1;
    }
    if (migrated_host.GetRetentionDays() != 90)
    {
        std::wcerr << L"late host migration should not overwrite host retention days with fallback default\n";
        return 1;
    }

    const auto concurrent_dir = CreateCleanDirectory(L"WordCountPlugin-concurrency");
    const auto concurrent_config = concurrent_dir / L"WordCountPlugin.ini";
    KeyCountStore concurrent_store(concurrent_config.wstring());
    for (int index = 0; index < 128; ++index)
    {
        concurrent_store.RecordKeyPressAt(H(2026, 7, 6, 8 + (index % 4)));
    }

    std::promise<void> save_started;
    std::shared_future<void> save_gate(save_started.get_future());
    std::promise<bool> save_finished;
    std::future<bool> save_result = save_finished.get_future();
    std::thread saver([&concurrent_store, save_gate, &save_finished]() mutable {
        save_gate.wait();
        save_finished.set_value(concurrent_store.Save());
    });

    save_started.set_value();
    bool concurrent_read_failed = false;
    for (int index = 0; index < 16; ++index)
    {
        concurrent_store.RecordKeyPressAt(H(2026, 7, 6, 12));
        const auto today_count = concurrent_store.GetTodayCount(H(2026, 7, 6, 13));
        if (today_count < 129)
        {
            concurrent_read_failed = true;
            break;
        }

        const auto points = concurrent_store.Query(H(2026, 7, 6, 8), H(2026, 7, 6, 12), AggregateDimension::Hour);
        if (points.empty())
        {
            concurrent_read_failed = true;
            break;
        }
    }

    saver.join();
    if (concurrent_read_failed)
    {
        std::wcerr << L"concurrent record/query/save should keep returning valid totals\n";
        return 1;
    }
    if (!save_result.get())
    {
        std::wcerr << L"concurrent save should succeed\n";
        return 1;
    }
    if (!concurrent_store.Save())
    {
        std::wcerr << L"final save after concurrent activity should succeed\n";
        return 1;
    }
    if (concurrent_store.GetTodayCount(H(2026, 7, 6, 13)) != 144)
    {
        std::wcerr << L"concurrent record/query/save should preserve final counts\n";
        return 1;
    }

    const auto config_path = std::filesystem::temp_directory_path() / L"WordCountPlugin-persist-test.ini";
    const auto history_june = std::filesystem::temp_directory_path() / L"history-2026-06.ini";
    const auto history_july = std::filesystem::temp_directory_path() / L"history-2026-07.ini";
    std::filesystem::remove(config_path);
    std::filesystem::remove(history_june);
    std::filesystem::remove(history_july);

    {
        KeyCountStore persisted(config_path.wstring());
        persisted.SetRetentionDays(30);
        persisted.RecordKeyPressAt(H(2026, 6, 30, 23));
        persisted.RecordKeyPressAt(H(2026, 7, 6, 9));
        persisted.RecordKeyPressAt(H(2026, 7, 6, 9));
        if (!persisted.Save())
        {
            std::wcerr << L"save should succeed\n";
            return 1;
        }
    }

    if (!std::filesystem::exists(history_june) || !std::filesystem::exists(history_july))
    {
        std::wcerr << L"history should be split by month\n";
        return 1;
    }

    const std::string config_text = ReadFileBytes(config_path);
    const std::string june_text = ReadFileBytes(history_june);
    const std::string july_text = ReadFileBytes(history_july);
    if (!MatchesIniLines(config_text, "[Settings]", std::regex(R"((RetentionDays=\d+|ValueSuffix=.*))"), 2))
    {
        std::wcerr << L"config file should only contain settings section, retention days and value suffix\n";
        return 1;
    }
    if (!MatchesIniLines(june_text, "[HourlyCounts]", std::regex(R"(\d{4}-\d{2}-\d{2} \d{2}=\d+)"), 1) ||
        !MatchesIniLines(july_text, "[HourlyCounts]", std::regex(R"(\d{4}-\d{2}-\d{2} \d{2}=\d+)"), 1))
    {
        std::wcerr << L"history files should only contain hourly count buckets\n";
        return 1;
    }
    if (ContainsSensitiveField(config_text) || ContainsSensitiveField(june_text) || ContainsSensitiveField(july_text))
    {
        std::wcerr << L"persisted files should not contain sensitive fields\n";
        return 1;
    }

    KeyCountStore reloaded(config_path.wstring());
    if (!reloaded.Load() || reloaded.GetRetentionDays() != 30 || reloaded.GetValueSuffix() != L"" || reloaded.GetTodayCount(H(2026, 7, 6, 12)) != 2)
    {
        std::wcerr << L"persisted data should reload\n";
        return 1;
    }

    reloaded.SetValueSuffix(L"次");
    if (!reloaded.Save())
    {
        std::wcerr << L"suffix save should succeed\n";
        return 1;
    }
    KeyCountStore suffix_reload(config_path.wstring());
    if (!suffix_reload.Load() || suffix_reload.GetValueSuffix() != L"次")
    {
        std::wcerr << L"saved value suffix should reload\n";
        return 1;
    }

    reloaded.ClearHistoryBeforeToday(H(2026, 7, 6, 12));
    if (reloaded.GetTodayCount(H(2026, 7, 6, 12)) != 2)
    {
        std::wcerr << L"clear history should keep today's buckets\n";
        return 1;
    }
    if (!reloaded.Query(H(2026, 6, 30, 0), H(2026, 6, 30, 23), AggregateDimension::Day).empty())
    {
        std::wcerr << L"clear history should remove previous days\n";
        return 1;
    }
    if (!reloaded.Save())
    {
        std::wcerr << L"save after clear history should succeed\n";
        return 1;
    }

    KeyCountStore cleared_reload(config_path.wstring());
    if (!cleared_reload.Load())
    {
        std::wcerr << L"reload after clear history should succeed\n";
        return 1;
    }
    if (cleared_reload.GetTodayCount(H(2026, 7, 6, 12)) != 2)
    {
        std::wcerr << L"clear history persisted data should keep today's buckets\n";
        return 1;
    }
    if (!cleared_reload.Query(H(2026, 6, 30, 0), H(2026, 6, 30, 23), AggregateDimension::Day).empty())
    {
        std::wcerr << L"clear history persisted data should remove previous days\n";
        return 1;
    }

    cleared_reload.SetRetentionDays(1);
    cleared_reload.CleanupExpired(H(2026, 7, 8, 12));
    if (!cleared_reload.Query(H(2026, 7, 6, 0), H(2026, 7, 6, 23), AggregateDimension::Day).empty())
    {
        std::wcerr << L"retention cleanup should remove data older than cutoff\n";
        return 1;
    }

    const auto safe_save_dir = std::filesystem::temp_directory_path() / L"WordCountPlugin-save-safety";
    const auto safe_config = safe_save_dir / L"WordCountPlugin-safe-save.ini";
    const auto safe_history_august = safe_save_dir / L"history-2026-08.ini";
    std::filesystem::remove_all(safe_save_dir);
    std::filesystem::create_directories(safe_save_dir);
    {
        std::ofstream august_file(safe_history_august, std::ios::binary | std::ios::trunc);
        august_file << "[HourlyCounts]\n2026-08-01 09=7\n";
        if (!august_file.good())
        {
            std::wcerr << L"should create pre-existing august history\n";
            return 1;
        }
    }
    if (!std::filesystem::exists(safe_history_august) ||
        ReadFileBytes(safe_history_august) != "[HourlyCounts]\n2026-08-01 09=7\n")
    {
        std::wcerr << L"pre-existing august history should exist before save\n";
        return 1;
    }

    {
        KeyCountStore safe_save_store(safe_config.wstring());
        safe_save_store.RecordKeyPressAt(H(2026, 7, 6, 9));
        if (!safe_save_store.Save())
        {
            std::wcerr << L"safe save should succeed with unrelated history files present\n";
            return 1;
        }
    }

    if (!std::filesystem::exists(safe_history_august) ||
        ReadFileBytes(safe_history_august) != "[HourlyCounts]\n2026-08-01 09=7\n")
    {
        std::wcerr << L"save should preserve unrelated month history files\n";
        return 1;
    }

    KeyCountStore safe_reload(safe_config.wstring());
    if (!safe_reload.Load())
    {
        std::wcerr << L"safe reload should succeed\n";
        return 1;
    }
    safe_reload.SetRetentionDays(1);
    safe_reload.CleanupExpired(H(2026, 8, 3, 12));
    if (!safe_reload.Save())
    {
        std::wcerr << L"save after explicit cleanup should succeed\n";
        return 1;
    }
    if (std::filesystem::exists(safe_history_august))
    {
        std::wcerr << L"save should delete month history after in-memory buckets are cleared\n";
        return 1;
    }

    std::filesystem::remove(config_path);
    std::filesystem::remove(history_june);
    std::filesystem::remove(history_july);
    std::filesystem::remove_all(safe_save_dir);

    std::filesystem::remove(temp_path);
    std::filesystem::remove_all(switch_dir);
    std::filesystem::remove_all(late_host_dir);
    std::filesystem::remove_all(concurrent_dir);
    return 0;
}
