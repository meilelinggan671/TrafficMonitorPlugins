#pragma once

#include <string>

struct HourKey
{
    int year{};
    int month{};
    int day{};
    int hour{};
};

enum class AggregateDimension
{
    Hour,
    Day,
    Week,
    Month
};

struct HistoryPoint
{
    std::wstring label;
    unsigned long long count{};
};
