#pragma once

#include "NetworkConfig.h"

#include <ctime>
#include <string>

std::wstring GetLogDirectory(const std::wstring& config_path);
std::wstring GetLogFilePath(const std::wstring& config_path, const std::tm& local_day);
void CleanupOldLogs(const std::wstring& config_path, int retention_days, const std::tm& today);
void CleanupOldLogs(const std::wstring& config_path, int retention_days);
void ClearPluginLogs(const std::wstring& config_path);
void WritePluginLog(const std::wstring& config_path, const NetworkConfig& config, const std::wstring& message);
