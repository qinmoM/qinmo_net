#pragma once

#include "Types.h"
#include <qinmo/tool/StringView.h>
#include <qinmo/tool/Optional.h>

namespace qinmo::net::http
{

template <typename RouteType>
class RouteRules;



template <typename RouteType>
class RouteResult
{
public:
    static_assert(
        std::is_enum<RouteType>::value ||
        std::is_integral<RouteType>::value,
    "RouteType must be an enum or integral.");

public:
    bool isMatched() const { return matched_; }

    RouteType getRoute() const { return route_; }

    qinmo::Optional<std::string> getParam(qinmo::StringView key) const
    {
        const auto it = params_.find(std::string(key.data(), key.size()));
        if (it == params_.end())
            return qinmo::nullopt;

        return qinmo::Optional<std::string>(it->second);
    }

private:
    friend class RouteRules<RouteType>;

    std::unordered_map<std::string, std::string> params_;
    RouteType route_;
    bool isMatched_ = false;
};



template <typename RouteType>
class RouteRules
{
public:
    static_assert(
        std::is_enum<RouteType>::value ||
        std::is_integral<RouteType>::value,
    "RouteType must be an enum or integral.");

    RouteRules(RouteType initialValue)
        : initialValue_(initialValue)
    { }

public:
    bool add(Method method, qinmo::StringView pattern, RouteType mappedValue)
    {
        // invalid pattern
        if (!isValidPattern(pattern))
            return false;

        std::vector<qinmo::StringView> pair = split(pattern.substr(1), '/');
        Rule rule = toRule(pair);
        rule.method = method;

        // conflicting key name within single rule
        for (std::size_t i = 0; i < rule.segments.size(); ++i)
        {
            if (!rule.segments[i].dynamic)
                continue;

            for (std::size_t j = i + 1; j < rule.segments.size(); ++j)
            {
                if (rule.segments[j].dynamic && rule.segments[i].value == rule.segments[j].value)
                    return false;
            }
        }

        // conflicting rule within exists rules
        for (const Rule& r : rules_[method])
        {
            if (isSameRule(r, rule))
                return false;
        }

        // add rule
        rules_[method].push_back(std::move(rule));
        return true;
    }

    RouteResult<RouteType> match(Method method, qinmo::StringView path);

private:
    bool isSameRule(const Rule& a, const Rule& b)
    {
        if (a.segments.size() != b.segments.size())
            return false;

        for (std::size_t i = 0; i < a.segments.size(); ++i)
        {
            if (a.segments[i].dynamic != b.segments[i].dynamic ||
                !a.segments[i].dynamic && a.segments[i].value != b.segments[i].value
            )
                return false;
        }
        return true;
    }

    struct Segment
    {
        std::string value;
        bool dynamic = false;
    };

    struct Rule
    {
        std::vector<Segment> segments;
        RouteType route;
        Method method;
    };

    std::unordered_map<Method, std::vector<Rule>> rules_;
    RouteType initialValue_;
};
} // namespace qinmo::net::http
