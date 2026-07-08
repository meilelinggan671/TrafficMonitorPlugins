#pragma once

#include <string>

std::string Sha256Hex(const std::string& body);
std::string HmacSha256Hex(const std::string& secret, const std::string& message);
std::string CanonicalProxyString(const std::string& timestamp, const std::string& nonce, const std::string& body_hash);
std::string GenerateNonce();
std::string CurrentUtcTimestamp();
