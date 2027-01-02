#include "qinmo/net/TcpConnect.h"

/// @namespace qinmo
namespace qinmo
{
/// @namespace qinmp::net
namespace net
{

TcpConnect TcpConnect::connectRaw(const InetAddr &serverAddr, SockFlags flags) noexcept
{
    SocketTCP sock = SocketTCP::createRaw(serverAddr, flags);
    if (!sock.isValid() || !sock.connect(serverAddr))
        return TcpConnect();

    return TcpConnect(std::move(sock));
}

TcpConnect TcpConnect::connectNonBlockOrDie(const InetAddr &serverAddr) noexcept
{
    return TcpConnect::connectRaw(serverAddr, SockFlags::NonBlocking | SockFlags::CloseOnExec);
}

TcpConnect::TcpConnect() noexcept : sock_() { }

TcpConnect::TcpConnect(SocketTCP&& sock) noexcept : sock_(std::move(sock)) { }

TcpConnect::~TcpConnect() { }


bool TcpConnect::isValid() const noexcept
{
    return sock_.isValid();
}

int TcpConnect::getfd() const noexcept
{
    return sock_.getfd();
}

InetAddr TcpConnect::getLocalAddr() const noexcept
{
    return sock_.getLocalAddr();
}

InetAddr TcpConnect::getPeerAddr() const noexcept
{
    return sock_.getPeerAddr();
}


ssize_t TcpConnect::recv(char *buf, size_t len) noexcept
{
    return sock_.recv(buf, len);
}

ssize_t TcpConnect::send(const char *buf, size_t len) noexcept
{
    return sock_.send(buf, len);
}

bool TcpConnect::shutdownWrite() noexcept
{
    return sock_.shutdownWrite();
}

bool TcpConnect::close() noexcept
{
    return sock_.close();
}


bool TcpConnect::setTcpNoDelay(bool enable) noexcept
{
    return sock_.setTcpNoDelay(enable);
}

bool TcpConnect::setKeepAlive(bool enable) noexcept
{
    return sock_.setKeepAlive(enable);
}

} // namespace net
} // namespace qinmo