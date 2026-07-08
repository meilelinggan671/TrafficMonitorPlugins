#include "OptionsDialog.h"

#include "OptionsDialogLayout.h"

#include <algorithm>
#include <array>
#include <commctrl.h>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace
{
constexpr wchar_t kWindowClassName[] = L"WordCountPluginOptionsWindow";
constexpr wchar_t kChartClassName[] = L"WordCountPluginChartWindow";
constexpr wchar_t kDialogTitle[] = L"Word Count Plugin 选项";

extern "C" IMAGE_DOS_HEADER __ImageBase;

enum ControlId
{
    IDC_DIMENSION = 1001,
    IDC_START_DATE = 1002,
    IDC_END_DATE = 1003,
    IDC_RETENTION_DAYS = 1004,
    IDC_APPLY_FILTER = 1005,
    IDC_CLEAR_HISTORY = 1006,
    IDC_HISTORY_LIST = 1007,
    IDC_CHART = 1008,
    IDC_VALUE_SUFFIX = 1009,
    IDC_OK = IDOK,
    IDC_CANCEL = IDCANCEL,
};

struct DialogState
{
    KeyCountStore* store{};
    HourKey today{};
    HourKey filter_start{};
    HourKey filter_end{};
    AggregateDimension dimension{AggregateDimension::Day};
    std::vector<HistoryPoint> points;
    bool saved{false};
    HFONT font{};
    bool font_owned{false};
    int active_tab{0};

    HWND tab_control{};
    HWND dimension_combo{};
    HWND start_date_edit{};
    HWND end_date_edit{};
    HWND retention_days_edit{};
    HWND value_suffix_edit{};
    HWND history_list{};
    HWND chart{};
    std::vector<HWND> stats_controls;
    std::vector<HWND> settings_controls;
};

HINSTANCE GetCurrentModuleInstance()
{
    return reinterpret_cast<HINSTANCE>(&__ImageBase);
}

std::wstring GetWindowTextValue(HWND hwnd)
{
    const int length = GetWindowTextLengthW(hwnd);
    if (length <= 0)
    {
        return {};
    }

    std::wstring value(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(hwnd, value.data(), length + 1);
    value.resize(static_cast<size_t>(length));
    return value;
}

void SetWindowTextValue(HWND hwnd, const std::wstring& value)
{
    SetWindowTextW(hwnd, value.c_str());
}

std::tuple<int, int, int, int> AsTuple(const HourKey& key)
{
    return std::make_tuple(key.year, key.month, key.day, key.hour);
}

long long DaysFromCivil(int year, unsigned month, unsigned day) noexcept
{
    year -= month <= 2 ? 1 : 0;
    const int era = (year >= 0 ? year : year - 399) / 400;
    const unsigned year_of_era = static_cast<unsigned>(year - era * 400);
    const unsigned adjusted_month = month > 2 ? month - 3U : month + 9U;
    const unsigned day_of_year = (153 * adjusted_month + 2) / 5 + day - 1;
    const unsigned day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return static_cast<long long>(era) * 146097LL + static_cast<long long>(day_of_era) - 719468LL;
}

HourKey CivilFromDays(long long days) noexcept
{
    days += 719468LL;
    const long long era = (days >= 0 ? days : days - 146096LL) / 146097LL;
    const unsigned day_of_era = static_cast<unsigned>(days - era * 146097LL);
    const unsigned year_of_era = (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    const int year = static_cast<int>(year_of_era) + static_cast<int>(era) * 400;
    const unsigned day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    const unsigned month_piece = (5 * day_of_year + 2) / 153;
    const unsigned day = day_of_year - (153 * month_piece + 2) / 5 + 1;
    const unsigned month = month_piece < 10 ? month_piece + 3U : month_piece - 9U;
    return HourKey{
        year + (month <= 2 ? 1 : 0),
        static_cast<int>(month),
        static_cast<int>(day),
        0};
}

bool IsValidDate(int year, int month, int day)
{
    if (year < 1900 || month < 1 || month > 12 || day < 1)
    {
        return false;
    }

    const HourKey normalized = CivilFromDays(DaysFromCivil(year, static_cast<unsigned>(month), static_cast<unsigned>(day)));
    return normalized.year == year && normalized.month == month && normalized.day == day;
}

HourKey AddDays(const HourKey& value, int offset_days)
{
    HourKey shifted = CivilFromDays(DaysFromCivil(value.year, static_cast<unsigned>(value.month), static_cast<unsigned>(value.day)) + offset_days);
    shifted.hour = value.hour;
    return shifted;
}

std::wstring FormatDateText(const HourKey& value)
{
    wchar_t buffer[16]{};
    swprintf_s(buffer, _countof(buffer), L"%04d-%02d-%02d", value.year, value.month, value.day);
    return buffer;
}

bool TryParseDateText(const std::wstring& text, HourKey& parsed)
{
    if (text.size() != 10 || text[4] != L'-' || text[7] != L'-')
    {
        return false;
    }

    for (size_t index : {0U, 1U, 2U, 3U, 5U, 6U, 8U, 9U})
    {
        if (text[index] < L'0' || text[index] > L'9')
        {
            return false;
        }
    }

    const int year = std::stoi(text.substr(0, 4));
    const int month = std::stoi(text.substr(5, 2));
    const int day = std::stoi(text.substr(8, 2));
    if (!IsValidDate(year, month, day))
    {
        return false;
    }

    parsed = HourKey{year, month, day, 0};
    return true;
}

bool TryParseInteger(const std::wstring& text, int& value)
{
    if (text.empty())
    {
        return false;
    }

    try
    {
        size_t parsed_length = 0;
        const int parsed_value = std::stoi(text, &parsed_length, 10);
        if (parsed_length != text.size())
        {
            return false;
        }
        value = parsed_value;
        return true;
    }
    catch (...)
    {
        return false;
    }
}

AggregateDimension MapDimensionText(const std::wstring& text)
{
    if (text == L"按小时")
    {
        return AggregateDimension::Hour;
    }
    if (text == L"按周")
    {
        return AggregateDimension::Week;
    }
    if (text == L"按月")
    {
        return AggregateDimension::Month;
    }
    return AggregateDimension::Day;
}

std::wstring FormatHistoryRow(const HistoryPoint& point)
{
    return point.label + L"    " + std::to_wstring(point.count);
}

HWND CreateControl(HWND parent, const wchar_t* class_name, const wchar_t* text, DWORD style, DWORD ex_style, int x, int y, int width, int height, int id, HFONT font, void* create_param = nullptr)
{
    HWND hwnd = CreateWindowExW(
        ex_style,
        class_name,
        text,
        WS_CHILD | WS_VISIBLE | style,
        x,
        y,
        width,
        height,
        parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetCurrentModuleInstance(),
        create_param);
    if (hwnd != nullptr && font != nullptr)
    {
        SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
    return hwnd;
}

HFONT CreateDialogFont(HWND hwnd, int point_size)
{
    HDC hdc = GetDC(hwnd);
    const int dpi_y = hdc != nullptr ? GetDeviceCaps(hdc, LOGPIXELSY) : 96;
    if (hdc != nullptr)
    {
        ReleaseDC(hwnd, hdc);
    }

    return CreateFontW(
        -MulDiv(point_size, dpi_y, 72),
        0,
        0,
        0,
        FW_NORMAL,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE,
        L"Segoe UI");
}

HWND CreateTrackedControl(std::vector<HWND>& controls, HWND parent, const wchar_t* class_name, const wchar_t* text, DWORD style, DWORD ex_style, int x, int y, int width, int height, int id, HFONT font, void* create_param = nullptr)
{
    HWND control = CreateControl(parent, class_name, text, style, ex_style, x, y, width, height, id, font, create_param);
    if (control != nullptr)
    {
        controls.push_back(control);
    }
    return control;
}

void InsertHistoryColumns(HWND list_view)
{
    const auto layout = GetWordCountOptionsLayout();
    LVCOLUMNW date_column{};
    date_column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
    date_column.fmt = LVCFMT_LEFT;
    date_column.cx = layout.history_date_column_width;
    date_column.pszText = const_cast<LPWSTR>(L"日期");
    ListView_InsertColumn(list_view, 0, &date_column);

    LVCOLUMNW count_column{};
    count_column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
    count_column.fmt = LVCFMT_RIGHT;
    count_column.cx = layout.history_count_column_width;
    count_column.pszText = const_cast<LPWSTR>(L"数量");
    ListView_InsertColumn(list_view, 1, &count_column);
    ListView_SetExtendedListViewStyle(list_view, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
}

void SetDatePickerValue(HWND hwnd, const HourKey& value)
{
    SYSTEMTIME system_time{};
    system_time.wYear = static_cast<WORD>(value.year);
    system_time.wMonth = static_cast<WORD>(value.month);
    system_time.wDay = static_cast<WORD>(value.day);
    DateTime_SetSystemtime(hwnd, GDT_VALID, &system_time);
}

bool TryGetDatePickerValue(HWND hwnd, HourKey& parsed)
{
    SYSTEMTIME system_time{};
    if (DateTime_GetSystemtime(hwnd, &system_time) != GDT_VALID)
    {
        return false;
    }

    parsed = HourKey{static_cast<int>(system_time.wYear), static_cast<int>(system_time.wMonth), static_cast<int>(system_time.wDay), 0};
    return IsValidDate(parsed.year, parsed.month, parsed.day);
}

void ShowActiveTab(DialogState& state)
{
    for (HWND control : state.stats_controls)
    {
        ShowWindow(control, state.active_tab == 0 ? SW_SHOW : SW_HIDE);
    }
    for (HWND control : state.settings_controls)
    {
        ShowWindow(control, state.active_tab == 1 ? SW_SHOW : SW_HIDE);
    }
    if (state.chart != nullptr)
    {
        InvalidateRect(state.chart, nullptr, TRUE);
    }
}

std::wstring GetSelectedComboText(HWND combo)
{
    const int selection = static_cast<int>(SendMessageW(combo, CB_GETCURSEL, 0, 0));
    if (selection == CB_ERR)
    {
        return {};
    }

    const int length = static_cast<int>(SendMessageW(combo, CB_GETLBTEXTLEN, selection, 0));
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    SendMessageW(combo, CB_GETLBTEXT, selection, reinterpret_cast<LPARAM>(text.data()));
    text.resize(static_cast<size_t>(length));
    return text;
}

bool TryBuildQueryRange(HWND hwnd, DialogState& state, HourKey& start, HourKey& end, AggregateDimension& dimension)
{
    if (!TryGetDatePickerValue(state.start_date_edit, start))
    {
        MessageBoxW(hwnd, L"请选择有效的开始日期。", kDialogTitle, MB_ICONWARNING | MB_OK);
        return false;
    }

    if (!TryGetDatePickerValue(state.end_date_edit, end))
    {
        MessageBoxW(hwnd, L"请选择有效的结束日期。", kDialogTitle, MB_ICONWARNING | MB_OK);
        return false;
    }

    end.hour = 23;
    dimension = MapDimensionText(GetSelectedComboText(state.dimension_combo));
    if (AsTuple(start) > AsTuple(end))
    {
        MessageBoxW(hwnd, L"结束日期不能早于开始日期。", kDialogTitle, MB_ICONWARNING | MB_OK);
        return false;
    }

    return true;
}

void UpdateHistoryList(DialogState& state)
{
    ListView_DeleteAllItems(state.history_list);
    for (int index = 0; index < static_cast<int>(state.points.size()); ++index)
    {
        const auto& point = state.points[static_cast<size_t>(index)];
        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = index;
        item.iSubItem = 0;
        item.pszText = const_cast<LPWSTR>(point.label.c_str());
        ListView_InsertItem(state.history_list, &item);

        std::wstring count = std::to_wstring(point.count);
        ListView_SetItemText(state.history_list, index, 1, count.data());
    }
}

void RefreshHistoryView(DialogState& state)
{
    state.points = state.store->Query(state.filter_start, state.filter_end, state.dimension);
    UpdateHistoryList(state);
    InvalidateRect(state.chart, nullptr, TRUE);
}

void DrawChart(HWND hwnd, HDC hdc, const DialogState& state)
{
    RECT rect{};
    GetClientRect(hwnd, &rect);
    FillRect(hdc, &rect, reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    SetBkMode(hdc, TRANSPARENT);

    if (state.points.empty())
    {
        const wchar_t* message = L"无历史数据";
        SIZE text_size{};
        GetTextExtentPoint32W(hdc, message, lstrlenW(message), &text_size);
        TextOutW(
            hdc,
            (rect.right - text_size.cx) / 2,
            (rect.bottom - text_size.cy) / 2,
            message,
            lstrlenW(message));
        return;
    }

    const int left = 52;
    const int top = 16;
    const int right = rect.right - 16;
    const int bottom = rect.bottom - 36;
    const auto layout = GetWordCountOptionsLayout();

    HPEN grid_pen = CreatePen(PS_SOLID, 1, RGB(230, 230, 230));
    HPEN previous_pen = static_cast<HPEN>(SelectObject(hdc, grid_pen));
    for (int index = 1; index <= layout.chart_grid_lines; ++index)
    {
        const int y = top + ((bottom - top) * index / (layout.chart_grid_lines + 1));
        MoveToEx(hdc, left, y, nullptr);
        LineTo(hdc, right, y);
    }

    HPEN axis_pen = CreatePen(PS_SOLID, 1, RGB(160, 160, 160));
    SelectObject(hdc, axis_pen);
    MoveToEx(hdc, left, top, nullptr);
    LineTo(hdc, left, bottom);
    LineTo(hdc, right, bottom);

    unsigned long long max_count = 0;
    for (const auto& point : state.points)
    {
        max_count = std::max(max_count, point.count);
    }
    if (max_count == 0)
    {
        max_count = 1;
    }

    std::vector<POINT> polyline_points;
    polyline_points.reserve(state.points.size());
    const int chart_width = std::max(1, right - left);
    const int chart_height = std::max(1, bottom - top);
    const size_t denominator = state.points.size() > 1 ? state.points.size() - 1 : 1;
    for (size_t index = 0; index < state.points.size(); ++index)
    {
        const double ratio_x = static_cast<double>(index) / static_cast<double>(denominator);
        const double ratio_y = static_cast<double>(state.points[index].count) / static_cast<double>(max_count);
        POINT point{};
        point.x = left + static_cast<int>(ratio_x * chart_width);
        point.y = bottom - static_cast<int>(ratio_y * chart_height);
        polyline_points.push_back(point);
    }

    HPEN line_pen = CreatePen(PS_SOLID, 2, RGB(36, 106, 225));
    SelectObject(hdc, line_pen);
    if (polyline_points.size() > 1)
    {
        Polyline(hdc, polyline_points.data(), static_cast<int>(polyline_points.size()));
    }
    else
    {
        Rectangle(
            hdc,
            polyline_points.front().x - 2,
            polyline_points.front().y - 2,
            polyline_points.front().x + 3,
            polyline_points.front().y + 3);
    }

    SetTextColor(hdc, RGB(80, 80, 80));
    const std::wstring max_label = std::to_wstring(max_count);
    TextOutW(hdc, 8, top - 2, max_label.c_str(), static_cast<int>(max_label.size()));

    const std::wstring& first_label = state.points.front().label;
    const std::wstring& last_label = state.points.back().label;
    TextOutW(hdc, left, bottom + 8, first_label.c_str(), static_cast<int>(first_label.size()));
    if (last_label != first_label)
    {
        SIZE last_size{};
        GetTextExtentPoint32W(hdc, last_label.c_str(), static_cast<int>(last_label.size()), &last_size);
        TextOutW(hdc, right - last_size.cx, bottom + 8, last_label.c_str(), static_cast<int>(last_label.size()));
    }

    SelectObject(hdc, previous_pen);
    DeleteObject(line_pen);
    DeleteObject(axis_pen);
    DeleteObject(grid_pen);
}

LRESULT CALLBACK ChartWindowProc(HWND hwnd, UINT message, WPARAM w_param, LPARAM l_param)
{
    switch (message)
    {
    case WM_NCCREATE:
    {
        auto* create_struct = reinterpret_cast<CREATESTRUCTW*>(l_param);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create_struct->lpCreateParams));
        return TRUE;
    }
    case WM_PAINT:
    {
        PAINTSTRUCT paint{};
        HDC hdc = BeginPaint(hwnd, &paint);
        const auto* state = reinterpret_cast<DialogState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (state != nullptr)
        {
            DrawChart(hwnd, hdc, *state);
        }
        EndPaint(hwnd, &paint);
        return 0;
    }
    default:
        break;
    }

    return DefWindowProcW(hwnd, message, w_param, l_param);
}

void ApplyCurrentFilter(HWND hwnd, DialogState& state)
{
    HourKey start{};
    HourKey end{};
    AggregateDimension dimension = AggregateDimension::Day;
    if (!TryBuildQueryRange(hwnd, state, start, end, dimension))
    {
        return;
    }

    state.filter_start = start;
    state.filter_end = end;
    state.dimension = dimension;
    RefreshHistoryView(state);
}

void SaveOptions(HWND hwnd, DialogState& state)
{
    int retention_days = 0;
    if (!TryParseInteger(GetWindowTextValue(state.retention_days_edit), retention_days) || retention_days < 1 || retention_days > 365)
    {
        MessageBoxW(hwnd, L"保存天数请输入 1-365 之间的整数。", L"Word Count Plugin", MB_ICONWARNING | MB_OK);
        return;
    }

    state.store->SetRetentionDays(retention_days);
    state.store->SetValueSuffix(GetWindowTextValue(state.value_suffix_edit));
    state.store->CleanupExpired(state.today);
    if (!state.store->Save())
    {
        MessageBoxW(hwnd, L"保存设置失败。", L"Word Count Plugin", MB_ICONERROR | MB_OK);
        return;
    }

    state.saved = true;
    DestroyWindow(hwnd);
}

void ClearHistory(HWND hwnd, DialogState& state)
{
    // 清空历史只删除今天之前的数据，今日累计继续保留，避免用户误清零当前统计。
    if (MessageBoxW(hwnd, L"将删除今天之前的统计数据，今日计数不会清零。", L"Word Count Plugin", MB_ICONQUESTION | MB_OKCANCEL) != IDOK)
    {
        return;
    }

    state.store->ClearHistoryBeforeToday(state.today);
    if (!state.store->Save())
    {
        MessageBoxW(hwnd, L"清空历史失败。", L"Word Count Plugin", MB_ICONERROR | MB_OK);
        return;
    }

    RefreshHistoryView(state);
}

void InitializeControls(HWND hwnd, DialogState& state)
{
    const auto layout = GetWordCountOptionsLayout();
    state.font = CreateDialogFont(hwnd, layout.font_point_size);
    state.font_owned = state.font != nullptr;
    if (state.font == nullptr)
    {
        state.font = reinterpret_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    }

    state.tab_control = CreateControl(hwnd, WC_TABCONTROLW, L"", WS_TABSTOP, 0, layout.tab_control.x, layout.tab_control.y, layout.tab_control.width, layout.tab_control.height, 0, state.font);
    TCITEMW stats_tab{};
    stats_tab.mask = TCIF_TEXT;
    stats_tab.pszText = const_cast<LPWSTR>(L"历史统计");
    TabCtrl_InsertItem(state.tab_control, 0, &stats_tab);
    TCITEMW settings_tab{};
    settings_tab.mask = TCIF_TEXT;
    settings_tab.pszText = const_cast<LPWSTR>(L"设置");
    TabCtrl_InsertItem(state.tab_control, 1, &settings_tab);

    CreateTrackedControl(state.stats_controls, hwnd, L"STATIC", L"维度", 0, 0, 32, 60, 40, 22, 0, state.font);
    state.dimension_combo = CreateTrackedControl(state.stats_controls, hwnd, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 0, layout.dimension_combo.x, layout.dimension_combo.y, layout.dimension_combo.width, layout.dimension_combo.height, IDC_DIMENSION, state.font);
    SendMessageW(state.dimension_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"按小时"));
    SendMessageW(state.dimension_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"按天"));
    SendMessageW(state.dimension_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"按周"));
    SendMessageW(state.dimension_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"按月"));
    SendMessageW(state.dimension_combo, CB_SETCURSEL, 1, 0);

    CreateTrackedControl(state.stats_controls, hwnd, L"STATIC", L"开始日期", 0, 0, 200, 60, 70, 22, 0, state.font);
    state.start_date_edit = CreateTrackedControl(state.stats_controls, hwnd, DATETIMEPICK_CLASSW, L"", DTS_SHORTDATEFORMAT | WS_TABSTOP, 0, layout.start_date_edit.x, layout.start_date_edit.y, layout.start_date_edit.width, layout.start_date_edit.height, IDC_START_DATE, state.font);
    DateTime_SetFormat(state.start_date_edit, L"yyyy-MM-dd");

    CreateTrackedControl(state.stats_controls, hwnd, L"STATIC", L"结束日期", 0, 0, 392, 60, 70, 22, 0, state.font);
    state.end_date_edit = CreateTrackedControl(state.stats_controls, hwnd, DATETIMEPICK_CLASSW, L"", DTS_SHORTDATEFORMAT | WS_TABSTOP, 0, layout.end_date_edit.x, layout.end_date_edit.y, layout.end_date_edit.width, layout.end_date_edit.height, IDC_END_DATE, state.font);
    DateTime_SetFormat(state.end_date_edit, L"yyyy-MM-dd");

    CreateTrackedControl(state.stats_controls, hwnd, L"BUTTON", L"应用筛选", WS_TABSTOP, 0, layout.apply_filter.x, layout.apply_filter.y, layout.apply_filter.width, layout.apply_filter.height, IDC_APPLY_FILTER, state.font);

    state.chart = CreateTrackedControl(state.stats_controls, hwnd, kChartClassName, L"", WS_BORDER, 0, layout.chart.x, layout.chart.y, layout.chart.width, layout.chart.height, IDC_CHART, state.font, &state);
    state.history_list = CreateTrackedControl(state.stats_controls, hwnd, WC_LISTVIEWW, L"", WS_BORDER | LVS_REPORT | LVS_SINGLESEL | LVS_NOSORTHEADER | WS_TABSTOP, WS_EX_CLIENTEDGE, layout.history_table.x, layout.history_table.y, layout.history_table.width, layout.history_table.height, IDC_HISTORY_LIST, state.font);
    InsertHistoryColumns(state.history_list);

    CreateTrackedControl(state.settings_controls, hwnd, L"BUTTON", L"显示设置", BS_GROUPBOX, 0, layout.display_group.x, layout.display_group.y, layout.display_group.width, layout.display_group.height, 0, state.font);
    CreateTrackedControl(state.settings_controls, hwnd, L"STATIC", L"值后缀", 0, 0, 48, 104, 70, 22, 0, state.font);
    state.value_suffix_edit = CreateTrackedControl(state.settings_controls, hwnd, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, 0, layout.value_suffix_edit.x, layout.value_suffix_edit.y, layout.value_suffix_edit.width, layout.value_suffix_edit.height, IDC_VALUE_SUFFIX, state.font);

    CreateTrackedControl(state.settings_controls, hwnd, L"BUTTON", L"历史保留", BS_GROUPBOX, 0, layout.retention_group.x, layout.retention_group.y, layout.retention_group.width, layout.retention_group.height, 0, state.font);
    CreateTrackedControl(state.settings_controls, hwnd, L"STATIC", L"保存天数", 0, 0, 48, 204, 70, 22, 0, state.font);
    state.retention_days_edit = CreateTrackedControl(state.settings_controls, hwnd, L"EDIT", L"", WS_BORDER | ES_NUMBER | ES_AUTOHSCROLL | WS_TABSTOP, 0, layout.retention_days_edit.x, layout.retention_days_edit.y, layout.retention_days_edit.width, layout.retention_days_edit.height, IDC_RETENTION_DAYS, state.font);
    CreateTrackedControl(state.settings_controls, hwnd, L"STATIC", L"天", 0, 0, 214, 204, 28, 22, 0, state.font);

    CreateTrackedControl(state.settings_controls, hwnd, L"BUTTON", L"数据管理", BS_GROUPBOX, 0, layout.data_group.x, layout.data_group.y, layout.data_group.width, layout.data_group.height, 0, state.font);
    CreateTrackedControl(state.settings_controls, hwnd, L"BUTTON", L"清空历史", WS_TABSTOP, 0, layout.clear_history.x, layout.clear_history.y, layout.clear_history.width, layout.clear_history.height, IDC_CLEAR_HISTORY, state.font);

    CreateControl(hwnd, L"BUTTON", L"确定", WS_TABSTOP | BS_DEFPUSHBUTTON, 0, layout.ok_button.x, layout.ok_button.y, layout.ok_button.width, layout.ok_button.height, IDC_OK, state.font);
    CreateControl(hwnd, L"BUTTON", L"取消", WS_TABSTOP, 0, layout.cancel_button.x, layout.cancel_button.y, layout.cancel_button.width, layout.cancel_button.height, IDC_CANCEL, state.font);

    const HourKey default_start = AddDays(state.today, -6);
    state.filter_start = HourKey{default_start.year, default_start.month, default_start.day, 0};
    state.filter_end = HourKey{state.today.year, state.today.month, state.today.day, 23};
    state.dimension = AggregateDimension::Day;

    SetDatePickerValue(state.start_date_edit, default_start);
    SetDatePickerValue(state.end_date_edit, state.today);
    SetWindowTextValue(state.retention_days_edit, std::to_wstring(state.store->GetRetentionDays()));
    SetWindowTextValue(state.value_suffix_edit, state.store->GetValueSuffix());

    RefreshHistoryView(state);
    ShowActiveTab(state);
}

