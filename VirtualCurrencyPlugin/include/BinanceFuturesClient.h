#pragma once

#include "NetworkConfig.h"

#include <string>

class BinanceFuturesClient
{
public:
    explicit BinanceFuturesClient(NetworkConfig config = {});

    bool FetchTickerPrices(std::string& response_body) const;

private:
    bool FetchDirect(std::string& response_body) const;
    bool FetchViaSignedProxy(std::string& response_body) const;

    NetworkConfig config_;
};
