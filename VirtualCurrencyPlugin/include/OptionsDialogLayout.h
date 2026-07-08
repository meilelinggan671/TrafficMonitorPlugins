#pragma once

struct VirtualCurrencyDialogRect
{
    int x;
    int y;
    int width;
    int height;
};

struct VirtualCurrencyOptionsLayout
{
    int window_width;
    int window_height;
    int client_width;
    int client_height;
    int font_point_size;
    int margin;
    int group_gap;
    int label_width;
    int control_height;
    VirtualCurrencyDialogRect network_group;
    VirtualCurrencyDialogRect mode_direct;
    VirtualCurrencyDialogRect mode_proxy;
    VirtualCurrencyDialogRect proxy_url;
    VirtualCurrencyDialogRect key_id;
    VirtualCurrencyDialogRect secret;
    VirtualCurrencyDialogRect test_connection;
    VirtualCurrencyDialogRect connection_status;
    VirtualCurrencyDialogRect display_group;
    VirtualCurrencyDialogRect refresh_interval;
    VirtualCurrencyDialogRect refresh_interval_spin;
    VirtualCurrencyDialogRect value_suffix;
    VirtualCurrencyDialogRect log_group;
    VirtualCurrencyDialogRect log_enabled;
    VirtualCurrencyDialogRect log_retention;
    VirtualCurrencyDialogRect log_retention_spin;
    VirtualCurrencyDialogRect open_log;
    VirtualCurrencyDialogRect clear_logs;
    VirtualCurrencyDialogRect ok_button;
    VirtualCurrencyDialogRect cancel_button;
};

inline constexpr VirtualCurrencyOptionsLayout GetVirtualCurrencyOptionsLayout()
{
    return {
        540,
        430,
        540,
        430,
        9,
        16,
        12,
        88,
        24,
        {16, 16, 508, 158},
        {120, 44, 126, 24},
        {260, 44, 144, 24},
        {120, 78, 380, 24},
        {120, 112, 142, 24},
        {322, 112, 178, 24},
        {120, 140, 92, 28},
        {226, 144, 274, 22},
        {16, 186, 508, 82},
        {120, 218, 82, 24},
        {184, 218, 18, 24},
        {322, 218, 178, 24},
        {16, 280, 508, 82},
        {32, 314, 124, 24},
        {260, 314, 72, 24},
        {314, 314, 18, 24},
        {342, 312, 80, 28},
        {432, 312, 80, 28},
        {328, 374, 88, 30},
        {428, 374, 88, 30},
    };
}
