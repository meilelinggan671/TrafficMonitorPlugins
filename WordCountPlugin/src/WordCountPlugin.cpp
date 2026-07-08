#include "OptionsDialog.h"
#include "WordCountPlugin.h"

#include <windows.h>

#include <array>
#include <filesystem>

namespace
{
constexpr auto kSaveInterval = std::chrono::seconds(5);
constexpr wchar_t kConfigFileName[] = L"WordCountPlugin.ini";

extern "C" IMAGE_DOS_HEADER __ImageBase;

HourKey CurrentLocalHour()
{
    SYSTEMTIME local_time{};
    GetLocalTime(&local_time);
    return HourKey{
        static_cast<int>(local_time.wYear),
        static_cast<int>(local_time.wMonth),
        static_cast<int>(local_time.wDay),
        static_cast<int>(local_time.wHour)};
}

std::wstring BuildConfigPathFromDirectory(const wchar_t* config_dir)
{
    if (config_dir == nullptr || config_dir[0] == L'\0')
    {
        return L"";
    }

    return (std::filesystem::path(config_dir) / kConfigFileName).wstring();
}

std::wstring ResolveFallbackConfigPath()
{
    std::array<wchar_t, MAX_PATH> module_path{};
    const DWORD length = GetModuleFileNameW(
        reinterpret_cast<HMODULE>(&__ImageBase),
        module_path.data(),
        static_cast<DWORD>(module_path.size()));
    if (length == 0 || length >= module_path.size())
    {
        return L"";
    }

    return (std::filesystem::path(std::wstring(module_path.data(), length)).parent_path() / kConfigFileName).wstring();
}
}

WordCountPlugin& WordCountPlugin::Instance()
{
    static WordCountPlugin plugin;
    return plugin;
}

WordCountPlugin::WordCountPlugin()
    : store_(L""),
      item_(value_text_, value_suffix_)
{
}

WordCountPlugin::~WordCountPlugin()
{
    StopHook();
    FinalizePendingSave(true);
    if (store_.HasUnsavedChanges())
    {
        (void)store_.Save();
    }
}

void WordCountPlugin::StartHook()
{
    if (hook_started_)
    {
        return;
    }

    hook_started_ = hook_service_.Start([this]() {
        store_.RecordKeyPressAt(CurrentLocalHour());
    });
    hook_start_failed_ = !hook_started_;
}

void WordCountPlugin::StopHook()
{
    hook_service_.Stop();
    hook_started_ = false;
}

void WordCountPlugin::RefreshValueText(const HourKey& now)
{
    value_suffix_ = store_.GetValueSuffix();
    value_text_ = std::to_wstring(store_.GetTodayCount(now));
}

