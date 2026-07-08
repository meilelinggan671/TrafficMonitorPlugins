#include "BinanceFuturesClient.h"
#include "RequestSigner.h"

#include <windows.h>
#include <winhttp.h>

#include <string>
#include <utility>
#include <vector>

#pragma comment(lib, "winhttp.lib")

namespace
{
constexpr wchar_t kUserAgent[] = L"TrafficMonitorVirtualCurrencyPlugin/1.0";
constexpr wchar_t kBinanceHost[] = L"fapi.binance.com";
constexpr wchar_t kBinancePath[] = L"/fapi/v2/ticker/price";
constexpr char kProxyRequestBody[] =
    "{\"method\":\"GET\",\"url\":\"https://fapi.binance.com/fapi/v2/ticker/price\","
    "\"headers\":{\"accept\":\"application/json\"},\"body\":\"\"}";

class WinHttpHandle
{
public:
    explicit WinHttpHandle(HINTERNET handle) : handle_(handle) {}

    ~WinHttpHandle()
    {
        if (handle_ != nullptr)
        {
            WinHttpCloseHandle(handle_);
        }
    }

    WinHttpHandle(const WinHttpHandle&) = delete;
    WinHttpHandle& operator=(const WinHttpHandle&) = delete;

    HINTERNET get() const { return handle_; }
    explicit operator bool() const { return handle_ != nullptr; }

private:
    HINTERNET handle_{};
};

struct ParsedUrl
{
    std::wstring host;
    std::wstring path;
    INTERNET_PORT port{0};
    bool secure{false};
};

std::string WideToUtf8(const std::wstring& value)
{
    if (value.empty())
    {
        return {};
    }

    const int size = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0)
    {
        return {};
    }

    std::string result(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.c_str(), static_cast<int>(value.size()), result.data(), size, nullptr, nullptr);
    return result;
}

bool ReadResponseBody(HINTERNET request, std::string& response_body)
{
    DWORD available_size = 0;
    do
    {
        available_size = 0;
        if (!WinHttpQueryDataAvailable(request, &available_size))
        {
            return false;
        }

        if (available_size == 0)
        {
            break;
        }

        std::string buffer(available_size, '\0');
        DWORD downloaded_size = 0;
        if (!WinHttpReadData(request, buffer.data(), available_size, &downloaded_size))
        {
            return false;
        }

        buffer.resize(downloaded_size);
        response_body.append(buffer);
    } while (available_size > 0);

    return !response_body.empty();
}

bool IsSuccessStatus(HINTERNET request)
{
    DWORD status_code = 0;
    DWORD status_code_size = sizeof(status_code);
    return WinHttpQueryHeaders(
               request,
               WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
               WINHTTP_HEADER_NAME_BY_INDEX,
               &status_code,
               &status_code_size,
               WINHTTP_NO_HEADER_INDEX) != FALSE &&
           status_code == 200;
}

bool ParseUrl(const std::wstring& url, ParsedUrl& parsed_url)
{
    URL_COMPONENTS components{};
    components.dwStructSize = sizeof(components);
    components.dwHostNameLength = static_cast<DWORD>(-1);
    components.dwUrlPathLength = static_cast<DWORD>(-1);
    components.dwExtraInfoLength = static_cast<DWORD>(-1);

    std::vector<wchar_t> buffer(url.begin(), url.end());
    buffer.push_back(L'\0');

    if (!WinHttpCrackUrl(buffer.data(), 0, 0, &components))
    {
        return false;
    }

    parsed_url.host.assign(components.lpszHostName, components.dwHostNameLength);
    parsed_url.path.assign(components.lpszUrlPath, components.dwUrlPathLength);
    if (components.dwExtraInfoLength > 0 && components.lpszExtraInfo != nullptr)
    {
        parsed_url.path.append(components.lpszExtraInfo, components.dwExtraInfoLength);
    }
    if (parsed_url.path.empty())
    {
        parsed_url.path = L"/";
    }
    parsed_url.port = components.nPort;
    parsed_url.secure = components.nScheme == INTERNET_SCHEME_HTTPS;
    return !parsed_url.host.empty() && parsed_url.port != 0;
}

