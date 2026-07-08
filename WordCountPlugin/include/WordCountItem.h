#pragma once

#include "PluginInterface.h"

#include <string>

class WordCountItem : public IPluginItem
{
public:
    WordCountItem(const std::wstring& value_text, const std::wstring& value_suffix);

    const wchar_t* GetItemName() const override;
    const wchar_t* GetItemId() const override;
    const wchar_t* GetItemLableText() const override;
    const wchar_t* GetItemValueText() const override;
    const wchar_t* GetItemValueSampleText() const override;

private:
    const std::wstring& value_text_;
    const std::wstring& value_suffix_;
    mutable std::wstring formatted_value_text_;
    mutable std::wstring sample_value_text_;
};
