#include <windows.h>

#include <chrono>
#include <filesystem>
#include <future>
#include <iostream>
#include <mutex>
#include <string>

#define private public
#include "WordCountPlugin.h"
#undef private
#define ShowOptionsDialogWindow FakeShowOptionsDialogWindow
#include "..\\src\\WordCountPlugin.cpp"
#undef ShowOptionsDialogWindow

bool FakeShowOptionsDialogWindow(HWND, KeyCountStore& store, const HourKey& today);

namespace
{
constexpr wchar_t kTestConfigFileName[] = L"WordCountPlugin.ini";
WordCountPlugin* g_active_plugin_for_dialog = nullptr;
bool g_dialog_should_save = false;
bool g_dialog_saw_running_save = false;

HourKey CurrentLocalHourForTest()
{
    SYSTEMTIME local_time{};
    GetLocalTime(&local_time);
    return HourKey{
        static_cast<int>(local_time.wYear),
        static_cast<int>(local_time.wMonth),
        static_cast<int>(local_time.wDay),
        static_cast<int>(local_time.wHour)};
}

std::filesystem::path CurrentModuleDirectory()
{
    wchar_t module_path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, module_path, MAX_PATH);
    return std::filesystem::path(std::wstring(module_path, length)).parent_path();
}

std::filesystem::path CreateCleanDirectory(const wchar_t* name)
{
    const auto path = std::filesystem::temp_directory_path() / name;
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    return path;
}

std::filesystem::path BuildHistoryPath(const std::filesystem::path& directory, const HourKey& hour)
{
    wchar_t file_name[32]{};
    swprintf_s(file_name, _countof(file_name), L"history-%04d-%02d.ini", hour.year, hour.month);
    return directory / file_name;
}

HourKey DifferentHourSameDay(const HourKey& hour)
{
    HourKey result = hour;
    result.hour = hour.hour == 0 ? 1 : 0;
    return result;
}

std::wstring FormatHourLabel(const HourKey& hour)
{
    wchar_t label[32]{};
    swprintf_s(label, _countof(label), L"%04d-%02d-%02d %02d", hour.year, hour.month, hour.day, hour.hour);
    return label;
}

unsigned long long FindCountByLabel(const std::vector<HistoryPoint>& points, const std::wstring& label)
{
    for (const auto& point : points)
    {
        if (point.label == label)
        {
            return point.count;
        }
    }

    return 0;
}

class TestTrafficMonitor : public ITrafficMonitor
{
public:
    explicit TestTrafficMonitor(const wchar_t* config_dir) : config_dir_(config_dir != nullptr ? config_dir : L"")
    {
    }

    int GetAPIVersion() override { return 7; }
    const wchar_t* GetVersion() override { return L"test"; }
    double GetMonitorValue(MonitorItem) override { return 0.0; }
    const wchar_t* GetMonitorValueString(MonitorItem, int) override { return L""; }
    void ShowNotifyMessage(const wchar_t*) override {}
    unsigned short GetLanguageId() const override { return 2052; }
    const wchar_t* GetPluginConfigDir() const override { return config_dir_.c_str(); }
    int GetDPI(DPIType) const override { return 96; }
    unsigned int GetThemeColor() const override { return 0; }
    const wchar_t* GetStringRes(const wchar_t*, const wchar_t*) override { return L""; }

private:
    std::wstring config_dir_;
};

}

bool FakeShowOptionsDialogWindow(HWND, KeyCountStore& store, const HourKey& today)
{
    if (g_active_plugin_for_dialog != nullptr)
    {
        g_dialog_saw_running_save =
            g_active_plugin_for_dialog->save_future_.valid() &&
            g_active_plugin_for_dialog->save_future_.wait_for(std::chrono::seconds(0)) != std::future_status::ready;
    }

    if (!g_dialog_should_save)
    {
        return false;
    }

    store.RecordKeyPressAt(today);
    return store.Save();
}

