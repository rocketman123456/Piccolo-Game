#pragma once

#include "runtime/core/meta/json.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <string_view>

namespace Piccolo::StoryDetail
{
    // Absolute civil minutes from 0001-01-01, independent of host locale, time zone and DST.
    constexpr int day = 1440;
    constexpr int daysBefore(int year)
    {
        const int y = year - 1;
        return 365 * y + y / 4 - y / 100 + y / 400;
    }
    constexpr std::int64_t endTime = std::int64_t(daysBefore(10000)) * day;

    inline int monthLength(int year, int month)
    {
        constexpr int lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        return lengths[month - 1] + (month == 2 && daysBefore(year + 1) - daysBefore(year) == 366);
    }

    inline std::int64_t parseTime(std::string_view text, bool daily = false)
    {
        const std::string_view format = daily ? "HH:MM" : "YYYY-MM-DD HH:MM";
        if (text.size() != format.size())
            return -1;
        for (std::size_t i = 0; i < text.size(); ++i)
        {
            if (format[i] >= 'A' ? (text[i] < '0' || text[i] > '9') : text[i] != format[i])
                return -1;
        }
        const auto pair = [&](std::size_t i) { return (text[i] - '0') * 10 + text[i + 1] - '0'; };
        const int hour = pair(text.size() - 5), minute = pair(text.size() - 2);
        if (hour > 23 || minute > 59)
            return -1;
        const int time = hour * 60 + minute;
        if (daily)
            return time;
        const int year = pair(0) * 100 + pair(2), month = pair(5), date = pair(8);
        if (year < 1 || month < 1 || month > 12 || date < 1 || date > monthLength(year, month))
            return -1;
        std::int64_t days = daysBefore(year) + date - 1;
        for (int i = 1; i < month; ++i)
            days += monthLength(year, i);
        return days * day + time;
    }

    // A full day starts at the authored hour. After midnight an overnight shift
    // still belongs to its start date (0001-01-01 was Monday).
    struct RoutineTime
    {
        int start, end, date, weekdays {};

        explicit RoutineTime(const Json& entry) :
            start(static_cast<int>(parseTime(entry["start"].string_value(), true))),
            end(static_cast<int>(parseTime(entry["end"].string_value(), true))), date(-1)
        {
            if (!entry["date"].is_null())
            {
                const auto midnight = parseTime(entry["date"].string_value() + " 00:00");
                if (midnight < 0) start = -1;
                else date = static_cast<int>(midnight / day);
            }
            for (const auto& value : entry["weekdays"].array_items())
                if (value.number_value() >= 1 && value.number_value() <= 7)
                    weekdays |= 1 << (value.int_value() - 1);
        }

        bool startsOn(int civilDay) const
        {
            return civilDay >= 0 && civilDay < daysBefore(10000) && start >= 0 && end >= 0 &&
                   (date < 0 || date == civilDay) && (!weekdays || (weekdays & (1 << (civilDay % 7))));
        }

        bool contains(int civilDay, int now) const
        {
            if (start < end ? (now < start || now >= end) : (now < start && now >= end)) return false;
            return startsOn(civilDay - (now < start));
        }
    };

    inline std::int64_t startTime(const Json& definition)
    {
        const auto& start = definition["clock"]["start"];
        return start.is_string() ? parseTime(start.string_value()) : parseTime("1996-04-06 15:30");
    }

    inline std::string formatTime(std::int64_t minute)
    {
        int days = static_cast<int>(minute / day);
        int year = 1, high = 10000;
        while (high - year > 1)
        {
            const int mid = (year + high) / 2;
            if (daysBefore(mid) <= days)
                year = mid;
            else
                high = mid;
        }
        days -= daysBefore(year);
        int month = 1;
        while (days >= monthLength(year, month))
            days -= monthLength(year, month++);
        char text[32];
        std::snprintf(text, sizeof(text), "%04d-%02d-%02d %02d:%02d", year, month, days + 1,
                      int(minute % day / 60), int(minute % 60));
        return text;
    }

    inline bool has(const Json& object, const std::string& key) { return object.object_items().count(key) != 0; }
    inline bool integer(const Json& value, int minimum = 0)
    {
        const double n = value.number_value();
        return value.is_number() && n >= minimum && n <= std::numeric_limits<int>::max() && n == std::trunc(n);
    }
    inline bool status(const Json& value)
    {
        const auto& s = value.string_value();
        return s == "active" || s == "completed" || s == "failed";
    }
    inline bool identifier(const std::string& id)
    {
        return id.find_first_not_of(" \t\r\n") != std::string::npos && id.find('\0') == std::string::npos;
    }
} // namespace Piccolo::StoryDetail
