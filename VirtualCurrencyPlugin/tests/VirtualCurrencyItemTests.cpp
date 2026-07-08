#include "VirtualCurrencyItem.h"

#include <iostream>

int RunVirtualCurrencyItemTests()
{
    PriceStore store;
    std::wstring suffix;
    VirtualCurrencyItem item(L"SOLUSDT 永续", L"VirtualCurrencySOLUSDT", L"SOL", CurrencySymbol::Sol, store, suffix);

    if (std::wstring(item.GetItemName()) != L"SOLUSDT 永续")
    {
        std::wcerr << L"virtual currency item name should be stable\n";
        return 1;
    }
    if (std::wstring(item.GetItemLableText()) != L"SOL")
    {
        std::wcerr << L"virtual currency label should not include suffix\n";
        return 1;
    }
    if (std::wstring(item.GetItemValueText()) != L"--")
    {
        std::wcerr << L"default suffix should keep startup value unchanged\n";
        return 1;
    }
    if (std::wstring(item.GetItemValueSampleText()) != L"888.88")
    {
        std::wcerr << L"default suffix should keep sample value unchanged\n";
        return 1;
    }

    suffix = L"美元";
    if (std::wstring(item.GetItemValueText()) != L"-- 美元")
    {
        std::wcerr << L"value should append configured suffix with a separator\n";
        return 1;
    }
    if (std::wstring(item.GetItemValueSampleText()) != L"888.88 美元")
    {
        std::wcerr << L"sample value should append configured suffix with a separator\n";
        return 1;
    }

    return 0;
}