int RunWordCountPluginLifecycleTests()
{
    const HourKey now = CurrentLocalHourForTest();
    const HourKey host_other_hour = DifferentHourSameDay(now);
    const auto module_dir = CurrentModuleDirectory();
    const auto fallback_config = module_dir / kTestConfigFileName;
    const auto fallback_history = BuildHistoryPath(module_dir, now);
    const auto temp_dir = CreateCleanDirectory(L"WordCountPlugin-lifecycle");
    const auto host_dir = temp_dir / L"host-config";
    const auto host_config = host_dir / kTestConfigFileName;
    const auto migrated_host_dir = temp_dir / L"migrated-host-config";
    const auto migrated_host_config = migrated_host_dir / kTestConfigFileName;

    const bool had_fallback_config = std::filesystem::exists(fallback_config);
    const bool had_fallback_history = std::filesystem::exists(fallback_history);
    std::filesystem::path fallback_config_backup = fallback_config;
    std::filesystem::path fallback_history_backup = fallback_history;
    fallback_config_backup += L".bak";
    fallback_history_backup += L".bak";

    const auto cleanup = [&]() {
        std::filesystem::remove_all(temp_dir);
        std::filesystem::remove(fallback_config);
        std::filesystem::remove(fallback_history);
        if (had_fallback_config && std::filesystem::exists(fallback_config_backup))
        {
            std::filesystem::rename(fallback_config_backup, fallback_config);
        }
        if (had_fallback_history && std::filesystem::exists(fallback_history_backup))
        {
            std::filesystem::rename(fallback_history_backup, fallback_history);
        }
    };

    std::filesystem::remove(fallback_config_backup);
    std::filesystem::remove(fallback_history_backup);
    if (had_fallback_config)
    {
        std::filesystem::rename(fallback_config, fallback_config_backup);
    }
    if (had_fallback_history)
    {
        std::filesystem::rename(fallback_history, fallback_history_backup);
    }

    {
        KeyCountStore fallback_store(fallback_config.wstring());
        fallback_store.RecordKeyPressAt(now);
        fallback_store.RecordKeyPressAt(now);
        fallback_store.RecordKeyPressAt(now);
        fallback_store.RecordKeyPressAt(now);
        if (!fallback_store.Save())
        {
            std::wcerr << L"should create fallback store fixture\n";
            cleanup();
            return 1;
        }
    }

    std::filesystem::create_directories(host_dir);
    std::filesystem::create_directories(migrated_host_dir);
    {
        KeyCountStore host_store(host_config.wstring());
        for (int index = 0; index < 9; ++index)
        {
            host_store.RecordKeyPressAt(now);
        }
        if (!host_store.Save())
        {
            std::wcerr << L"should create host store fixture\n";
            cleanup();
            return 1;
        }
    }
    {
        KeyCountStore migrated_host_store(migrated_host_config.wstring());
        for (int index = 0; index < 11; ++index)
        {
            migrated_host_store.RecordKeyPressAt(now);
        }
        for (int index = 0; index < 6; ++index)
        {
            migrated_host_store.RecordKeyPressAt(host_other_hour);
        }
        if (!migrated_host_store.Save())
        {
            std::wcerr << L"should create migrated host store fixture\n";
            cleanup();
            return 1;
        }
    }

    {
        WordCountPlugin plugin;
        if (plugin.GetItem(0) == nullptr || plugin.GetItem(1) != nullptr)
        {
            std::wcerr << L"plugin should expose exactly one display item\n";
            cleanup();
            return 1;
        }
        if (plugin.value_text_ != L"0")
        {
            std::wcerr << L"constructor should not load fallback data before config directory is known\n";
            cleanup();
            return 1;
        }

        plugin.DataRequired();
        plugin.StopHook();
        if (plugin.value_text_ != L"4")
        {
            std::wcerr << L"first DataRequired should initialize fallback data when host config is absent\n";
            cleanup();
            return 1;
        }
    }

    {
        WordCountPlugin plugin;
        plugin.DataRequired();
        plugin.StopHook();
        if (plugin.value_text_ != L"4")
        {
            std::wcerr << L"fallback initialization should load fallback data before host config arrives\n";
            cleanup();
            return 1;
        }

        plugin.store_.RecordKeyPressAt(now);
        plugin.RefreshValueText(now);
        if (plugin.value_text_ != L"5")
        {
            std::wcerr << L"runtime in-memory count should be visible before config migration\n";
            cleanup();
            return 1;
        }

        plugin.OnExtenedInfo(ITMPlugin::EI_CONFIG_DIR, migrated_host_dir.c_str());
        plugin.StopHook();
        if (plugin.config_path_ != migrated_host_config.wstring())
        {
            std::wcerr << L"late host config should switch save target away from fallback path\n";
            cleanup();
            return 1;
        }
        if (plugin.value_text_ != L"22")
        {
            std::wcerr << L"late host config migration should merge fallback count with host same-month history\n";
            cleanup();
            return 1;
        }

        plugin.OnExtenedInfo(ITMPlugin::EI_CONFIG_DIR, migrated_host_dir.c_str());
        if (plugin.value_text_ != L"22")
        {
            std::wcerr << L"same migrated host config notification should stay idempotent\n";
            cleanup();
            return 1;
        }

        plugin.RequestAsyncSave(true);
        plugin.FinalizePendingSave(true);

        KeyCountStore migrated_store(migrated_host_config.wstring());
        if (!migrated_store.Load() || migrated_store.GetTodayCount(now) != 22)
        {
            std::wcerr << L"migrated host config should persist merged same-day counts after save\n";
            cleanup();
            return 1;
        }

        const auto migrated_hourly = migrated_store.Query(
            HourKey{now.year, now.month, now.day, 0},
            HourKey{now.year, now.month, now.day, 23},
            AggregateDimension::Hour);
        if (FindCountByLabel(migrated_hourly, FormatHourLabel(now)) != 16)
        {
            std::wcerr << L"migrated host config should add fallback and host counts for the same hour bucket\n";
            cleanup();
            return 1;
        }
        if (FindCountByLabel(migrated_hourly, FormatHourLabel(host_other_hour)) != 6)
        {
            std::wcerr << L"migrated host config should preserve host-only buckets from the same month\n";
            cleanup();
            return 1;
        }

        KeyCountStore fallback_store_after_switch(fallback_config.wstring());
        if (!fallback_store_after_switch.Load() || fallback_store_after_switch.GetTodayCount(now) != 4)
        {
            std::wcerr << L"fallback config should stop receiving writes after host migration\n";
            cleanup();
            return 1;
        }
    }

    {
        WordCountPlugin plugin;
        TestTrafficMonitor monitor(host_dir.c_str());
        plugin.OnInitialize(&monitor);
        plugin.StopHook();
        if (plugin.config_path_ != host_config.wstring())
        {
            std::wcerr << L"OnInitialize should apply host config directory\n";
            cleanup();
            return 1;
        }
        if (plugin.value_text_ != L"9")
        {
            std::wcerr << L"OnInitialize should load host config data\n";
            cleanup();
            return 1;
        }
    }

    {
        WordCountPlugin plugin;
        TestTrafficMonitor monitor(host_dir.c_str());
        plugin.OnInitialize(&monitor);
        plugin.StopHook();
        plugin.store_.RecordKeyPressAt(now);
        plugin.RequestAsyncSave(true);

        g_active_plugin_for_dialog = &plugin;
        g_dialog_should_save = true;
        g_dialog_saw_running_save = false;

        const auto result = plugin.ShowOptionsDialog(nullptr);

        g_active_plugin_for_dialog = nullptr;
        g_dialog_should_save = false;

        if (result != ITMPlugin::OR_OPTION_CHANGED)
        {
            std::wcerr << L"show options should report changed when dialog saves\n";
            cleanup();
            return 1;
        }
        if (g_dialog_saw_running_save)
        {
            std::wcerr << L"show options should wait for pending async save before entering dialog save boundary\n";
            cleanup();
            return 1;
        }

        plugin.FinalizePendingSave(true);
        KeyCountStore reloaded(host_config.wstring());
        if (!reloaded.Load() || reloaded.GetTodayCount(now) != 11)
        {
            std::wcerr << L"dialog save should persist on top of the settled store snapshot\n";
            cleanup();
            return 1;
        }
    }

    cleanup();
    return 0;
}
