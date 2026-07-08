#pragma once

#include "BinanceFuturesClient.h"
#include "PluginInterface.h"
#include "PriceStore.h"
#include "VirtualCurrencyItem.h"

#include <array>
#include <chrono>

class VirtualCurrencyPlugin : public ITMPlugin
{
public:
    static VirtualCurrencyPlugin& Instance();

    IPluginItem* GetItem(int index) override;
    void DataRequired() override;
    OptionReturn ShowOptionsDialog(void* parent) override;
    const wchar_t* GetInfo(PluginInfoIndex index) override;

private:
    VirtualCurrencyPlugin();

    std::wstring config_path_;
    NetworkConfig config_;
    PriceStore price_store_;
    BinanceFuturesClient client_;
    std::array<VirtualCurrencyItem, 4> items_;
    std::chrono::steady_clock::time_point last_fetch_time_{};
    bool has_fetch_time_{false};
};
