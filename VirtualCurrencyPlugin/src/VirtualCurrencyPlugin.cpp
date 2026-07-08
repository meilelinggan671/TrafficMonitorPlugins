#include "VirtualCurrencyPlugin.h"

#include "NetworkConfig.h"
#include "OptionsDialog.h"
#include "PluginLogger.h"
#include "PriceParser.h"

#include <windows.h>

#include <string>
#include <vector>

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace
{
const wchar_t* NetworkModeName(NetworkMode mode)
{
    return mode == NetworkMode::SignedProxy ? L"signed_proxy" : L"direct";
}

std::wstring GetPluginConfigPath()
{
    wchar_t buffer[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase), buffer, MAX_PATH);
    if (length == 0 || length >= MAX_PATH)
    {
        return {};
    }

    std::wstring path(buffer, length);
    const size_t separator = path.find_last_of(L"\\/");
    if (separator == std::wstring::npos)
    {
        return {};
    }

    path.resize(separator + 1);
    path += L"VirtualCurrencyPlugin.ini";
    return path;
}
}

VirtualCurrencyPlugin& VirtualCurrencyPlugin::Instance()
{
    static VirtualCurrencyPlugin plugin;
    return plugin;
}

VirtualCurrencyPlugin::VirtualCurrencyPlugin()
    : config_path_(GetPluginConfigPath()),
      config_(LoadNetworkConfig(config_path_)),
      client_(config_),
      items_{
          VirtualCurrencyItem(L"BTCUSDT 永续", L"VirtualCurrencyBTCUSDT", L"BTC", CurrencySymbol::Btc, price_store_, config_.value_suffix),
          VirtualCurrencyItem(L"ETHUSDT 永续", L"VirtualCurrencyETHUSDT", L"ETH", CurrencySymbol::Eth, price_store_, config_.value_suffix),
          VirtualCurrencyItem(L"BNBUSDT 永续", L"VirtualCurrencyBNBUSDT", L"BNB", CurrencySymbol::Bnb, price_store_, config_.value_suffix),
          VirtualCurrencyItem(L"SOLUSDT 永续", L"VirtualCurrencySOLUSDT", L"SOL", CurrencySymbol::Sol, price_store_, config_.value_suffix),
      }
{
    CleanupOldLogs(config_path_, config_.log_retention_days);
}

IPluginItem* VirtualCurrencyPlugin::GetItem(int index)
{
    if (index < 0 || index >= static_cast<int>(items_.size()))
    {
        return nullptr;
    }

    return &items_[static_cast<size_t>(index)];
}

void VirtualCurrencyPlugin::DataRequired()
{
    const auto now = std::chrono::steady_clock::now();
    if (has_fetch_time_ && now - last_fetch_time_ < std::chrono::seconds(config_.refresh_interval_seconds))
    {
        return;
    }

    last_fetch_time_ = now;
    has_fetch_time_ = true;

    const auto fetch_start = std::chrono::steady_clock::now();
    std::string response_body;
    if (!client_.FetchTickerPrices(response_body))
    {
        const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - fetch_start).count();
        WritePluginLog(
            config_path_,
            config_,
            L"fetch failed mode=" + std::wstring(NetworkModeName(config_.mode)) +
                L" elapsed_ms=" + std::to_wstring(elapsed_ms));
        return;
    }

    const std::vector<std::wstring> symbols{L"BTCUSDT", L"ETHUSDT", L"BNBUSDT", L"SOLUSDT"};
    const auto prices = ParseBinanceTickerPrices(response_body, symbols);
    if (!prices.empty())
    {
        price_store_.UpdatePrices(prices);
    }

    const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - fetch_start).count();
    WritePluginLog(
        config_path_,
        config_,
        L"fetch succeeded mode=" + std::wstring(NetworkModeName(config_.mode)) +
            L" parsed_symbols=" + std::to_wstring(prices.size()) +
            L" elapsed_ms=" + std::to_wstring(elapsed_ms));
}

ITMPlugin::OptionReturn VirtualCurrencyPlugin::ShowOptionsDialog(void* parent)
{
    NetworkConfig updated_config = config_;
    if (!ShowOptionsDialogWindow(static_cast<HWND>(parent), config_path_, updated_config))
    {
        return ITMPlugin::OR_OPTION_UNCHANGED;
    }

    config_ = updated_config;
    client_ = BinanceFuturesClient(config_);
    return ITMPlugin::OR_OPTION_CHANGED;
}

const wchar_t* VirtualCurrencyPlugin::GetInfo(PluginInfoIndex index)
{
    switch (index)
    {
    case ITMPlugin::TMI_NAME:
        return L"Virtual Currency Plugin";
    case ITMPlugin::TMI_DESCRIPTION:
        return L"Display Binance USDT-M Futures prices for BTC, ETH, BNB and SOL.";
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
