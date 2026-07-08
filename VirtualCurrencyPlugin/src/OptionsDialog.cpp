#include "OptionsDialog.h"

#include "BinanceFuturesClient.h"
#include "OptionsDialogLayout.h"
#include "PluginLogger.h"
#include "PriceParser.h"

#include <commctrl.h>
#include <shellapi.h>

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace
{
constexpr wchar_t kWindowClassName[] = L"VirtualCurrencyPluginOptionsWindow";

enum ControlId
{
    IDC_MODE_DIRECT = 1001,
    IDC_MODE_PROXY = 1002,
    IDC_PROXY_URL = 1003,
    IDC_KEY_ID = 1004,
    IDC_SECRET = 1005,
    IDC_REFRESH_INTERVAL = 1006,
    IDC_LOG_ENABLED = 1007,
    IDC_LOG_RETENTION = 1008,
    IDC_TEST_CONNECTION = 1009,
    IDC_OPEN_LOG = 1010,
    IDC_CLEAR_LOGS = 1011,
    IDC_VALUE_SUFFIX = 1012,
    IDC_CONNECTION_STATUS = 1013,
    IDC_REFRESH_INTERVAL_SPIN = 1014,
    IDC_LOG_RETENTION_SPIN = 1015,
    IDC_OK = IDOK,
    IDC_CANCEL = IDCANCEL,
};

struct DialogState
{
    std::wstring config_path;
    NetworkConfig config;
    bool saved{false};
    HFONT font{};
    bool font_owned{false};

    HWND mode_direct{};
    HWND mode_proxy{};
    HWND proxy_url{};
    HWND key_id{};
    HWND secret{};
    HWND refresh_interval{};
    HWND refresh_interval_spin{};
    HWND value_suffix{};
    HWND log_enabled{};
    HWND log_retention{};
    HWND log_retention_spin{};
    HWND connection_status{};
};

std::tm CurrentLocalDay()
{
    const std::time_t now = std::time(nullptr);
    std::tm local_time{};
    localtime_s(&local_time, &now);
    local_time.tm_hour = 12;
    local_time.tm_min = 0;
    local_time.tm_sec = 0;
    return local_time;
}

int ClampInt(int value, int min_value, int max_value)
{
    return value < min_value ? min_value : (value > max_value ? max_value : value);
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

int GetIntegerValue(HWND hwnd, int default_value, int min_value, int max_value)
{
    try
    {
        const std::wstring text = GetWindowTextValue(hwnd);
        size_t parsed = 0;
        const int value = std::stoi(text, &parsed, 10);
        if (parsed != text.size())
        {
            return default_value;
        }
        return ClampInt(value, min_value, max_value);
    }
    catch (...)
    {
        return default_value;
    }
}

void SetWindowTextValue(HWND hwnd, const std::wstring& value)
{
    SetWindowTextW(hwnd, value.c_str());
}

void SetIntegerValue(HWND hwnd, int value)
{
    SetWindowTextW(hwnd, std::to_wstring(value).c_str());
}

HWND CreateControl(HWND parent, const wchar_t* class_name, const wchar_t* text, DWORD style, int x, int y, int width, int height, int id, HFONT font)
{
    HWND hwnd = CreateWindowExW(
        0,
        class_name,
        text,
        WS_CHILD | WS_VISIBLE | style,
        x,
        y,
        width,
        height,
        parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr),
        nullptr);
    if (hwnd != nullptr && font != nullptr)
    {
        SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
    return hwnd;
}

HWND CreateControlEx(HWND parent, const wchar_t* class_name, const wchar_t* text, DWORD style, DWORD ex_style, int x, int y, int width, int height, int id, HFONT font)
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
        GetModuleHandleW(nullptr),
        nullptr);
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

void UpdateModeControls(DialogState& state)
{
    const bool proxy_mode = SendMessageW(state.mode_proxy, BM_GETCHECK, 0, 0) == BST_CHECKED;
    EnableWindow(state.proxy_url, proxy_mode);
    EnableWindow(state.key_id, proxy_mode);
    EnableWindow(state.secret, proxy_mode);
}

void SetConnectionStatus(DialogState& state, const std::wstring& text)
{
    if (state.connection_status != nullptr)
    {
        SetWindowTextW(state.connection_status, text.c_str());
    }
}

NetworkConfig CollectConfig(DialogState& state)
{
    NetworkConfig config;
    config.mode = SendMessageW(state.mode_proxy, BM_GETCHECK, 0, 0) == BST_CHECKED ? NetworkMode::SignedProxy : NetworkMode::Direct;
    config.proxy_base_url = GetWindowTextValue(state.proxy_url);
    config.key_id = GetWindowTextValue(state.key_id);
    config.secret = GetWindowTextValue(state.secret);
    config.refresh_interval_seconds = GetIntegerValue(state.refresh_interval, 5, 5, 300);
    config.value_suffix = GetWindowTextValue(state.value_suffix);
    config.log_enabled = SendMessageW(state.log_enabled, BM_GETCHECK, 0, 0) == BST_CHECKED;
    config.log_retention_days = GetIntegerValue(state.log_retention, 2, 1, 30);
    return config;
}

bool ValidateConfig(HWND hwnd, const NetworkConfig& config)
{
    if (config.mode == NetworkMode::SignedProxy && !IsSignedProxyConfigValid(config))
    {
        MessageBoxW(hwnd, L"签名代理模式需要 HTTPS 代理地址、Key ID 和 Secret。", L"Virtual Currency Plugin", MB_ICONWARNING | MB_OK);
        return false;
    }
    return true;
}

void TestConnection(HWND hwnd, DialogState& state)
{
    const NetworkConfig config = CollectConfig(state);
    if (!ValidateConfig(hwnd, config))
    {
        SetConnectionStatus(state, L"状态：配置不完整");
        return;
    }

    SetConnectionStatus(state, L"状态：正在测试...");
    UpdateWindow(state.connection_status);

    std::string response_body;
    BinanceFuturesClient client(config);
    const auto start = std::chrono::steady_clock::now();
    if (!client.FetchTickerPrices(response_body))
    {
        SetConnectionStatus(state, L"状态：连接失败");
        MessageBoxW(hwnd, L"测试连接失败，请检查网络模式、代理地址和密钥。", L"Virtual Currency Plugin", MB_ICONERROR | MB_OK);
        return;
    }

    const std::vector<std::wstring> symbols{L"BTCUSDT", L"ETHUSDT", L"BNBUSDT", L"SOLUSDT"};
    const auto prices = ParseBinanceTickerPrices(response_body, symbols);
    if (prices.empty())
    {
        SetConnectionStatus(state, L"状态：响应无目标币种");
        MessageBoxW(hwnd, L"已收到响应，但没有解析到目标币种价格。", L"Virtual Currency Plugin", MB_ICONWARNING | MB_OK);
        return;
    }

    const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    const std::wstring message = L"测试连接成功，解析到 " + std::to_wstring(prices.size()) + L" 个币种，耗时 " + std::to_wstring(elapsed_ms) + L" ms。";
    SetConnectionStatus(state, L"状态：成功，" + std::to_wstring(prices.size()) + L" 个币种，" + std::to_wstring(elapsed_ms) + L" ms");
    MessageBoxW(hwnd, message.c_str(), L"Virtual Currency Plugin", MB_ICONINFORMATION | MB_OK);
}

void OpenLogFile(HWND hwnd, DialogState& state)
{
    const std::filesystem::path log_path(GetLogFilePath(state.config_path, CurrentLocalDay()));
    std::error_code ignored;
    std::filesystem::create_directories(log_path.parent_path(), ignored);
    if (!std::filesystem::exists(log_path))
    {
        std::wofstream file(log_path);
    }

    const HINSTANCE result = ShellExecuteW(hwnd, L"open", L"notepad.exe", log_path.c_str(), nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(result) <= 32)
    {
        MessageBoxW(hwnd, L"打开日志文件失败。", L"Virtual Currency Plugin", MB_ICONERROR | MB_OK);
    }
}

void ClearLogs(HWND hwnd, DialogState& state)
{
    ClearPluginLogs(state.config_path);
    MessageBoxW(hwnd, L"本地日志已清理。", L"Virtual Currency Plugin", MB_ICONINFORMATION | MB_OK);
}

void SaveOptions(HWND hwnd, DialogState& state)
{
    NetworkConfig config = CollectConfig(state);
    if (!ValidateConfig(hwnd, config))
    {
        return;
    }

    if (!SaveNetworkConfig(state.config_path, config))
    {
        MessageBoxW(hwnd, L"保存配置失败。", L"Virtual Currency Plugin", MB_ICONERROR | MB_OK);
        return;
    }

    CleanupOldLogs(state.config_path, config.log_retention_days, CurrentLocalDay());
    state.config = config;
    state.saved = true;
    DestroyWindow(hwnd);
}

void InitializeControls(HWND hwnd, DialogState& state)
{
    const auto layout = GetVirtualCurrencyOptionsLayout();
    state.font = CreateDialogFont(hwnd, layout.font_point_size);
    state.font_owned = state.font != nullptr;
    if (state.font == nullptr)
    {
        state.font = reinterpret_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    }

    CreateControl(hwnd, L"BUTTON", L"网络连接", BS_GROUPBOX, layout.network_group.x, layout.network_group.y, layout.network_group.width, layout.network_group.height, 0, state.font);
    CreateControl(hwnd, L"STATIC", L"网络模式", 0, 32, 46, layout.label_width, 22, 0, state.font);
    state.mode_direct = CreateControl(hwnd, L"BUTTON", L"直连 Binance", BS_AUTORADIOBUTTON | WS_TABSTOP, layout.mode_direct.x, layout.mode_direct.y, layout.mode_direct.width, layout.mode_direct.height, IDC_MODE_DIRECT, state.font);
    state.mode_proxy = CreateControl(hwnd, L"BUTTON", L"使用签名代理", BS_AUTORADIOBUTTON | WS_TABSTOP, layout.mode_proxy.x, layout.mode_proxy.y, layout.mode_proxy.width, layout.mode_proxy.height, IDC_MODE_PROXY, state.font);

    CreateControl(hwnd, L"STATIC", L"代理地址", 0, 32, 80, layout.label_width, 22, 0, state.font);
    state.proxy_url = CreateControl(hwnd, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, layout.proxy_url.x, layout.proxy_url.y, layout.proxy_url.width, layout.proxy_url.height, IDC_PROXY_URL, state.font);

    CreateControl(hwnd, L"STATIC", L"Key ID", 0, 32, 114, layout.label_width, 22, 0, state.font);
    state.key_id = CreateControl(hwnd, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, layout.key_id.x, layout.key_id.y, layout.key_id.width, layout.key_id.height, IDC_KEY_ID, state.font);
    CreateControl(hwnd, L"STATIC", L"Secret", 0, 274, 114, 48, 22, 0, state.font);
    state.secret = CreateControl(hwnd, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL | ES_PASSWORD | WS_TABSTOP, layout.secret.x, layout.secret.y, layout.secret.width, layout.secret.height, IDC_SECRET, state.font);
    CreateControl(hwnd, L"BUTTON", L"测试连接", WS_TABSTOP, layout.test_connection.x, layout.test_connection.y, layout.test_connection.width, layout.test_connection.height, IDC_TEST_CONNECTION, state.font);
    state.connection_status = CreateControl(hwnd, L"STATIC", L"状态：未测试", 0, layout.connection_status.x, layout.connection_status.y, layout.connection_status.width, layout.connection_status.height, IDC_CONNECTION_STATUS, state.font);

    CreateControl(hwnd, L"BUTTON", L"显示设置", BS_GROUPBOX, layout.display_group.x, layout.display_group.y, layout.display_group.width, layout.display_group.height, 0, state.font);
    CreateControl(hwnd, L"STATIC", L"刷新间隔", 0, 32, 220, layout.label_width, 22, 0, state.font);
    state.refresh_interval = CreateControl(hwnd, L"EDIT", L"", WS_BORDER | ES_NUMBER | WS_TABSTOP, layout.refresh_interval.x, layout.refresh_interval.y, layout.refresh_interval.width, layout.refresh_interval.height, IDC_REFRESH_INTERVAL, state.font);
    state.refresh_interval_spin = CreateControlEx(hwnd, UPDOWN_CLASSW, L"", UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS, 0, layout.refresh_interval_spin.x, layout.refresh_interval_spin.y, layout.refresh_interval_spin.width, layout.refresh_interval_spin.height, IDC_REFRESH_INTERVAL_SPIN, state.font);
    SendMessageW(state.refresh_interval_spin, UDM_SETBUDDY, reinterpret_cast<WPARAM>(state.refresh_interval), 0);
    SendMessageW(state.refresh_interval_spin, UDM_SETRANGE32, 5, 300);
    CreateControl(hwnd, L"STATIC", L"秒", 0, 208, 220, 28, 22, 0, state.font);
    CreateControl(hwnd, L"STATIC", L"值后缀", 0, 274, 220, 48, 22, 0, state.font);
    state.value_suffix = CreateControl(hwnd, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, layout.value_suffix.x, layout.value_suffix.y, layout.value_suffix.width, layout.value_suffix.height, IDC_VALUE_SUFFIX, state.font);

    CreateControl(hwnd, L"BUTTON", L"日志", BS_GROUPBOX, layout.log_group.x, layout.log_group.y, layout.log_group.width, layout.log_group.height, 0, state.font);
    state.log_enabled = CreateControl(hwnd, L"BUTTON", L"启用本地日志", BS_AUTOCHECKBOX | WS_TABSTOP, layout.log_enabled.x, layout.log_enabled.y, layout.log_enabled.width, layout.log_enabled.height, IDC_LOG_ENABLED, state.font);
    CreateControl(hwnd, L"STATIC", L"保留天数", 0, 192, 316, 68, 22, 0, state.font);
    state.log_retention = CreateControl(hwnd, L"EDIT", L"", WS_BORDER | ES_NUMBER | WS_TABSTOP, layout.log_retention.x, layout.log_retention.y, layout.log_retention.width, layout.log_retention.height, IDC_LOG_RETENTION, state.font);
    state.log_retention_spin = CreateControlEx(hwnd, UPDOWN_CLASSW, L"", UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS, 0, layout.log_retention_spin.x, layout.log_retention_spin.y, layout.log_retention_spin.width, layout.log_retention_spin.height, IDC_LOG_RETENTION_SPIN, state.font);
    SendMessageW(state.log_retention_spin, UDM_SETBUDDY, reinterpret_cast<WPARAM>(state.log_retention), 0);
    SendMessageW(state.log_retention_spin, UDM_SETRANGE32, 1, 30);
    CreateControl(hwnd, L"BUTTON", L"打开日志", WS_TABSTOP, layout.open_log.x, layout.open_log.y, layout.open_log.width, layout.open_log.height, IDC_OPEN_LOG, state.font);
    CreateControl(hwnd, L"BUTTON", L"清理日志", WS_TABSTOP, layout.clear_logs.x, layout.clear_logs.y, layout.clear_logs.width, layout.clear_logs.height, IDC_CLEAR_LOGS, state.font);

    CreateControl(hwnd, L"BUTTON", L"确定", WS_TABSTOP | BS_DEFPUSHBUTTON, layout.ok_button.x, layout.ok_button.y, layout.ok_button.width, layout.ok_button.height, IDC_OK, state.font);
    CreateControl(hwnd, L"BUTTON", L"取消", WS_TABSTOP, layout.cancel_button.x, layout.cancel_button.y, layout.cancel_button.width, layout.cancel_button.height, IDC_CANCEL, state.font);

    SendMessageW(state.mode_direct, BM_SETCHECK, state.config.mode == NetworkMode::Direct ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(state.mode_proxy, BM_SETCHECK, state.config.mode == NetworkMode::SignedProxy ? BST_CHECKED : BST_UNCHECKED, 0);
    SetWindowTextValue(state.proxy_url, state.config.proxy_base_url);
    SetWindowTextValue(state.key_id, state.config.key_id);
    SetWindowTextValue(state.secret, state.config.secret);
    SetIntegerValue(state.refresh_interval, state.config.refresh_interval_seconds);
    SetWindowTextValue(state.value_suffix, state.config.value_suffix);
    SendMessageW(state.log_enabled, BM_SETCHECK, state.config.log_enabled ? BST_CHECKED : BST_UNCHECKED, 0);
    SetIntegerValue(state.log_retention, state.config.log_retention_days);
    UpdateModeControls(state);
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
        switch (LOWORD(w_param))
        {
        case IDC_MODE_DIRECT:
        case IDC_MODE_PROXY:
            UpdateModeControls(*state);
            return 0;
        case IDC_TEST_CONNECTION:
            TestConnection(hwnd, *state);
            return 0;
        case IDC_OPEN_LOG:
            OpenLogFile(hwnd, *state);
            return 0;
        case IDC_CLEAR_LOGS:
            ClearLogs(hwnd, *state);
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

void RegisterOptionsWindowClass()
{
    static bool registered = false;
    if (registered)
    {
        return;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = OptionsWindowProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = kWindowClassName;
    RegisterClassExW(&wc);
    INITCOMMONCONTROLSEX common_controls{};
    common_controls.dwSize = sizeof(common_controls);
    common_controls.dwICC = ICC_UPDOWN_CLASS;
    InitCommonControlsEx(&common_controls);
    registered = true;
}

void AdjustWindowSizeForClientArea(DWORD style, DWORD ex_style, int client_width, int client_height, int& window_width, int& window_height)
{
    RECT rect{0, 0, client_width, client_height};
    AdjustWindowRectEx(&rect, style, FALSE, ex_style);
    window_width = rect.right - rect.left;
    window_height = rect.bottom - rect.top;
}
}

bool ShowOptionsDialogWindow(HWND owner, const std::wstring& config_path, NetworkConfig& config)
{
    RegisterOptionsWindowClass();
    const auto layout = GetVirtualCurrencyOptionsLayout();

    DialogState state;
    state.config_path = config_path;
    state.config = config;
    CleanupOldLogs(config_path, config.log_retention_days, CurrentLocalDay());

    const DWORD ex_style = WS_EX_DLGMODALFRAME;
    const DWORD style = WS_CAPTION | WS_SYSMENU | WS_POPUP;
    int window_width = layout.window_width;
    int window_height = layout.window_height;
    AdjustWindowSizeForClientArea(style, ex_style, layout.client_width, layout.client_height, window_width, window_height);

    HWND hwnd = CreateWindowExW(
        ex_style,
        kWindowClassName,
        L"Virtual Currency Plugin 选项",
        style,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        window_width,
        window_height,
        owner,
        nullptr,
        GetModuleHandleW(nullptr),
        &state);
    if (hwnd == nullptr)
    {
        return false;
    }

    if (owner != nullptr)
    {
        EnableWindow(owner, FALSE);
    }

    RECT rect{};
    GetWindowRect(hwnd, &rect);
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    const int screen_width = GetSystemMetrics(SM_CXSCREEN);
    const int screen_height = GetSystemMetrics(SM_CYSCREEN);
    SetWindowPos(hwnd, nullptr, (screen_width - width) / 2, (screen_height - height) / 2, 0, 0, SWP_NOZORDER | SWP_NOSIZE);

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg{};
    while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0) > 0)
    {
        if (!IsDialogMessageW(hwnd, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    if (owner != nullptr)
    {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }

    if (state.saved)
    {
        config = state.config;
    }
    return state.saved;
}
