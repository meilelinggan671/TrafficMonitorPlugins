#pragma once

#include <map>
#include <string>
#include <vector>

std::map<std::wstring, double> ParseBinanceTickerPrices(
    const std::string& json,
    const std::vector<std::wstring>& symbols);
