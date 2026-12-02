#pragma once

#include <stdint.h>

namespace qinmo::net::http
{

struct Route
{
    std::unordered_map<std::string, std::string> values_;
    uint64_t route_ = 0;
    bool hasRoute_ = false;
};
} // namespace qinmo::net::http
