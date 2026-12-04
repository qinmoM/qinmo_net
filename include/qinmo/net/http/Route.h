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

    bool add(Method method, qinmo::StringView pattern, RouteType mappedValue);
    RouteResult<RouteType> match(Method method, qinmo::StringView path);

private:
    RouteType initialValue_;
};
} // namespace qinmo::net::http
