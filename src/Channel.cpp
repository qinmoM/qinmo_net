#include "qinmo/net/Channel.h"
#include "qinmo/net/EventLoop.h"

namespace qinmo
{
/// @namespace qinmo::net
namespace net
{

Channel::Channel(EventLoop& eventLoop, int fd)
    : loop_(eventLoop)
    , tie_()
    , tied_(false)
    , fd_(fd)
    , events_(0)
    , revents_(0)
    , isInLoop_(false)
{ }

int Channel::fd() const noexcept
{
    return fd_;
}

poller::EventsType Channel::events() const noexcept
{
    return events_;
}

void Channel::tie(const std::shared_ptr<void>& obj)
{
    tied_ = true;
    tie_ = obj;
}

void Channel::setRevents(poller::EventsType revt)
{
    revents_ = revt;
}

EventLoop& Channel::getLoop() noexcept
{
    return loop_;
}

const EventLoop& Channel::getLoop() const noexcept
{
    return loop_;
}

bool Channel::isInLoop() const noexcept
{
    return isInLoop_.load();
}

void Channel::remove()
{
    loop_.removeChannel(*this);
}

void Channel::setReadEvent(TimeEventCallback ev) noexcept
{
    readEvent_ = std::move(ev);
}

void Channel::setWriteEvent(EventCallback ev) noexcept
{
    writeEvent_ = std::move(ev);
}

void Channel::setCloseEvent(EventCallback ev) noexcept
{
    closeEvent_ = std::move(ev);
}

void Channel::setErrorEvent(EventCallback ev) noexcept
{
    errorEvent_ = std::move(ev);
}

void Channel::enableRead()
{
    events_ |= poller::kReadEvent;
    updateInEventLoop();
}

void Channel::disableRead()
{
    events_ &= ~poller::kReadEvent;
    updateInEventLoop();
}

void Channel::enableWrite()
{
    events_ |= poller::kWriteEvent;
    updateInEventLoop();
}

void Channel::disableWrite()
{
    events_ &= ~poller::kWriteEvent;
    updateInEventLoop();
}

void Channel::disableAll()
{
    events_ = poller::kNoneEvent;
    updateInEventLoop();
}

bool Channel::isNone() const noexcept
{
    return !events_;
}

bool Channel::isRead() const noexcept
{
    return events_ & poller::kReadEvent;
}

bool Channel::isWrite() const noexcept
{
    return events_ & poller::kWriteEvent;
}

bool Channel::isAll() const noexcept
{
    return isRead() && isWrite();
}

void Channel::handle(Timestamp timestamp)
{
    auto guard = tie_.lock();
    if (tied_ && !guard)
        return;

    isInLoop_.store(true);

    if (closeEvent_ && (  (revents_ & (EPOLLHUP))  &&  !(revents_ & (EPOLLIN))  ) )
        closeEvent_();

    if (errorEvent_ && (  revents_ & (EPOLLERR)  ) )
        errorEvent_();

    if (readEvent_ && (  revents_ & (EPOLLIN | EPOLLPRI | EPOLLRDHUP)  ) )
        readEvent_(timestamp);

    if (writeEvent_ && (  revents_ & (EPOLLOUT)  ) )
        writeEvent_();

    isInLoop_.store(false);
}

void Channel::updateInEventLoop()
{
    loop_.setChannel(*this);
}

} // namespace net
} // namespace qinmo