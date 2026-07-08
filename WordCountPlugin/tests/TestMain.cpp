#include <iostream>

int RunKeyCountStoreTests();
int RunKeyboardHookServiceTests();
int RunOptionsDialogTests();
int RunWordCountItemTests();
int RunWordCountPluginLifecycleTests();

int main()
{
    const int store_result = RunKeyCountStoreTests();
    const int keyboard_result = RunKeyboardHookServiceTests();
    const int options_result = RunOptionsDialogTests();
    const int item_result = RunWordCountItemTests();
    const int plugin_result = RunWordCountPluginLifecycleTests();
    if (store_result != 0 || keyboard_result != 0 || options_result != 0 || item_result != 0 || plugin_result != 0)
    {
        std::wcerr << L"WordCountPlugin tests failed\n";
        return 1;
    }

    std::wcout << L"WordCountPlugin tests passed\n";
    return 0;
}
