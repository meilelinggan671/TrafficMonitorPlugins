#include "WordCountItem.h"

#include <iostream>

int RunWordCountItemTests()
{
    std::wstring value = L"1234";
    std::wstring suffix;
    WordCountItem item(value, suffix);

    if (std::wstring(item.GetItemName()) != L"今日按键")
    {
        std::wcerr << L"item name should be 今日按键\n";
        return 1;
    }
    if (std::wstring(item.GetItemId()) != L"WordCountTodayKeyCount")
    {
        std::wcerr << L"item id should be stable\n";
        return 1;
    }
    if (std::wstring(item.GetItemLableText()) != L"按键:")
    {
        std::wcerr << L"label should be 按键:\n";
        return 1;
    }
    if (std::wstring(item.GetItemValueText()) != L"1234")
    {
        std::wcerr << L"value should come from shared display string\n";
        return 1;
    }
    if (std::wstring(item.GetItemValueSampleText()) != L"1234")
    {
        std::wcerr << L"sample value should be 1234\n";
        return 1;
    }
    suffix = L"次";
    if (std::wstring(item.GetItemValueText()) != L"1234 次")
    {
        std::wcerr << L"value should append configured suffix with a separator\n";
        return 1;
    }
    if (std::wstring(item.GetItemValueSampleText()) != L"1234 次")
    {
        std::wcerr << L"sample value should append configured suffix with a separator\n";
        return 1;
    }
    return 0;
}
