#include "PriceParser.h"

#include <cmath>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace
{
bool EqualDouble(double left, double right)
{
    return std::fabs(left - right) < 0.000001;
}
}

int RunPriceParserTests()
{
    const std::vector<std::wstring> symbols{L"BTCUSDT", L"ETHUSDT", L"BNBUSDT", L"SOLUSDT"};

    const std::string json =
        R"([{"symbol":"BTCUSDT","price":"61234.56789"},)"
        R"({"symbol":"ETHUSDT","price":"3380.21"},)"
        R"({"symbol":"DOGEUSDT","price":"0.12"},)"
        R"({"symbol":"BNBUSDT","price":"580.25"},)"
        R"({"symbol":"SOLUSDT","price":"148.6"}])";

    const auto prices = ParseBinanceTickerPrices(json, symbols);
    if (prices.size() != 4 ||
        !EqualDouble(prices.at(L"BTCUSDT"), 61234.56789) ||
        !EqualDouble(prices.at(L"ETHUSDT"), 3380.21) ||
        !EqualDouble(prices.at(L"BNBUSDT"), 580.25) ||
        !EqualDouble(prices.at(L"SOLUSDT"), 148.6))
    {
        std::wcerr << L"RunPriceParserTests failed: expected four target prices\n";
        return 1;
    }

    const auto missing = ParseBinanceTickerPrices(R"([{"symbol":"BTCUSDT","price":"1.5"}])", symbols);
    if (missing.size() != 1 || !EqualDouble(missing.at(L"BTCUSDT"), 1.5))
    {
        std::wcerr << L"RunPriceParserTests failed: missing symbols should be ignored\n";
        return 1;
    }

    const auto malformed = ParseBinanceTickerPrices(R"({"symbol":"BTCUSDT","price":)", symbols);
    if (!malformed.empty())
    {
        std::wcerr << L"RunPriceParserTests failed: malformed json should produce no prices\n";
        return 1;
    }

    return 0;
}
