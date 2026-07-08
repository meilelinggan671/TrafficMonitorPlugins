#pragma once

#include "PluginInterface.h"
#include "PriceStore.h"

#include <string>

class VirtualCurrencyItem : public IPluginItem
{
public:
    VirtualCurrencyItem(
        std::wstring item_name,
        std::wstring item_id,
        std::wstring label_text,
        CurrencySymbol symbol,
        const PriceStore& price_store,
        const std::wstring& value_suffix);

    const wchar_t* GetItemName() const override;
    const wchar_t* GetItemId() const override;
    const wchar_t* GetItemLableText() const override;
    const wchar_t* GetItemValueText() const override;
    const wchar_t* GetItemValueSampleText() const override;

private:
    std::wstring item_name_;
    std::wstring item_id_;
    std::wstring label_text_;
    CurrencySymbol symbol_;
    const PriceStore& price_store_;
    const std::wstring& value_suffix_;
    mutable std::wstring value_text_{L"--"};
    mutable std::wstring sample_value_text_;
};
