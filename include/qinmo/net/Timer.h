#pragma once

#include "../base/Timestamp.h"
#include <functional>
#include <atomic>

namespace qinmo
{
/// @namespace qinmo::net
namespace net
{

using TimerFunc = std::function<void()>;

class Timer
{
public:
    Timer(TimerFunc func, Timestamp when, double intervalSeconds) noexcept;
    ~Timer();

public:
    uint64_t getSequence() const noexcept;
    Timestamp getTimestamp() const noexcept;
    int64_t getInterval() const noexcept;

    void run();
    void reset() noexcept;

private:
    static std::atomic<uint64_t> s_currSeq;

    TimerFunc func_;
    qinmo::Timestamp time_;
    uint64_t seq_;
    int64_t interval_;

};
} // namespace net
} // namespace qinmo