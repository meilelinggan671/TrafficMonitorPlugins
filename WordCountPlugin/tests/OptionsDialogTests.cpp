#include <iostream>

#include "..\\include\\OptionsDialogLayout.h"
#include "..\\src\\OptionsDialog.cpp"

int RunOptionsDialogTests()
{
    HourKey parsed{};
    if (!TryParseDateText(L"2026-07-06", parsed))
    {
        std::wcerr << L"options dialog should parse valid date text\n";
        return 1;
    }

    if (parsed.year != 2026 || parsed.month != 7 || parsed.day != 6 || parsed.hour != 0)
    {
        std::wcerr << L"parsed date should keep year/month/day and reset hour\n";
        return 1;
    }

    if (TryParseDateText(L"2026-07-32", parsed))
    {
        std::wcerr << L"options dialog should reject invalid day values\n";
        return 1;
    }

    if (MapDimensionText(L"按周") != AggregateDimension::Week)
    {
        std::wcerr << L"options dialog should map week text to weekly aggregation\n";
        return 1;
    }

    if (FormatHistoryRow({L"2026-07-06", 1234}) != L"2026-07-06    1234")
    {
        std::wcerr << L"options dialog should render history row text with label and count\n";
        return 1;
    }

    const WordCountOptionsLayout layout = GetWordCountOptionsLayout();
    if (layout.font_point_size != 9 || layout.margin != 16 || layout.group_gap != 12 || layout.control_height != 24)
    {
        std::wcerr << L"word count options layout should use the shared compact dialog rhythm\n";
        return 1;
    }

    if (layout.window_width != 760 || layout.window_height != 560)
    {
        std::wcerr << L"word count options dialog should reserve enough room for chart and tabs\n";
        return 1;
    }

    if (layout.stats_tab.x != 16 || layout.stats_tab.y != 16 || layout.settings_tab.x <= layout.stats_tab.x)
    {
        std::wcerr << L"word count options dialog should expose history and settings tab positions\n";
        return 1;
    }

    if (layout.chart.height <= layout.history_table.height || layout.chart.y >= layout.history_table.y)
    {
        std::wcerr << L"word count options dialog should make the chart the primary visual area\n";
        return 1;
    }

    if (layout.date_picker_format_width < 100 || layout.chart_grid_lines != 4)
    {
        std::wcerr << L"word count options dialog should define date picker width and chart grid density\n";
        return 1;
    }

    if (layout.history_date_column_width + layout.history_count_column_width < layout.history_table.width - 32)
    {
        std::wcerr << L"history table columns should fill the visible list width without large blank space\n";
        return 1;
    }

    if (layout.cancel_button.y + layout.cancel_button.height + layout.margin > layout.client_height)
    {
        std::wcerr << L"word count options action buttons should fit inside the client area with margin\n";
        return 1;
    }

    const HourKey today{2026, 7, 6, 12};
    const HourKey start = AddDays(today, -6);
    if (start.year != 2026 || start.month != 6 || start.day != 30)
    {
        std::wcerr << L"options dialog should default start date to the recent 7-day window\n";
        return 1;
    }

    return 0;
}
