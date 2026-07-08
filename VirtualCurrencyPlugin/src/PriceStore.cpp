#include "PriceStore.h"

#include <iomanip>
#include <sstream>

std::wstring PriceStore::GetDisplayText(CurrencySymbol symbol) const
{
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = display_texts_.find(symbol);
    return it == display_texts_.end() ? L"--" : it->second;
}

void PriceStore::UpdatePrices(const std::map<std::wstring, double>& prices)
{
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& entry : display_texts_)
    {
        const auto price_it = prices.find(FullSymbol(entry.first));
        if (price_it != prices.end())
        {
            entry.second = FormatPrice(entry.first, price_it->second);
        }
    }
}

std::wstring PriceStore::FormatPrice(CurrencySymbol symbol, double price)
{
    std::wostringstream stream;
    const int precision = (symbol == CurrencySymbol::Btc || symbol == CurrencySymbol::Eth) ? 1 : 2;
    stream << std::fixed << std::setprecision(precision) << price;
    return stream.str();
}

const wchar_t* PriceStore::FullSymbol(CurrencySymbol symbol)
{
    switch (symbol)
    {
    case CurrencySymbol::Btc:
        return L"BTCUSDT";
    case CurrencySymbol::Eth:
        return L"ETHUSDT";
    case CurrencySymbol::Bnb:
        return L"BNBUSDT";
    case CurrencySymbol::Sol:
        return L"SOLUSDT";
    default:
        return L"";
    }
}
