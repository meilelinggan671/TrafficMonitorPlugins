#pragma once

#include "KeyCountStore.h"
#include "KeyboardHookService.h"
#include "PluginInterface.h"
#include "WordCountItem.h"

#include <chrono>
#include <future>
#include <mutex>
#include <string>

class WordCountPlugin : public ITMPlugin
{
public:
    static WordCountPlugin& Instance();

    IPluginItem* GetItem(int index) override;
    void DataRequired() override;
    OptionReturn ShowOptionsDialog(void* parent) override;
    const wchar_t* GetInfo(PluginInfoIndex index) override;
    void OnInitialize(ITrafficMonitor* monitor) override;
    void OnExtenedInfo(ExtendedInfoIndex index, const wchar_t* data) override;

private:
    WordCountPlugin();
    ~WordCountPlugin();

    void StartHook();
    void StopHook();
    void RefreshValueText(const HourKey& now);
    void FinalizePendingSave(bool wait);
    void RequestAsyncSave(bool force);
    void InitializeStore(const std::wstring& config_path, const HourKey& now);
    void ApplyConfigDirectory(const wchar_t* config_dir);

    std::wstring config_path_;
    KeyCountStore store_;
    KeyboardHookService hook_service_;
    std::wstring value_text_{L"0"};
    std::wstring value_suffix_;
    WordCountItem item_;
    std::chrono::steady_clock::time_point last_save_time_{};
    bool has_save_time_{false};
    bool store_initialized_{false};
    bool hook_started_{false};
    bool hook_start_failed_{false};
    std::future<bool> save_future_;
    std::mutex save_mutex_;
};
