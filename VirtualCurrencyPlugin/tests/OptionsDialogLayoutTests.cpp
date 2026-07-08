#include <iostream>

#include "..\\include\\OptionsDialogLayout.h"

int RunOptionsDialogLayoutTests()
{
    const VirtualCurrencyOptionsLayout layout = GetVirtualCurrencyOptionsLayout();
    if (layout.font_point_size != 9 || layout.margin != 16 || layout.group_gap != 12 || layout.control_height != 24)
    {
        std::wcerr << L"virtual currency options layout should use the shared compact dialog rhythm\n";
        return 1;
    }

    if (layout.window_width != 540 || layout.window_height != 430)
    {
        std::wcerr << L"virtual currency options dialog should use the designed window size\n";
        return 1;
    }

    if (layout.network_group.y >= layout.display_group.y || layout.display_group.y >= layout.log_group.y)
    {
        std::wcerr << L"virtual currency options sections should be ordered by task priority\n";
        return 1;
    }

    if (layout.proxy_url.width <= layout.secret.width || layout.test_connection.y <= layout.secret.y)
    {
        std::wcerr << L"network settings should give proxy URL room and place testing below credentials\n";
        return 1;
    }

    if (layout.connection_status.x <= layout.test_connection.x || layout.connection_status.width < 240)
    {
        std::wcerr << L"connection test status should sit beside the test button with enough readable space\n";
        return 1;
    }

    if (layout.refresh_interval_spin.x <= layout.refresh_interval.x || layout.log_retention_spin.x <= layout.log_retention.x)
    {
        std::wcerr << L"numeric fields should reserve space for up-down controls\n";
        return 1;
    }

    if (layout.ok_button.y != layout.cancel_button.y || layout.cancel_button.x <= layout.ok_button.x)
    {
        std::wcerr << L"dialog action buttons should be aligned at the bottom right\n";
        return 1;
    }

    if (layout.ok_button.y + layout.ok_button.height + layout.margin > layout.client_height)
    {
        std::wcerr << L"virtual currency options action buttons should fit inside the client area with margin\n";
        return 1;
    }

    return 0;
}
