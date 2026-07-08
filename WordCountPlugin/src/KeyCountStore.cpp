#include "KeyCountStore.h"

#include <windows.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <tuple>
#include <utility>
#include <vector>

namespace
{
using HourlyCountMap = std::map<HourKey, unsigned long long, KeyCountStore::HourKeyLess>;
using HistoryMonthSet = std::set<std::pair<int, int>>;

struct SaveSnapshot
{
    std::wstring config_path;
    int retention_days{30};
    std::wstring value_suffix;
    HourlyCountMap hourly_counts;
    HistoryMonthSet known_history_months;
    unsigned long long state_version{};
    bool dirty{false};
};

struct LoadedStoreState
{
    bool has_retention_days{false};
    int retention_days{30};
    bool has_value_suffix{false};
    std::wstring value_suffix;
    HourlyCountMap hourly_counts;
    HistoryMonthSet known_history_months;
};

std::wstring Trim(std::wstring value)
{
    const auto first = std::find_if_not(value.begin(), value.end(), iswspace);
    const auto last = std::find_if_not(value.rbegin(), value.rend(), iswspace).base();
    if (first >= last)
    {
        return L"";
    }

    return std::wstring(first, last);
}

std::wstring ReadUtf8TextFile(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        return {};
    }

    const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (bytes.empty())
    {
        return {};
    }

    size_t offset = 0;
    if (bytes.size() >= 3 &&
        static_cast<unsigned char>(bytes[0]) == 0xEF &&
        static_cast<unsigned char>(bytes[1]) == 0xBB &&
        static_cast<unsigned char>(bytes[2]) == 0xBF)
    {
        offset = 3;
    }

    const int wide_size = MultiByteToWideChar(
        CP_UTF8,
        0,
        bytes.data() + static_cast<std::ptrdiff_t>(offset),
        static_cast<int>(bytes.size() - offset),
        nullptr,
        0);
    if (wide_size <= 0)
    {
        return {};
    }

    std::wstring text(static_cast<size_t>(wide_size), L'\0');
    MultiByteToWideChar(
        CP_UTF8,
        0,
        bytes.data() + static_cast<std::ptrdiff_t>(offset),
        static_cast<int>(bytes.size() - offset),
        text.data(),
        wide_size);
    return text;
}

bool WriteUtf8TextFile(const std::filesystem::path& path, const std::wstring& text)
{
    const int utf8_size = WideCharToMultiByte(
        CP_UTF8,
        0,
        text.c_str(),
        static_cast<int>(text.size()),
        nullptr,
        0,
        nullptr,
        nullptr);
    if (utf8_size <= 0)
    {
        return false;
    }

    std::string utf8(static_cast<size_t>(utf8_size), '\0');
    WideCharToMultiByte(
        CP_UTF8,
        0,
        text.c_str(),
        static_cast<int>(text.size()),
        utf8.data(),
        utf8_size,
        nullptr,
        nullptr);

    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file)
    {
        return false;
    }

    file.write(utf8.data(), static_cast<std::streamsize>(utf8.size()));
    return file.good();
}

