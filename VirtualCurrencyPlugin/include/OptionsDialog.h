#pragma once

#include "NetworkConfig.h"

#include <windows.h>

#include <string>

bool ShowOptionsDialogWindow(HWND owner, const std::wstring& config_path, NetworkConfig& config);
