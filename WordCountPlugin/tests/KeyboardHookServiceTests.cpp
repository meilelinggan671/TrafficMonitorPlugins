#include "KeyboardHookService.h"

#include <iostream>
#include <iterator>

namespace
{
bool IsHookSmokeTestSkipped()
{
    wchar_t value[8]{};
    return GetEnvironmentVariableW(L"WORDCOUNTPLUGIN_SKIP_HOOK_SMOKE", value, static_cast<DWORD>(std::size(value))) > 0;
}
}

int RunKeyboardHookServiceTests()
{
    const HINSTANCE hook_module = KeyboardHookService::GetHookModuleHandleForTest();
    if (hook_module == nullptr)
    {
        std::wcerr << L"hook module handle should be available\n";
        return 1;
    }

    wchar_t module_path[MAX_PATH]{};
    if (GetModuleFileNameW(hook_module, module_path, MAX_PATH) == 0)
    {
        std::wcerr << L"hook module handle should identify a loaded module\n";
        return 1;
    }

    if (!IsHookSmokeTestSkipped())
    {
        KeyboardHookService runtime_service;
        if (!runtime_service.Start([]() {}))
        {
            std::wcerr << L"runtime keyboard hook should install and stop cleanly\n";
            return 1;
        }
        runtime_service.Stop();
    }

    int count = 0;
    KeyboardHookService service;
    service.StartForTest([&count]() { ++count; });

    if (!service.HandleKeyboardMessageForTest(WM_KEYDOWN, 'A', 0x1E, 0) || count != 1)
    {
        std::wcerr << L"first keydown should count\n";
        return 1;
    }

    if (service.HandleKeyboardMessageForTest(WM_KEYDOWN, 'A', 0x1E, 0) || count != 1)
    {
        std::wcerr << L"auto-repeat keydown should not count\n";
        return 1;
    }

    service.HandleKeyboardMessageForTest(WM_KEYUP, 'A', 0x1E, 0);
    if (!service.HandleKeyboardMessageForTest(WM_KEYDOWN, 'A', 0x1E, 0) || count != 2)
    {
        std::wcerr << L"keydown after keyup should count again\n";
        return 1;
    }

    service.HandleKeyboardMessageForTest(WM_SYSKEYDOWN, VK_MENU, 0x38, LLKHF_ALTDOWN);
    if (count != 3)
    {
        std::wcerr << L"system keydown should count\n";
        return 1;
    }

    if (service.HandleKeyboardMessageForTest(WM_SYSKEYDOWN, VK_MENU, 0x38, LLKHF_ALTDOWN) || count != 3)
    {
        std::wcerr << L"repeated system keydown should not count\n";
        return 1;
    }

    service.HandleKeyboardMessageForTest(WM_SYSKEYUP, VK_MENU, 0x38, LLKHF_ALTDOWN);
    if (!service.HandleKeyboardMessageForTest(WM_SYSKEYDOWN, VK_MENU, 0x38, LLKHF_ALTDOWN) || count != 4)
    {
        std::wcerr << L"system keydown after syskeyup should count again\n";
        return 1;
    }

    service.Stop();
    return 0;
}