std::wstring BuildProxyHeaders(
    const std::wstring& key_id,
    const std::string& timestamp,
    const std::string& nonce,
    const std::string& body_hash,
    const std::string& signature)
{
    const std::wstring key_id_utf16 = key_id;
    const std::wstring timestamp_utf16(timestamp.begin(), timestamp.end());
    const std::wstring nonce_utf16(nonce.begin(), nonce.end());
    const std::wstring body_hash_utf16(body_hash.begin(), body_hash.end());
    const std::wstring signature_utf16(signature.begin(), signature.end());

    return L"Content-Type: application/json\r\n"
           L"X-NA-Key-Id: " + key_id_utf16 + L"\r\n"
           L"X-NA-Timestamp: " + timestamp_utf16 + L"\r\n"
           L"X-NA-Nonce: " + nonce_utf16 + L"\r\n"
           L"X-NA-Body-SHA256: " + body_hash_utf16 + L"\r\n"
           L"X-NA-Signature: " + signature_utf16 + L"\r\n";
}
}

BinanceFuturesClient::BinanceFuturesClient(NetworkConfig config)
    : config_(std::move(config))
{
}

bool BinanceFuturesClient::FetchDirect(std::string& response_body) const
{
    WinHttpHandle session(WinHttpOpen(
        kUserAgent,
        WINHTTP_ACCESS_TYPE_NO_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0));
    if (!session)
    {
        return false;
    }

    WinHttpSetTimeouts(session.get(), 3000, 3000, 3000, 3000);

    WinHttpHandle connect(WinHttpConnect(session.get(), kBinanceHost, INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!connect)
    {
        return false;
    }

    WinHttpHandle request(WinHttpOpenRequest(
        connect.get(),
        L"GET",
        kBinancePath,
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE));
    if (!request)
    {
        return false;
    }

    if (!WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0))
    {
        return false;
    }

    if (!WinHttpReceiveResponse(request.get(), nullptr))
    {
        return false;
    }

    if (!IsSuccessStatus(request.get()))
    {
        return false;
    }

    return ReadResponseBody(request.get(), response_body);
}

bool BinanceFuturesClient::FetchViaSignedProxy(std::string& response_body) const
{
    ParsedUrl proxy_url;
    if (!ParseUrl(config_.proxy_base_url + L"/api/v1/proxy", proxy_url))
    {
        return false;
    }

    const std::string request_body = kProxyRequestBody;
    const std::string timestamp = CurrentUtcTimestamp();
    const std::string nonce = GenerateNonce();
    const std::string body_hash = Sha256Hex(request_body);
    const std::string signature = HmacSha256Hex(
        WideToUtf8(config_.secret),
        CanonicalProxyString(timestamp, nonce, body_hash));
    if (timestamp.empty() || nonce.empty() || body_hash.empty() || signature.empty())
    {
        return false;
    }

    const std::wstring headers = BuildProxyHeaders(config_.key_id, timestamp, nonce, body_hash, signature);

    WinHttpHandle session(WinHttpOpen(
        kUserAgent,
        WINHTTP_ACCESS_TYPE_NO_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0));
    if (!session)
    {
        return false;
    }

    WinHttpSetTimeouts(session.get(), 3000, 3000, 3000, 3000);

    WinHttpHandle connect(WinHttpConnect(session.get(), proxy_url.host.c_str(), proxy_url.port, 0));
    if (!connect)
    {
        return false;
    }

    const DWORD flags = proxy_url.secure ? WINHTTP_FLAG_SECURE : 0;
    WinHttpHandle request(WinHttpOpenRequest(
        connect.get(),
        L"POST",
        proxy_url.path.c_str(),
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        flags));
    if (!request)
    {
        return false;
    }

    if (!WinHttpSendRequest(
            request.get(),
            headers.c_str(),
            static_cast<DWORD>(headers.size()),
            const_cast<char*>(request_body.data()),
            static_cast<DWORD>(request_body.size()),
            static_cast<DWORD>(request_body.size()),
            0))
    {
        return false;
    }

    if (!WinHttpReceiveResponse(request.get(), nullptr))
    {
        return false;
    }

    if (!IsSuccessStatus(request.get()))
    {
        return false;
    }

    return ReadResponseBody(request.get(), response_body);
}

bool BinanceFuturesClient::FetchTickerPrices(std::string& response_body) const
{
    response_body.clear();

    if (config_.mode == NetworkMode::Direct)
    {
        return FetchDirect(response_body);
    }

    if (!IsSignedProxyConfigValid(config_))
    {
        return false;
    }

    return FetchViaSignedProxy(response_body);
}
