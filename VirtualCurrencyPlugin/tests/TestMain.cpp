#include <iostream>

int RunPriceParserTests();
int RunPriceStoreTests();
int RunNetworkConfigTests();
int RunRequestSignerTests();
int RunPluginLoggerTests();
int RunVirtualCurrencyItemTests();
int RunOptionsDialogLayoutTests();

int main()
{
    const int parser_result = RunPriceParserTests();
    const int store_result = RunPriceStoreTests();
    const int network_result = RunNetworkConfigTests();
    const int signer_result = RunRequestSignerTests();
    const int logger_result = RunPluginLoggerTests();
    const int item_result = RunVirtualCurrencyItemTests();
    const int options_layout_result = RunOptionsDialogLayoutTests();
    if (parser_result != 0 || store_result != 0 || network_result != 0 || signer_result != 0 || logger_result != 0 || item_result != 0 || options_layout_result != 0)
    {
        std::wcerr << L"VirtualCurrencyPlugin tests failed\n";
        return 1;
    }

    std::wcout << L"VirtualCurrencyPlugin tests passed\n";
    return 0;
}
