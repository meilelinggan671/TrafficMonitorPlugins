#pragma once

#include "WordCountTypes.h"

#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

class KeyCountStore
{
public:
    struct HourKeyLess
    {
        bool operator()(const HourKey& lhs, const HourKey& rhs) const;
    };

    /**
     * 使用配置路径构造内存计数器。
     */
    explicit KeyCountStore(std::wstring config_path);

    /**
     * 从配置文件和月度历史文件加载持久化数据。
     */
    bool Load();

    /**
     * 将设置和当前内存中的小时桶持久化到配置文件与月度历史文件。
     */
    bool Save();

    /**
     * 更新配置文件路径，供宿主切换插件配置目录后重载使用。
     */
    void SetConfigPath(std::wstring config_path);

    /**
     * 切换到新的配置目录，并把目标目录已存在的历史与当前内存计数按小时桶相加后保留到内存。
     */
    bool MoveToConfigPathPreservingCounts(std::wstring config_path);

    /**
     * 判断是否存在未保存的修改。
     */
    bool HasUnsavedChanges() const;

    /**
     * 获取保留天数。
     */
    int GetRetentionDays() const;

    /**
     * 获取显示值后缀。
     */
    std::wstring GetValueSuffix() const;

    /**
     * 设置保留天数，范围限定为 1..365。
     */
    bool SetRetentionDays(int days);

    /**
     * 设置显示值后缀，空字符串表示不追加后缀。
     */
    bool SetValueSuffix(std::wstring suffix);

    /**
     * 记录某小时的按键次数。
     */
    void RecordKeyPressAt(const HourKey& hour);

    /**
     * 统计给定日期当天的总按键次数。
     */
    unsigned long long GetTodayCount(const HourKey& today) const;

    /**
     * 按小时、天、周或月汇总指定范围内的数据。
     */
    std::vector<HistoryPoint> Query(const HourKey& start, const HourKey& end, AggregateDimension dimension) const;

    /**
     * 清除今天之前的历史数据。
     */
    void ClearHistoryBeforeToday(const HourKey& today);

    /**
     * 清理超出保留期的历史数据。
     */
    void CleanupExpired(const HourKey& today);

private:
    static long long DaysFromCivil(int year, unsigned month, unsigned day) noexcept;
    static HourKey CivilFromDays(long long days) noexcept;
    static int IsoWeekYear(const HourKey& key) noexcept;
    static unsigned IsoWeekNumber(const HourKey& key) noexcept;
    static std::wstring FormatHourKey(const HourKey& key);
    static std::wstring FormatDayLabel(const HourKey& key);
    static std::wstring FormatMonthLabel(const HourKey& key);
    static std::wstring FormatWeekLabel(const HourKey& key);
    static bool IsInRange(const HourKey& key, const HourKey& start, const HourKey& end);
    static std::wstring FormatDimensionLabel(const HourKey& key, AggregateDimension dimension);

    std::wstring config_path_;
    int retention_days_{30};
    std::wstring value_suffix_;
    std::map<HourKey, unsigned long long, HourKeyLess> hourly_counts_;
    std::set<std::pair<int, int>> known_history_months_;
    bool dirty_{false};
    unsigned long long state_version_{0};
    mutable std::mutex mutex_;
};