void WordCountPlugin::FinalizePendingSave(bool wait)
{
    std::future<bool> completed_save;
    {
        std::lock_guard<std::mutex> lock(save_mutex_);
        if (!save_future_.valid())
        {
            return;
        }

        if (!wait && save_future_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        {
            return;
        }

        completed_save = std::move(save_future_);
    }

    const bool saved = completed_save.get();
    if (!saved)
    {
        return;
    }

    std::lock_guard<std::mutex> lock(save_mutex_);
    last_save_time_ = std::chrono::steady_clock::now();
    has_save_time_ = true;
}

void WordCountPlugin::RequestAsyncSave(bool force)
{
    FinalizePendingSave(false);
    if (!store_.HasUnsavedChanges())
    {
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(save_mutex_);
    if (save_future_.valid())
    {
        return;
    }

    if (!force && has_save_time_ && now - last_save_time_ < kSaveInterval)
    {
        return;
    }

    save_future_ = std::async(std::launch::async, [this]() {
        return store_.Save();
    });
}

void WordCountPlugin::InitializeStore(const std::wstring& config_path, const HourKey& now)
{
    if (store_initialized_)
    {
        if (!hook_started_)
        {
            StartHook();
        }
        return;
    }

    config_path_ = config_path;
    store_.SetConfigPath(config_path_);
    (void)store_.Load();
    store_initialized_ = true;
    {
        std::lock_guard<std::mutex> lock(save_mutex_);
        has_save_time_ = false;
    }
    RefreshValueText(now);
    StartHook();
}

void WordCountPlugin::ApplyConfigDirectory(const wchar_t* config_dir)
{
    const std::wstring config_path = BuildConfigPathFromDirectory(config_dir);
    if (config_path.empty())
    {
        return;
    }

    if (store_initialized_)
    {
        if (config_path == config_path_)
        {
            // 宿主可能重复通过 OnInitialize/OnExtenedInfo 通知同一路径，此时保持当前内存计数不重载。
            if (!hook_started_)
            {
                StartHook();
            }
            return;
        }

        // fallback 先初始化后，宿主目录可能晚到。这里在 store 内合并宿主已有历史与当前内存计数，避免覆盖宿主同月桶。
        FinalizePendingSave(true);
        if (!store_.MoveToConfigPathPreservingCounts(config_path))
        {
            return;
        }
        config_path_ = config_path;
        {
            std::lock_guard<std::mutex> lock(save_mutex_);
            has_save_time_ = false;
        }
        RefreshValueText(CurrentLocalHour());
        if (!hook_started_)
        {
            StartHook();
        }
        RequestAsyncSave(true);
        return;
    }

    InitializeStore(config_path, CurrentLocalHour());
}

IPluginItem* WordCountPlugin::GetItem(int index)
{
    return index == 0 ? &item_ : nullptr;
}

void WordCountPlugin::DataRequired()
{
    FinalizePendingSave(false);

    const HourKey now = CurrentLocalHour();
    if (!store_initialized_)
    {
        InitializeStore(ResolveFallbackConfigPath(), now);
    }
    store_.CleanupExpired(now);
    RefreshValueText(now);
    RequestAsyncSave(false);
}

ITMPlugin::OptionReturn WordCountPlugin::ShowOptionsDialog(void* parent)
{
    const HourKey now = CurrentLocalHour();
    if (!store_initialized_)
    {
        InitializeStore(ResolveFallbackConfigPath(), now);
    }

    // 进入设置窗口前先收敛后台旧快照保存，避免对话框内同步 Save 与异步 Save 并发覆盖。
    FinalizePendingSave(true);
    if (ShowOptionsDialogWindow(static_cast<HWND>(parent), store_, now))
    {
        RefreshValueText(CurrentLocalHour());
        return ITMPlugin::OR_OPTION_CHANGED;
    }
    return ITMPlugin::OR_OPTION_UNCHANGED;
}

const wchar_t* WordCountPlugin::GetInfo(PluginInfoIndex index)
{
    switch (index)
    {
    case ITMPlugin::TMI_NAME:
        return L"Word Count Plugin";
    case ITMPlugin::TMI_DESCRIPTION:
        return L"Display today's keyboard press count.";
    case ITMPlugin::TMI_AUTHOR:
        return L"TrafficMonitorPlugins";
    case ITMPlugin::TMI_COPYRIGHT:
        return L"Copyright (C) 2026";
    case ITMPlugin::TMI_VERSION:
        return L"1.0.0";
    case ITMPlugin::TMI_URL:
        return L"https://github.com/meilelinggan671/TrafficMonitorPlugins";
    default:
        return L"";
    }
}

void WordCountPlugin::OnInitialize(ITrafficMonitor* monitor)
{
    if (monitor != nullptr)
    {
        ApplyConfigDirectory(monitor->GetPluginConfigDir());
    }
}

void WordCountPlugin::OnExtenedInfo(ExtendedInfoIndex index, const wchar_t* data)
{
    if (index == ITMPlugin::EI_CONFIG_DIR)
    {
        ApplyConfigDirectory(data);
    }
}
