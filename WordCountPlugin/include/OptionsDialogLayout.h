#pragma once

struct WordCountDialogRect
{
    int x;
    int y;
    int width;
    int height;
};

struct WordCountOptionsLayout
{
    int window_width;
    int window_height;
    int client_width;
    int client_height;
    int font_point_size;
    int margin;
    int group_gap;
    int control_height;
    int date_picker_format_width;
    int chart_grid_lines;
    int history_date_column_width;
    int history_count_column_width;
    WordCountDialogRect tab_control;
    WordCountDialogRect stats_tab;
    WordCountDialogRect settings_tab;
    WordCountDialogRect dimension_combo;
    WordCountDialogRect start_date_edit;
    WordCountDialogRect end_date_edit;
    WordCountDialogRect apply_filter;
    WordCountDialogRect chart;
    WordCountDialogRect history_table;
    WordCountDialogRect display_group;
    WordCountDialogRect value_suffix_edit;
    WordCountDialogRect retention_group;
    WordCountDialogRect retention_days_edit;
    WordCountDialogRect data_group;
    WordCountDialogRect clear_history;
    WordCountDialogRect ok_button;
    WordCountDialogRect cancel_button;
};

inline constexpr WordCountOptionsLayout GetWordCountOptionsLayout()
{
    return {
        760,
        560,
        760,
        560,
        9,
        16,
        12,
        24,
        112,
        4,
        430,
        230,
        {16, 16, 728, 456},
        {16, 16, 96, 28},
        {120, 16, 96, 28},
        {72, 58, 110, 240},
        {270, 58, 112, 24},
        {462, 58, 112, 24},
        {622, 56, 96, 28},
        {28, 98, 692, 236},
        {28, 346, 692, 108},
        {28, 64, 692, 88},
        {120, 102, 180, 24},
        {28, 164, 692, 88},
        {120, 202, 88, 24},
        {28, 264, 692, 96},
        {120, 304, 96, 28},
        {556, 486, 88, 30},
        {656, 486, 88, 30},
    };
}
