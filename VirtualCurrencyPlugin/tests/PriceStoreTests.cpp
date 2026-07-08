#include "PriceStore.h"

#include <iostream>
#include <map>

int RunPriceStoreTests()
{
    PriceStore store;
    if (store.GetDisplayText(CurrencySymbol::Btc) != L"--")
    {
        std::wcerr << L"RunPriceStoreTests failed: startup text should be --\n";
        return 1;
    }

    store.UpdatePrices({
        {L"BTCUSDT", 61234.567},
        {L"ETHUSDT", 3380.21},
        {L"BNBUSDT", 580.251},
        {L"SOLUSDT", 148.6},
    });

    if (store.GetDisplayText(CurrencySymbol::Btc) != L"61234.6" ||
        store.GetDisplayText(CurrencySymbol::Eth) != L"3380.2" ||
        store.GetDisplayText(CurrencySymbol::Bnb) != L"580.25" ||
        store.GetDisplayText(CurrencySymbol::Sol) != L"148.60")
    {
        std::wcerr << L"RunPriceStoreTests failed: formatted prices mismatch\n";
        return 1;
    }

    store.UpdatePrices({{L"BTCUSDT", 1.0}});
    if (store.GetDisplayText(CurrencySymbol::Btc) != L"1.0" ||
        store.GetDisplayText(CurrencySymbol::Eth) != L"3380.2")
    {
        std::wcerr << L"RunPriceStoreTests failed: missing symbols should keep old values\n";
        return 1;
    }

    return 0;
}
