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
    bool isMatched() const { return isMatched_; }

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

        // construct rule
        std::vector<qinmo::StringView> pair = qinmo::split(pattern.substr(1), '/');
        if (!checkStringSegment(pair))
            return false;

        Rule rule = toRule(pair, mappedValue);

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

    RouteResult<RouteType> match(Method method, qinmo::StringView path)
    {
        RouteResult<RouteType> res;
        res.route_ = initialValue_;

        // invalid path
        if (!isValidPattern(path))
            return res;

        // non-exists
        auto it = rules_.find(method);
        if (rules_.end() == it)
            return res;

        // match
        std::vector<qinmo::StringView> pair = qinmo::split(path.substr(1), '/');
        for (const Rule& r : it->second)
        {
            if (r.segments.size() != pair.size())
                continue;

            std::unordered_map<std::string, std::string> params;
            bool matched = true;
            for (std::size_t i = 0; i < pair.size(); ++i)
            {
                auto ruleSegment = r.segments[i];

                if (ruleSegment.dynamic) // dynamic
                {
                    auto ret = params.emplace(ruleSegment.value, std::string(pair[i].data(), pair[i].size()));
                    if (!ret.second)
                        throw std::runtime_error("duplicate key inserted.");
                }
                else if (ruleSegment.value != pair[i]) // static and mismatched
                {
                    matched = false;
                    break;
                }
            }

            if (!matched)
                continue;

            res.isMatched_ = true;
            res.route_ = r.route;
            res.params_ = std::move(params);
            break;
        }

        return res;
    }

private:
    struct Segment
    {
        std::string value;
        bool dynamic = false;

        Segment(qinmo::StringView sv, bool isDynamic)
            : value(sv.data(), sv.size())
            , dynamic(isDynamic)
        { }
    };

    struct Rule
    {
        std::vector<Segment> segments;
        RouteType route;
    };


    bool isSameRule(const Rule& a, const Rule& b) const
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

    bool isValidPattern(const qinmo::StringView& pattern) const
    {
        if (pattern.empty() || '/' != pattern[0] || pattern.find('?') != std::string::npos)
            return false;

        return true;
    }

    bool checkStringSegment(std::vector<qinmo::StringView> segments) const
    {
        for (const qinmo::StringView& s : segments)
        {
            std::size_t open = 0;
            std::size_t close = 0;
            for (const char c : s)
            {
                if (c == '{')
                    ++open;
                else if (c == '}')
                    ++close;
            }

            if (!(open == 0 && close == 0) &&
                !(open == 1 && close == 1 && s.front() == '{' && s.back() == '}' && s.size() > 2))
                return false;
        }

        return true;
    }

    Rule toRule(std::vector<qinmo::StringView> segments, RouteType mappedValue) const
    {
        Rule res;
        res.route = mappedValue;
        for (const qinmo::StringView& sv : segments)
        {
            bool isDynamic = '{' == sv[0];
            res.segments.emplace_back(!isDynamic ? sv : sv.substr(1, sv.size() - 2), isDynamic);
        }

        return res;
    }

    std::unordered_map<Method, std::vector<Rule>> rules_;
    RouteType initialValue_;
};
} // namespace qinmo::net::http
