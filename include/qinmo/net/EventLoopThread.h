#pragma once

#include "qinmo/base/Thread.h"

namespace qinmo
{
/// @namespace qinmo::net
namespace net
{

class EventLoop;

class EventLoopThread
{
public:
    using EventLoopThreadInitFunc = std::function<void(EventLoop&)>;

public:
    /// @param func initialization function
    EventLoopThread(EventLoopThreadInitFunc func = [](EventLoop&) -> void {});
    ~EventLoopThread();

    EventLoopThread(const EventLoopThread&) = delete;
    EventLoopThread& operator=(const EventLoopThread&) = delete;

    EventLoopThread(EventLoopThread&&) = delete;
    EventLoopThread& operator=(EventLoopThread&&) = delete;

public:
    /// @brief start `EventLoop` and `Thread` when first called  and  get `EventLoop` pointer
    /// @note - only return EventLoop pointer when already started
    /// @note - blocking until EventLoop has created
    /// @note - Not thread-safe, do not call concurrently from two threads
    EventLoop* start();

private:
    /// @brief pass to the thread
    void threadFunc();

    std::atomic<bool> started_;

    qinmo::Thread thread_;
    EventLoopThreadInitFunc func_;

    EventLoop* loop_;
    std::mutex mutex_;
    std::condition_variable cv_;

};
} // namespace net
} // namespace qinmo