#include "WordCountItem.h"

namespace
{
std::wstring AppendValueSuffix(const std::wstring& value, const std::wstring& suffix)
{
    return suffix.empty() ? value : value + L" " + suffix;
}
}

WordCountItem::WordCountItem(const std::wstring& value_text, const std::wstring& value_suffix)
    : value_text_(value_text),
      value_suffix_(value_suffix)
{
}

const wchar_t* WordCountItem::GetItemName() const
{
    return L"今日按键";
}

const wchar_t* WordCountItem::GetItemId() const
{
    return L"WordCountTodayKeyCount";
}

const wchar_t* WordCountItem::GetItemLableText() const
{
    return L"按键:";
}

const wchar_t* WordCountItem::GetItemValueText() const
{
    formatted_value_text_ = AppendValueSuffix(value_text_, value_suffix_);
    return formatted_value_text_.c_str();
}

const wchar_t* WordCountItem::GetItemValueSampleText() const
{
    sample_value_text_ = AppendValueSuffix(L"1234", value_suffix_);
    return sample_value_text_.c_str();
}
