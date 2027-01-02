#include "qinmo/net/TcpListen.h"

/// @namespace qinmo
namespace qinmo
{
/// @namespace qinmp::net
namespace net
{

TcpListen TcpListen::createRaw(const InetAddr& addr, SockFlags flags) noexcept
{
    return TcpListen(SocketTCP::createRaw(addr, flags));
}

TcpListen TcpListen::createNonBlockOrDie(const InetAddr& addr) noexcept
{
    return TcpListen::createRaw(addr, SockFlags::NonBlocking | SockFlags::CloseOnExec);
}



TcpListen::TcpListen() noexcept
    : sock_()
    , state_(TcpListenState::Created)
{ }

TcpListen::TcpListen(SocketTCP&& sock) noexcept
    : sock_(std::move(sock))
    , state_(TcpListenState::Created)
{ }



bool TcpListen::isValid() const noexcept
{
    return sock_.isValid();
}

bool TcpListen::isBind() const noexcept
{
    return state_ >= TcpListenState::Bound;
}

bool TcpListen::isListen() const noexcept
{
    return state_ >= TcpListenState::Listening;
}

int TcpListen::getfd() const noexcept
{
    return sock_.getfd();
}

InetAddr TcpListen::getLocalAddr() const noexcept
{
    return sock_.getLocalAddr();
}

InetAddr TcpListen::getPeerAddr() const noexcept
{
    return sock_.getPeerAddr();
}



ssize_t TcpListen::recv(char* buf, size_t len) noexcept
{
    return sock_.recv(buf, len);
}

ssize_t TcpListen::send(const char* buf, size_t len) noexcept
{
    return sock_.send(buf, len);
}

bool TcpListen::bind(const InetAddr& addr) noexcept
{
    if (TcpListenState::Created != state_ || !sock_.bind(addr))
        return false;

    state_ = TcpListenState::Bound;
    return true;
}

bool TcpListen::listen(int num) noexcept
{
    if (TcpListenState::Bound != state_ || !sock_.listen(num))
        return false;

    state_ = TcpListenState::Listening;
    return true;
}

TcpConnect TcpListen::accept(InetAddr& addr, SockFlags flags) noexcept
{
    if (TcpListenState::Listening != state_)
        return TcpConnect();

    return TcpConnect(sock_.accept(addr, flags));
}

TcpConnect TcpListen::acceptNonBlockOrDie(InetAddr &addr) noexcept
{
    return accept(addr, SockFlags::NonBlocking | SockFlags::CloseOnExec);
}

bool TcpListen::close() noexcept
{
    return sock_.close();
}



bool TcpListen::setReusePort(bool enable) noexcept
{
    if (TcpListenState::Created > state_ || TcpListenState::Bound <= state_)
        return false;

    return sock_.setReusePort(enable);
}

bool TcpListen::setReuseAddr(bool enable) noexcept
{
    if (TcpListenState::Created > state_ || TcpListenState::Bound <= state_)
        return false;

    return sock_.setReuseAddr(enable);
}


} // namespace net
} // namespace qinmo