std::vector<std::filesystem::path> EnumerateHistoryFiles(const std::filesystem::path& history_directory)
{
    std::vector<std::filesystem::path> files;
    WIN32_FIND_DATAW find_data{};
    const std::wstring pattern = (history_directory / L"history-*.ini").wstring();
    HANDLE handle = FindFirstFileW(pattern.c_str(), &find_data);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return files;
    }

    do
    {
        if ((find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
        {
            continue;
        }

        files.push_back(history_directory / find_data.cFileName);
    } while (FindNextFileW(handle, &find_data) != 0);

    FindClose(handle);
    return files;
}

std::filesystem::path ResolveHistoryDirectory(const std::wstring& config_path)
{
    const std::filesystem::path config_file(config_path);
    return config_file.parent_path();
}

std::wstring BuildHistoryFileName(int year, int month)
{
    wchar_t buffer[32]{};
    swprintf_s(buffer, _countof(buffer), L"history-%04d-%02d.ini", year, month);
    return buffer;
}

bool TryParseInt(const std::wstring& text, int& value)
{
    try
    {
        size_t parsed = 0;
        value = std::stoi(text, &parsed, 10);
        return parsed == text.size();
    }
    catch (...)
    {
        return false;
    }
}

bool TryParseUnsignedLongLong(const std::wstring& text, unsigned long long& value)
{
    try
    {
        size_t parsed = 0;
        value = std::stoull(text, &parsed, 10);
        return parsed == text.size();
    }
    catch (...)
    {
        return false;
    }
}

bool TryParseHourKey(const std::wstring& text, HourKey& key)
{
    if (text.size() != 13 || text[4] != L'-' || text[7] != L'-' || text[10] != L' ')
    {
        return false;
    }

    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    if (!TryParseInt(text.substr(0, 4), year) ||
        !TryParseInt(text.substr(5, 2), month) ||
        !TryParseInt(text.substr(8, 2), day) ||
        !TryParseInt(text.substr(11, 2), hour))
    {
        return false;
    }

    key = HourKey{year, month, day, hour};
    return true;
}

bool TryParseHistoryMonth(const std::filesystem::path& path, std::pair<int, int>& year_month)
{
    const std::wstring file_name = path.filename().wstring();
    if (file_name.size() != 19 ||
        file_name.compare(0, 8, L"history-") != 0 ||
        file_name[12] != L'-' ||
        file_name.compare(15, 4, L".ini") != 0)
    {
        return false;
    }

    int year = 0;
    int month = 0;
    if (!TryParseInt(file_name.substr(8, 4), year) || !TryParseInt(file_name.substr(13, 2), month))
    {
        return false;
    }

    year_month = {year, month};
    return month >= 1 && month <= 12;
}

bool HourKeyEquals(const HourKey& lhs, const HourKey& rhs)
{
    return lhs.year == rhs.year &&
           lhs.month == rhs.month &&
           lhs.day == rhs.day &&
           lhs.hour == rhs.hour;
}

bool SameHourlyCounts(const HourlyCountMap& lhs, const HourlyCountMap& rhs)
{
    if (lhs.size() != rhs.size())
    {
        return false;
    }

    auto lhs_it = lhs.begin();
    auto rhs_it = rhs.begin();
    while (lhs_it != lhs.end())
    {
        if (!HourKeyEquals(lhs_it->first, rhs_it->first) || lhs_it->second != rhs_it->second)
        {
            return false;
        }

        ++lhs_it;
        ++rhs_it;
    }

    return true;
}

LoadedStoreState LoadStoreStateFromPath(const std::wstring& config_path)
{
    LoadedStoreState loaded_state;

    const std::filesystem::path config_file(config_path);
    if (std::filesystem::exists(config_file))
    {
        std::wistringstream config_stream(ReadUtf8TextFile(config_file));
        std::wstring line;
        bool in_settings = false;
        while (std::getline(config_stream, line))
        {
            line = Trim(line);
            if (line.empty() || line[0] == L';' || line[0] == L'#')
            {
                continue;
            }

            if (line.front() == L'[' && line.back() == L']')
            {
                in_settings = Trim(line.substr(1, line.size() - 2)) == L"Settings";
                continue;
            }

            if (!in_settings)
            {
                continue;
            }

            const size_t equals = line.find(L'=');
            if (equals == std::wstring::npos)
            {
                continue;
            }

            const std::wstring key = Trim(line.substr(0, equals));
            const std::wstring value = Trim(line.substr(equals + 1));
            int retention = 0;
            if (key == L"RetentionDays" && TryParseInt(value, retention) && retention >= 1 && retention <= 365)
            {
                loaded_state.has_retention_days = true;
                loaded_state.retention_days = retention;
            }
            else if (key == L"ValueSuffix")
            {
                loaded_state.has_value_suffix = true;
                loaded_state.value_suffix = value;
            }
        }
    }

    const std::filesystem::path history_directory = ResolveHistoryDirectory(config_path);
    if (!history_directory.empty())
    {
        for (const auto& history_file : EnumerateHistoryFiles(history_directory))
        {
            std::pair<int, int> year_month{};
            if (TryParseHistoryMonth(history_file, year_month))
            {
                loaded_state.known_history_months.insert(year_month);
            }

            std::wistringstream history_stream(ReadUtf8TextFile(history_file));
            std::wstring line;
            bool in_hourly_counts = false;
            while (std::getline(history_stream, line))
            {
                line = Trim(line);
                if (line.empty() || line[0] == L';' || line[0] == L'#')
                {
                    continue;
                }

                if (line.front() == L'[' && line.back() == L']')
                {
                    in_hourly_counts = Trim(line.substr(1, line.size() - 2)) == L"HourlyCounts";
                    continue;
                }

                if (!in_hourly_counts)
                {
                    continue;
                }

                const size_t equals = line.find(L'=');
                if (equals == std::wstring::npos)
                {
                    continue;
                }

                HourKey hour_key{};
                unsigned long long count = 0;
                if (!TryParseHourKey(Trim(line.substr(0, equals)), hour_key) ||
                    !TryParseUnsignedLongLong(Trim(line.substr(equals + 1)), count))
                {
                    continue;
                }

                loaded_state.hourly_counts[hour_key] = count;
            }
        }
    }

    return loaded_state;
}

void MergeHourlyCounts(HourlyCountMap& destination, const HourlyCountMap& source)
{
    for (const auto& [hour_key, count] : source)
    {
        destination[hour_key] += count;
    }
}

}

