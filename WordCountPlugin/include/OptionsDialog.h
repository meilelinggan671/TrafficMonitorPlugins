#pragma once

#include "KeyCountStore.h"

#include <windows.h>

bool ShowOptionsDialogWindow(HWND owner, KeyCountStore& store, const HourKey& today);
