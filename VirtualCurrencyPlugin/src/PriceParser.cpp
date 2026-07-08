#include "PriceParser.h"

#include <cstdlib>

namespace
{
std::string NarrowAscii(const std::wstring& value)
{
    std::string result;
    result.reserve(value.size());
    for (wchar_t ch : value)
    {
        if (ch > 0x7F)
        {
            return {};
        }
        result.push_back(static_cast<char>(ch));
    }
    return result;
}

bool IsJsonArrayLike(const std::string& json)
{
    const auto first = json.find_first_not_of(" \r\n\t");
    const auto last = json.find_last_not_of(" \r\n\t");
    return first != std::string::npos && last != std::string::npos &&
           json[first] == '[' && json[last] == ']';
}

bool ParseDouble(const std::string& text, double& value)
{
    char* parse_end = nullptr;
    value = std::strtod(text.c_str(), &parse_end);
    return parse_end != text.c_str() && parse_end != nullptr && *parse_end == '\0';
}
}

std::map<std::wstring, double> ParseBinanceTickerPrices(
    const std::string& json,
    const std::vector<std::wstring>& symbols)
{
    std::map<std::wstring, double> prices;
    if (!IsJsonArrayLike(json))
    {
        return prices;
    }

    for (const auto& symbol : symbols)
    {
        const std::string narrow_symbol = NarrowAscii(symbol);
        if (narrow_symbol.empty())
        {
            continue;
        }

        const std::string symbol_pattern = "\"symbol\":\"" + narrow_symbol + "\"";
        const auto symbol_pos = json.find(symbol_pattern);
        if (symbol_pos == std::string::npos)
        {
            continue;
        }

        const auto object_end = json.find('}', symbol_pos);
        if (object_end == std::string::npos)
        {
            return {};
        }

        const std::string price_pattern = "\"price\":\"";
        const auto price_pos = json.find(price_pattern, symbol_pos);
        if (price_pos == std::string::npos || price_pos > object_end)
        {
            continue;
        }

        const auto value_begin = price_pos + price_pattern.size();
        const auto value_end = json.find('"', value_begin);
        if (value_end == std::string::npos || value_end > object_end)
        {
            return {};
        }

        const std::string price_text = json.substr(value_begin, value_end - value_begin);
        double price = 0.0;
        if (ParseDouble(price_text, price))
        {
            prices.emplace(symbol, price);
        }
    }

    return prices;
}