KeyCountStore::KeyCountStore(std::wstring config_path) : config_path_(std::move(config_path))
{
}

bool KeyCountStore::Load()
{
    std::wstring config_path;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        config_path = config_path_;
    }

    LoadedStoreState loaded_state = LoadStoreStateFromPath(config_path);

    std::lock_guard<std::mutex> lock(mutex_);
    if (config_path_ != config_path)
    {
        return false;
    }

    retention_days_ = loaded_state.has_retention_days ? loaded_state.retention_days : 30;
    value_suffix_ = loaded_state.has_value_suffix ? loaded_state.value_suffix : L"";
    hourly_counts_ = std::move(loaded_state.hourly_counts);
    known_history_months_ = std::move(loaded_state.known_history_months);
    dirty_ = false;
    ++state_version_;
    return true;
}

bool KeyCountStore::Save()
{
    SaveSnapshot snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!dirty_)
        {
            return true;
        }

        snapshot.config_path = config_path_;
        snapshot.retention_days = retention_days_;
        snapshot.value_suffix = value_suffix_;
        snapshot.hourly_counts = hourly_counts_;
        snapshot.known_history_months = known_history_months_;
        snapshot.state_version = state_version_;
        snapshot.dirty = dirty_;
    }

    const std::filesystem::path history_directory = ResolveHistoryDirectory(snapshot.config_path);
    if (snapshot.config_path.empty() || history_directory.empty())
    {
        return false;
    }

    std::error_code error;
    std::filesystem::create_directories(history_directory, error);
    if (error)
    {
        return false;
    }

    std::wostringstream config_text;
    config_text << L"[Settings]\n";
    config_text << L"RetentionDays=" << snapshot.retention_days << L"\n";
    config_text << L"ValueSuffix=" << snapshot.value_suffix << L"\n";
    if (!WriteUtf8TextFile(snapshot.config_path, config_text.str()))
    {
        return false;
    }

    std::map<std::pair<int, int>, std::vector<std::pair<HourKey, unsigned long long>>> grouped_counts;
    for (const auto& [hour_key, count] : snapshot.hourly_counts)
    {
        grouped_counts[{hour_key.year, hour_key.month}].push_back({hour_key, count});
    }

    for (const auto& [year_month, entries] : grouped_counts)
    {
        std::wostringstream history_text;
        history_text << L"[HourlyCounts]\n";
        for (const auto& [hour_key, count] : entries)
        {
            history_text << FormatHourKey(hour_key) << L'=' << count << L"\n";
        }

        const std::filesystem::path history_path = history_directory / BuildHistoryFileName(year_month.first, year_month.second);
        if (!WriteUtf8TextFile(history_path, history_text.str()))
        {
            return false;
        }
    }

    for (const auto& history_file : EnumerateHistoryFiles(history_directory))
    {
        std::pair<int, int> year_month{};
        if (!TryParseHistoryMonth(history_file, year_month))
        {
            continue;
        }

        if (snapshot.known_history_months.find(year_month) == snapshot.known_history_months.end() ||
            grouped_counts.find(year_month) != grouped_counts.end())
        {
            continue;
        }

        error.clear();
        std::filesystem::remove(history_file, error);
        if (error)
        {
            return false;
        }
    }

    HistoryMonthSet saved_history_months;
    for (const auto& [year_month, entries] : grouped_counts)
    {
        (void)entries;
        saved_history_months.insert(year_month);
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (config_path_ == snapshot.config_path)
    {
        known_history_months_ = std::move(saved_history_months);
        if (state_version_ == snapshot.state_version &&
            dirty_ == snapshot.dirty &&
            retention_days_ == snapshot.retention_days &&
            value_suffix_ == snapshot.value_suffix &&
            SameHourlyCounts(hourly_counts_, snapshot.hourly_counts))
        {
            dirty_ = false;
        }
        ++state_version_;
    }

    return true;
}

void KeyCountStore::SetConfigPath(std::wstring config_path)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (config_path_ == config_path)
    {
        return;
    }

    // 切换配置目录后需要把当前内存快照重新持久化到新目录，避免继续写旧路径。
    config_path_ = std::move(config_path);
    dirty_ = true;
    ++state_version_;
}