LRESULT CALLBACK OptionsWindowProc(HWND hwnd, UINT message, WPARAM w_param, LPARAM l_param)
{
    auto* state = reinterpret_cast<DialogState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (message)
    {
    case WM_NCCREATE:
    {
        auto* create_struct = reinterpret_cast<CREATESTRUCTW*>(l_param);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create_struct->lpCreateParams));
        return TRUE;
    }
    case WM_CREATE:
        state = reinterpret_cast<DialogState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        InitializeControls(hwnd, *state);
        return 0;
    case WM_COMMAND:
        if (state == nullptr)
        {
            return 0;
        }
        switch (LOWORD(w_param))
        {
        case IDC_APPLY_FILTER:
            ApplyCurrentFilter(hwnd, *state);
            return 0;
        case IDC_CLEAR_HISTORY:
            ClearHistory(hwnd, *state);
            return 0;
        case IDC_OK:
            SaveOptions(hwnd, *state);
            return 0;
        case IDC_CANCEL:
            DestroyWindow(hwnd);
            return 0;
        default:
            break;
        }
        break;
    case WM_NOTIFY:
        if (state != nullptr)
        {
            const auto* notify = reinterpret_cast<NMHDR*>(l_param);
            if (notify != nullptr && notify->hwndFrom == state->tab_control && notify->code == TCN_SELCHANGE)
            {
                state->active_tab = static_cast<int>(TabCtrl_GetCurSel(state->tab_control));
                ShowActiveTab(*state);
                return 0;
            }
        }
        break;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (state != nullptr && state->font_owned && state->font != nullptr)
        {
            DeleteObject(state->font);
            state->font = nullptr;
            state->font_owned = false;
        }
        return 0;
    default:
        break;
    }

    return DefWindowProcW(hwnd, message, w_param, l_param);
}

