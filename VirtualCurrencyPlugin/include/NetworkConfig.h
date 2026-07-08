#pragma once

#include <string>

enum class NetworkMode
{
    Direct,
    SignedProxy
};

struct NetworkConfig
{
    NetworkMode mode{NetworkMode::Direct};
    std::wstring proxy_base_url;
    std::wstring key_id;
    std::wstring secret;
    int refresh_interval_seconds{5};
    bool log_enabled{false};
    int log_retention_days{2};
    std::wstring value_suffix;
};

NetworkConfig LoadNetworkConfig(const std::wstring& ini_path);
bool SaveNetworkConfig(const std::wstring& ini_path, const NetworkConfig& config);
bool IsSignedProxyConfigValid(const NetworkConfig& config);
