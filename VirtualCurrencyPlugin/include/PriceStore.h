#pragma once

#include <map>
#include <mutex>
#include <string>

enum class CurrencySymbol
{
    Btc,
    Eth,
    Bnb,
    Sol
};

class PriceStore
{
public:
    std::wstring GetDisplayText(CurrencySymbol symbol) const;
    void UpdatePrices(const std::map<std::wstring, double>& prices);

private:
    static std::wstring FormatPrice(CurrencySymbol symbol, double price);
    static const wchar_t* FullSymbol(CurrencySymbol symbol);

    mutable std::mutex mutex_;
    std::map<CurrencySymbol, std::wstring> display_texts_{
        {CurrencySymbol::Btc, L"--"},
        {CurrencySymbol::Eth, L"--"},
        {CurrencySymbol::Bnb, L"--"},
        {CurrencySymbol::Sol, L"--"},
    };
};