void RegisterWindowClass(const wchar_t* class_name, WNDPROC window_proc, HBRUSH background)
{
    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = GetCurrentModuleInstance();
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.hbrBackground = background;
    window_class.lpszClassName = class_name;
    RegisterClassExW(&window_class);
}

void EnsureWindowClassesRegistered()
{
    static bool registered = false;
    if (registered)
    {
        return;
    }

    INITCOMMONCONTROLSEX common_controls{};
    common_controls.dwSize = sizeof(common_controls);
    common_controls.dwICC = ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES | ICC_DATE_CLASSES;
    InitCommonControlsEx(&common_controls);

    RegisterWindowClass(kWindowClassName, OptionsWindowProc, reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1));
    RegisterWindowClass(kChartClassName, ChartWindowProc, reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    registered = true;
}

void CenterWindowOnScreen(HWND hwnd)
{
    RECT rect{};
    GetWindowRect(hwnd, &rect);
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    const int screen_width = GetSystemMetrics(SM_CXSCREEN);
    const int screen_height = GetSystemMetrics(SM_CYSCREEN);
    SetWindowPos(hwnd, nullptr, (screen_width - width) / 2, (screen_height - height) / 2, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
}

void AdjustWindowSizeForClientArea(DWORD style, DWORD ex_style, int client_width, int client_height, int& window_width, int& window_height)
{
    RECT rect{0, 0, client_width, client_height};
    AdjustWindowRectEx(&rect, style, FALSE, ex_style);
    window_width = rect.right - rect.left;
    window_height = rect.bottom - rect.top;
}
}

bool ShowOptionsDialogWindow(HWND owner, KeyCountStore& store, const HourKey& today)
{
    EnsureWindowClassesRegistered();
    const auto layout = GetWordCountOptionsLayout();

    DialogState state;
    state.store = &store;
    state.today = today;

    const DWORD ex_style = WS_EX_DLGMODALFRAME;
    const DWORD style = WS_CAPTION | WS_SYSMENU | WS_POPUP;
    int window_width = layout.window_width;
    int window_height = layout.window_height;
    AdjustWindowSizeForClientArea(style, ex_style, layout.client_width, layout.client_height, window_width, window_height);

    HWND hwnd = CreateWindowExW(
        ex_style,
        kWindowClassName,
        kDialogTitle,
        style,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        window_width,
        window_height,
        owner,
        nullptr,
        GetCurrentModuleInstance(),
        &state);
    if (hwnd == nullptr)
    {
        return false;
    }

    if (owner != nullptr)
    {
        EnableWindow(owner, FALSE);
    }

    CenterWindowOnScreen(hwnd);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG message{};
    while (IsWindow(hwnd) && GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        if (!IsDialogMessageW(hwnd, &message))
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }

    if (owner != nullptr)
    {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }

    return state.saved;
}