bool KeyCountStore::MoveToConfigPathPreservingCounts(std::wstring config_path)
{
    if (config_path.empty())
    {
        return false;
    }

    LoadedStoreState target_state = LoadStoreStateFromPath(config_path);

    std::lock_guard<std::mutex> lock(mutex_);
    if (config_path_ == config_path)
    {
        return true;
    }

    // 宿主目录晚到时，保留 fallback 期间内存中的小时桶，并把宿主已有同月历史按小时相加后一起迁移。
    MergeHourlyCounts(hourly_counts_, target_state.hourly_counts);
    known_history_months_.insert(target_state.known_history_months.begin(), target_state.known_history_months.end());
    if (target_state.has_retention_days)
    {
        // 目标目录已有有效设置时优先保留，避免 fallback 默认值覆盖宿主配置。
        retention_days_ = target_state.retention_days;
    }
    if (target_state.has_value_suffix)
    {
        value_suffix_ = target_state.value_suffix;
    }
    config_path_ = std::move(config_path);
    dirty_ = true;
    ++state_version_;
    return true;
}

bool KeyCountStore::HasUnsavedChanges() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return dirty_;
}

int KeyCountStore::GetRetentionDays() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return retention_days_;
}

std::wstring KeyCountStore::GetValueSuffix() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return value_suffix_;
}

bool KeyCountStore::SetRetentionDays(int days)
{
    if (days < 1 || days > 365)
    {
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (retention_days_ == days)
    {
        return true;
    }

    retention_days_ = days;
    dirty_ = true;
    ++state_version_;
    return true;
}

bool KeyCountStore::SetValueSuffix(std::wstring suffix)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (value_suffix_ == suffix)
    {
        return true;
    }

    value_suffix_ = std::move(suffix);
    dirty_ = true;
    ++state_version_;
    return true;
}

void KeyCountStore::RecordKeyPressAt(const HourKey& hour)
{
    std::lock_guard<std::mutex> lock(mutex_);
    ++hourly_counts_[hour];
    dirty_ = true;
    ++state_version_;
}

unsigned long long KeyCountStore::GetTodayCount(const HourKey& today) const
{
    std::lock_guard<std::mutex> lock(mutex_);
    unsigned long long total = 0;
    for (const auto& [key, count] : hourly_counts_)
    {
        if (key.year == today.year && key.month == today.month && key.day == today.day)
        {
            total += count;
        }
    }

    return total;
}

std::vector<HistoryPoint> KeyCountStore::Query(const HourKey& start, const HourKey& end, AggregateDimension dimension) const
{
    std::lock_guard<std::mutex> lock(mutex_);
    std::map<std::wstring, unsigned long long> totals;
    if (HourKeyLess{}(end, start))
    {
        return {};
    }

    for (const auto& [key, count] : hourly_counts_)
    {
        if (!IsInRange(key, start, end))
        {
            continue;
        }

        totals[FormatDimensionLabel(key, dimension)] += count;
    }

    std::vector<HistoryPoint> result;
    result.reserve(totals.size());
    for (const auto& [label, count] : totals)
    {
        result.push_back(HistoryPoint{label, count});
    }

    return result;
}

void KeyCountStore::ClearHistoryBeforeToday(const HourKey& today)
{
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto it = hourly_counts_.begin(); it != hourly_counts_.end();)
    {
        const HourKey& key = it->first;
        const bool is_before_today =
            std::tie(key.year, key.month, key.day) < std::tie(today.year, today.month, today.day);
        if (is_before_today)
        {
            it = hourly_counts_.erase(it);
            dirty_ = true;
            ++state_version_;
            continue;
        }

        ++it;
    }
}

void KeyCountStore::CleanupExpired(const HourKey& today)
{
    std::lock_guard<std::mutex> lock(mutex_);
    const long long today_days = DaysFromCivil(today.year, static_cast<unsigned>(today.month), static_cast<unsigned>(today.day));
    for (auto it = hourly_counts_.begin(); it != hourly_counts_.end();)
    {
        const HourKey& key = it->first;
        const long long key_days = DaysFromCivil(key.year, static_cast<unsigned>(key.month), static_cast<unsigned>(key.day));
        const long long day_distance = today_days - key_days;
        if (day_distance >= retention_days_)
        {
            it = hourly_counts_.erase(it);
            dirty_ = true;
            ++state_version_;
            continue;
        }

        ++it;
    }
}

