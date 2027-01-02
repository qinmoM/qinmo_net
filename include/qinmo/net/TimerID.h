#pragma once

#include <stdint.h>

namespace qinmo
{
/// @namespace qinmo::net
namespace net
{

class TimerID
{
public:
    TimerID() noexcept : seq_(0) { }
    ~TimerID() = default;

    TimerID(const TimerID&) noexcept = default;
    TimerID& operator=(const TimerID&) noexcept = default;

    TimerID(TimerID&&) noexcept = default;
    TimerID& operator=(TimerID&&) noexcept = default;

    bool operator<(const TimerID& b) const noexcept
    {
        return seq_ < b.seq_;
    }

private:
    TimerID(uint64_t seq) noexcept : seq_(seq) { }

    uint64_t seq_;

    friend class TimerManager;
};
} // namespace net
} // namespace qinmo