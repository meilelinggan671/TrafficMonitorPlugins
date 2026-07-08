#include "VirtualCurrencyItem.h"

#include <utility>

namespace
{
std::wstring AppendValueSuffix(const std::wstring& value, const std::wstring& suffix)
{
    return suffix.empty() ? value : value + L" " + suffix;
}
}

VirtualCurrencyItem::VirtualCurrencyItem(
    std::wstring item_name,
    std::wstring item_id,
    std::wstring label_text,
    CurrencySymbol symbol,
    const PriceStore& price_store,
    const std::wstring& value_suffix)
    : item_name_(std::move(item_name)),
      item_id_(std::move(item_id)),
      label_text_(std::move(label_text)),
      symbol_(symbol),
      price_store_(price_store),
      value_suffix_(value_suffix)
{
}

const wchar_t* VirtualCurrencyItem::GetItemName() const
{
    return item_name_.c_str();
}

const wchar_t* VirtualCurrencyItem::GetItemId() const
{
    return item_id_.c_str();
}

const wchar_t* VirtualCurrencyItem::GetItemLableText() const
{
    return label_text_.c_str();
}

const wchar_t* VirtualCurrencyItem::GetItemValueText() const
{
    value_text_ = AppendValueSuffix(price_store_.GetDisplayText(symbol_), value_suffix_);
    return value_text_.c_str();
}

const wchar_t* VirtualCurrencyItem::GetItemValueSampleText() const
{
    const wchar_t* sample = L"--";
    switch (symbol_)
    {
    case CurrencySymbol::Btc:
        sample = L"88888.8";
        break;
    case CurrencySymbol::Eth:
        sample = L"8888.8";
        break;
    case CurrencySymbol::Bnb:
    case CurrencySymbol::Sol:
        sample = L"888.88";
        break;
    default:
        break;
    }
    sample_value_text_ = AppendValueSuffix(sample, value_suffix_);
    return sample_value_text_.c_str();
}