bool KeyCountStore::HourKeyLess::operator()(const HourKey& lhs, const HourKey& rhs) const
{
    return std::tie(lhs.year, lhs.month, lhs.day, lhs.hour) < std::tie(rhs.year, rhs.month, rhs.day, rhs.hour);
}

long long KeyCountStore::DaysFromCivil(int year, unsigned month, unsigned day) noexcept
{
    year -= month <= 2;
    const long long era = (year >= 0 ? year : year - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(year - static_cast<int>(era) * 400);
    const int month_adjust = month > 2U ? -3 : 9;
    const unsigned doy = (153U * static_cast<unsigned>(static_cast<int>(month) + month_adjust) + 2U) / 5U + day - 1U;
    const unsigned doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
    return era * 146097 + static_cast<long long>(doe) - 719468;
}

HourKey KeyCountStore::CivilFromDays(long long days) noexcept
{
    days += 719468;
    const long long era = (days >= 0 ? days : days - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(days - era * 146097);
    const unsigned yoe = (doe - doe / 1460U + doe / 36524U - doe / 146096U) / 365U;
    int year = static_cast<int>(yoe) + static_cast<int>(era) * 400;
    const unsigned doy = doe - (365U * yoe + yoe / 4U - yoe / 100U);
    const unsigned mp = (5U * doy + 2U) / 153U;
    const unsigned day = doy - (153U * mp + 2U) / 5U + 1U;
    const unsigned month = mp < 10U ? mp + 3U : mp - 9U;
    year += month <= 2U;
    return HourKey{year, static_cast<int>(month), static_cast<int>(day), 0};
}

int KeyCountStore::IsoWeekYear(const HourKey& key) noexcept
{
    const long long days = DaysFromCivil(key.year, static_cast<unsigned>(key.month), static_cast<unsigned>(key.day));
    const long long weekday = ((days + 3) % 7 + 7) % 7;
    const long long thursday = days + (3 - weekday);
    return CivilFromDays(thursday).year;
}

unsigned KeyCountStore::IsoWeekNumber(const HourKey& key) noexcept
{
    const long long days = DaysFromCivil(key.year, static_cast<unsigned>(key.month), static_cast<unsigned>(key.day));
    const long long weekday = ((days + 3) % 7 + 7) % 7;
    const long long thursday = days + (3 - weekday);
    const int week_year = CivilFromDays(thursday).year;
    const long long jan4 = DaysFromCivil(week_year, 1U, 4U);
    const long long jan4_weekday = ((jan4 + 3) % 7 + 7) % 7;
    const long long week1_thursday = jan4 + (3 - jan4_weekday);
    return static_cast<unsigned>((thursday - week1_thursday) / 7 + 1);
}

std::wstring KeyCountStore::FormatHourKey(const HourKey& key)
{
    std::wstringstream stream;
    stream << std::setfill(L'0')
           << std::setw(4) << key.year
           << L'-' << std::setw(2) << key.month
           << L'-' << std::setw(2) << key.day
           << L' ' << std::setw(2) << key.hour;
    return stream.str();
}

std::wstring KeyCountStore::FormatDayLabel(const HourKey& key)
{
    std::wstringstream stream;
    stream << std::setfill(L'0')
           << std::setw(4) << key.year
           << L'-' << std::setw(2) << key.month
           << L'-' << std::setw(2) << key.day;
    return stream.str();
}

std::wstring KeyCountStore::FormatMonthLabel(const HourKey& key)
{
    std::wstringstream stream;
    stream << std::setfill(L'0')
           << std::setw(4) << key.year
           << L'-' << std::setw(2) << key.month;
    return stream.str();
}

std::wstring KeyCountStore::FormatWeekLabel(const HourKey& key)
{
    std::wstringstream stream;
    stream << std::setfill(L'0')
           << std::setw(4) << IsoWeekYear(key)
           << L"-W" << std::setw(2) << IsoWeekNumber(key);
    return stream.str();
}

bool KeyCountStore::IsInRange(const HourKey& key, const HourKey& start, const HourKey& end)
{
    return !HourKeyLess{}(key, start) && !HourKeyLess{}(end, key);
}

std::wstring KeyCountStore::FormatDimensionLabel(const HourKey& key, AggregateDimension dimension)
{
    switch (dimension)
    {
    case AggregateDimension::Hour:
        return FormatHourKey(key);
    case AggregateDimension::Day:
        return FormatDayLabel(key);
    case AggregateDimension::Week:
        return FormatWeekLabel(key);
    case AggregateDimension::Month:
        return FormatMonthLabel(key);
    }

    return FormatHourKey(key);
}
